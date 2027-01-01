// GetDP - Copyright (C) 1997-2027 P. Dular and C. Geuzaine, University of Liège
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include <math.h>
#include <string.h>
#include <map>
#include <vector>
#include "ProData.h"
#include "ProDefine.h"
#include "GeoData.h"
#include "Cal_Quantity.h"
#include "Cal_Value.h"
#include "Cal_IntegralQuantity.h"
#include "Get_Geometry.h"
#include "Get_FunctionValue.h"
#include "Get_DofOfElement.h"
#include "Get_ElementSource.h"
#include "Message.h"

void Cal_InitIntegralQuantity(struct Element *Element,
                              struct IntegralQuantityActive *IQA,
                              struct QuantityStorage *QuantityStorage_P)
{
  struct Quadrature *Quadrature_P;
  int ElementSourceType;
  int i, j;

  ElementSourceType = Element->ElementSource->Type;

  // Get integration method
  IQA->IntegrationCase_P =
    Get_IntegrationCase(Element, IQA->IntegrationCase_L, IQA->CriterionIndex);

  switch(IQA->IntegrationCase_P->Type) {
    // Numerical Integration
  case GAUSS:
  case GAUSSLEGENDRE:
    if(IQA->IntegrationCase_P->Auto) {
      Message::Error("Integration Auto cannot be used for integral "
                     "quantities: define an Integration method");
      return;
    }
    Quadrature_P = Get_QuadratureOfElement(IQA->IntegrationCase_P,
                                           Element->ElementSource, -1);

    if(!Quadrature_P) {
      Message::Error("Unknown type of Element (%s) for Integration method (%s)",
                     Get_StringForDefine(Element_Type, ElementSourceType),
                     ((struct IntegrationMethod *)List_Pointer(
                        Problem_S.IntegrationMethod,
                        QuantityStorage_P->DefineQuantity->IntegralQuantity
                          .IntegrationMethodIndex))
                       ->Name);
      return;
    }

    IQA->Nbr_IntPoints = Quadrature_P->NumberOfPoints;
    IQA->Get_IntPoint = Quadrature_P->Function;
    IQA->xChangeOfCoordinates =
      (void (*)())Get_ChangeOfCoordinates(1, IQA->Type_FormDof);

    i = 0;
    while((i < List_Nbr(IQA->JacobianCase_L)) &&
          ((j = ((struct JacobianCase *)List_Pointer(IQA->JacobianCase_L, i))
                  ->RegionIndex) >= 0) &&
          !List_Search(
            ((struct Group *)List_Pointer(Problem_S.Group, j))->InitialList,
            &Element->ElementSource->Region, fcmp_int))
      i++;

    if(i == List_Nbr(IQA->JacobianCase_L)) {
      Message::Error("Undefined Jacobian in Region %d",
                     Element->ElementSource->Region);
      return;
    }

    Element->ElementSource->JacobianCase =
      (struct JacobianCase *)List_Pointer(IQA->JacobianCase_L, i);

    IQA->Get_Jacobian = (double (*)())Get_JacobianFunction(
      Element->ElementSource->JacobianCase->TypeJacobian, ElementSourceType,
      &IQA->Type_Dimension);

    if(QuantityStorage_P->DefineQuantity->IntegralQuantity.Symmetry) {
      Message::Error(
        "Symmetries of integral kernels not ready with numerical integration");
      return;
    }
    break;

    // Analytical Integration (the jacobian method is not defined, since we also
    // express the basis functions analytically)

  case ANALYTIC:
    switch(QuantityStorage_P->DefineQuantity->IntegralQuantity
             .CanonicalWholeQuantity) {
    case CWQ_GF:
    case CWQ_GF_PSCA_DOF:
    case CWQ_GF_PSCA_EXP:
    case CWQ_GF_PVEC_EXP:
    case CWQ_EXP_TIME_GF_PSCA_DOF: break;
    case CWQ_GF_PVEC_DOF:
    case CWQ_EXP_TIME_GF_PVEC_DOF:
    default:
      Message::Error(
        "Unrecognized Integral Quantity to integrate analytically");
      return;
    }
    break;

  default:
    Message::Error(
      "Unknown type of Integration method (%s) for Integral Quantity",
      ((struct IntegrationMethod *)List_Pointer(
         Problem_S.IntegrationMethod,
         QuantityStorage_P->DefineQuantity->IntegralQuantity
           .IntegrationMethodIndex))
        ->Name);
    return;
  }

  IQA->Type_ValueDof = Get_ValueFromForm(IQA->Type_FormDof);
}

