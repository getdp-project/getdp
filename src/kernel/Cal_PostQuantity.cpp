// GetDP - Copyright (C) 1997-2027 P. Dular and C. Geuzaine, University of Liège
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include <math.h>
#include <map>
#include <unordered_set>
#include <vector>
#include "ProData.h"
#include "ProDefine.h"
#include "GeoData.h"
#include "Get_DofOfElement.h"
#include "Cal_Quantity.h"
#include "Cal_PostQuantity.h"
#include "Cal_GalerkinTermOfFemEquation.h"
#include "Cal_Value.h"
#include "Get_Geometry.h"
#include "Get_FunctionValue.h"
#include "ExtendedGroup.h"
#include "Pos_Formulation.h"
#include "Pos_Search.h"
#include "MallocUtils.h"
#include "Message.h"
#include "DofData.h"

static MessageOnce Warning_NoJacobian;

void Pos_LocalOrIntegralQuantity(struct PostQuantity *PostQuantity_P,
                                 struct DefineQuantity *DefineQuantity_P0,
                                 struct QuantityStorage *QuantityStorage_P0,
                                 struct PostQuantityTerm *PostQuantityTerm_P,
                                 struct Element *Element, double u, double v,
                                 double w, struct Value *Value)
{
  struct FunctionSpace *FunctionSpace_P;
  struct DefineQuantity *DefineQuantity_P;
  struct QuantityStorage *QuantityStorage_P;
  struct Value TermValue, tmpValue;
  struct JacobianCase *JacobianCase_P0;
  struct IntegrationCase *IntegrationCase_P;
  struct Quadrature *Quadrature_P;

  List_T *IntegrationCase_L, *JacobianCase_L;
  double ui, vi, wi, weight, Factor;
  int Index_DefineQuantity;
  int i, j, Type_Dimension;
  int CriterionIndex, Nbr_IntPoints, i_IntPoint;

  double (*Get_Jacobian)(struct Element * Element, MATRIX3x3 * Jac) = 0;
  void (*Get_IntPoint)(int Nbr_Points, int Num, double *u, double *v, double *w,
                       double *wght);

  // Get the functionspaces
  // Get the DoF for local quantities

  for(i = 0; i < PostQuantityTerm_P->NbrQuantityIndex; i++) {
    Index_DefineQuantity = PostQuantityTerm_P->QuantityIndexTable[i];
    DefineQuantity_P = DefineQuantity_P0 + Index_DefineQuantity;
    QuantityStorage_P = QuantityStorage_P0 + Index_DefineQuantity;

    if(QuantityStorage_P->BasisFunctionsFor != Element->Num) {
      QuantityStorage_P->BasisFunctionsFor = Element->Num;

      if(DefineQuantity_P->Type != INTEGRALQUANTITY) {
        QuantityStorage_P->FunctionSpace = FunctionSpace_P =
          (struct FunctionSpace *)List_Pointer(
            Problem_S.FunctionSpace, DefineQuantity_P->FunctionSpaceIndex);
        if(DefineQuantity_P->Type == LOCALQUANTITY)
          Get_DofOfElement(Element, FunctionSpace_P, QuantityStorage_P,
                           DefineQuantity_P->IndexInFunctionSpace);
      }
      else { // INTEGRALQUANTITY
        if(DefineQuantity_P->IntegralQuantity.DefineQuantityIndexDof >= 0)
          QuantityStorage_P->FunctionSpace =
            (struct FunctionSpace *)List_Pointer(
              Problem_S.FunctionSpace, DefineQuantity_P->FunctionSpaceIndex);
        // Get the function space for the associated local quantities (the one
        // of the Dof included)
        const struct IntegralQuantity &IQ = DefineQuantity_P->IntegralQuantity;
        auto setFunctionSpace = [&](int Index) {
          (QuantityStorage_P0 + Index)->FunctionSpace =
            (struct FunctionSpace *)List_Pointer(
              Problem_S.FunctionSpace,
              (DefineQuantity_P0 + Index)->FunctionSpaceIndex);
        };
        for(j = 0; j < IQ.NbrQuantityIndex; j++)
          setFunctionSpace(IQ.QuantityIndexTable[j]);
        if(IQ.DefineQuantityIndexDof >= 0)
          setFunctionSpace(IQ.DefineQuantityIndexDof);
      }
    }
  }

  // get the jacobian

  if(Element->Num != NO_ELEMENT) {
    if(PostQuantityTerm_P->JacobianMethodIndex >= 0) {
      JacobianCase_L =
        ((struct JacobianMethod *)List_Pointer(
           Problem_S.JacobianMethod, PostQuantityTerm_P->JacobianMethodIndex))
          ->JacobianCase;
      JacobianCase_P0 = (struct JacobianCase *)List_Pointer(JacobianCase_L, 0);

      i = 0;
      while((i < List_Nbr(JacobianCase_L)) &&
            ((j = (JacobianCase_P0 + i)->RegionIndex) >= 0) &&
            !List_Search(
              ((struct Group *)List_Pointer(Problem_S.Group, j))->InitialList,
              &Element->Region, fcmp_int))
        i++;

      if(i == List_Nbr(JacobianCase_L)) {
        Message::Error("Undefined Jacobian in Region %d", Element->Region);
        return;
      }

      Element->JacobianCase = JacobianCase_P0 + i;
      Get_Jacobian =
        (double (*)(struct Element *, MATRIX3x3 *))Get_JacobianFunction(
          Element->JacobianCase->TypeJacobian, Element->Type, &Type_Dimension);
    }
    else {
      if(Warning_NoJacobian.first())
        Message::Warning(
          "No Jacobian method specification in PostProcessing quantity: "
          "using default Jacobian (Vol)");
      Get_Jacobian =
        (double (*)(struct Element *, MATRIX3x3 *))Get_JacobianFunction(
          JACOBIAN_VOL, Element->Type, &Type_Dimension);
    }

    Get_NodesCoordinatesOfElement(Element);
  }

  // local evaluation at one point

  if(PostQuantityTerm_P->EvaluationType == LOCAL) {
    if(Element->Num != NO_ELEMENT) {
      Get_BFGeoElement(Element, u, v, w);
      Element->DetJac = Get_Jacobian(Element, &Element->Jac);
      if(Element->DetJac != 0.)
        Get_InverseMatrix(Type_Dimension, Element->Type, Element->DetJac,
                          &Element->Jac, &Element->InvJac);
    }

    Cal_WholeQuantity(Current.Element = Element, QuantityStorage_P0,
                      PostQuantityTerm_P->WholeQuantity, Current.u = u,
                      Current.v = v, Current.w = w, -1, -1, &TermValue);
  }

  // integral evaluation over the element

  else if(PostQuantityTerm_P->EvaluationType == INTEGRAL) {
    if(Element->Num == NO_ELEMENT) {
      Message::Error("No element in which to integrate");
      return;
    }

    if(PostQuantityTerm_P->IntegrationMethodIndex < 0) {
      Message::Error(
        "Missing Integration method in PostProcesssing Quantity '%s'",
        PostQuantity_P->Name);
      return;
    }

    IntegrationCase_L = ((struct IntegrationMethod *)List_Pointer(
                           Problem_S.IntegrationMethod,
                           PostQuantityTerm_P->IntegrationMethodIndex))
                          ->IntegrationCase;

    CriterionIndex = ((struct IntegrationMethod *)List_Pointer(
                        Problem_S.IntegrationMethod,
                        PostQuantityTerm_P->IntegrationMethodIndex))
                       ->CriterionIndex;

    IntegrationCase_P =
      Get_IntegrationCase(Element, IntegrationCase_L, CriterionIndex);

    if(IntegrationCase_P->Type != GAUSS &&
       IntegrationCase_P->Type != GAUSSLEGENDRE &&
       IntegrationCase_P->Type != COLLOCATION) {
      Message::Error("Only numerical integration is available "
                     "in Integral PostQuantities");
      return;
    }

    // (for Integration Auto: twice the degree of the quantities of the term,
    // plus two as the integrand is not a polynomial in general)
    int Degree = -1;
    if(IntegrationCase_P->Auto) {
      int d = 1;
      for(i = 0; i < PostQuantityTerm_P->NbrQuantityIndex; i++) {
        struct QuantityStorage *Q =
          QuantityStorage_P0 + PostQuantityTerm_P->QuantityIndexTable[i];
        if((DefineQuantity_P0 + PostQuantityTerm_P->QuantityIndexTable[i])
             ->Type != LOCALQUANTITY)
          continue;
        int dq = Get_IntegrationDegree(Element, Q, NOOP);
        if(dq > d) d = dq;
      }
      Degree = 2 * d + 2 + Get_GeometricIntegrationDegree(Element);
    }
    Quadrature_P = Get_QuadratureOfElement(IntegrationCase_P, Element, Degree);

    if(!Quadrature_P) {
      Message::Error("Unknown type of Element (%s) for Integration method (%s) "
                     " in PostProcessing Quantity (%s)",
                     Get_StringForDefine(Element_Type, Element->Type),
                     ((struct IntegrationMethod *)List_Pointer(
                        Problem_S.IntegrationMethod,
                        PostQuantityTerm_P->IntegrationMethodIndex))
                       ->Name,
                     PostQuantity_P->Name);
      return;
    }

    Cal_ZeroValue(&TermValue);

    Nbr_IntPoints = Quadrature_P->NumberOfPoints;
    Get_IntPoint = (void (*)(int, int, double *, double *, double *,
                             double *))Quadrature_P->Function;

    for(i_IntPoint = 0; i_IntPoint < Nbr_IntPoints; i_IntPoint++) {
      Current.QuadraturePointIndex = i_IntPoint;

      Get_IntPoint(Nbr_IntPoints, i_IntPoint, &ui, &vi, &wi, &weight);

      Get_BFGeoElementAtPoint(Element, Quadrature_P, i_IntPoint, ui, vi, wi);
      Element->DetJac = Get_Jacobian(Element, &Element->Jac);
      if(Element->DetJac != 0.) {
        Get_InverseMatrix(Type_Dimension, Element->Type, Element->DetJac,
                          &Element->Jac, &Element->InvJac);
      }
      else {
        Message::Warning("Zero determinant in 'Cal_PostQuantity'");
      }
      // the coordinates of the point, for the functions X[], XYZ[]... and
      // those that read Current.x, y and z (e.g. FoilWindingPolynomialBF), as
      // in the assembly of the Galerkin terms
      double xi = 0., yi = 0., zi = 0.;
      for(i = 0; i < Element->GeoElement->NbrNodes; i++) {
        xi += Element->x[i] * Element->n[i];
        yi += Element->y[i] * Element->n[i];
        zi += Element->z[i] * Element->n[i];
      }
      Current.x = xi;
      Current.y = yi;
      Current.z = zi;

      // the integration points are the same for all the elements of a type:
      // the values of the functions in the reference element are computed
      // once, and the values of the Dofs once per element
      Cal_SetReferencePoint(Element, Quadrature_P, i_IntPoint, ui, vi, wi);
      Cal_SetReferencePointCoordinates(xi, yi, zi);

      Cal_WholeQuantity(Current.Element = Element, QuantityStorage_P0,
                        PostQuantityTerm_P->WholeQuantity, Current.u = ui,
                        Current.v = vi, Current.w = wi, -1, -1, &tmpValue);

      Factor = weight * fabs(Element->DetJac);

      TermValue.Type = tmpValue.Type;
      Cal_AddMultValue(&TermValue, &tmpValue, Factor, &TermValue);
    }
    Cal_SetReferencePoint(NULL, NULL, 0, 0., 0., 0.);
  }

  Value->Type = TermValue.Type;
  Cal_AddValue(Value, &TermValue, Value);
}

