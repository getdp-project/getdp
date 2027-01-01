// GetDP - Copyright (C) 1997-2027 P. Dular and C. Geuzaine, University of Liège
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include <stdlib.h>
#include <math.h>
#include "ProData.h"
#include "GeoData.h"
#include "DofData.h"
#include "Cal_Quantity.h"
#include "BF.h"
#include "Gauss.h"
#include "Message.h"

#define SQU(a) ((a) * (a))

int Get_ValueFromForm(int Form)
{
  switch(Form) {
  case FORM0:
  case FORM3:
  case FORM3P:
  case SCALAR: return (SCALAR);

  case FORM1:
  case FORM1P:
  case FORM1S:
  case FORM2:
  case FORM2P:
  case FORM2S:
  case VECTOR:
  case VECTORP: return (VECTOR);

  default:
    Message::Error("Unknown Form type in 'Get_ValueFromForm'");
    return (-1);
  }
}

// The 'Current.XXX' should be reorganized

struct IntegrationCase *Get_IntegrationCase(struct Element *Element,
                                            List_T *IntegrationCase_L,
                                            int CriterionIndex)
{
  struct Value Criterion;

  if(CriterionIndex >= 0) {
    Current.Element = Element;
    Current.ElementSource = Element->ElementSource;
    Get_ValueOfExpression(
      (struct Expression *)List_Pointer(Problem_S.Expression, CriterionIndex),
      NULL, 0., 0., 0., &Criterion);
    if(Criterion.Val[0] < 0 || Criterion.Val[0] >= List_Nbr(IntegrationCase_L))
      Message::Error("Integration criterion out of range");
  }
  else {
    if(List_Nbr(IntegrationCase_L) > 1)
      Message::Error("Missing integration criterion");
    Criterion.Val[0] = 0;
  }

  return ((struct IntegrationCase *)List_Pointer(IntegrationCase_L,
                                                 (int)Criterion.Val[0]));
}

// The quadrature of an integration case for an element: the one of the
// degree of the case if it has one, the one given for the type of the element
// or, with Integration Auto, the smallest rule that is exact for the
// polynomials of the given degree (a negative Degree means that the degree of
// the integrand is not known). Returns NULL if there is none.
struct Quadrature *Get_QuadratureOfElement(
  struct IntegrationCase *IntegrationCase_P, struct Element *Element,
  int Degree)
{
  if(IntegrationCase_P->Degree >= 0)
    return Get_QuadratureOfDegree(IntegrationCase_P->Type, Element->Type,
                                  IntegrationCase_P->Degree);
  if(!IntegrationCase_P->Auto)
    return (struct Quadrature *)List_PQuery(IntegrationCase_P->Case,
                                            &Element->Type, fcmp_int);
  if(Degree < 0) {
    Message::Error("Integration Auto cannot be used here (the degree of the "
                   "integrand is not known): define an Integration method");
    return NULL;
  }
  return Get_AutomaticQuadrature(Element->Type,
                                 Degree + IntegrationCase_P->AutoExtra);
}

// the order of the geometry of the elements of a type, and whether they are
// simplices
int Get_GeometricOrder(int Type, bool *Simplex)
{
  *Simplex = false;
  switch(Type) {
  case POINT_ELEMENT:
  case LINE:
  case TRIANGLE:
  case TETRAHEDRON: *Simplex = true; return 1;
  case LINE_2:
  case TRIANGLE_2:
  case TETRAHEDRON_2: *Simplex = true; return 2;
  case LINE_3:
  case TRIANGLE_3:
  case TETRAHEDRON_3: *Simplex = true; return 3;
  case LINE_4:
  case TRIANGLE_4:
  case TETRAHEDRON_4: *Simplex = true; return 4;
  case QUADRANGLE_2:
  case QUADRANGLE_2_8N:
  case HEXAHEDRON_2:
  case HEXAHEDRON_2_20N:
  case PRISM_2:
  case PRISM_2_15N:
  case PYRAMID_2:
  case PYRAMID_2_13N: return 2;
  case QUADRANGLE_3:
  case HEXAHEDRON_3:
  case PRISM_3:
  case PYRAMID_3: return 3;
  case QUADRANGLE_4:
  case HEXAHEDRON_4:
  case PRISM_4: return 4;
  default: return 1;
  }
}