void Apply_ConstantFactor(struct QuantityStorage *QuantityStorage_P,
                          struct Value *vBFxDof, struct Value *Val)
{
  switch(QuantityStorage_P->DefineQuantity->IntegralQuantity
           .CanonicalWholeQuantity) {
  case CWQ_GF:
  case CWQ_GF_PSCA_DOF:
  case CWQ_GF_PVEC_DOF:
  case CWQ_DOF_PVEC_GF: break;
  case CWQ_GF_PSCA_EXP:
  case CWQ_EXP_TIME_GF_PSCA_DOF:
  case CWQ_EXP_TIME_GF_PVEC_DOF:
  case CWQ_FCT_TIME_GF_PSCA_DOF:
  case CWQ_FCT_TIME_GF_PVEC_DOF: Cal_ProductValue(Val, vBFxDof, vBFxDof); break;
  case CWQ_GF_PVEC_EXP: Cal_CrossProductValue(vBFxDof, Val, vBFxDof); break;
  case CWQ_EXP_PVEC_GF:
  case CWQ_EXP_PVEC_GF_PSCA_DOF:
  case CWQ_EXP_PVEC_GF_PVEC_DOF:
  case CWQ_FCT_PVEC_GF_PSCA_DOF:
  case CWQ_FCT_PVEC_GF_PVEC_DOF:
    Cal_CrossProductValue(Val, vBFxDof, vBFxDof);
    break;
  default:
    Message::Error("Unknown type of canonical Integral Quantity");
    return;
  }
}

// The geometry of the integration points of the elements of the source of an
// integral quantity is the same for all the points where the quantity is
// evaluated: it is computed once, kept, and copied back to the element of the
// source for the other points. It only depends on the elements of the source,
// on their integration rule and on their Jacobian: it is kept for an integral
// quantity and a mesh until the geometry of the mesh changes (see
// Geo_GeometryChanged), and at most until the end of the operation (see
// Cal_ResetIntegralQuantities). It is not kept when the integration rule can
// depend on the element of the field (with an integration criterion).
namespace {
  // what is computed at a point: the reference coordinates and the weight of
  // the point, its coordinates, the shape functions and their derivatives,
  // the Jacobian matrix, its determinant and its inverse
  struct SourceElementGeometry {
    long long Num = -1; // (the element)
    int NbrPoints = 0, NbrNodes = 0;
    void (*Get_IntPoint)() = nullptr;
    double (*Get_Jacobian)() = nullptr;
    std::vector<double> Data;
  };
  struct SourceGeometry {
    struct GeoData *GeoData = nullptr;
    std::size_t GeometryVersion = 0;
    std::vector<SourceElementGeometry> Elements; // (by position in the source)
  };
  std::map<struct IntegralQuantity *, SourceGeometry> SourceGeometries;
  // (the number of doubles kept, for all the integral quantities, and its
  // limit: the points of the other elements are then computed each time)
  std::size_t SourceGeometrySize = 0;
  const std::size_t MaxSourceGeometrySize = 25000000;

  static_assert(sizeof(MATRIX3x3) == 9 * sizeof(double),
                "MATRIX3x3 is kept as 9 doubles");

  std::size_t PointSize(int NbrNodes) { return 8 + 9 + 9 + 4 * NbrNodes; }

  void StorePoint(double *d, struct Element *ES, double weight)
  {
    *d++ = Current.us;
    *d++ = Current.vs;
    *d++ = Current.ws;
    *d++ = weight;
    *d++ = Current.xs;
    *d++ = Current.ys;
    *d++ = Current.zs;
    *d++ = ES->DetJac;
    memcpy(d, &ES->Jac, sizeof(MATRIX3x3));
    d += 9;
    memcpy(d, &ES->InvJac, sizeof(MATRIX3x3));
    d += 9;
    const int n = ES->GeoElement->NbrNodes;
    memcpy(d, ES->n, n * sizeof(double));
    d += n;
    memcpy(d, ES->dndu, 3 * n * sizeof(double));
  }

  void RestorePoint(const double *d, struct Element *ES, double *weight)
  {
    Current.us = *d++;
    Current.vs = *d++;
    Current.ws = *d++;
    *weight = *d++;
    Current.xs = *d++;
    Current.ys = *d++;
    Current.zs = *d++;
    ES->DetJac = *d++;
    memcpy(&ES->Jac, d, sizeof(MATRIX3x3));
    d += 9;
    memcpy(&ES->InvJac, d, sizeof(MATRIX3x3));
    d += 9;
    const int n = ES->GeoElement->NbrNodes;
    memcpy(ES->n, d, n * sizeof(double));
    d += n;
    memcpy(ES->dndu, d, 3 * n * sizeof(double));
  }