// A Term evaluated in the current region (Current.Region), with the Dofs of
// its global quantities in that region; its value is added to Value
static void Pos_TermInRegion(struct DefineQuantity *DefineQuantity_P0,
                             struct QuantityStorage *QuantityStorage_P0,
                             struct PostQuantityTerm *PostQuantityTerm_P,
                             struct Element *ElementEmpty, struct Value *Value)
{
  for(int k = 0; k < PostQuantityTerm_P->NbrQuantityIndex; k++) {
    int Index_DefineQuantity = PostQuantityTerm_P->QuantityIndexTable[k];
    struct DefineQuantity *DefineQuantity_P =
      DefineQuantity_P0 + Index_DefineQuantity;
    struct QuantityStorage *QuantityStorage_P =
      QuantityStorage_P0 + Index_DefineQuantity;

    if(QuantityStorage_P->BasisFunctionsFor != Current.Region) {
      QuantityStorage_P->BasisFunctionsFor = Current.Region;
      struct FunctionSpace *FunctionSpace_P;
      QuantityStorage_P->FunctionSpace = FunctionSpace_P =
        (struct FunctionSpace *)List_Pointer(
          Problem_S.FunctionSpace, DefineQuantity_P->FunctionSpaceIndex);
      struct GlobalQuantity *GlobalQuantity_P =
        (struct GlobalQuantity *)List_Pointer(
          QuantityStorage_P->FunctionSpace->GlobalQuantity,
          *(int *)List_Pointer(DefineQuantity_P->IndexInFunctionSpace, 0));

      if(DefineQuantity_P->Type == GLOBALQUANTITY)
        Get_DofOfRegion(Current.Region, GlobalQuantity_P, FunctionSpace_P,
                        QuantityStorage_P);
    }
  }

