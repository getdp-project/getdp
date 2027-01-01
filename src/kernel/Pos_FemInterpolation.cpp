// GetDP - Copyright (C) 1997-2027 P. Dular and C. Geuzaine, University of Liège
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include <algorithm>
#include <memory>
#include <vector>
#include "ProData.h"
#include "GeoData.h"
#include "DofData.h"
#include "Get_DofOfElement.h"
#include "Get_ElementSource.h"
#include "Get_Geometry.h"
#include "Get_FunctionValue.h"
#include "Cal_IntegralQuantity.h"
#include "Cal_GalerkinTermOfFemEquation.h"
#include "Pos_Search.h"
#include "Message.h"

// Pos_FemInterpolation, at the end of this file, computes the value of a
// quantity at a point of an element: the sum, over its basis functions, of
// the value of the function times the value of its Dof. There is one function
// for each kind of quantity:
//
// - a global quantity (a current, a voltage...) is the value of its Dof;
// - a local quantity (a field) is interpolated with the basis functions of
//   the element;
// - an integral quantity is the sum, over the elements of its source, of the
//   integrals of the basis functions of these elements times a kernel.
//
// The value has Current.NbrHar parts (1 for a real value; the real and the
// imaginary parts of each frequency otherwise), of MAX_DIM components each.

// Whether the functions of a form have scalar or vector values (NONE if the
// form is unknown)
static int Get_TypeOfValueOfForm(int Type_Form)
{
  switch(Type_Form) {
  case FORM0:
  case FORM3:
  case FORM3P:
  case SCALAR: return SCALAR;
  case FORM1:
  case FORM1P:
  case FORM2:
  case FORM2P:
  case FORM1S:
  case FORM2S:
  case VECTOR:
  case VECTORP: return VECTOR;
  default: return NONE;
  }
}

// The Current.NbrHar parts of the value of the Dof of a basis function of a
// quantity. With QUANTITY_BF the basis function itself is asked for, not the
// field: the value is then 1 for the function of the current sub-region and 0
// for the others. The system of the quantity can have fewer harmonics than the
// current one (e.g. a static field in a harmonic formulation): the parts that
// it does not have are 0 (with more, only those of the current one are read).
static void
Get_DofValueOfBasisFunction(struct QuantityStorage *QuantityStorage_P, int j,
                            int Type_Quantity, double *Value)
{
  struct Dof *Dof_P = QuantityStorage_P->BasisFunction[j].Dof;
  if(Type_Quantity == QUANTITY_BF) {
    for(int k = 0; k < Current.NbrHar; k++) Value[k] = 0.;
    const double one = (Dof_P->Entity == Current.SubRegion) ? 1. : 0.;
    for(int k = 0; k < Current.NbrHar; k += 2) Value[k] = one;
  }
  else {
    struct DofData *DofData_P = QuantityStorage_P->FunctionSpace->DofData;
    const int NbrHar = std::min(Current.NbrHar, DofData_P->NbrHar);
    for(int k = NbrHar; k < Current.NbrHar; k++) Value[k] = 0.;
    if(NbrHar == 1)
      Dof_GetRealDofValue(DofData_P, Dof_P, Value);
    else
      for(int k = 0; k < NbrHar; k += 2)
        Dof_GetComplexDofValue(DofData_P, Dof_P + k / 2 * gCOMPLEX_INCREMENT,
                               &Value[k], &Value[k + 1]);
  }
}

// Adds to Val the product of the real value of a function (BF: NbrComp
// components) by the value of its Dof
static inline void Add_RealFunctionTimesDof(const double *BF, int NbrComp,
                                            const double *DofValue, double *Val)
{
  for(int k = 0; k < Current.NbrHar; k++)
    for(int c = 0; c < NbrComp; c++)
      Val[MAX_DIM * k + c] += BF[c] * DofValue[k];
}