// The degree of the polynomials that the basis functions of a quantity (or
// their derivative, for another operator than NoOp) are in the reference
// element: the total degree on the simplices, the degree in each variable on
// the other elements.
int Get_IntegrationDegree(struct Element *Element,
                          struct QuantityStorage *QuantityStorage_P,
                          int Type_Operator)
{
  bool simplex;
  const int geometric = Get_GeometricOrder(Element->Type, &simplex);
  int degree = 0;
  for(int i = 0; i < QuantityStorage_P->NbrElementaryBasisFunction; i++) {
    struct BasisFunction *BF = QuantityStorage_P->BasisFunction[i].BasisFunction;
    if(!BF) continue;
    // the orders of the vector functions are half integers for the
    // incomplete polynomials (e.g. 0.5 for the Whitney functions, of degree
    // 1)
    double order = BF->Order;
    // the order of a Legendre function depends on the type of element (that
    // of the BasisFunction is its order on the simplices: the functions of
    // the edges are of higher degree on the other elements)
    if(BF->Legendre > 0) {
      const double o = BF_GetLegendreOrder(BF, Element->Type);
      if(o >= 0.) order = o;
    }
    int d = (int)ceil(order - 1.e-6);
    // the nodal functions, and those made of them, have the order of the
    // element
    void (*const F)() = BF->Function;
    if((F == (void (*)())BF_Node || F == (void (*)())BF_GroupOfNodes ||
        F == (void (*)())BF_PerpendicularEdge ||
        F == (void (*)())BF_GroupOfPerpendicularEdges ||
        F == (void (*)())BF_NodeX || F == (void (*)())BF_NodeY ||
        F == (void (*)())BF_NodeZ) &&
       d < geometric)
      d = geometric;
    // the functions that are derivatives (e.g. BF_GradNode, whose derivative
    // is BF_Zero) have the order of the derivative on the simplices: on the
    // other elements they keep the degree in the other variables (one too
    // many for the constant functions)
    if(!simplex &&
       (BF->LegendreDerivative || BF->dFunction == (void (*)())BF_Zero))
      d++;
    if(d > degree) degree = d;
  }
  // the derivative loses one degree on the simplices only: on the other
  // elements the degree in the other variables is kept
  if(Type_Operator != NOOP && simplex && degree > 0) degree--;
  return degree;
}

// What the geometry adds to the degree of an integrand: nothing on the
// straight simplices, whose Jacobian is constant; one degree on the other
// straight elements, and two per order of the geometry beyond the first on
// the curved ones (the integrands are then rational functions: these are
// rules of thumb). The axisymmetric Jacobians multiply the integrand by the
// radius (one more degree), and those in the square of the radius (VolAxiSqu)
// by two more degrees.
int Get_GeometricIntegrationDegree(struct Element *Element)
{
  bool simplex;
  const int geometric = Get_GeometricOrder(Element->Type, &simplex);
  int axi = 0;
  if(Element->JacobianCase) {
    switch(Element->JacobianCase->TypeJacobian) {
    case JACOBIAN_SUR_AXI:
    case JACOBIAN_VOL_AXI:
    case JACOBIAN_SUR_AXI_SPH_SHELL:
    case JACOBIAN_VOL_AXI_SPH_SHELL:
    case JACOBIAN_SUR_AXI_RECT_SHELL:
    case JACOBIAN_VOL_AXI_RECT_SHELL:
    case JACOBIAN_VOL_AXI_PLPD_X: axi = 1; break;
    case JACOBIAN_SUR_AXI_SQU:
    case JACOBIAN_VOL_AXI_SQU:
    case JACOBIAN_SUR_AXI_SQU_SPH_SHELL:
    case JACOBIAN_VOL_AXI_SQU_SPH_SHELL:
    case JACOBIAN_SUR_AXI_SQU_RECT_SHELL:
    case JACOBIAN_VOL_AXI_SQU_RECT_SHELL: axi = 2; break;
    default: break;
    }
  }
  return (simplex ? 0 : 1) + 2 * (geometric - 1) + axi;
}