  struct Value TermValue;
  Cal_WholeQuantity(Current.Element = ElementEmpty, QuantityStorage_P0,
                    PostQuantityTerm_P->WholeQuantity, Current.u = 0.,
                    Current.v = 0., Current.w = 0., -1, -1, &TermValue);

  Value->Type = TermValue.Type;
  Cal_AddValue(Value, &TermValue, Value);
}

// The i-th number of the In list of a term: a region, or the number of an
// element (in 64 bits) for ElementsOf
static long long Pos_NumberInRegionList(List_T *InRegion_L, bool inElements,
                                        int i)
{
  if(inElements) return *(long long *)List_Pointer(InRegion_L, i);
  return *(int *)List_Pointer(InRegion_L, i);
}

void Pos_GlobalQuantity(struct PostQuantity *PostQuantity_P,
                        struct DefineQuantity *DefineQuantity_P0,
                        struct QuantityStorage *QuantityStorage_P0,
                        struct PostQuantityTerm *PostQuantityTerm_P,
                        struct Element *ElementEmpty, List_T *InRegion_L,
                        List_T *Support_L, struct Value *Value,
                        int Type_InRegion, bool partitioned,
                        List_T *SupportElement_L = NULL)
{
  int Nbr_Element, i_Element;
  struct Element Element;

  // InRegion_L is a list of regions, or of numbers of elements (in 64 bits)
  // for ElementsOf
  const bool inElements = (Type_InRegion == ELEMENTSOF);
  long long Current_Region = Current.Region;

  // (a term without In applies everywhere)
  if(PostQuantityTerm_P->EvaluationType == LOCAL &&
     (!InRegion_L ||
      (inElements ? List_Search(InRegion_L, &Current_Region, fcmp_longlong) :
                    List_Search(InRegion_L, &Current.Region, fcmp_int)))) {
    Pos_TermInRegion(DefineQuantity_P0, QuantityStorage_P0, PostQuantityTerm_P,
                     ElementEmpty, Value);
  } // if LOCAL && ...

  else if(PostQuantityTerm_P->EvaluationType == INTEGRAL) {
    Nbr_Element = Geo_GetNbrGeoElements();
    Get_InitDofOfElement(&Element);

    // The elements in both InRegion_L and Support_L (and in SupportElement_L,
    // the elements of a support ElementsOf), computed once per mesh and pair
    // of groups: an integral evaluated at each time step over a small
    // part of a large mesh would otherwise test every element of the mesh, on
    // every rank, at every evaluation.
    std::vector<long long> cacheKey;
    cacheKey.push_back(Nbr_Element);
    cacheKey.push_back(Type_InRegion);
    cacheKey.push_back(InRegion_L ? List_Nbr(InRegion_L) : -1);
    for(int i = 0; i < List_Nbr(InRegion_L); i++)
      cacheKey.push_back(Pos_NumberInRegionList(InRegion_L, inElements, i));
    cacheKey.push_back(Support_L ? List_Nbr(Support_L) : -1);
    for(int i = 0; i < List_Nbr(Support_L); i++)
      cacheKey.push_back(*(int *)List_Pointer(Support_L, i));
    cacheKey.push_back(SupportElement_L ? List_Nbr(SupportElement_L) : -1);
    for(int i = 0; i < List_Nbr(SupportElement_L); i++)
      cacheKey.push_back(*(long long *)List_Pointer(SupportElement_L, i));
    static std::map<std::pair<void *, std::vector<long long> >,
                    std::vector<int> >
      elementsInSupport;
    std::vector<int> &elements = elementsInSupport[std::make_pair(
      (void *)Current.GeoData, cacheKey)];
    if(elements.empty()) {
      // (sets, to speed up the search compared to the bsearch of List_Search:
      // 3 times faster to integrate over each of many regions)
      // (numbers of regions, or of elements for ElementsOf)
      std::unordered_set<long long> InRegion_S, SupportElement_S;
      std::unordered_set<int> Support_S;
      for(int i = 0; i < List_Nbr(InRegion_L); i++)
        InRegion_S.insert(Pos_NumberInRegionList(InRegion_L, inElements, i));
      for(int i = 0; i < List_Nbr(Support_L); i++)
        Support_S.insert(*(int *)List_Pointer(Support_L, i));
      for(int i = 0; i < List_Nbr(SupportElement_L); i++)
        SupportElement_S.insert(
          *(long long *)List_Pointer(SupportElement_L, i));
      for(i_Element = 0; i_Element < Nbr_Element; i_Element++) {
        struct Geo_Element *ge = Geo_GetGeoElement(i_Element);
        long long key = inElements ? ge->Num : ge->Region;
        if((!InRegion_L || InRegion_S.count(key)) &&
           (!Support_L || Support_S.count(ge->Region)) &&
           (!SupportElement_L || SupportElement_S.count(ge->Num)))
          elements.push_back(i_Element);
      }
      if(elements.empty()) elements.push_back(-1); // no element: cached too
    }

    // the integral of this term, summed over the ranks before it is added
    // to the value of the quantity (which can have other terms)
    struct Value Integral;
    Cal_ZeroValue(&Integral);
    Integral.Type = SCALAR;

    // (local quantities, which are integrated here; the loop sets the region
    // of each element, which is put back after it, for the other terms)
    const int Region_Before = Current.Region;
    for(std::size_t i = 0; i < elements.size(); i++) {
      i_Element = elements[i];
      if(i_Element < 0) break;

      // if partitioned, each rank takes the elements of the support that are
      // in its mesh partition (with rank-local Dofs it only has their Dofs);
      // with all the Dofs on all the ranks the elements are split over the
      // ranks in a round-robin fashion, so that they are evenly distributed
      // even when the support is unevenly distributed over the partitions
      if(partitioned) {
        if(Dof_UseLocalDofs()) {
          if(!Dof_IsPartitionOfThisRank(Geo_GetGeoElement(i_Element)->Partition))
            continue;
        }
        else if((int)(i % Message::GetCommSize()) != Message::GetCommRank())
          continue;
      }

      Element.GeoElement = Geo_GetGeoElement(i_Element);
      Element.Num = Element.GeoElement->Num;
      Element.Type = Element.GeoElement->Type;
      Current.Region = Element.Region = Element.GeoElement->Region;

      Get_NodesCoordinatesOfElement(&Element);
      Current.x = Element.x[0];
      Current.y = Element.y[0];
      Current.z = Element.z[0];
      Pos_LocalOrIntegralQuantity(PostQuantity_P, DefineQuantity_P0,
                                  QuantityStorage_P0, PostQuantityTerm_P,
                                  &Element, 0., 0., 0., &Integral);
    } // for i_Element ...
    Current.Region = Region_Before;

    // A rank without any element of the support still has the default
    // scalar zero: the type is the one of the ranks that have some (the types
    // other than SCALAR have larger numbers)
    if(partitioned) {
#if defined(HAVE_MPI)
      MPI_Allreduce(MPI_IN_PLACE, &Integral.Type, 1, MPI_INT, MPI_MAX,
                    MPI_COMM_WORLD);
      MPI_Allreduce(MPI_IN_PLACE, Integral.Val, Current.NbrHar * MAX_DIM,
                    MPI_DOUBLE, MPI_SUM, MPI_COMM_WORLD);
#endif
    }

    // the same holds for the value if this is its first term
    bool zero = true;
    for(int i = 0; i < Current.NbrHar * MAX_DIM; i++)
      if(Integral.Val[i] != 0.) zero = false;
    if(!zero || Integral.Type != SCALAR) {
      Value->Type = Integral.Type;
      Cal_AddValue(Value, &Integral, Value);
    }
  } // if INTEGRAL ...
}