// The same for a function that has a value of Current.NbrHar parts, like the
// value of the Dof
static inline void Add_FunctionTimesDof(const double *BF, int NbrComp,
                                        const double *DofValue, double *Val)
{
  if(Current.NbrHar == 1) {
    for(int c = 0; c < NbrComp; c++) Val[c] += BF[c] * DofValue[0];
    return;
  }
  for(int k = 0; k < Current.NbrHar; k += 2) {
    const double *BF_r = &BF[MAX_DIM * k], *BF_i = &BF[MAX_DIM * (k + 1)];
    const double Dof_r = DofValue[k], Dof_i = DofValue[k + 1];
    for(int c = 0; c < NbrComp; c++) {
      Val[MAX_DIM * k + c] += BF_r[c] * Dof_r - BF_i[c] * Dof_i;
      Val[MAX_DIM * (k + 1) + c] += BF_r[c] * Dof_i + BF_i[c] * Dof_r;
    }
  }
}

// The element of the interpolation

// The supports of the basis functions of a quantity (of those of its subspace,
// if it has one), outside of which it is zero; none for a global quantity, nor
// for an integral quantity, whose supports are those of its sources
static std::vector<struct Group *>
Get_SupportsOfQuantity(struct QuantityStorage *QuantityStorage_P)
{
  std::vector<struct Group *> Supports;
  if(QuantityStorage_P->DefineQuantity->Type != LOCALQUANTITY) return Supports;
  List_T *BasisFunction_L = QuantityStorage_P->FunctionSpace->BasisFunction;
  List_T *Index_L = QuantityStorage_P->DefineQuantity->IndexInFunctionSpace;
  const int n = List_Nbr(Index_L ? Index_L : BasisFunction_L);
  for(int i = 0; i < n; i++) {
    const int j = Index_L ? *(int *)List_Pointer(Index_L, i) : i;
    struct Group *Group_P = (struct Group *)List_Pointer(
      Problem_S.Group,
      ((struct BasisFunction *)List_Pointer(BasisFunction_L, j))->SupportIndex);
    // (defined in all the regions)
    if(!Group_P->InitialList) return std::vector<struct Group *>();
    if(std::find(Supports.begin(), Supports.end(), Group_P) == Supports.end())
      Supports.push_back(Group_P);
  }
  return Supports;
}

// Returns the element in which the quantity is interpolated, or NULL after an
// error. It is the element that is given, unless the quantity is asked for at
// given coordinates (UseXYZ) or lives on another mesh than the current one:
// the element that contains the point is then searched (it becomes
// TheElement, with (u, v, w) the point in its reference element), in that
// other mesh if need be, which becomes the current one: *PreviousGeoData is
// then the mesh to restore after the interpolation (NULL otherwise).
static struct Element *Get_ElementOfInterpolation(
  struct Element *Element, struct QuantityStorage *QuantityStorage_P,
  int Type_Dimension, int UseXYZ, double *u, double *v, double *w, double x,
  double y, double z, struct Element *TheElement,
  struct GeoData **PreviousGeoData)
{
  *PreviousGeoData = NULL;

  if(!QuantityStorage_P->FunctionSpace) {
    Message::Error("No available function space for quantity");
    return NULL;
  }
  if(!QuantityStorage_P->FunctionSpace->DofData) {
    Message::Error("No available data to interpolate quantity");
    return NULL;
  }

  int GeoDataNum = QuantityStorage_P->FunctionSpace->DofData->GeoDataIndex;
  bool UseNewGeo = (GeoDataNum != Current.GeoData->Num);

  if(!UseXYZ && !UseNewGeo) return Element;