  // The geometry kept for the current element of the source (*Stored set), or
  // to be kept (*Stored unset), or nullptr if it is not kept
  SourceElementGeometry *GetSourceElementGeometry(
    struct QuantityStorage *QuantityStorage_P,
    struct IntegralQuantityActive *IQA, struct Element *ES, bool *Stored)
  {
    if(Opt.NoIntegralCache || IQA->CriterionIndex >= 0 || !Current.GeoData)
      return nullptr;
    const int Position = Get_ElementSourcePosition();
    const int NbrElements = Get_NbrElementSource();
    if(Position < 0 || Position >= NbrElements) return nullptr;
    SourceGeometry &G =
      SourceGeometries[&QuantityStorage_P->DefineQuantity->IntegralQuantity];
    if(G.GeoData != Current.GeoData ||
       G.GeometryVersion != Current.GeoData->GeometryVersion ||
       (int)G.Elements.size() != NbrElements) {
      for(auto &E : G.Elements) SourceGeometrySize -= E.Data.size();
      G.Elements.assign(NbrElements, SourceElementGeometry());
      G.GeoData = Current.GeoData;
      G.GeometryVersion = Current.GeoData->GeometryVersion;
    }
    SourceElementGeometry &E = G.Elements[Position];
    if(E.Num >= 0) {
      // (kept for this element, this rule and this Jacobian only)
      *Stored = true;
      if(E.Num == ES->Num && E.NbrPoints == IQA->Nbr_IntPoints &&
         E.NbrNodes == ES->GeoElement->NbrNodes &&
         E.Get_IntPoint == IQA->Get_IntPoint &&
         E.Get_Jacobian == IQA->Get_Jacobian)
        return &E;
      return nullptr;
    }
    const std::size_t Size =
      IQA->Nbr_IntPoints * PointSize(ES->GeoElement->NbrNodes);
    if(SourceGeometrySize + Size > MaxSourceGeometrySize) return nullptr;
    *Stored = false;
    E.Data.resize(Size);
    SourceGeometrySize += Size;
    return &E;
  }
} // namespace

bool Cal_HasLocalQuantityWithDof(struct IntegralQuantity *IQ_P)
{
  if(IQ_P->DefineQuantityIndexDof < 0) return false;
  for(int i = 0; i < List_Nbr(IQ_P->WholeQuantity); i++) {
    struct WholeQuantity *WQ_P =
      (struct WholeQuantity *)List_Pointer(IQ_P->WholeQuantity, i);
    if(WQ_P->Type == WQ_OPERATORANDQUANTITY &&
       i != IQ_P->DofIndexInWholeQuantity)
      return true;
  }
  return false;
}

void Cal_RestoreQuantityOfElement(struct Element *Element,
                                  struct QuantityStorage *QuantityStorage_P)
{
  if(Element->Num != NO_ELEMENT &&
     QuantityStorage_P->BasisFunctionsFor == Element->Num)
    Get_DofOfElement(Element, QuantityStorage_P->FunctionSpace,
                     QuantityStorage_P,
                     QuantityStorage_P->DefineQuantity->IndexInFunctionSpace);
  else
    QuantityStorage_P->BasisFunctionsFor = 0;
}

void Cal_SetFieldPoint(struct Element *Element)
{
  if(Element->Num == NO_ELEMENT) return;
  Current.x = Current.y = Current.z = 0.;
  for(int i = 0; i < Element->GeoElement->NbrNodes; i++) {
    Current.x += Element->x[i] * Element->n[i];
    Current.y += Element->y[i] * Element->n[i];
    Current.z += Element->z[i] * Element->n[i];
  }
}

double Cal_SourcePoint(struct Element *ES, struct IntegralQuantityActive *IQA,
                       int i_IntPoint)
{
  double weight;
  ((void (*)(int, int, double *, double *, double *, double *))
     IQA->Get_IntPoint)(IQA->Nbr_IntPoints, i_IntPoint, &Current.us,
                        &Current.vs, &Current.ws, &weight);
  Get_BFGeoElement(ES, Current.us, Current.vs, Current.ws);
  ES->DetJac = ((double (*)(struct Element *, MATRIX3x3 *))IQA->Get_Jacobian)(
    ES, &ES->Jac);

  // (always: for the functions of the Dof, and for the local quantities of the
  // expression, whatever their types; without error for a null determinant,
  // except for a 1-form, which needs it)
  if(ES->DetJac != 0. || IQA->Type_FormDof == FORM1)
    Get_InverseMatrix(IQA->Type_Dimension, ES->Type, ES->DetJac, &ES->Jac,
                      &ES->InvJac);

  Current.xs = Current.ys = Current.zs = 0.;
  for(int i = 0; i < ES->GeoElement->NbrNodes; i++) {
    Current.xs += ES->x[i] * ES->n[i];
    Current.ys += ES->y[i] * ES->n[i];
    Current.zs += ES->z[i] * ES->n[i];
  }
  return weight;
}