// A term of a value per region: Print OnRegion (in the region r of the
// element, which has no element), or OnGlobal (r is NO_REGION). The term is
// computed over the regions it applies to: those of its In group, within the
// support of the Print (q[S]) if there is one, and within r with OnRegion. An
// Integral over a support ElementsOf is restricted to the elements of the
// support (SupportElement_L).
//
//   - An Integral is integrated over the elements of these regions.
//   - A Term is evaluated in each of these regions, and the values are summed
//     (for a global quantity, e.g. the voltages of several electrodes). A Term
//     without In is evaluated once (in r with OnRegion).
//
// So a quantity with an Integral and a Term printed OnGlobal is the integral
// plus the sum of the term over its regions, whatever the order of the terms.
// In parallel the integrals are summed over the ranks, not the terms, which
// every rank evaluates (it has the global quantities).
static void Pos_TermOverRegions(struct PostQuantity *PostQuantity_P,
                                struct DefineQuantity *DefineQuantity_P0,
                                struct QuantityStorage *QuantityStorage_P0,
                                struct PostQuantityTerm *PostQuantityTerm_P,
                                struct Element *Element, List_T *InRegion_L,
                                List_T *Support_L, List_T *SupportElement_L,
                                int Type_InRegion, bool partitioned,
                                struct Value *Value)
{
  int r = Element->Region;
  const bool onRegion = (r != NO_REGION);