  if(Dof_UseLocalDofs()) {
    // the point can be anywhere in the mesh, in an element whose Dofs (or
    // that itself) this rank does not have
    Message::Error("A quantity evaluated at given coordinates or on "
                   "another mesh needs all the Dofs on all the ranks "
                   "(use -all-dofs)");
    return NULL;
  }
  if(UseNewGeo) {
    *PreviousGeoData = Current.GeoData;
    Current.GeoData = (struct GeoData *)List_Pointer(Run.GeoData_L, GeoDataNum);
  }
  if(!UseXYZ) {
    x = y = z = 0.;
    for(int i = 0; i < Element->GeoElement->NbrNodes; i++) {
      x += Element->x[i] * Element->n[i];
      y += Element->y[i] * Element->n[i];
      z += Element->z[i] * Element->n[i];
    }
  }
  Get_InitDofOfElement(TheElement);
  // (a point between several regions, or in an element that is in several
  // groups, is taken where the quantity is defined)
  InWhichElement(Current.GeoData, NULL, TheElement,
                 (Type_Dimension >= 0) ? Type_Dimension : DIM_ALL, x, y, z, u,
                 v, w, Get_SupportsOfQuantity(QuantityStorage_P));
  Get_DofOfElement(TheElement, QuantityStorage_P->FunctionSpace,
                   QuantityStorage_P,
                   QuantityStorage_P->DefineQuantity->IndexInFunctionSpace);
  return TheElement;
}

// Global quantity
static void Pos_GlobalInterpolation(struct QuantityStorage *QuantityStorage_P,
                                    int Type_Quantity, double Val[],
                                    int *Type_Value)
{
  double DofValue[NBR_MAX_HARMONIC];
  for(int k = 0; k < Current.NbrHar; k++) DofValue[k] = 0.;
  if(QuantityStorage_P->NbrElementaryBasisFunction)
    Get_DofValueOfBasisFunction(QuantityStorage_P, 0, Type_Quantity, DofValue);
  for(int k = 0; k < Current.NbrHar; k++) Val[MAX_DIM * k] = DofValue[k];
  *Type_Value = SCALAR;
}

// Local quantity

// At the points of a set given for the element (the nodes of the element on
// which a field is exported, the points of a quadrature) the values of the
// Dofs of a quantity are those of the first point: they are kept (for a few
// quantities), and returned here; NULL if the point is not one of a set.
//
// The values are in use until the KeptDofValues returned is destroyed: the
// interpolation of a quantity can interpolate others before it is done (a
// BF_Global function is the field of another quantity), which must not take
// the place of values in use. If all the places are in use the values are
// not kept (NULL).
struct DofValuesOfElement {
  struct QuantityStorage *Quantity = NULL;
  struct Solution *Solution = NULL;
  unsigned long long Pass = 0;
  int NbrDof = 0, NbrHar = 0, Users = 0;
  std::vector<double> Values;
};

class KeptDofValues {
public:
  KeptDofValues(DofValuesOfElement *d) : _d(d)
  {
    if(_d) _d->Users++;
  }
  KeptDofValues(const KeptDofValues &) = delete;
  KeptDofValues &operator=(const KeptDofValues &) = delete;
  ~KeptDofValues()
  {
    if(_d) _d->Users--;
  }
  const double *data() const { return _d ? _d->Values.data() : NULL; }

private:
  DofValuesOfElement *_d;
};

static DofValuesOfElement *
Get_KeptDofValuesOfElement(struct Element *Element,
                           struct QuantityStorage *QuantityStorage_P)
{
  const unsigned long long pass = Cal_GetReferencePointPass(Element);
  if(!pass) return NULL;

  static std::vector<DofValuesOfElement> Kept(4);
  static int Next = 0;

  const int Nbr_Dof = QuantityStorage_P->NbrElementaryBasisFunction;
  struct DofData *DofData_P = QuantityStorage_P->FunctionSpace->DofData;
  for(auto &d : Kept)
    if(d.Pass == pass && d.Quantity == QuantityStorage_P &&
       d.Solution == DofData_P->CurrentSolution && d.NbrDof == Nbr_Dof &&
       d.NbrHar == Current.NbrHar)
      return &d;