void Cal_NumericalIntegralQuantity(struct Element *Element,
                                   struct IntegralQuantityActive *IQA,
                                   struct QuantityStorage *QuantityStorage_P0,
                                   struct QuantityStorage *QuantityStorage_P,
                                   int Type_DefineQuantity, int Nbr_Dof,
                                   void (*xFunctionBF[])(),
                                   struct Value vBFxDof[])
{
  StackArray<struct Value, NBR_BASISFUNCTIONS_ON_STACK> vBFx;
  int j, i_IntPoint;
  double Factor, weight;
  StackArray<double[MAX_DIM], NBR_BASISFUNCTIONS_ON_STACK> vBFu;
  struct Element *ES;

  vBFx.resize(Nbr_Dof);
  vBFu.resize(Nbr_Dof);

  // This routine is valid for all QUADRATURE cases: GAUSS,
  // GAUSSLEGENDRE

  Cal_SetFieldPoint(Element);

  Current.Element = Element;
  Current.ElementSource = Element->ElementSource;
  // (the functions of the Dof in the expression are those of this quantity)
  struct QuantityStorage *Save_QuantityStorageDof = Current.QuantityStorageDof;
  Current.QuantityStorageDof =
    (Type_DefineQuantity != NODOF) ? QuantityStorage_P : NULL;

  for(j = 0; j < Nbr_Dof; j++) Cal_ZeroValue(&vBFxDof[j]);

  ES = Element->ElementSource;

  // the geometry of the points of this element of the source, if it is kept
  bool Stored = false;
  SourceElementGeometry *Geometry =
    GetSourceElementGeometry(QuantityStorage_P, IQA, ES, &Stored);
  const std::size_t Stride = PointSize(ES->GeoElement->NbrNodes);

  for(i_IntPoint = 0; i_IntPoint < IQA->Nbr_IntPoints; i_IntPoint++) {
    if(Geometry && Stored) {
      RestorePoint(&Geometry->Data[i_IntPoint * Stride], ES, &weight);
    }
    else {
      weight = Cal_SourcePoint(ES, IQA, i_IntPoint);
      if(Geometry)
        StorePoint(&Geometry->Data[i_IntPoint * Stride], ES, weight);
    }

    if(Type_DefineQuantity != NODOF) {
      for(j = 0; j < Nbr_Dof; j++) {
        ((void (*)(struct Element *, int, double, double, double,
                   double *))xFunctionBF[j])(
          Element->ElementSource,
          QuantityStorage_P->BasisFunction[j].NumEntityInElement + 1,
          Current.us, Current.vs, Current.ws, vBFu[j]);

        ((void (*)(struct Element *, double *,
                   double *))IQA->xChangeOfCoordinates)(Element->ElementSource,
                                                        vBFu[j], vBFx[j].Val);

        vBFx[j].Type = IQA->Type_ValueDof;
        Cal_SetHarmonicValue(&vBFx[j]);
      }
    }

    Factor = weight * fabs(ES->DetJac);

    Current.Region = Element->ElementSource->Region;

    // The canonical case Function[] * Dof should be defined

    Cal_WholeQuantity(
      Element->ElementSource, QuantityStorage_P0,
      QuantityStorage_P->DefineQuantity->IntegralQuantity.WholeQuantity,
      Current.us, Current.vs, Current.ws,
      QuantityStorage_P->DefineQuantity->IntegralQuantity
        .DofIndexInWholeQuantity,
      Nbr_Dof, vBFx);

    Current.Region = Element->Region;

    for(j = 0; j < Nbr_Dof; j++) {
      vBFxDof[j].Type = vBFx[j].Type;
      Cal_AddMultValue(&vBFxDof[j], &vBFx[j], Factor, &vBFxDof[j]);
    }
  }

  Current.QuantityStorageDof = Save_QuantityStorageDof;