  if(PostQuantityTerm_P->EvaluationType == INTEGRAL) {
    if(!InRegion_L && !Support_L) {
      Message::Error("Integral without In in PostProcessing Quantity '%s': "
                     "give the region to integrate over, with In or with "
                     "the support of the Print (%s[group])",
                     PostQuantity_P->Name, PostQuantity_P->Name);
      return;
    }
    // with OnRegion, the support is r (within S)
    List_T *OneRegion_L = nullptr;
    if(onRegion) {
      OneRegion_L = List_Create(1, 1, sizeof(int));
      if(!Support_L || List_Search(Support_L, &r, fcmp_int))
        List_Add(OneRegion_L, &r);
    }
    Pos_GlobalQuantity(PostQuantity_P, DefineQuantity_P0, QuantityStorage_P0,
                       PostQuantityTerm_P, Element, InRegion_L,
                       onRegion ? OneRegion_L : Support_L, Value,
                       Type_InRegion, partitioned, SupportElement_L);
    if(OneRegion_L) List_Delete(OneRegion_L);
    return;
  }

  // a Term of a field (a local quantity) has no value in a region
  if(PostQuantityTerm_P->Type == LOCALQUANTITY &&
     PostQuantityTerm_P->NbrQuantityIndex > 0) {
    if(Support_L)
      Message::Error("PostProcessing Quantity '%s' has a Term of a local "
                     "quantity, which is not integrated over a region "
                     "(%s[group]): print it without [group], OnElementsOf or "
                     "OnPoint, or define it with an Integral",
                     PostQuantity_P->Name, PostQuantity_P->Name);
    else
      Message::Error("PostProcessing Quantity '%s' has a Term of a local "
                     "quantity, which has no value per region: print it "
                     "OnElementsOf or OnPoint, or integrate it (Integral)",
                     PostQuantity_P->Name);
    return;
  }