  // the next place that is not in use
  DofValuesOfElement *D = NULL;
  for(std::size_t i = 0; i < Kept.size() && !D; i++) {
    if(!Kept[Next].Users) D = &Kept[Next];
    Next = (Next + 1) % Kept.size();
  }
  if(!D) return NULL;

  D->Pass = 0; // (not valid until all the values are set)
  D->Quantity = QuantityStorage_P;
  D->Solution = DofData_P->CurrentSolution;
  D->NbrDof = Nbr_Dof;
  D->NbrHar = Current.NbrHar;
  D->Values.resize((std::size_t)Nbr_Dof * Current.NbrHar);
  KeptDofValues InUse(D);
  for(int j = 0; j < Nbr_Dof; j++)
    Get_DofValueOfBasisFunction(QuantityStorage_P, j, QUANTITY_SIMPLE,
                                &D->Values[(std::size_t)j * Current.NbrHar]);
  D->Pass = pass;
  return D;
}

static void Pos_LocalInterpolation(struct Element *Element,
                                   struct QuantityStorage *QuantityStorage_P,
                                   int Type_Quantity, int Type_Operator,
                                   double u, double v, double w, double Val[],
                                   int *Type_Value,
                                   int Flag_ChangeOfCoordinates)
{
  typedef void (*BF_Function)(struct Element *, int, double, double, double,
                              double[]);
  typedef void (*ChangeOfCoordinates_Function)(struct Element *, double *,
                                               double *);

  for(int k = 0; k < Current.NbrHar * MAX_DIM; k++) Val[k] = 0.;

  if(Element->Num == NO_ELEMENT) {
    Message::Warning(
      "No element found in mesh for LocalQuantity interpolation");
    *Type_Value = VECTOR;
    return;
  }

  // the basis functions (with the operator applied) and their change of
  // coordinates from the reference element
  const int Nbr_Dof = QuantityStorage_P->NbrElementaryBasisFunction;
  StackArray<BF_Function, NBR_BASISFUNCTIONS_ON_STACK> xFunctionBF;
  xFunctionBF.resize(Nbr_Dof);
  int Type_Form;
  Get_FunctionValue(Nbr_Dof, (void (**)())xFunctionBF.data(), Type_Operator,
                    QuantityStorage_P, &Type_Form);
  ChangeOfCoordinates_Function xChangeOfCoordinates =
    (ChangeOfCoordinates_Function)Get_ChangeOfCoordinates(
      Flag_ChangeOfCoordinates, Type_Form);

  *Type_Value = Get_TypeOfValueOfForm(Type_Form);
  if(*Type_Value == NONE) {
    Message::Error("Unknown Form type in 'Pos_FemInterpolation'");
    return;
  }
  const int NbrComp = (*Type_Value == SCALAR) ? 1 : 3;

  // the values of the Dofs can be at hand
  // (in use until the end of the interpolation)
  KeptDofValues Kept((Type_Quantity != QUANTITY_BF) ?
                       Get_KeptDofValuesOfElement(Element, QuantityStorage_P) :
                       NULL);
  const double *DofValues = Kept.data();

  // and so can the values of the functions in the reference element, at an
  // integration point of a Galerkin term
  const double *Ref = Cal_GetReferenceValuesAtIntegrationPoint(
    Element, u, v, w, Nbr_Dof, (void (**)())xFunctionBF.data(),
    QuantityStorage_P);

  if(Ref && DofValues) {
    // with both, the field is interpolated in the reference element, and the
    // result (each of its parts) is mapped to the element once: the change of
    // coordinates is linear
    const int nh = Current.NbrHar;
    for(int k = 0; k < nh; k++) {
      double r[3] = {0., 0., 0.}, m[MAX_DIM] = {0., 0., 0.};
      for(int j = 0; j < Nbr_Dof; j++) {
        const double d = DofValues[j * nh + k];
        r[0] += Ref[3 * j] * d;
        r[1] += Ref[3 * j + 1] * d;
        r[2] += Ref[3 * j + 2] * d;
      }
      xChangeOfCoordinates(Element, r, m);
      for(int c = 0; c < NbrComp; c++) Val[MAX_DIM * k + c] += m[c];
    }
    return;
  }

  // otherwise each function is mapped to the element, and multiplied by the
  // value of its Dof
  for(int j = 0; j < Nbr_Dof; j++) {
    double BFu[MAX_DIM], BF[MAX_DIM], DofValue[NBR_MAX_HARMONIC];
    if(Ref) {
      BFu[0] = Ref[3 * j];
      BFu[1] = Ref[3 * j + 1];
      BFu[2] = Ref[3 * j + 2];
    }
    else
      xFunctionBF[j](Element,
                     QuantityStorage_P->BasisFunction[j].NumEntityInElement + 1,
                     u, v, w, BFu);
    xChangeOfCoordinates(Element, BFu, BF);
    if(DofValues)
      Add_RealFunctionTimesDof(BF, NbrComp, &DofValues[j * Current.NbrHar],
                               Val);
    else {
      Get_DofValueOfBasisFunction(QuantityStorage_P, j, Type_Quantity,
                                  DofValue);
      Add_RealFunctionTimesDof(BF, NbrComp, DofValue, Val);
    }
  }
}