void Get_FunctionValue(int Nbr_Function, void (*xFunctionBF[])(),
                       int Type_Operator,
                       struct QuantityStorage *QuantityStorage_P,
                       int *Type_Form)
{
  int i;

  switch(Type_Operator) {
  case NOOP:
    *Type_Form = QuantityStorage_P->TypeQuantity;
    for(i = 0; i < Nbr_Function; i++)
      xFunctionBF[i] =
        QuantityStorage_P->BasisFunction[i].BasisFunction->Function;
    break;

  case EXTDER:
    *Type_Form = QuantityStorage_P->TypeQuantity + 1;
    for(i = 0; i < Nbr_Function; i++)
      xFunctionBF[i] =
        QuantityStorage_P->BasisFunction[i].BasisFunction->dFunction;
    break;

  case EXTDERINV:
    *Type_Form = QuantityStorage_P->TypeQuantity - 1;
    for(i = 0; i < Nbr_Function; i++)
      xFunctionBF[i] =
        QuantityStorage_P->BasisFunction[i].BasisFunction->dInvFunction;
    break;

  case GRAD:
    if(QuantityStorage_P->TypeQuantity == FORM0) {
      *Type_Form = QuantityStorage_P->TypeQuantity + 1;
      for(i = 0; i < Nbr_Function; i++)
        xFunctionBF[i] =
          QuantityStorage_P->BasisFunction[i].BasisFunction->dFunction;
    }
    else {
      // (not on a space of Type Scalar: its basis functions have no
      // derivative in the physical space)
      Message::Error("Cannot apply Grad operator to quantity type %d",
                     QuantityStorage_P->TypeQuantity);
    }
    break;

  case CURL:
    if((QuantityStorage_P->TypeQuantity == FORM1) ||
       (QuantityStorage_P->TypeQuantity == FORM1P)) {
      *Type_Form = QuantityStorage_P->TypeQuantity + 1;
      for(i = 0; i < Nbr_Function; i++)
        xFunctionBF[i] =
          QuantityStorage_P->BasisFunction[i].BasisFunction->dFunction;
    }
    else if(QuantityStorage_P->TypeQuantity == VECTOR) {
      *Type_Form = VECTOR;
      for(i = 0; i < Nbr_Function; i++)
        xFunctionBF[i] =
          QuantityStorage_P->BasisFunction[i].BasisFunction->dFunction;
    }
    else {
      Message::Error("Cannot apply Curl operator to quantity type %d",
                     QuantityStorage_P->TypeQuantity);
    }
    break;

  case DIV:
    if(QuantityStorage_P->TypeQuantity == FORM2) {
      *Type_Form = QuantityStorage_P->TypeQuantity + 1;
      for(i = 0; i < Nbr_Function; i++)
        xFunctionBF[i] =
          QuantityStorage_P->BasisFunction[i].BasisFunction->dFunction;
    }
    else if(QuantityStorage_P->TypeQuantity == VECTOR) {
      *Type_Form = SCALAR;
      for(i = 0; i < Nbr_Function; i++)
        xFunctionBF[i] =
          QuantityStorage_P->BasisFunction[i].BasisFunction->dInvFunction;
    }
    else {
      Message::Error("Cannot apply Div operator to quantity type %d",
                     QuantityStorage_P->TypeQuantity);
    }
    break;

  case GRADINV:
    if(QuantityStorage_P->TypeQuantity == FORM1) {
      *Type_Form = QuantityStorage_P->TypeQuantity - 1;
      for(i = 0; i < Nbr_Function; i++)
        xFunctionBF[i] =
          QuantityStorage_P->BasisFunction[i].BasisFunction->dInvFunction;
    }
    else {
      Message::Error("Cannot apply GradInv operator to quantity type %d",
                     QuantityStorage_P->TypeQuantity);
    }
    break;

  case CURLINV:
    if(QuantityStorage_P->TypeQuantity == FORM2) {
      *Type_Form = QuantityStorage_P->TypeQuantity - 1;
      for(i = 0; i < Nbr_Function; i++)
        xFunctionBF[i] =
          QuantityStorage_P->BasisFunction[i].BasisFunction->dInvFunction;
    }
    else {
      Message::Error("Cannot apply CurlInv operator to quantity type %d",
                     QuantityStorage_P->TypeQuantity);
    }
    break;

  case DIVINV:
    if((QuantityStorage_P->TypeQuantity == FORM3) ||
       (QuantityStorage_P->TypeQuantity == FORM3P)) {
      *Type_Form = QuantityStorage_P->TypeQuantity - 1;
      for(i = 0; i < Nbr_Function; i++)
        xFunctionBF[i] =
          QuantityStorage_P->BasisFunction[i].BasisFunction->dInvFunction;
    }
    else {
      Message::Error("Cannot apply DivInv operator to quantity type %d",
                     QuantityStorage_P->TypeQuantity);
    }
    break;

  case OP_D1:
    if(QuantityStorage_P->TypeQuantity == VECTOR) {
      *Type_Form = VECTOR;
      for(i = 0; i < Nbr_Function; i++)
        xFunctionBF[i] =
          QuantityStorage_P->BasisFunction[i].BasisFunction->dFunction;
    }
    else {
      Message::Error("Cannot apply D1 operator to quantity type %d",
                     QuantityStorage_P->TypeQuantity);
    }
    break;

  case OP_D2:
    if(QuantityStorage_P->TypeQuantity == VECTOR) {
      *Type_Form = VECTOR;
      for(i = 0; i < Nbr_Function; i++)
        xFunctionBF[i] =
          QuantityStorage_P->BasisFunction[i].BasisFunction->dInvFunction;
    }
    else {
      Message::Error("Cannot apply D2 operator to quantity type %d",
                     QuantityStorage_P->TypeQuantity);
    }
    break;

  case OP_D3:
    if(QuantityStorage_P->TypeQuantity == VECTOR) {
      *Type_Form = VECTOR;
      for(i = 0; i < Nbr_Function; i++)
        xFunctionBF[i] =
          QuantityStorage_P->BasisFunction[i].BasisFunction->dPlusFunction;
    }
    else {
      Message::Error("Cannot apply D3 operator to quantity type %d",
                     QuantityStorage_P->TypeQuantity);
    }
    break;

  default: Message::Error("Unknown operator in 'Get_FunctionValue'"); break;
  }
}