  // the regions of the term
  std::vector<int> regions;
  if(InRegion_L) {
    for(int i = 0; i < List_Nbr(InRegion_L); i++) {
      int q = *(int *)List_Pointer(InRegion_L, i);
      if(Support_L && !List_Search(Support_L, &q, fcmp_int)) continue;
      if(onRegion && q != r) continue;
      regions.push_back(q);
    }
  }
  else
    regions.push_back(r); // (evaluated once)

  const int Region_Before = Current.Region, SubRegion_Before = Current.SubRegion;
  for(int q : regions) {
    Current.Region = q;
    // (the entity of a global quantity, unless the term gives a SubRegion)
    if(PostQuantityTerm_P->SubRegion < 0) Current.SubRegion = q;
    Pos_TermInRegion(DefineQuantity_P0, QuantityStorage_P0, PostQuantityTerm_P,
                     Element, Value);
  }
  Current.Region = Region_Before;
  Current.SubRegion = SubRegion_Before;
}

// Whether the integrals (Pos_GlobalQuantity) are computed by all the ranks
// together, each one on the elements of its partition, and summed: when the
// mesh is partitioned with a partition for each rank (with rank-local Dofs, a
// rank only has the Dofs of its partition), unless the Print is done by a
// single rank (SingleProcess, or the first rank alone)
static bool Pos_IntegratesByPartition(bool singleProcess)
{
  bool partitioned = Dof_HasRankPartitions();
#if !defined(HAVE_MPI)
  partitioned = false;
#endif
  if(Dof_UseLocalDofs()) partitioned = !Run.PostOnRootOnly;
  if(singleProcess) partitioned = false;
  return partitioned;
}

// The In group of a term: its list of regions (or of elements, with
// ElementsOf) and its type
static List_T *Pos_InRegionsOfTerm(struct PostQuantityTerm *PostQuantityTerm_P,
                                   int *Type_InRegion)
{
  struct Group *Group_P =
    (PostQuantityTerm_P->InIndex < 0) ?
      NULL :
      (struct Group *)List_Pointer(Problem_S.Group, PostQuantityTerm_P->InIndex);
  *Type_InRegion = Group_P ? Group_P->FunctionType : REGION;
  if(Group_P && Group_P->FunctionType == ELEMENTSOF) {
    if(!Check_IsElementsOfDomain(Group_P)) return NULL;
    if(!Group_P->ExtendedList) Generate_ExtendedGroup(Group_P);
    return Group_P->ExtendedList;
  }
  return Group_P ? Group_P->InitialList : NULL;
}

// The In groups of the terms of a quantity (of regions, or of elements with
// ElementsOf), where it has a value: none if a term has no In group (or In All)
std::vector<struct Group *>
Cal_GroupsOfPostQuantity(struct PostQuantity *PostQuantity_P)
{
  std::vector<struct Group *> Groups;
  for(int i = 0; i < List_Nbr(PostQuantity_P->PostQuantityTerm); i++) {
    const int index = ((struct PostQuantityTerm *)List_Pointer(
                         PostQuantity_P->PostQuantityTerm, i))
                        ->InIndex;
    struct Group *Group_P =
      (index < 0) ? NULL : (struct Group *)List_Pointer(Problem_S.Group, index);
    if(!Group_P || !Group_P->InitialList) return std::vector<struct Group *>();
    Groups.push_back(Group_P);
  }
  return Groups;
}