// Integral quantity

// FIXME: the local quantity of an integral quantity should not be
// interpolated here: Cal_Quantity, called by Cal_IntegralQuantity, should
// interpolate it when it is needed (but how, with the analytic integration?)

static void
Pos_IntegralInterpolation(struct Element *Element,
                          struct QuantityStorage *QuantityStorage_P0,
                          struct QuantityStorage *QuantityStorage_P,
                          int Type_Operator, double Val[], int *Type_Value)
{
  typedef void (*BF_Function)(struct Element *, int, double, double, double,
                              double[]);
  StackArray<BF_Function, NBR_BASISFUNCTIONS_ON_STACK> xFunctionBF;
  // the integrals of the functions of an element of the source
  StackArray<struct Value, NBR_BASISFUNCTIONS_ON_STACK> vBFxDof;

  struct IntegralQuantity *IQ_P =
    &QuantityStorage_P->DefineQuantity->IntegralQuantity;
  // an integral quantity without Dof is the integral of an expression
  const bool NoDof = (IQ_P->DefineQuantityIndexDof < 0);

  if(Type_Operator != NOOP)
    Message::Error("Operator acting on Integral Quantity");

  // (this can be in the loop on the source of another integral quantity)
  ElementSourceScope sourceScope(Element);

  struct IntegralQuantityActive IQA;
  struct IntegrationMethod *IntegrationMethod_P =
    (struct IntegrationMethod *)List_Pointer(Problem_S.IntegrationMethod,
                                             IQ_P->IntegrationMethodIndex);
  IQA.IntegrationCase_L = IntegrationMethod_P->IntegrationCase;
  IQA.CriterionIndex = IntegrationMethod_P->CriterionIndex;
  IQA.JacobianCase_L = ((struct JacobianMethod *)List_Pointer(
                          Problem_S.JacobianMethod, IQ_P->JacobianMethodIndex))
                         ->JacobianCase;

  for(int k = 0; k < Current.NbrHar * MAX_DIM; k++) Val[k] = 0.;

  // the integral from the table of the values of the parts of the expression
  // at the points of the source, if it has one (with a Dof, its field with the
  // solution), see Cal_IntegralQuantityTable.cpp
  {
    const int Type = Cal_IntegralQuantityFromTable(
      Element, &IQA, QuantityStorage_P0, QuantityStorage_P, Val);
    if(Type >= 0) {
      *Type_Value = Get_TypeOfValueOfForm(Type);
      return;
    }
    for(int k = 0; k < Current.NbrHar * MAX_DIM; k++) Val[k] = 0.;
  }

  // the local quantities of the expression: without Dof, or of the same
  // quantity as the Dof (e.g. [ {j} * Dof{j} * Laplace[]{3} ])
  const bool LocalQuantities =
    NoDof || Cal_HasLocalQuantityWithDof(IQ_P);

  // the loop on the elements of the source
  Get_InitElementSource(Element, IQ_P->InIndex);
  int Type = -1; // (of the values of the expression)
  while(Get_NextElementSource(Element->ElementSource)) {
    Get_NodesCoordinatesOfElement(Element->ElementSource);

    int Nbr_Dof;
    if(!NoDof) {
      Get_DofOfElement(Element->ElementSource, QuantityStorage_P->FunctionSpace,
                       QuantityStorage_P,
                       QuantityStorage_P->DefineQuantity->IndexInFunctionSpace);
      Nbr_Dof = QuantityStorage_P->NbrElementaryBasisFunction;
      xFunctionBF.resize(Nbr_Dof);
      vBFxDof.resize(Nbr_Dof);
      Get_FunctionValue(Nbr_Dof, (void (**)())xFunctionBF.data(),
                        IQ_P->TypeOperatorDof, QuantityStorage_P,
                        &IQA.Type_FormDof);
    }
    else {
      Nbr_Dof = 1;
      xFunctionBF[0] = NULL; // for analytic integration tests
      IQA.Type_FormDof = VECTOR; // form type unknown
    }
    // the quantities of the expression, in the element of the source
    if(LocalQuantities)
      for(int j = 0; j < IQ_P->NbrQuantityIndex; j++) {
        struct QuantityStorage *QS_P =
          QuantityStorage_P0 + IQ_P->QuantityIndexTable[j];
        Get_DofOfElement(Element->ElementSource, QS_P->FunctionSpace, QS_P,
                         QS_P->DefineQuantity->IndexInFunctionSpace);
      }

    Cal_InitIntegralQuantity(Element, &IQA, QuantityStorage_P);

    // the integrals (their values can be complex)
    if(IQA.IntegrationCase_P->Type == ANALYTIC)
      Cal_AnalyticIntegralQuantity(Current.Element = Element, QuantityStorage_P,
                                   Nbr_Dof, (void (**)())xFunctionBF.data(),
                                   vBFxDof);
    else
      Cal_NumericalIntegralQuantity(Current.Element = Element, &IQA,
                                    QuantityStorage_P0, QuantityStorage_P,
                                    NoDof ? NODOF : INTEGRALQUANTITY, Nbr_Dof,
                                    (void (**)())xFunctionBF.data(), vBFxDof);

    Type = vBFxDof[0].Type;
    *Type_Value = Get_TypeOfValueOfForm(vBFxDof[0].Type);
    if(*Type_Value == NONE) {
      Message::Error("Unknown Form type in 'Pos_FemInterpolation'");
      continue;
    }
    const int NbrComp = (*Type_Value == SCALAR) ? 1 : 3;

    if(NoDof) {
      for(int k = 0; k < Current.NbrHar; k++)
        for(int c = 0; c < NbrComp; c++)
          Val[MAX_DIM * k + c] += vBFxDof[0].Val[MAX_DIM * k + c];
    }
    else {
      for(int j = 0; j < Nbr_Dof; j++) {
        double DofValue[NBR_MAX_HARMONIC];
        Get_DofValueOfBasisFunction(QuantityStorage_P, j, QUANTITY_SIMPLE,
                                    DofValue);
        Add_FunctionTimesDof(vBFxDof[j].Val, NbrComp, DofValue, Val);
      }
    }
  }

  // (the table is checked against this integral before it is used)
  if(Type >= 0) Cal_KeepIntegralQuantity(QuantityStorage_P, Val, Type);

  // the quantities of the expression now hold the basis functions of the last
  // element of the source
  if(LocalQuantities)
    for(int j = 0; j < IQ_P->NbrQuantityIndex; j++)
      Cal_RestoreQuantityOfElement(
        Element, QuantityStorage_P0 + IQ_P->QuantityIndexTable[j]);
}