void Get_InitFunctionValue(int Type_Operator,
                           struct QuantityStorage *QuantityStorage_P,
                           int *Type_Form)
{
  switch(Type_Operator) {
  case NOOP: *Type_Form = QuantityStorage_P->TypeQuantity; break;

  case EXTDER: *Type_Form = QuantityStorage_P->TypeQuantity + 1; break;

  case EXTDERINV: *Type_Form = QuantityStorage_P->TypeQuantity - 1; break;

  case GRAD:
    if(QuantityStorage_P->TypeQuantity == FORM0)
      *Type_Form = QuantityStorage_P->TypeQuantity + 1;
    else if(QuantityStorage_P->TypeQuantity == SCALAR)
      *Type_Form = VECTOR;
    break;

  case CURL:
    if((QuantityStorage_P->TypeQuantity == FORM1) ||
       (QuantityStorage_P->TypeQuantity == FORM1P))
      *Type_Form = QuantityStorage_P->TypeQuantity + 1;
    else if(QuantityStorage_P->TypeQuantity == VECTOR)
      *Type_Form = VECTOR;
    break;

  case DIV:
    if(QuantityStorage_P->TypeQuantity == FORM2)
      *Type_Form = QuantityStorage_P->TypeQuantity + 1;
    else if(QuantityStorage_P->TypeQuantity == VECTOR)
      *Type_Form = SCALAR;
    break;

  case GRADINV:
    if(QuantityStorage_P->TypeQuantity == FORM1)
      *Type_Form = QuantityStorage_P->TypeQuantity - 1;
    else if(QuantityStorage_P->TypeQuantity == VECTOR)
      *Type_Form = SCALAR;
    break;

  case CURLINV:
    if(QuantityStorage_P->TypeQuantity == FORM2)
      *Type_Form = QuantityStorage_P->TypeQuantity - 1;
    else if(QuantityStorage_P->TypeQuantity == VECTOR)
      *Type_Form = VECTOR;
    break;

  case DIVINV:
    if((QuantityStorage_P->TypeQuantity == FORM3) ||
       (QuantityStorage_P->TypeQuantity == FORM3P))
      *Type_Form = QuantityStorage_P->TypeQuantity - 1;
    else if(QuantityStorage_P->TypeQuantity == SCALAR)
      *Type_Form = VECTOR;
    break;

  case OP_D1:
  case OP_D2:
  case OP_D3:
    *Type_Form = VECTOR;
    break;

  default: Message::Error("Unknown operator in 'Get_InitFunctionValue'"); break;
  }
}

double Cal_InterpolationOrder(struct Element *Element,
                              struct QuantityStorage *QuantityStorage)
{
  int i;
  double Order = 0.0;

  for(i = 0; i < QuantityStorage->NbrElementaryBasisFunction; i++)
    if(QuantityStorage->BasisFunction[i].Dof->Type == DOF_UNKNOWN)
      Order =
        std::max(QuantityStorage->BasisFunction[i].BasisFunction->Order, Order);

  return (Order);
}

double Cal_MaxEdgeLength(struct Element *Element)
{
  int i, NbrEdges;
  const int *IM, *N;
  double l, lmax = 0.0;

  IM = Geo_GetIM_Den(Element->Type, &NbrEdges);
  for(i = 0; i < NbrEdges; i++) {
    N = IM + i * NBR_MAX_SUBENTITIES_IN_ELEMENT;
    l = sqrt(SQU(Element->x[abs(N[1]) - 1] - Element->x[abs(N[0]) - 1]) +
             SQU(Element->y[abs(N[1]) - 1] - Element->y[abs(N[0]) - 1]) +
             SQU(Element->z[abs(N[1]) - 1] - Element->z[abs(N[0]) - 1]));
    lmax = std::max(lmax, l);
  }

  return (lmax);
}