  // (the geometry of all the points of the element is now kept)
  if(Geometry && !Stored) {
    Geometry->Num = ES->Num;
    Geometry->NbrPoints = IQA->Nbr_IntPoints;
    Geometry->NbrNodes = ES->GeoElement->NbrNodes;
    Geometry->Get_IntPoint = IQA->Get_IntPoint;
    Geometry->Get_Jacobian = IQA->Get_Jacobian;
  }
}

static void ResetIntegralQuantities()
{
  Cal_ResetIntegralQuantityTables();
  SourceGeometries.clear();
  SourceGeometrySize = 0;
  Get_ResetElementSource();
}

IntegralQuantitiesScope::IntegralQuantitiesScope()
{
  ResetIntegralQuantities();
}

IntegralQuantitiesScope::~IntegralQuantitiesScope()
{
  ResetIntegralQuantities();
}

void Cal_AnalyticIntegralQuantity(struct Element *Element,
                                  struct QuantityStorage *QuantityStorage_P,
                                  int Nbr_Dof, void (*xFunctionBF[])(),
                                  struct Value vBFxDof[])
{
  struct Value Val0;
  int i, j;

  Cal_SetFieldPoint(Element);

  Current.Element = Element;
  Current.ElementSource = Element->ElementSource;

  switch(QuantityStorage_P->DefineQuantity->IntegralQuantity
           .CanonicalWholeQuantity) {
  case CWQ_GF:
  case CWQ_GF_PSCA_DOF: break;
  case CWQ_GF_PVEC_DOF:
  case CWQ_EXP_TIME_GF_PVEC_DOF:
    Message::Error("Vector product of GF_Function and Dof{} not done for "
                   "analytic integration");
    return;
  case CWQ_GF_PSCA_EXP:
  case CWQ_GF_PVEC_EXP:
  case CWQ_EXP_TIME_GF_PSCA_DOF:
    Current.ElementSource = Element->ElementSource;
    Current.Region = Element->ElementSource->Region;
    Get_ValueOfExpression(
      (struct Expression *)List_Pointer(
        Problem_S.Expression, QuantityStorage_P->DefineQuantity
                                ->IntegralQuantity.ExpressionIndexForCanonical),
      NULL, 0., 0., 0., &Val0);
    Current.Region = Element->Region;
    break;
  default:
    Message::Error("Unknown type of canonical Integral Quantity");
    return;
  }

  for(j = 0; j < Nbr_Dof; j++) {
    ((void (*)(struct Element *, struct Function *, void (*)(), int, double,
               double, double, struct Value *))QuantityStorage_P->DefineQuantity
       ->IntegralQuantity.FunctionForCanonical.Fct)(
      Element,
      &QuantityStorage_P->DefineQuantity->IntegralQuantity.FunctionForCanonical,
      xFunctionBF[j],
      QuantityStorage_P->BasisFunction[j].NumEntityInElement + 1, Current.x,
      Current.y, Current.z, &vBFxDof[j]);

    Apply_ConstantFactor(QuantityStorage_P, &vBFxDof[j], &Val0);
  }

  switch(QuantityStorage_P->DefineQuantity->IntegralQuantity.Symmetry) {
  case 0: break; // No Symmetry

  case 1: // y -> -y
    for(i = 0; i < Element->ElementSource->GeoElement->NbrNodes; i++)
      Element->ElementSource->y[i] *= -1.;

    for(j = 0; j < Nbr_Dof; j++) {
      // the image, with the same factor (Val0) as the direct term
      struct Value Image;
      ((void (*)(struct Element *, struct Function *, void (*)(), int, double,
                 double, double, struct Value *))QuantityStorage_P
         ->DefineQuantity->IntegralQuantity.FunctionForCanonical.Fct)(
        Element,
        &QuantityStorage_P->DefineQuantity->IntegralQuantity
           .FunctionForCanonical,
        xFunctionBF[j],
        QuantityStorage_P->BasisFunction[j].NumEntityInElement + 1, Current.x,
        Current.y, Current.z, &Image);

      Apply_ConstantFactor(QuantityStorage_P, &Image, &Val0);

      if(vBFxDof[j].Type == SCALAR) { vBFxDof[j].Val[0] -= Image.Val[0]; }
      else {
        vBFxDof[j].Val[0] -= Image.Val[0];
        vBFxDof[j].Val[1] -= Image.Val[1];
        vBFxDof[j].Val[2] -= Image.Val[2];
      }
    }

    for(i = 0; i < Element->ElementSource->GeoElement->NbrNodes; i++)
      Element->ElementSource->y[i] *= -1.;

    break;

  default:
    Message::Error("Unknown type of symmetry in Integral Quantity");
    break;
  }
}