// The basis functions of a quantity, which the quantity holds for one element
// at a time: its value at given coordinates, or on another mesh, loads those
// of the element found there, in place of those of the current element (the
// trace element, the region...), which the rest of the expression and of the
// term still use (other occurrences of the quantity, its equations in the
// assembly). They are put back after the interpolation.
class SavedBasisFunctions {
public:
  SavedBasisFunctions(struct QuantityStorage *Q)
    : _q(Q), _for(Q->BasisFunctionsFor), _nbr(Q->NbrElementaryBasisFunction),
      _type(Q->TypeQuantity),
      _functions(Q->BasisFunction, Q->BasisFunction + (Q->BasisFunction ?
                                                         _nbr : 0))
  {
  }
  SavedBasisFunctions(const SavedBasisFunctions &) = delete;
  SavedBasisFunctions &operator=(const SavedBasisFunctions &) = delete;
  ~SavedBasisFunctions()
  {
    QuantityStorage_Reserve(_q, (int)_functions.size());
    std::copy(_functions.begin(), _functions.end(), _q->BasisFunction);
    _q->NbrElementaryBasisFunction = _nbr;
    _q->TypeQuantity = _type;
    _q->BasisFunctionsFor = _for;
  }

private:
  struct QuantityStorage *_q;
  long long _for;
  int _nbr, _type;
  std::vector<QuantityStorageBasisFunction> _functions;
};