// An Integral of Type Global is a single value, the integral over its whole In
// group, also when the quantity is evaluated element by element (a field
// Print). It is computed for each time step of the Print before the Print
// evaluates the quantity (Cal_PrepareGlobalIntegrals), by all the ranks at once:
// during the evaluation, each rank only evaluates its own elements, so that the
// ranks would not compute the integral together; and it would be computed for
// each element.
static struct PostQuantity *GlobalIntegrals_Quantity = NULL;
static std::map<std::pair<int, int>, struct Value> GlobalIntegrals; // (term, step)

static bool Pos_IsGlobalIntegral(struct PostQuantityTerm *PostQuantityTerm_P)
{
  return PostQuantityTerm_P->EvaluationType == INTEGRAL &&
         PostQuantityTerm_P->Type == GLOBALQUANTITY;
}

void Cal_PrepareGlobalIntegrals(struct PostQuantity *PostQuantity_P,
                                struct DefineQuantity *DefineQuantity_P0,
                                struct QuantityStorage *QuantityStorage_P0,
                                bool singleProcess, List_T *TimeStep_L)
{
  Cal_ClearGlobalIntegrals();
  std::vector<int> terms;
  for(int i = 0; i < List_Nbr(PostQuantity_P->PostQuantityTerm); i++)
    if(Pos_IsGlobalIntegral(
         (struct PostQuantityTerm *)List_Pointer(PostQuantity_P->PostQuantityTerm, i)))
      terms.push_back(i);
  if(terms.empty()) return;

  GlobalIntegrals_Quantity = PostQuantity_P;
  const bool partitioned = Pos_IntegratesByPartition(singleProcess);
  struct Element Element;
  Element.GeoElement = NULL;
  Element.Num = NO_ELEMENT;
  Element.Type = -1;
  Element.Region = NO_REGION;
  for(int iTime = 0; iTime < List_Nbr(TimeStep_L); iTime++) {
    Pos_InitAllSolutions(TimeStep_L, iTime);
    for(int i : terms) {
      struct PostQuantityTerm PostQuantityTerm;
      List_Read(PostQuantity_P->PostQuantityTerm, i, &PostQuantityTerm);
      int Type_InRegion;
      List_T *InRegion_L = Pos_InRegionsOfTerm(&PostQuantityTerm, &Type_InRegion);
      struct Value Value;
      Cal_ZeroValue(&Value);
      Value.Type = SCALAR;
      Pos_GlobalQuantity(PostQuantity_P, DefineQuantity_P0, QuantityStorage_P0,
                         &PostQuantityTerm, &Element, InRegion_L, NULL, &Value,
                         Type_InRegion, partitioned);
      GlobalIntegrals[std::make_pair(i, iTime)] = Value;
    }
  }
}

void Cal_ClearGlobalIntegrals()
{
  GlobalIntegrals_Quantity = NULL;
  GlobalIntegrals.clear();
}

void Cal_PostQuantity(struct PostQuantity *PostQuantity_P,
                      struct DefineQuantity *DefineQuantity_P0,
                      struct QuantityStorage *QuantityStorage_P0,
                      bool singleProcess,
                      struct Group *Support_P, struct Element *Element,
                      double u, double v, double w, struct Value *Value,
                      bool PerRegion)
{
  struct PostQuantityTerm PostQuantityTerm;

  // The support of the Print (q[S]): its regions, and its elements if it is a
  // group of elements (ElementsOf), which restrict the integrals. The terms
  // of the quantity are not changed: they keep their In group for the other
  // Prints.
  List_T *Support_L = Support_P ? Support_P->InitialList : NULL;
  List_T *SupportElement_L = NULL;
  if(Support_P && Support_P->FunctionType == ELEMENTSOF) {
    if(!Support_P->ExtendedList) Generate_ExtendedGroup(Support_P);
    SupportElement_L = Support_P->ExtendedList;
  }

  // InRegion_L is the region (group) on which the quantity in the
  // PostProcessing section is defined (so it's actually a "support"...)

  List_T *InRegion_L;
  int i_PQT, Type_Quantity, Type_InRegion;

  // set everything to zero: the return type is not known a priori
  // (default type and value returned if Type_Quantity == -1)

  Cal_ZeroValue(Value);
  Value->Type = SCALAR;

  const bool partitioned = Pos_IntegratesByPartition(singleProcess);

  // Loop on PostQuantity Terms
  // ... with sum of results if common supports (In ...)

  for(i_PQT = 0; i_PQT < List_Nbr(PostQuantity_P->PostQuantityTerm); i_PQT++) {
    List_Read(PostQuantity_P->PostQuantityTerm, i_PQT, &PostQuantityTerm);

    if(PostQuantityTerm.SubRegion >= 0) {
      struct Group *GroupSubRegion_P = (struct Group *)List_Pointer(
        Problem_S.Group, PostQuantityTerm.SubRegion);
      if(List_Nbr(GroupSubRegion_P->InitialList) == 1) {
        List_Read(GroupSubRegion_P->InitialList, 0, &Current.SubRegion);
      }
      else {
        Message::Error("One region allowed in SubRegion");
        Current.SubRegion = -1;
      }
    }

    InRegion_L = Pos_InRegionsOfTerm(&PostQuantityTerm, &Type_InRegion);

    // A value per region (Print OnRegion, OnGlobal, or a quantity integrated
    // over a support): the term is computed over its regions (see
    // Pos_TermOverRegions). Not for a Term of an integral quantity, nor for a
    // Term on elements given one by one (In ElementsOf).
    if(PerRegion && !(PostQuantityTerm.EvaluationType == LOCAL &&
                      (PostQuantityTerm.Type == INTEGRALQUANTITY ||
                       Type_InRegion == ELEMENTSOF))) {
      Pos_TermOverRegions(PostQuantity_P, DefineQuantity_P0, QuantityStorage_P0,
                          &PostQuantityTerm, Element, InRegion_L, Support_L,
                          SupportElement_L, Type_InRegion, partitioned, Value);
      continue;
    }

    if(!Support_L)
      Type_Quantity = PostQuantityTerm.Type;
    else
      Type_Quantity = GLOBALQUANTITY; // Always if Support

    if(InRegion_L) {
      if(Element->Num != NO_ELEMENT) {
        if(!Pos_IsInGroup((struct Group *)List_Pointer(
                            Problem_S.Group, PostQuantityTerm.InIndex),
                          Element->GeoElement))
          Type_Quantity = -1;
      }
      else {
        if(Type_Quantity == GLOBALQUANTITY) {
          // (no test on the region here: the OnRegion of the PostOperation
          // is not the support of the integration. Whether a region of
          // InRegion_L is in Support_L is checked later, for each element)
        }
        else if(Type_Quantity != INTEGRALQUANTITY) {
          Type_Quantity = -1;
        }
      }
    }
    // else if !InRegion_L -> No filter, i.e. globally defined quantity

    // Local or Integral quantities

    if(Type_Quantity == LOCALQUANTITY || Type_Quantity == INTEGRALQUANTITY) {
      Pos_LocalOrIntegralQuantity(PostQuantity_P, DefineQuantity_P0,
                                  QuantityStorage_P0, &PostQuantityTerm,
                                  Element, u, v, w, Value);
    }

    // Global quantities

    else if(Type_Quantity == GLOBALQUANTITY && !Support_L &&
            Pos_IsGlobalIntegral(&PostQuantityTerm) &&
            GlobalIntegrals_Quantity == PostQuantity_P &&
            GlobalIntegrals.count(std::make_pair(i_PQT, Pos_GetTimeStepIndex()))) {
      // (an Integral of Type Global, computed before the Print: also at a
      // point that is in no element, which only the rank that prints
      // evaluates, and which cannot sum the integral over the ranks)
      struct Value &Integral =
        GlobalIntegrals[std::make_pair(i_PQT, Pos_GetTimeStepIndex())];
      Value->Type = Integral.Type;
      Cal_AddValue(Value, &Integral, Value);
    }

    else if(Type_Quantity == GLOBALQUANTITY) {
      Pos_GlobalQuantity(PostQuantity_P, DefineQuantity_P0, QuantityStorage_P0,
                         &PostQuantityTerm, Element, InRegion_L, Support_L,
                         Value, Type_InRegion, partitioned, SupportElement_L);
    }
  } // for i_PQT ...
}

void Cal_PostIntegratedQuantity(int SupportIndex, List_T *TimeStep_L,
                                struct PostQuantity *PostQuantity_P,
                                struct DefineQuantity *DefineQuantity_P0,
                                struct QuantityStorage *QuantityStorage_P0,
                                bool singleProcess, struct Value **Values)
{
  struct Element Element;
  int i, NbrTimeStep;

  struct Group *Support_P =
    (struct Group *)List_Pointer(Problem_S.Group, SupportIndex);

  NbrTimeStep = List_Nbr(TimeStep_L);
  *Values = (struct Value *)Malloc(NbrTimeStep * sizeof(struct Value));

  // (one value for the whole support, as with Print OnGlobal)
  Element.GeoElement = NULL;
  Element.Num = NO_ELEMENT;
  Element.Type = -1;
  Element.Region = NO_REGION;

  for(i = 0; i < NbrTimeStep; i++) {
    Pos_InitAllSolutions(TimeStep_L, i);

    // (with SingleProcess the rank that does the Print integrates alone)
    Cal_PostQuantity(PostQuantity_P, DefineQuantity_P0, QuantityStorage_P0,
                     singleProcess, Support_P, &Element, 0, 0, 0, &(*Values)[i],
                     true);
  }
}