// The interpolation of a quantity
void Pos_FemInterpolation(struct Element *Element,
                          struct QuantityStorage *QuantityStorage_P0,
                          struct QuantityStorage *QuantityStorage_P,
                          int Type_Quantity, int Type_Operator,
                          int Type_Dimension, int UseXYZ, double u, double v,
                          double w, double x, double y, double z, double Val[],
                          int *Type_Value, int Flag_ChangeOfCoordinates)
{
  const int Type_DefineQuantity = QuantityStorage_P->DefineQuantity->Type;

  struct Element TheElement, *TheElement_P = Element;
  struct GeoData *PreviousGeoData = NULL;
  std::unique_ptr<SavedBasisFunctions> Saved;

  // (an integral quantity without Dof has no function space)
  if(!(Type_DefineQuantity == INTEGRALQUANTITY &&
       QuantityStorage_P->DefineQuantity->IntegralQuantity
           .DefineQuantityIndexDof < 0)) {
    // (in another element than the current one)
    if(UseXYZ ||
       (QuantityStorage_P->FunctionSpace &&
        QuantityStorage_P->FunctionSpace->DofData &&
        QuantityStorage_P->FunctionSpace->DofData->GeoDataIndex !=
          Current.GeoData->Num))
      Saved.reset(new SavedBasisFunctions(QuantityStorage_P));
    TheElement_P = Get_ElementOfInterpolation(
      Element, QuantityStorage_P, Type_Dimension, UseXYZ, &u, &v, &w, x, y, z,
      &TheElement, &PreviousGeoData);
    if(!TheElement_P) return;
  }

  switch(Type_DefineQuantity) {
  case GLOBALQUANTITY:
    Pos_GlobalInterpolation(QuantityStorage_P, Type_Quantity, Val, Type_Value);
    break;
  case LOCALQUANTITY:
    Pos_LocalInterpolation(TheElement_P, QuantityStorage_P, Type_Quantity,
                           Type_Operator, u, v, w, Val, Type_Value,
                           Flag_ChangeOfCoordinates);
    break;
  case INTEGRALQUANTITY:
    Pos_IntegralInterpolation(TheElement_P, QuantityStorage_P0,
                              QuantityStorage_P, Type_Operator, Val,
                              Type_Value);
    break;
  }

  if(PreviousGeoData) Current.GeoData = PreviousGeoData;
}
