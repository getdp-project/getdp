// GetDP - Copyright (C) 1997-2027 P. Dular and C. Geuzaine, University of Liège
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.
//
// Contributor(s):
//   François Henrotte
//   Guillaume Demésy

#include <algorithm>
#include <math.h>
#include "ProData.h"
#include "GeoData.h"
#include "DofData.h"
#include "Get_ConstraintOfElement.h"
#include "ExtendedGroup.h"
#include "Cal_Quantity.h"
#include "Cal_Value.h"
#include "MallocUtils.h"
#include "Message.h"
#include "rtree.h"

// Sets Current.{x,y,z} to the center of the nodes of an edge or a facet of the
// current element (their positions in the element, from 1 and signed, as given
// by Geo_GetNodesOfEdgeInElement and Geo_GetNodesOfFacetInElement; the list of
// a facet ends with 0)
static void Set_CenterOfEntityInElement(const int *nodes, bool edge)
{
  struct Geo_Element *ge = Current.Element->GeoElement;
  double x = 0., y = 0., z = 0.;
  int n = 0;
  for(; edge ? n < 2 : nodes[n] != 0; n++) {
    long long num = ge->NumNodes[abs(nodes[n]) - 1];
    double xn, yn, zn;
    Geo_GetNodesCoordinates(1, &num, &xn, &yn, &zn);
    x += xn;
    y += yn;
    z += zn;
  }
  Current.x = x / n;
  Current.y = y / n;
  Current.z = z / n;
}

// The constraint (Link or LinkCplx) of an entity or a region linked with
// itself, e.g. a node or an edge on the axis of a sector: its coefficient is
// equal to itself times that of the link (in Value, with the sign of the
// orientation for an edge), so that it is not constrained if the latter is 1,
// and zero otherwise (e.g. with the coefficient -1 of an anti-periodic sector)
static void
Treatment_LinkWithItself(struct QuantityStorageBasisFunction *BF_P)
{
  const double TOL = 1e-8;
  const double Im = (BF_P->Constraint == CST_LINKCPLX) ? BF_P->Value[1] : 0.;

  if(fabs(BF_P->Value[0] - 1.) < TOL && fabs(Im) < TOL) {
    BF_P->Constraint = NONE;
    return;
  }
  BF_P->Constraint = ASSIGN;
  for(int k = 0; k < std::max(Current.NbrHar, 2); k++)
    BF_P->Value[k] = BF_P->Value2[k] = 0.;
  BF_P->TimeFunctionIndex = -1;
}

void Treatment_ConstraintForElement(struct FunctionSpace *FunctionSpace_P,
                                    struct QuantityStorageBasisFunction *BF_P,
                                    long long Num_Entity[], int i_Entity,
                                    int i_BFunction, int EntityType)
{
  const long long Entity = llabs(Num_Entity[i_Entity]);

  BF_P->Constraint = NONE;

  // the first constraint of the function space that applies to the function
  // (this is done for each function of each element: the list of the
  // constraints is read directly)
  const int Nbr_Constraint = List_Nbr(FunctionSpace_P->Constraint);
  struct ConstraintInFS *Constraint_P0 =
    Nbr_Constraint ?
      (struct ConstraintInFS *)List_Pointer(FunctionSpace_P->Constraint, 0) :
      NULL;
  for(int i_Constraint = 0; i_Constraint < Nbr_Constraint && !BF_P->Constraint;
      i_Constraint++) {
    struct ConstraintInFS *Constraint_P = Constraint_P0 + i_Constraint;
    const int Type = Constraint_P->ConstraintPerRegion->Type;

    if(Type != ASSIGN && Type != INIT && Type != ASSIGNFROMRESOLUTION &&
       Type != INITFROMRESOLUTION && Type != CST_LINK && Type != CST_LINKCPLX) {
      Message::Error("Unknown type of Constraint");
      continue;
    }

    // whether the constraint applies to the basis function on the entity: a
    // constraint on a local quantity refers to the basis function, and gives
    // the entities in a group; a constraint on a global quantity refers to
    // the global quantity of the basis function (AliasOf), and gives the
    // entities (regions) in a list
    bool Local = false, Applies = false;
    auto GroupEntity = [&]() {
      return (struct Group *)List_Pointer(Problem_S.Group,
                                          Constraint_P->EntityIndex);
    };
    switch(Constraint_P->QuantityType) {
    case LOCALQUANTITY:
      Local = true;
      Applies = (Constraint_P->ReferenceIndex == i_BFunction &&
                 Check_IsEntityInExtendedGroup(GroupEntity(), Entity, 1));
      break;
    case GLOBALQUANTITY: {
      struct GlobalQuantity *GlobalQuantity_P =
        (struct GlobalQuantity *)List_Pointer(FunctionSpace_P->GlobalQuantity,
                                              Constraint_P->ReferenceIndex);
      // (the entity is a region)
      int Region = (int)Num_Entity[i_Entity];
      Applies = (GlobalQuantity_P->Type == ALIASOF &&
                 GlobalQuantity_P->ReferenceIndex == i_BFunction &&
                 List_Search(GroupEntity()->InitialList, &Region, fcmp_int));
    } break;
    default:
      Message::Error("Unknown type of Quantity in Constraint of type Fixed");
      break;
    }
    if(!Applies) continue;

    BF_P->Constraint = Type;

    if(Type == ASSIGN || Type == INIT) {
      // the value, evaluated at the entity: at the coordinates of a node, in
      // the element for a volume, at the midpoint of an edge or at the center
      // of a facet
      bool KeepCurrentElement = false;
      if(Local) {
        switch(EntityType) {
        case NODESOF:
        case GROUPSOFEDGESONNODESOF:
          Current.NumEntity = Entity;
          // Note: Current.Element will be set to 0 in Get_ValueForConstraint
          // so that Current.{x,y,z} will be used in CoordXYZ[] functions
          Geo_GetNodesCoordinates(1, &Current.NumEntity, &Current.x, &Current.y,
                                  &Current.z);
          break;
        case VOLUMESOF:
          Current.NumEntity = Entity;
          KeepCurrentElement = true;
          break;
        case EDGESOF:
          Current.NumEntity = Entity;
          Current.NumEntityInElement = i_Entity;
          Set_CenterOfEntityInElement(
            Geo_GetNodesOfEdgeInElement(Current.Element->GeoElement, i_Entity),
            true);
          break;
        case FACETSOF:
          Current.NumEntity = Entity;
          Current.NumEntityInElement = i_Entity;
          Set_CenterOfEntityInElement(
            Geo_GetNodesOfFacetInElement(Current.Element->GeoElement,
                                         i_Entity),
            false);
          break;
        }
      }
      Get_ValueForConstraint(Constraint_P, BF_P->Value, BF_P->Value2,
                             &BF_P->TimeFunctionIndex, KeepCurrentElement);
    }
    else if(Type == CST_LINK || Type == CST_LINKCPLX) {
      // (FIXME: to be validated for global quantities)
      if(!Get_LinkForConstraint(Constraint_P, Entity, &BF_P->CodeEntity_Link,
                                BF_P->BasisFunction->Orient, BF_P->Value))
        BF_P->Constraint = NONE;
      else if(Entity == BF_P->CodeEntity_Link)
        Treatment_LinkWithItself(BF_P);
    }
    else {
      Get_PreResolutionForConstraint(Constraint_P, &BF_P->TimeFunctionIndex);
    }
  }

  // Constraints due to P-refinement
  if(Current.GeoData->P) {
    int Index_GeoElement =
      Geo_GetGeoElementIndex(Current.Element->GeoElement);
    if(Current.GeoData->P[Index_GeoElement + 1] >= 0 &&
       Current.GeoData->P[Index_GeoElement + 1] <
         BF_P->BasisFunction->Order) {
      BF_P->Constraint = ASSIGN;
      for(int k = 0; k < Current.NbrHar; k++)
        BF_P->Value[k] = 0.;
      BF_P->TimeFunctionIndex = -1;
    }
  }
}

void Get_ValueForConstraint(struct ConstraintInFS *Constraint_P, double Value[],
                            double Value2[], int *Index_TimeFunction,
                            bool KeepCurrentElement)
{
  int k;
  struct Value Val_Modulus, Val_Modulus2, Val_TimeFunction;

  // Note: Current.{u,v,w} is not defined, so we cannot interpolate expressions
  // in the reference element. We thus set Current.Element=0 and rely on
  // Current.{x,y,z}.
  struct Element *old = Current.Element;

  if(!KeepCurrentElement) Current.Element = 0;

  Get_ValueOfExpression(
    (struct Expression *)List_Pointer(
      Problem_S.Expression,
      Constraint_P->ConstraintPerRegion->Case.Fixed.ExpressionIndex),
    NULL, 0., 0., 0., &Val_Modulus);

  int idx2 = Constraint_P->ConstraintPerRegion->Case.Fixed.ExpressionIndex2;
  if(idx2 >= 0) {
    Get_ValueOfExpression(
      (struct Expression *)List_Pointer(Problem_S.Expression, idx2), NULL, 0.,
      0., 0., &Val_Modulus2);
  }
  else {
    Cal_ZeroValue(&Val_Modulus2);
  }

  *Index_TimeFunction = Constraint_P->ConstraintPerRegion->TimeFunctionIndex;

  if(Current.NbrHar > 1) {
    if(*Index_TimeFunction >= 0) {
      Get_ValueOfExpression(
        (struct Expression *)List_Pointer(
          Problem_S.Expression,
          Constraint_P->ConstraintPerRegion->TimeFunctionIndex),
        NULL, 0., 0., 0., &Val_TimeFunction);
      Cal_ProductValue(&Val_Modulus, &Val_TimeFunction, &Val_Modulus);
    }
    for(k = 0; k < Current.NbrHar; k++) {
      Value[k] = Val_Modulus.Val[MAX_DIM * k];
      Value2[k] = Val_Modulus2.Val[MAX_DIM * k];
    }
  }
  else {
    Value[0] = Val_Modulus.Val[0];
    Value2[0] = Val_Modulus2.Val[0];
    // Set this to zero to avoid having an uninitialized imaginary part if you
    // use a complex arithmetic solver (on a real matrix) --
    // cf. LinAlg_SetScalar() calls in DofData.cpp
    Value[1] = 0.;
    Value2[1] = 0.;
  }

  // the higher order functions of a space do not take the value
  if(Constraint_P->ZeroValue) {
    for(k = 0; k < std::max(Current.NbrHar, 2); k++) Value[k] = Value2[k] = 0.;
  }

  Current.Element = old;
}

// Whether a constraint of a function space applies to one of its global
// quantities. A global quantity of type AliasOf is the coefficient of a basis
// function under another name, e.g.
//
//   BasisFunction {
//     { Name sc; NameOfCoef I1; Function BF_GroupOfEdges;
//       Support Omega; Entity GroupsOfEdgesOf[Cut]; } }
//   GlobalQuantity {
//     { Name Current; Type AliasOf; NameOfCoef I1; }
//     { Name Voltage; Type AssociatedWith; NameOfCoef I1; } }
//
// so that the current can be imposed in two equivalent ways: on the global
// quantity ({ NameOfCoef Current; ... }) or on the coefficient itself
// ({ NameOfCoef I1; ... }). Treatment_ConstraintForElement, for the local
// terms (Galerkin), finds both; this function, for the global terms
// (GlobalTerm), must find both too. Otherwise, in parallel with rank-local
// Dofs, a rank that assembles the global term of the cut but none of its local
// terms takes the current as unknown while the other ranks take it as fixed,
// and the ranks number the voltage, its associated unknown, differently.
static bool
IsConstraintOfGlobalQuantity(struct ConstraintInFS *Constraint_P,
                             struct GlobalQuantity *GlobalQuantity_P,
                             struct FunctionSpace *FunctionSpace_P)
{
  if(Constraint_P->QuantityType == GLOBALQUANTITY)
    return List_Pointer(FunctionSpace_P->GlobalQuantity,
                        Constraint_P->ReferenceIndex) == GlobalQuantity_P;
  if(Constraint_P->QuantityType != LOCALQUANTITY ||
     GlobalQuantity_P->Type != ALIASOF ||
     Constraint_P->ReferenceIndex != GlobalQuantity_P->ReferenceIndex)
    return false;
  // The constraint on the coefficient gives the entities of the basis
  // function, here GroupsOfEdgesOf[Cut], i.e. the region of the cut, which is
  // what the global term compares with. A constraint on other entities of the
  // same region, e.g. EdgesOf[Cut], lists the same region but constrains the
  // edges, not the global quantity: the kinds of entities must match.
  struct BasisFunction *BasisFunction_P = (struct BasisFunction *)List_Pointer(
    FunctionSpace_P->BasisFunction, GlobalQuantity_P->ReferenceIndex);
  struct Group *Group_P =
    (struct Group *)List_Pointer(Problem_S.Group, Constraint_P->EntityIndex);
  struct Group *GroupBF_P =
    (struct Group *)List_Pointer(Problem_S.Group, BasisFunction_P->EntityIndex);
  return Group_P->FunctionType == GroupBF_P->FunctionType;
}

// The constraint of a global quantity in the region of a global term, for
// the assembly of that term: QuantityStorage_P->BasisFunction[0] is the global
// quantity, and its CodeEntity the region. The first constraint of the function
// space that applies to the quantity (IsConstraintOfGlobalQuantity) and lists
// the region is taken, with what it needs: its value (Assign, Init), the
// region it links to (Link), or the resolution its value comes from
// (AssignFromResolution, InitFromResolution).
void Treatment_ConstraintForRegion(struct GlobalQuantity *GlobalQuantity_P,
                                   struct FunctionSpace *FunctionSpace_P,
                                   struct QuantityStorage *QuantityStorage_P)
{
  struct QuantityStorageBasisFunction *BF_P =
    &QuantityStorage_P->BasisFunction[0];

  BF_P->Constraint = NONE;

  const int Nbr_Constraint = List_Nbr(FunctionSpace_P->Constraint);
  for(int i_Constraint = 0; i_Constraint < Nbr_Constraint && !BF_P->Constraint;
      i_Constraint++) {
    struct ConstraintInFS *Constraint_P = (struct ConstraintInFS *)List_Pointer(
      FunctionSpace_P->Constraint, i_Constraint);
    const int Type = Constraint_P->ConstraintPerRegion->Type;

    if(Type != ASSIGN && Type != INIT && Type != ASSIGNFROMRESOLUTION &&
       Type != INITFROMRESOLUTION && Type != CST_LINK && Type != CST_LINKCPLX) {
      Message::Error("Unknown type of Constraint");
      continue;
    }

    if(!IsConstraintOfGlobalQuantity(Constraint_P, GlobalQuantity_P,
                                     FunctionSpace_P))
      continue;
    struct Group *GroupEntity_P =
      (struct Group *)List_Pointer(Problem_S.Group, Constraint_P->EntityIndex);
    // (the entity of a global quantity is a region)
    int Region = (int)BF_P->CodeEntity;
    if(!List_Search(GroupEntity_P->InitialList, &Region, fcmp_int)) continue;

    BF_P->Constraint = Type;

    if(Type == ASSIGN || Type == INIT) {
      Get_ValueForConstraint(Constraint_P, BF_P->Value, BF_P->Value2,
                             &BF_P->TimeFunctionIndex);
    }
    else if(Type == CST_LINK || Type == CST_LINKCPLX) {
      if(!Get_LinkForConstraint(Constraint_P, BF_P->CodeEntity,
                                &BF_P->CodeEntity_Link,
                                BF_P->BasisFunction->Orient, BF_P->Value))
        BF_P->Constraint = NONE;
      else if(BF_P->CodeEntity == BF_P->CodeEntity_Link)
        Treatment_LinkWithItself(BF_P);
    }
    else {
      Get_PreResolutionForConstraint(Constraint_P, &BF_P->TimeFunctionIndex);
    }
  }
}

void Get_PreResolutionForConstraint(struct ConstraintInFS *Constraint_P,
                                    int *Index_TimeFunction)
{
  struct PreResolutionInfo PreResolutionInfo_S;

  int fcmp_Resolution_Name(const void *a, const void *b);

  *Index_TimeFunction = Constraint_P->ConstraintPerRegion->TimeFunctionIndex;

  if(Constraint_P->Active.ResolutionIndex < 0)
    if((Constraint_P->Active.ResolutionIndex = List_ISearchSeq(
          Problem_S.Resolution,
          Constraint_P->ConstraintPerRegion->Case.Solve.ResolutionName,
          fcmp_Resolution_Name)) < 0) {
      Message::Error(
        "Unknown ResolutionName '%s' in Constraint",
        Constraint_P->ConstraintPerRegion->Case.Solve.ResolutionName);
    }
  if(List_ISearchSeq(Run.PreResolutionIndex_L,
                     &Constraint_P->Active.ResolutionIndex, fcmp_int) < 0) {
    PreResolutionInfo_S.Index = Constraint_P->Active.ResolutionIndex;
    PreResolutionInfo_S.Type = PR_CONSTRAINT;
    List_Add(Run.PreResolutionIndex_L, &PreResolutionInfo_S);
    Message::Info("  Adding Resolution '%s' for Pre-Resolution (Constraint)",
                  Constraint_P->ConstraintPerRegion->Case.Solve.ResolutionName);
  }
}

// Get_LinkForConstraint & Co

// (the numbers of two entities of the mesh, and a coefficient)
struct TwoNumOneDouble {
  long long Num1, Num2;
  double Double, Double2;
};

// Gives the entity to which Num_Entity is linked, and the coefficient of the
// link; returns false if it has no link (e.g. a node left out by the Filter)
bool Get_LinkForConstraint(struct ConstraintInFS *Constraint_P,
                           long long Num_Entity, long long *CodeEntity_Link,
                           int Orient, double Value[])
{
  // Note: Current.{u,v,w} is not defined, so we cannot interpolate expressions
  // in the reference element. We thus set Current.Element=0 and rely on
  // Current.{x,y,z}.
  struct Element *old = Current.Element;
  Current.Element = 0;

  struct TwoNumOneDouble *TwoNumOneDouble_P;
  List_T *Couples_L;

  void Generate_Link(struct ConstraintInFS * Constraint_P, int Flag_New);

  if(!Constraint_P->Active.Active)
    Generate_Link(Constraint_P, 1);
  else if(Constraint_P->Active.Active->TimeStep != (int)Current.TimeStep)
    Generate_Link(Constraint_P, 0);
  else if(Constraint_P->Active.Active->SubTimeStep != Run.SubTimeStep)
    Generate_Link(Constraint_P, 0);

  TwoNumOneDouble_P =
    (struct TwoNumOneDouble
       *)((Couples_L = Constraint_P->Active.Active->Case.Link.Couples) ?
            List_PQuery(Couples_L, &Num_Entity, fcmp_abslonglong) :
            NULL);

  if(TwoNumOneDouble_P) {
    *CodeEntity_Link = llabs(TwoNumOneDouble_P->Num2);
    Value[0] = TwoNumOneDouble_P->Double;
    if(Orient && TwoNumOneDouble_P->Num1 < 0) Value[0] *= -1.;
    Value[1] = TwoNumOneDouble_P->Double2; // LinkCplx
    if(Orient && TwoNumOneDouble_P->Num1 < 0) Value[1] *= -1.;
  }
  else if(Constraint_P->ConstraintPerRegion->Case.Link.FilterIndex < 0) {
    Message::Warning("Did not find link for entity %lld", Num_Entity);
  }
  Current.Element = old;
  return TwoNumOneDouble_P != NULL;
}

// Utility structs and classes for node, edge and face connections

struct NodeXYZ {
  long long NumNode;
  double x, y, z;
};

struct EdgeXYZ {
  long long NumEdge;
  long long Node1, Node2;
  double x, y, z;
};

struct FacetXYZ {
  long long NumFacet;
  long long Node1, Node2, Node3, Node4;
  double x, y, z;
};

void Generate_ElementaryEntities_EdgeXYZ(List_T *InitialList,
                                         List_T **ExtendedList)
{
  Tree_T *Entity_Tr;
  struct Geo_Element *GeoElement;
  int Nbr_Element, i_Element;
  int Nbr_Entity = 0, i_Entity;
  long long *Num_Entities = NULL;

  struct EdgeXYZ EdgeXYZ;
  const int *Num_Nodes;

  if(InitialList != NULL) {
    Entity_Tr = Tree_Create(sizeof(struct EdgeXYZ), fcmp_longlong);

    Nbr_Element = Geo_GetNbrGeoElements();
    for(i_Element = 0; i_Element < Nbr_Element; i_Element++) {
      GeoElement = Geo_GetGeoElement(i_Element);

      if(List_Search(InitialList, &GeoElement->Region, fcmp_int)) {
        if(GeoElement->NbrEdges == 0) Geo_CreateEdgesOfElement(GeoElement);
        Nbr_Entity = GeoElement->NbrEdges;
        Num_Entities = GeoElement->NumEdges;
        for(i_Entity = 0; i_Entity < Nbr_Entity; i_Entity++) {
          EdgeXYZ.NumEdge = llabs(Num_Entities[i_Entity]);
          Num_Nodes = Geo_GetNodesOfEdgeInElement(GeoElement, i_Entity);
          EdgeXYZ.Node1 = GeoElement->NumNodes[abs(Num_Nodes[0]) - 1];
          EdgeXYZ.Node2 = GeoElement->NumNodes[abs(Num_Nodes[1]) - 1];
          double x1, y1, z1, x2, y2, z2;
          Geo_GetNodesCoordinates(1, &EdgeXYZ.Node1, &x1, &y1, &z1);
          Geo_GetNodesCoordinates(1, &EdgeXYZ.Node2, &x2, &y2, &z2);
          EdgeXYZ.x = 0.5 * (x1 + x2);
          EdgeXYZ.y = 0.5 * (y1 + y2);
          EdgeXYZ.z = 0.5 * (z1 + z2);
          if(!Tree_Search(Entity_Tr, &EdgeXYZ)) Tree_Add(Entity_Tr, &EdgeXYZ);
        }
      }
    }

    *ExtendedList = Tree2List(Entity_Tr);
    Tree_Delete(Entity_Tr);
  }
  else
    *ExtendedList = NULL;
}

void Generate_ElementaryEntities_FacetXYZ(List_T *InitialList,
                                          List_T **ExtendedList)
{
  Tree_T *Entity_Tr;
  struct Geo_Element *GeoElement;
  int Nbr_Element, i_Element;
  int Nbr_Entity = 0, i_Entity;
  long long *Num_Entities = NULL;

  struct FacetXYZ FacetXYZ;
  const int *Num_Nodes;

  if(InitialList != NULL) {
    Entity_Tr = Tree_Create(sizeof(struct FacetXYZ), fcmp_longlong);

    Nbr_Element = Geo_GetNbrGeoElements();
    for(i_Element = 0; i_Element < Nbr_Element; i_Element++) {
      GeoElement = Geo_GetGeoElement(i_Element);

      if(List_Search(InitialList, &GeoElement->Region, fcmp_int)) {
        if(GeoElement->NbrEdges == 0) Geo_CreateEdgesOfElement(GeoElement);
        if(GeoElement->NbrFacets == 0) Geo_CreateFacetsOfElement(GeoElement);
        Nbr_Entity = GeoElement->NbrFacets;
        Num_Entities = GeoElement->NumFacets;
        for(i_Entity = 0; i_Entity < Nbr_Entity; i_Entity++) {
          FacetXYZ.NumFacet = llabs(Num_Entities[i_Entity]);
          Num_Nodes = Geo_GetNodesOfFacetInElement(GeoElement, i_Entity);
          FacetXYZ.Node1 = GeoElement->NumNodes[abs(Num_Nodes[0]) - 1];
          FacetXYZ.Node2 = GeoElement->NumNodes[abs(Num_Nodes[1]) - 1];
          FacetXYZ.Node3 = GeoElement->NumNodes[abs(Num_Nodes[2]) - 1];
          FacetXYZ.Node4 =
            Num_Nodes[3] ? GeoElement->NumNodes[abs(Num_Nodes[3]) - 1] : -1;
          // (the nodes in the order of the positive orientation of the facet,
          // which is the opposite of that of the facet in this element if
          // its number is negative there; see Generate_LinkFacets)
          if(Num_Entities[i_Entity] < 0)
            std::swap(FacetXYZ.Node2,
                      Num_Nodes[3] ? FacetXYZ.Node4 : FacetXYZ.Node3);
          double x1, y1, z1, x2, y2, z2, x3, y3, z3;
          Geo_GetNodesCoordinates(1, &FacetXYZ.Node1, &x1, &y1, &z1);
          Geo_GetNodesCoordinates(1, &FacetXYZ.Node2, &x2, &y2, &z2);
          Geo_GetNodesCoordinates(1, &FacetXYZ.Node3, &x3, &y3, &z3);
          if(Num_Nodes[3]) {
            double x4, y4, z4;
            Geo_GetNodesCoordinates(1, &FacetXYZ.Node4, &x4, &y4, &z4);
            FacetXYZ.x = 0.25 * (x1 + x2 + x3 + x4);
            FacetXYZ.y = 0.25 * (y1 + y2 + y3 + y4);
            FacetXYZ.z = 0.25 * (z1 + z2 + z3 + z4);
          }
          else {
            FacetXYZ.x = (x1 + x2 + x3) / 3.;
            FacetXYZ.y = (y1 + y2 + y3) / 3.;
            FacetXYZ.z = (z1 + z2 + z3) / 3.;
          }
          if(!Tree_Search(Entity_Tr, &FacetXYZ)) Tree_Add(Entity_Tr, &FacetXYZ);
        }
      }
    }

    *ExtendedList = Tree2List(Entity_Tr);
    Tree_Delete(Entity_Tr);
  }
  else
    *ExtendedList = NULL;
}

// Whether a facet and its master (ref) facet have the same orientation: the
// normal of a facet is that of its first three nodes, given in the order of
// its positive orientation and mapped as the facets are for the link
static void MappedNormal_FacetXYZ(FacetXYZ &f, int Function_Index, double n[3])
{
  long long nodes[3] = {f.Node1, f.Node2, f.Node3};
  double p[3][3];
  for(int i = 0; i < 3; i++) {
    Geo_GetNodesCoordinates(1, &nodes[i], &p[i][0], &p[i][1], &p[i][2]);
    if(Function_Index >= 0) {
      Current.x = p[i][0];
      Current.y = p[i][1];
      Current.z = p[i][2];
      struct Value Value;
      Get_ValueOfExpressionByIndex(Function_Index, NULL, 0., 0., 0., &Value);
      for(int c = 0; c < 3; c++) p[i][c] = Value.Val[c];
    }
  }
  const double a[3] = {p[1][0] - p[0][0], p[1][1] - p[0][1], p[1][2] - p[0][2]};
  const double b[3] = {p[2][0] - p[0][0], p[2][1] - p[0][1], p[2][2] - p[0][2]};
  n[0] = a[1] * b[2] - a[2] * b[1];
  n[1] = a[2] * b[0] - a[0] * b[2];
  n[2] = a[0] * b[1] - a[1] * b[0];
}

static bool SameOrientation_FacetXYZ(FacetXYZ &f, FacetXYZ &fref,
                                     int Function_Index, int FunctionRef_Index)
{
  double n[3], nref[3];
  MappedNormal_FacetXYZ(f, Function_Index, n);
  MappedNormal_FacetXYZ(fref, FunctionRef_Index, nref);
  return n[0] * nref[0] + n[1] * nref[1] + n[2] * nref[2] >= 0.;
}

bool SameOrientation_EdgeXYZ(EdgeXYZ &e, EdgeXYZ &eref, double TOL,
                             int Function_Index, int FunctionRef_Index)
{
  // Instead of mapping both end vertices (which can be wrapped by the
  // periodicity for sliding surfaces), just map an intermediate point... which
  // is not in the middle :-)
  double x1, y1, z1, x2, y2, z2;
  Geo_GetNodesCoordinates(1, &e.Node1, &x1, &y1, &z1);
  Geo_GetNodesCoordinates(1, &e.Node2, &x2, &y2, &z2);
  double x3 = Current.x = 0.25 * x1 + 0.75 * x2;
  double y3 = Current.y = 0.25 * y1 + 0.75 * y2;
  double z3 = Current.z = 0.25 * z1 + 0.75 * z2;
  if(Function_Index >= 0) {
    struct Value Value;
    Get_ValueOfExpressionByIndex(Function_Index, NULL, 0., 0., 0., &Value);
    x3 = Value.Val[0];
    y3 = Value.Val[1];
    z3 = Value.Val[2];
  }

  Geo_GetNodesCoordinates(1, &eref.Node1, &x1, &y1, &z1);
  Geo_GetNodesCoordinates(1, &eref.Node2, &x2, &y2, &z2);
  double x3ref = Current.x = 0.25 * x1 + 0.75 * x2;
  double y3ref = Current.y = 0.25 * y1 + 0.75 * y2;
  double z3ref = Current.z = 0.25 * z1 + 0.75 * z2;
  if(FunctionRef_Index >= 0) {
    struct Value Value;
    Get_ValueOfExpressionByIndex(FunctionRef_Index, NULL, 0., 0., 0., &Value);
    x3ref = Value.Val[0];
    y3ref = Value.Val[1];
    z3ref = Value.Val[2];
  }

  if((fabs(x3 - x3ref) > TOL) || (fabs(y3 - y3ref) > TOL) ||
     (fabs(z3 - z3ref) > TOL))
    return false;
  return true;
}

class NodeXYZRTree {
private:
  RTree<struct NodeXYZ *, double, 3, double> *_rtree;
  double _tol;
  static bool rtree_callback(struct NodeXYZ *v, void *ctx)
  {
    struct NodeXYZ **out = static_cast<NodeXYZ **>(ctx);
    *out = v;
    return false; // we're done searching
  }

public:
  NodeXYZRTree(double tolerance = 1.e-8)
  {
    _rtree = new RTree<struct NodeXYZ *, double, 3, double>();
    _tol = tolerance;
  }
  ~NodeXYZRTree()
  {
    _rtree->RemoveAll();
    delete _rtree;
  }
  void insert(struct NodeXYZ *v)
  {
    struct NodeXYZ *out;
    double _min[3] = {v->x - _tol, v->y - _tol, v->z - _tol};
    double _max[3] = {v->x + _tol, v->y + _tol, v->z + _tol};
    if(!_rtree->Search(_min, _max, rtree_callback, &out)) {
      _rtree->Insert(_min, _max, v);
    }
    else {
      Message::Warning("Node %lld (%.16g, %.16g, %.16g) already exists "
                       "with tolerance %g: node %lld (%.16g, %.16g, %.16g)",
                       v->NumNode, v->x, v->y, v->z, _tol, out->NumNode, out->x,
                       out->y, out->z);
    }
  }
  struct NodeXYZ *find(struct NodeXYZ *n)
  {
    struct NodeXYZ *out;
    double _min[3] = {n->x - _tol, n->y - _tol, n->z - _tol};
    double _max[3] = {n->x + _tol, n->y + _tol, n->z + _tol};
    if(_rtree->Search(_min, _max, rtree_callback, &out)) { return out; }
    else {
      Message::Warning("Could not find node corresponding to reference node "
                       "%lld (%g, %g, %g)",
                       n->NumNode, n->x, n->y, n->z);
      return 0;
    }
  }
};

class EdgeXYZRTree {
private:
  RTree<struct EdgeXYZ *, double, 3, double> *_rtree;
  double _tol;
  static bool rtree_callback(struct EdgeXYZ *v, void *ctx)
  {
    struct EdgeXYZ **out = static_cast<EdgeXYZ **>(ctx);
    *out = v;
    return false; // we're done searching
  }

public:
  EdgeXYZRTree(double tolerance = 1.e-8)
  {
    _rtree = new RTree<struct EdgeXYZ *, double, 3, double>();
    _tol = tolerance;
  }
  ~EdgeXYZRTree()
  {
    _rtree->RemoveAll();
    delete _rtree;
  }
  void insert(struct EdgeXYZ *v)
  {
    struct EdgeXYZ *out;
    double _min[3] = {v->x - _tol, v->y - _tol, v->z - _tol};
    double _max[3] = {v->x + _tol, v->y + _tol, v->z + _tol};
    if(!_rtree->Search(_min, _max, rtree_callback, &out)) {
      _rtree->Insert(_min, _max, v);
    }
    else {
      Message::Warning(
        "Edge %lld (nodes %lld %lld, barycenter %g %g %g) already "
        "exists with tolerance %g: edge %lld (nodes %lld %lld)",
        v->NumEdge, v->Node1, v->Node2, v->x, v->y, v->z, _tol, out->NumEdge,
        out->Node1, out->Node2);
    }
  }
  struct EdgeXYZ *find(struct EdgeXYZ *n)
  {
    struct EdgeXYZ *out;
    double _min[3] = {n->x - _tol, n->y - _tol, n->z - _tol};
    double _max[3] = {n->x + _tol, n->y + _tol, n->z + _tol};
    if(_rtree->Search(_min, _max, rtree_callback, &out)) { return out; }
    else {
      Message::Warning("Could not find edge corresponding to reference edge "
                       "%lld (nodes %lld %lld, barycenter %g %g %g)",
                       n->NumEdge, n->Node1, n->Node2, n->x, n->y, n->z);
      return 0;
    }
  }
};

class FacetXYZRTree {
private:
  RTree<struct FacetXYZ *, double, 3, double> *_rtree;
  double _tol;
  static bool rtree_callback(struct FacetXYZ *v, void *ctx)
  {
    struct FacetXYZ **out = static_cast<FacetXYZ **>(ctx);
    *out = v;
    return false; // we're done searching
  }

public:
  FacetXYZRTree(double tolerance = 1.e-8)
  {
    _rtree = new RTree<struct FacetXYZ *, double, 3, double>();
    _tol = tolerance;
  }
  ~FacetXYZRTree()
  {
    _rtree->RemoveAll();
    delete _rtree;
  }
  void insert(struct FacetXYZ *v)
  {
    struct FacetXYZ *out;
    double _min[3] = {v->x - _tol, v->y - _tol, v->z - _tol};
    double _max[3] = {v->x + _tol, v->y + _tol, v->z + _tol};
    if(!_rtree->Search(_min, _max, rtree_callback, &out)) {
      _rtree->Insert(_min, _max, v);
    }
    else {
      Message::Warning(
        "Facet %lld (nodes %lld %lld %lld, barycenter %g %g %g) already "
        "exists with tolerance %g: facet %lld (nodes %lld %lld %lld)",
        v->NumFacet, v->Node1, v->Node2, v->Node3, v->x, v->y, v->z, _tol,
        out->NumFacet, out->Node1, out->Node2, out->Node3);
    }
  }
  struct FacetXYZ *find(struct FacetXYZ *n)
  {
    struct FacetXYZ *out;
    double _min[3] = {n->x - _tol, n->y - _tol, n->z - _tol};
    double _max[3] = {n->x + _tol, n->y + _tol, n->z + _tol};
    if(_rtree->Search(_min, _max, rtree_callback, &out)) { return out; }
    else {
      Message::Warning("Could not find facet corresponding to reference facet "
                       "%lld (nodes %lld %lld %lld, barycenter %g %g %g)",
                       n->NumFacet, n->Node1, n->Node2, n->Node3, n->x, n->y,
                       n->z);
      return 0;
    }
  }
};

// Sets Current.{x,y,z} to the barycenter of nodes, at their position in the mesh
static void Set_BarycenterOfNodes(int n, long long *nodes)
{
  double x[4], y[4], z[4];
  Geo_GetNodesCoordinates(n, nodes, x, y, z);
  Current.x = Current.y = Current.z = 0.;
  for(int i = 0; i < n; i++) {
    Current.x += x[i];
    Current.y += y[i];
    Current.z += z[i];
  }
  Current.x /= n;
  Current.y /= n;
  Current.z /= n;
}

void Generate_LinkNodes(List_T *ExtendedList_L, List_T *ExtendedSuppList_L,
                        struct Group *RegionRef_P, struct Group *SubRegionRef_P,
                        int Index_Filter, int Index_Function,
                        int Index_FunctionRef, int Index_Coef,
                        double ToleranceFactor, List_T *Couples_L)
{
  int Nbr_Entity, i, Nbr_EntityRef, Flag_Filter;
  struct TwoNumOneDouble TwoNumOneDouble;
  struct NodeXYZ NodeXYZ, NodeXYZRef;
  List_T *NodeXYZ_L, *NodeXYZRef_L;
  List_T *ExtendedListRef_L, *ExtendedSuppListRef_L;
  struct Value Value;

  // by default, ToleranceFactor is 1.e-8 (it can be changed with
  // "ToleranceFactor value;" in the Link constraint).
  double TOL = Current.GeoData->CharacteristicLength * ToleranceFactor;

  // We could also use the periodic node information right from the $Periodic
  // section in Gmsh meshes, when available

  // Establish the list of slave nodes, i.e., nodes in "Region" = ExtendedList_L
  // excluding those in "SubRegion" = ExtendedSuppList_L and accounting for a
  // possible user-defined Filter. "Function" is applied to the coordinates of
  // the node before storing it in the list.
  Nbr_Entity = List_Nbr(ExtendedList_L);
  NodeXYZ_L = List_Create(Nbr_Entity, 1, sizeof(struct NodeXYZ));
  for(i = 0; i < Nbr_Entity; i++) {
    List_Read(ExtendedList_L, i, &NodeXYZ.NumNode);
    if(!(ExtendedSuppList_L &&
         List_Search(ExtendedSuppList_L, &NodeXYZ.NumNode, fcmp_longlong))) {
      Geo_GetNodesCoordinates(1, &NodeXYZ.NumNode, &Current.x, &Current.y,
                              &Current.z);
      Get_ValueOfExpressionByIndex(Index_Function, NULL, 0., 0., 0., &Value);
      Current.x = Value.Val[0];
      Current.y = Value.Val[1];
      Current.z = Value.Val[2];
      if(Index_Filter < 0)
        Flag_Filter = 1;
      else {
        Get_ValueOfExpressionByIndex(Index_Filter, NULL, 0., 0., 0., &Value);
        Flag_Filter = (int)Value.Val[0];
      }

      if(Flag_Filter) {
        NodeXYZ.x = Current.x;
        NodeXYZ.y = Current.y;
        NodeXYZ.z = Current.z;
        List_Add(NodeXYZ_L, &NodeXYZ);
      }
    }
  }
  Nbr_Entity = List_Nbr(NodeXYZ_L);

  // Establish the list of reference (master) nodes, i.e., nodes in "RegionRef"
  // = RegionRef_P->InitialList excluding those in "SubRegionRef" =
  // SubRegionRef_P->InitialList and accounting for a possible user-defined
  // Filter. "FunctionRef" is applied to the coordinates of the node before
  // storing it in the list.
  Generate_ElementaryEntities(RegionRef_P->InitialList, &ExtendedListRef_L,
                              NODESOF);
  if(SubRegionRef_P)
    Generate_ElementaryEntities(SubRegionRef_P->InitialList,
                                &ExtendedSuppListRef_L, NODESOF);
  else
    ExtendedSuppListRef_L = NULL;

  Nbr_EntityRef = List_Nbr(ExtendedListRef_L);
  NodeXYZRef_L = List_Create(Nbr_EntityRef, 1, sizeof(struct NodeXYZ));
  for(i = 0; i < Nbr_EntityRef; i++) {
    List_Read(ExtendedListRef_L, i, &NodeXYZRef.NumNode);
    if(!(ExtendedSuppListRef_L &&
         List_Search(ExtendedSuppListRef_L, &NodeXYZRef.NumNode,
                     fcmp_longlong))) {
      Geo_GetNodesCoordinates(1, &NodeXYZRef.NumNode, &Current.x, &Current.y,
                              &Current.z);
      if(Index_FunctionRef >= 0) {
        Get_ValueOfExpressionByIndex(Index_FunctionRef, NULL, 0., 0., 0.,
                                     &Value);
        Current.x = Value.Val[0];
        Current.y = Value.Val[1];
        Current.z = Value.Val[2];
      }
      if(Index_Filter < 0)
        Flag_Filter = 1;
      else {
        Get_ValueOfExpressionByIndex(Index_Filter, NULL, 0., 0., 0., &Value);
        Flag_Filter = (int)Value.Val[0];
      }

      if(Flag_Filter) {
        NodeXYZRef.x = Current.x;
        NodeXYZRef.y = Current.y;
        NodeXYZRef.z = Current.z;
        List_Add(NodeXYZRef_L, &NodeXYZRef);
      }
    }
  }
  Nbr_EntityRef = List_Nbr(NodeXYZRef_L);

  // Master (ref) and slave nodes to be paired are now in NodeXYZRef_L and
  // NodeXYZ_L resp. Master nodes are listed with their actual position.  Slave
  // nodes are listed with their position after applying "Function", which maps
  // the coordinates of the slave nodes onto their periodic correspondant in the
  // master surface.  Due to the periodicity, 2 slave nodes can be mapped onto
  // the same location (depending on whether or not the "SubRegions" were given)
  // Fill the rtree with the master (ref) nodes. Filling with the slaves could
  // mean losing some when two are at the same location (and the search for DoFs
  // is performed on slaves)
  NodeXYZRTree rt(TOL);
  List_T *tmp = List_Create(List_Nbr(NodeXYZRef_L), 1, sizeof(struct NodeXYZ));
  List_Copy(NodeXYZRef_L, tmp);
  List_Reset(NodeXYZRef_L);
  for(int i = 0; i < List_Nbr(tmp); i++) {
    rt.insert((struct NodeXYZ *)List_Pointer(tmp, i));
  }
  for(int i = 0; i < List_Nbr(NodeXYZ_L); i++) {
    struct NodeXYZ *n = (struct NodeXYZ *)List_Pointer(NodeXYZ_L, i);
    struct NodeXYZ *ref = rt.find(n); // find matching master node
    if(ref) List_Add(NodeXYZRef_L, ref);
  }
  Nbr_EntityRef = List_Nbr(NodeXYZRef_L);
  List_Delete(tmp);

  if(Nbr_EntityRef != Nbr_Entity) {
    Message::Error(
      "Constraint Link: bad correspondance of number of Nodes (%d, %d)",
      Nbr_Entity, Nbr_EntityRef);
    return;
  }
  // The master node list NodeXYZRef_L has been reordered so that the ith node
  // in NodeXYZ_L is at the same location as the ith node in NodeXYZRef_L.  Two
  // slave nodes can be paired with the same master node.

  Message::Debug("==> List of link for nodes");

  for(i = 0; i < Nbr_Entity; i++) {
    List_Read(NodeXYZ_L, i, &NodeXYZ);
    List_Read(NodeXYZRef_L, i, &NodeXYZRef);

    if((fabs(NodeXYZ.x - NodeXYZRef.x) > TOL) ||
       (fabs(NodeXYZ.y - NodeXYZRef.y) > TOL) ||
       (fabs(NodeXYZ.z - NodeXYZRef.z) > TOL)) {
      Message::Error(
        "Constraint Link: bad correspondance of Nodes (%lld, %lld)"
        " (%e %e %e), TOL=%g",
        NodeXYZ.NumNode, NodeXYZRef.NumNode, fabs(NodeXYZ.x - NodeXYZRef.x),
        fabs(NodeXYZ.y - NodeXYZRef.y), fabs(NodeXYZ.z - NodeXYZRef.z), TOL);
      return;
    }

    TwoNumOneDouble.Num1 = NodeXYZ.NumNode;
    TwoNumOneDouble.Num2 = NodeXYZRef.NumNode;

    // Computes the coefficient of the link based on the user-defined "Coef"
    // function which determines whether the preimage of the coordinates of the
    // matched stator-slave pair by "Function" is in a positive or a negative
    // periodic copy of the master surface.
    Geo_GetNodesCoordinates(1, &NodeXYZRef.NumNode, &Current.x, &Current.y,
                            &Current.z);
    Get_ValueOfExpressionByIndex(Index_Coef, NULL, 0., 0., 0., &Value);
    TwoNumOneDouble.Double = Value.Val[0];
    if(Current.NbrHar == 1)
      TwoNumOneDouble.Double2 = 0.;
    else
      TwoNumOneDouble.Double2 = Value.Val[MAX_DIM]; // LinkCplx

    List_Add(Couples_L, &TwoNumOneDouble);

    Message::Debug("%lld %lld : coef %e %e", NodeXYZ.NumNode,
                   NodeXYZRef.NumNode, TwoNumOneDouble.Double,
                   TwoNumOneDouble.Double2);
  }

  List_Delete(NodeXYZ_L);
  List_Delete(NodeXYZRef_L);
  List_Delete(ExtendedListRef_L);
  List_Delete(ExtendedSuppListRef_L);
}

void Generate_LinkEdges(struct ConstraintInFS *Constraint_P,
                        struct Group *Group_P, struct Group *RegionRef_P,
                        struct Group *SubRegionRef_P, List_T *Couples_L)
{
  Message::Info("====> Begin Link Edge");

  // Fill ExtendedList_L with the barycenters of the edges of all elements in
  // Group_P->InitialList. Fill ExtendedSuppList_L with the barycenters of the
  // edges of all elements in Group_P->InitialSuppList.

  List_T *ExtendedList_L, *ExtendedSuppList_L;
  Generate_ElementaryEntities_EdgeXYZ(Group_P->InitialList, &ExtendedList_L);
  if(Group_P->InitialSuppList)
    Generate_ElementaryEntities_EdgeXYZ(Group_P->InitialSuppList,
                                        &ExtendedSuppList_L);
  else
    ExtendedSuppList_L = NULL;

  // Add slave edges in the list EdgeXYZ_L from ExtendedList_L excluding
  // possibly those in ExtendedSuppList_L.  No Filter for edges. The function
  // "Function" is applied to the edge barycenter coordinates before storing it
  // in the list.

  int Nbr_Entity = List_Nbr(ExtendedList_L);
  List_T *EdgeXYZ_L = List_Create(Nbr_Entity, 1, sizeof(struct EdgeXYZ));
  for(int i = 0; i < Nbr_Entity; i++) {
    struct EdgeXYZ EdgeXYZ;
    List_Read(ExtendedList_L, i, &EdgeXYZ);
    if(!(ExtendedSuppList_L &&
         List_Search(ExtendedSuppList_L, &EdgeXYZ.NumEdge, fcmp_longlong))) {
      Current.x = EdgeXYZ.x;
      Current.y = EdgeXYZ.y;
      Current.z = EdgeXYZ.z;
      struct Value Value;
      Get_ValueOfExpressionByIndex(
        Constraint_P->ConstraintPerRegion->Case.Link.FunctionIndex, NULL, 0.,
        0., 0., &Value);
      EdgeXYZ.x = Value.Val[0];
      EdgeXYZ.y = Value.Val[1];
      EdgeXYZ.z = Value.Val[2];
      List_Add(EdgeXYZ_L, &EdgeXYZ);
    }
  }
  Nbr_Entity = List_Nbr(EdgeXYZ_L);

  // Fill ExtendedListRef_L with the barycenters of the edges of all elements in
  // RegionRef_P->InitialList.  Fill ExtendedSuppListRef_L with the barycenters
  // of the edges of all elements in SubRegionRef_P->InitialList.

  List_T *ExtendedListRef_L, *ExtendedSuppListRef_L;
  Generate_ElementaryEntities_EdgeXYZ(RegionRef_P->InitialList,
                                      &ExtendedListRef_L);
  if(SubRegionRef_P)
    Generate_ElementaryEntities_EdgeXYZ(SubRegionRef_P->InitialList,
                                        &ExtendedSuppListRef_L);
  else
    ExtendedSuppListRef_L = NULL;

  // Add master (ref) edges in the list EdgeXYZRef_L from ExtendedListRef_L
  // excluding possibly those in ExtendedSuppListRef_L. The function
  // "FunctionRef" is applied to the edge barycenter coordinates before storing
  // it in the list.

  int Nbr_EntityRef = List_Nbr(ExtendedListRef_L);
  List_T *EdgeXYZRef_L = List_Create(Nbr_EntityRef, 1, sizeof(struct EdgeXYZ));
  for(int i = 0; i < Nbr_EntityRef; i++) {
    struct EdgeXYZ EdgeXYZRef;
    List_Read(ExtendedListRef_L, i, &EdgeXYZRef);
    if(!(ExtendedSuppListRef_L &&
         List_Search(ExtendedSuppListRef_L, &EdgeXYZRef.NumEdge,
                     fcmp_longlong))) {
      if(Constraint_P->ConstraintPerRegion->Case.Link.FunctionRefIndex >= 0) {
        Current.x = EdgeXYZRef.x;
        Current.y = EdgeXYZRef.y;
        Current.z = EdgeXYZRef.z;
        struct Value Value;
        Get_ValueOfExpressionByIndex(
          Constraint_P->ConstraintPerRegion->Case.Link.FunctionRefIndex, NULL,
          0., 0., 0., &Value);
        EdgeXYZRef.x = Value.Val[0];
        EdgeXYZRef.y = Value.Val[1];
        EdgeXYZRef.z = Value.Val[2];
      }
      List_Add(EdgeXYZRef_L, &EdgeXYZRef);
    }
  }
  Nbr_EntityRef = List_Nbr(EdgeXYZRef_L);

  // fill the rtree with the master (ref) edges
  double TOL = Current.GeoData->CharacteristicLength *
               Constraint_P->ConstraintPerRegion->Case.Link.ToleranceFactor;
  EdgeXYZRTree rt(TOL);
  List_T *tmp = List_Create(List_Nbr(EdgeXYZRef_L), 1, sizeof(struct EdgeXYZ));
  List_Copy(EdgeXYZRef_L, tmp);
  List_Reset(EdgeXYZRef_L);
  for(int i = 0; i < List_Nbr(tmp); i++) {
    rt.insert((struct EdgeXYZ *)List_Pointer(tmp, i));
  }
  for(int i = 0; i < List_Nbr(EdgeXYZ_L); i++) {
    struct EdgeXYZ *n = (struct EdgeXYZ *)List_Pointer(EdgeXYZ_L, i);
    struct EdgeXYZ *ref = rt.find(n);
    if(ref) List_Add(EdgeXYZRef_L, ref);
  }
  Nbr_EntityRef = List_Nbr(EdgeXYZRef_L);
  List_Delete(tmp);

  if(Nbr_EntityRef != Nbr_Entity) {
    Message::Error(
      "Constraint Link: bad correspondance of number of edges (%d, %d)",
      Nbr_Entity, Nbr_EntityRef);
    return;
  }

  for(int i = 0; i < Nbr_Entity; i++) {
    struct EdgeXYZ EdgeXYZ, EdgeXYZRef;
    List_Read(EdgeXYZ_L, i, &EdgeXYZ);
    List_Read(EdgeXYZRef_L, i, &EdgeXYZRef);

    Message::Debug(
      "Final : %d: edge %lld (nodes %lld %lld) / edge %lld (nodes %lld %lld)",
      i, EdgeXYZ.NumEdge, EdgeXYZ.Node1, EdgeXYZ.Node2, EdgeXYZRef.NumEdge,
      EdgeXYZRef.Node1, EdgeXYZRef.Node2);

    TwoNumOneDouble TwoNumOneDouble;
    TwoNumOneDouble.Num1 = EdgeXYZ.NumEdge;
    TwoNumOneDouble.Num2 = EdgeXYZRef.NumEdge;

    // Compute coefficient based on the barycenter of the master (ref) edge, at
    // its position in the mesh (before FunctionRef), as for the nodes
    long long nodes[2] = {EdgeXYZRef.Node1, EdgeXYZRef.Node2};
    Set_BarycenterOfNodes(2, nodes);
    struct Value Value;
    Get_ValueOfExpressionByIndex(
      Constraint_P->ConstraintPerRegion->Case.Link.CoefIndex, NULL, 0., 0., 0.,
      &Value);
    TwoNumOneDouble.Double = Value.Val[0];
    if(Current.NbrHar == 1)
      TwoNumOneDouble.Double2 = 0.;
    else
      TwoNumOneDouble.Double2 = Value.Val[MAX_DIM]; // LinkCplx

    // Set positive orientation for both edges
    if(EdgeXYZ.Node1 > EdgeXYZ.Node2) {
      long long tmp = EdgeXYZ.Node1;
      EdgeXYZ.Node1 = EdgeXYZ.Node2;
      EdgeXYZ.Node2 = tmp;
    }
    if(EdgeXYZRef.Node1 > EdgeXYZRef.Node2) {
      long long tmp = EdgeXYZRef.Node1;
      EdgeXYZRef.Node1 = EdgeXYZRef.Node2;
      EdgeXYZRef.Node2 = tmp;
    }
    if(!SameOrientation_EdgeXYZ(
         EdgeXYZ, EdgeXYZRef, TOL,
         Constraint_P->ConstraintPerRegion->Case.Link.FunctionIndex,
         Constraint_P->ConstraintPerRegion->Case.Link.FunctionRefIndex))
      TwoNumOneDouble.Num1 *= -1;

    List_Add(Couples_L, &TwoNumOneDouble);
  }

  List_Delete(EdgeXYZ_L);
  List_Delete(EdgeXYZRef_L);
  List_Delete(ExtendedList_L);
  List_Delete(ExtendedSuppList_L);
  List_Delete(ExtendedListRef_L);
  List_Delete(ExtendedSuppListRef_L);

  Message::Info("====> End Link Edge");
}

void Generate_LinkFacets(struct ConstraintInFS *Constraint_P,
                         struct Group *Group_P, struct Group *RegionRef_P,
                         struct Group *SubRegionRef_P, List_T *Couples_L)
{
  Message::Info("====> Begin Link Facet");

  // Fill ExtendedList_L with the barycenters of the faces of all elements in
  // Group_P->InitialList. Fill ExtendedSuppList_L with the barycenters of the
  // facets of all elements in Group_P->InitialSuppList.

  List_T *ExtendedList_L, *ExtendedSuppList_L;
  Generate_ElementaryEntities_FacetXYZ(Group_P->InitialList, &ExtendedList_L);
  if(Group_P->InitialSuppList)
    Generate_ElementaryEntities_FacetXYZ(Group_P->InitialSuppList,
                                         &ExtendedSuppList_L);
  else
    ExtendedSuppList_L = NULL;

  // Add slave facets in the list FacetXYZ_L from ExtendedList_L excluding
  // possibly those in ExtendedSuppList_L. No Filter for facets. The function
  // "Function" is applied to the facet barycenter coordinates before storing it
  // in the list.

  int Nbr_Entity = List_Nbr(ExtendedList_L);
  List_T *FacetXYZ_L = List_Create(Nbr_Entity, 1, sizeof(struct FacetXYZ));
  for(int i = 0; i < Nbr_Entity; i++) {
    struct FacetXYZ FacetXYZ;
    List_Read(ExtendedList_L, i, &FacetXYZ);
    if(!(ExtendedSuppList_L &&
         List_Search(ExtendedSuppList_L, &FacetXYZ.NumFacet, fcmp_longlong))) {
      Current.x = FacetXYZ.x;
      Current.y = FacetXYZ.y;
      Current.z = FacetXYZ.z;
      struct Value Value;
      Get_ValueOfExpressionByIndex(
        Constraint_P->ConstraintPerRegion->Case.Link.FunctionIndex, NULL, 0.,
        0., 0., &Value);
      FacetXYZ.x = Value.Val[0];
      FacetXYZ.y = Value.Val[1];
      FacetXYZ.z = Value.Val[2];
      List_Add(FacetXYZ_L, &FacetXYZ);
    }
  }
  Nbr_Entity = List_Nbr(FacetXYZ_L);

  // Fill ExtendedListRef_L with the barycenters of the facets of all elements
  // in RegionRef_P->InitialList.  Fill ExtendedSuppListRef_L with the
  // barycenters of the facets of all elements in SubRegionRef_P->InitialList.

  List_T *ExtendedListRef_L, *ExtendedSuppListRef_L;
  Generate_ElementaryEntities_FacetXYZ(RegionRef_P->InitialList,
                                       &ExtendedListRef_L);
  if(SubRegionRef_P)
    Generate_ElementaryEntities_FacetXYZ(SubRegionRef_P->InitialList,
                                         &ExtendedSuppListRef_L);
  else
    ExtendedSuppListRef_L = NULL;

  // Add master (ref) facets in the list FacetXYZRef_L from ExtendedListRef_L
  // excluding possibly those in ExtendedSuppListRef_L. The function
  // "FunctionRef" is applied to the facet barycenter coordinates before storing
  // it in the list.

  int Nbr_EntityRef = List_Nbr(ExtendedListRef_L);
  List_T *FacetXYZRef_L =
    List_Create(Nbr_EntityRef, 1, sizeof(struct FacetXYZ));
  for(int i = 0; i < Nbr_EntityRef; i++) {
    struct FacetXYZ FacetXYZRef;
    List_Read(ExtendedListRef_L, i, &FacetXYZRef);
    if(!(ExtendedSuppListRef_L &&
         List_Search(ExtendedSuppListRef_L, &FacetXYZRef.NumFacet,
                     fcmp_longlong))) {
      if(Constraint_P->ConstraintPerRegion->Case.Link.FunctionRefIndex >= 0) {
        Current.x = FacetXYZRef.x;
        Current.y = FacetXYZRef.y;
        Current.z = FacetXYZRef.z;
        struct Value Value;
        Get_ValueOfExpressionByIndex(
          Constraint_P->ConstraintPerRegion->Case.Link.FunctionRefIndex, NULL,
          0., 0., 0., &Value);
        FacetXYZRef.x = Value.Val[0];
        FacetXYZRef.y = Value.Val[1];
        FacetXYZRef.z = Value.Val[2];
      }
      List_Add(FacetXYZRef_L, &FacetXYZRef);
    }
  }
  Nbr_EntityRef = List_Nbr(FacetXYZRef_L);

  // fill the rtree with the master (ref) facets
  double TOL = Current.GeoData->CharacteristicLength *
               Constraint_P->ConstraintPerRegion->Case.Link.ToleranceFactor;
  FacetXYZRTree rt(TOL);
  List_T *tmp =
    List_Create(List_Nbr(FacetXYZRef_L), 1, sizeof(struct FacetXYZ));
  List_Copy(FacetXYZRef_L, tmp);
  List_Reset(FacetXYZRef_L);
  for(int i = 0; i < List_Nbr(tmp); i++) {
    rt.insert((struct FacetXYZ *)List_Pointer(tmp, i));
  }
  for(int i = 0; i < List_Nbr(FacetXYZ_L); i++) {
    struct FacetXYZ *n = (struct FacetXYZ *)List_Pointer(FacetXYZ_L, i);
    struct FacetXYZ *ref = rt.find(n);
    if(ref) List_Add(FacetXYZRef_L, ref);
  }
  Nbr_EntityRef = List_Nbr(FacetXYZRef_L);
  List_Delete(tmp);

  if(Nbr_EntityRef != Nbr_Entity) {
    Message::Error(
      "Constraint Link: bad correspondance of number of facets (%d, %d)",
      Nbr_Entity, Nbr_EntityRef);
    return;
  }

  for(int i = 0; i < Nbr_Entity; i++) {
    struct FacetXYZ FacetXYZ, FacetXYZRef;
    List_Read(FacetXYZ_L, i, &FacetXYZ);
    List_Read(FacetXYZRef_L, i, &FacetXYZRef);

    Message::Debug("Final : %d: facet %lld (nodes %lld %lld %lld %lld) / facet "
                   "%lld (nodes %lld %lld %lld %lld)",
                   i, FacetXYZ.NumFacet, FacetXYZ.Node1, FacetXYZ.Node2,
                   FacetXYZ.Node3, FacetXYZ.Node4, FacetXYZRef.NumFacet,
                   FacetXYZRef.Node1, FacetXYZRef.Node2, FacetXYZRef.Node3,
                   FacetXYZRef.Node4);

    TwoNumOneDouble TwoNumOneDouble;
    TwoNumOneDouble.Num1 = FacetXYZ.NumFacet;
    TwoNumOneDouble.Num2 = FacetXYZRef.NumFacet;

    // Compute coefficient based on the barycenter of the master (ref) facet, at
    // its position in the mesh (before FunctionRef), as for the nodes
    long long nodes[4] = {FacetXYZRef.Node1, FacetXYZRef.Node2,
                          FacetXYZRef.Node3, FacetXYZRef.Node4};
    Set_BarycenterOfNodes(FacetXYZRef.Node4 > 0 ? 4 : 3, nodes);
    struct Value Value;
    Get_ValueOfExpressionByIndex(
      Constraint_P->ConstraintPerRegion->Case.Link.CoefIndex, NULL, 0., 0., 0.,
      &Value);
    TwoNumOneDouble.Double = Value.Val[0];
    if(Current.NbrHar == 1)
      TwoNumOneDouble.Double2 = 0.;
    else
      TwoNumOneDouble.Double2 = Value.Val[MAX_DIM]; // LinkCplx

    // the fluxes through the two facets have opposite signs if their positive
    // orientations are not the same
    if(!SameOrientation_FacetXYZ(
         FacetXYZ, FacetXYZRef,
         Constraint_P->ConstraintPerRegion->Case.Link.FunctionIndex,
         Constraint_P->ConstraintPerRegion->Case.Link.FunctionRefIndex))
      TwoNumOneDouble.Num1 *= -1;

    List_Add(Couples_L, &TwoNumOneDouble);
  }

  List_Delete(FacetXYZ_L);
  List_Delete(FacetXYZRef_L);
  List_Delete(ExtendedList_L);
  List_Delete(ExtendedSuppList_L);
  List_Delete(ExtendedListRef_L);
  List_Delete(ExtendedSuppListRef_L);

  Message::Info("====> End Link Facet");
}

void Generate_LinkRegions(struct ConstraintInFS *Constraint_P, List_T *Region_L,
                          List_T *RegionRef_L, int Index_Coef,
                          List_T *Couples_L)
{
  struct TwoNumOneDouble TwoNumOneDouble;
  struct Value Value;

  if(List_Nbr(Region_L) > 1 || List_Nbr(RegionRef_L) > 1) {
    Message::Error("More than one region for link type constraint");
    return;
  }

  // (the lists hold the numbers of the regions)
  int Region, RegionRef;
  List_Read(Region_L, 0, &Region);
  List_Read(RegionRef_L, 0, &RegionRef);
  TwoNumOneDouble.Num1 = Region;
  TwoNumOneDouble.Num2 = RegionRef;

  Get_ValueOfExpressionByIndex(Index_Coef, NULL, 0., 0., 0., &Value);
  TwoNumOneDouble.Double = Value.Val[0];
  if(Current.NbrHar == 1)
    TwoNumOneDouble.Double2 = 0.;
  else
    TwoNumOneDouble.Double2 = Value.Val[MAX_DIM]; // LinkCplx

  List_Add(Couples_L, &TwoNumOneDouble);
}

// Generate_Link

// Keep track of the slave -> master nodes of the groups with a link of nodes,
// edges or facets: the basis functions of the edges and facets that depend on
// the order of the tags of their nodes (BF_Edge_3F, the Legendre functions)
// need them to be the same on an entity and on its periodic counterpart
static void Keep_PeriodicNodes(struct ConstraintInFS *Constraint_P,
                               struct Group *Group_P,
                               struct Group *RegionRef_P)
{
  List_T *ExtendedListNodes_L;
  Generate_ElementaryEntities(Group_P->InitialList, &ExtendedListNodes_L,
                              NODESOF);
  List_T *CouplesOfNodes_L = List_Create(List_Nbr(ExtendedListNodes_L), 1,
                                         sizeof(struct TwoNumOneDouble));
  Generate_LinkNodes(
    ExtendedListNodes_L, NULL, RegionRef_P, NULL,
    Constraint_P->ConstraintPerRegion->Case.Link.FilterIndex,
    Constraint_P->ConstraintPerRegion->Case.Link.FunctionIndex,
    Constraint_P->ConstraintPerRegion->Case.Link.FunctionRefIndex,
    Constraint_P->ConstraintPerRegion->Case.Link.CoefIndex,
    Constraint_P->ConstraintPerRegion->Case.Link.ToleranceFactor,
    CouplesOfNodes_L);
  // the link is identified by the first region of its slave group, which
  // does not depend on the type of the entities of the constraint nor on the
  // function space
  int link = Constraint_P->EntityIndex;
  if(List_Nbr(Group_P->InitialList)) List_Read(Group_P->InitialList, 0, &link);
  if(!Current.GeoData->PeriodicNodes)
    Current.GeoData->PeriodicNodes =
      new std::map<long long, std::pair<long long, int> >;
  for(int i = 0; i < List_Nbr(CouplesOfNodes_L); i++) {
    struct TwoNumOneDouble t;
    List_Read(CouplesOfNodes_L, i, &t);
    (*Current.GeoData->PeriodicNodes)[t.Num1] = std::make_pair(t.Num2, link);
    Message::Debug("Keeping track of periodic node slave %lld -> master %lld",
                   t.Num1, t.Num2);
  }
  List_Delete(CouplesOfNodes_L);
  List_Delete(ExtendedListNodes_L);
}

// The relations between the nodes and the slave edges of a link of edges, for
// the trees of edges (see Geo_TreeLinks). The couples of edges are generated as
// for the link itself, but without its SubRegion and with the coefficient at
// the barycenter of the master edge, which is not ambiguous at the boundary of
// a sector. A couple relates the nodes of its two edges: the first node of the
// slave edge (by number) to the first node of the master edge if they have the
// same orientation, to the second otherwise, and the same for the second node.
static void Keep_TreeLinks(struct ConstraintInFS *Constraint_P,
                           struct Group *Group_P, struct Group *RegionRef_P,
                           struct Geo_TreeLinks &links)
{
  struct Group *SubRegionRef_P =
    (Constraint_P->ConstraintPerRegion->Case.Link.SubRegionRefIndex >= 0) ?
      (struct Group *)List_Pointer(
        Problem_S.Group,
        Constraint_P->ConstraintPerRegion->Case.Link.SubRegionRefIndex) :
      NULL;
  List_T *Couples_L = List_Create(1000, 1000, sizeof(struct TwoNumOneDouble));
  Generate_LinkEdges(Constraint_P, Group_P, RegionRef_P, SubRegionRef_P,
                     Couples_L);

  // the nodes of the slave and master edges, by increasing number
  std::map<long long, std::pair<long long, long long> > nodes;
  List_T *Lists[2] = {Group_P->InitialList, RegionRef_P->InitialList};
  for(int k = 0; k < 2; k++) {
    List_T *EdgeXYZ_L;
    Generate_ElementaryEntities_EdgeXYZ(Lists[k], &EdgeXYZ_L);
    for(int i = 0; i < List_Nbr(EdgeXYZ_L); i++) {
      struct EdgeXYZ *e = (struct EdgeXYZ *)List_Pointer(EdgeXYZ_L, i);
      nodes[e->NumEdge] = std::make_pair(std::min(e->Node1, e->Node2),
                                         std::max(e->Node1, e->Node2));
    }
    List_Delete(EdgeXYZ_L);
  }

  for(int i = 0; i < List_Nbr(Couples_L); i++) {
    struct TwoNumOneDouble *t =
      (struct TwoNumOneDouble *)List_Pointer(Couples_L, i);
    auto s = nodes.find(llabs(t->Num1)), m = nodes.find(t->Num2);
    if(s == nodes.end() || m == nodes.end()) continue;
    links.slaveEdges.insert(llabs(t->Num1));
    std::pair<long long, long long> b = m->second;
    if(t->Num1 < 0) std::swap(b.first, b.second);
    std::pair<long long, long long> pairs[2] = {{s->second.first, b.first},
                                                {s->second.second, b.second}};
    for(auto &key : pairs) {
      auto it = links.relations.find(key);
      if(it != links.relations.end() && it->second != t->Double)
        Message::Warning(
          "Tree with links: node %lld linked to node %lld with the "
          "coefficients %g and %g",
          key.first, key.second, it->second, t->Double);
      links.relations[key] = t->Double;
    }
  }
  List_Delete(Couples_L);
}

// The periodic links of edges of a function space, for the trees of edges of
// the current mesh (see Geo_TreeLinks): done once per function space and mesh,
// when the space has a tree of edges (see Generate_PeriodicNodes), or for the
// trees built before the pre-processing or by AMS
void Generate_TreeLinks(struct FunctionSpace *FunctionSpace_P)
{
  if(!Current.GeoData->TreeLinks)
    Current.GeoData->TreeLinks = new struct Geo_TreeLinks;
  struct Geo_TreeLinks &links = *Current.GeoData->TreeLinks;
  int index = (int)(FunctionSpace_P - (struct FunctionSpace *)List_Pointer(
                                        Problem_S.FunctionSpace, 0));
  if(!links.spaces.insert(index).second) return;

  // as for the links, the expressions are evaluated without element
  struct Element *old = Current.Element;
  for(int i = 0; i < List_Nbr(FunctionSpace_P->Constraint); i++) {
    struct ConstraintInFS *Constraint_P =
      (struct ConstraintInFS *)List_Pointer(FunctionSpace_P->Constraint, i);
    if(!Constraint_P->ConstraintPerRegion ||
       (Constraint_P->ConstraintPerRegion->Type != CST_LINK &&
        Constraint_P->ConstraintPerRegion->Type != CST_LINKCPLX))
      continue;
    struct Group *Group_P =
      (struct Group *)List_Pointer(Problem_S.Group, Constraint_P->EntityIndex);
    if(Group_P->FunctionType != EDGESOF) continue;
    struct Group *RegionRef_P = (struct Group *)List_Pointer(
      Problem_S.Group,
      Constraint_P->ConstraintPerRegion->Case.Link.RegionRefIndex);
    Current.Element = 0;
    Keep_TreeLinks(Constraint_P, Group_P, RegionRef_P, links);
  }
  Current.Element = old;
}

// Generate the periodic nodes of all the links of nodes, edges and facets of
// a function space. The links themselves are only generated when the
// constraints are treated, in the pre-processing; the basis functions that
// depend on the periodic nodes need them whenever they are evaluated, also when
// the processing or the post-processing is run on its own.
static void Generate_PeriodicNodesOfSpace(struct FunctionSpace *FunctionSpace_P)
{
  if(FunctionSpace_P->PeriodicNodesGeoData == Current.GeoData) return;
  FunctionSpace_P->PeriodicNodesGeoData = Current.GeoData;

  // the links of edges, for a tree of edges of the space
  for(int i = 0; i < List_Nbr(FunctionSpace_P->Constraint); i++) {
    struct ConstraintInFS *Constraint_P =
      (struct ConstraintInFS *)List_Pointer(FunctionSpace_P->Constraint, i);
    if(((struct Group *)List_Pointer(Problem_S.Group, Constraint_P->EntityIndex))
         ->FunctionType == EDGESOFTREEIN) {
      Generate_TreeLinks(FunctionSpace_P);
      break;
    }
  }

  // as for the links, the expressions are evaluated without element
  struct Element *old = Current.Element;
  for(int i = 0; i < List_Nbr(FunctionSpace_P->Constraint); i++) {
    struct ConstraintInFS *Constraint_P =
      (struct ConstraintInFS *)List_Pointer(FunctionSpace_P->Constraint, i);
    if(!Constraint_P->ConstraintPerRegion ||
       (Constraint_P->ConstraintPerRegion->Type != CST_LINK &&
        Constraint_P->ConstraintPerRegion->Type != CST_LINKCPLX))
      continue;
    struct Group *Group_P =
      (struct Group *)List_Pointer(Problem_S.Group, Constraint_P->EntityIndex);
    if(Group_P->FunctionType != NODESOF && Group_P->FunctionType != EDGESOF &&
       Group_P->FunctionType != FACETSOF)
      continue;
    struct Group *RegionRef_P = (struct Group *)List_Pointer(
      Problem_S.Group,
      Constraint_P->ConstraintPerRegion->Case.Link.RegionRefIndex);
    Current.Element = 0;
    Keep_PeriodicNodes(Constraint_P, Group_P, RegionRef_P);
  }
  Current.Element = old;
}

// The periodic nodes belong to the mesh: they order the nodes in all the
// function spaces on it, also in those without links. With the periodic
// nodes of a function space, those of the other function spaces of the
// systems on the same mesh are thus generated as well. Otherwise the
// functions of a space without links would be oriented in one way until a
// space with links is first used, and in another way after that: e.g. in a
// post-processing run on its own that only uses the first space, whose
// solution was computed after a pre-processing that used them all. (During
// the pre-processing the function spaces of the systems are not all known
// yet: it goes through all of them before anything is evaluated.)
void Generate_PeriodicNodes(struct FunctionSpace *FunctionSpace_P)
{
  if(FunctionSpace_P->PeriodicNodesGeoData == Current.GeoData) return;
  Generate_PeriodicNodesOfSpace(FunctionSpace_P);
  if(Run.Status == STATUS_PRE || !Current.DofData_P0) return;
  for(int i = 0; i < Current.NbrSystem; i++) {
    struct DofData *DofData_P = Current.DofData_P0 + i;
    if((struct GeoData *)List_Pointer(Run.GeoData_L, DofData_P->GeoDataIndex) !=
       Current.GeoData)
      continue;
    for(int j = 0; j < List_Nbr(DofData_P->FunctionSpaceIndex); j++)
      Generate_PeriodicNodesOfSpace((struct FunctionSpace *)List_Pointer(
        Problem_S.FunctionSpace,
        *(int *)List_Pointer(DofData_P->FunctionSpaceIndex, j)));
  }
}

void Generate_Link(struct ConstraintInFS *Constraint_P, int Flag_New)
{
  struct ConstraintActive *Active;
  struct Group *Group_P, *RegionRef_P, *SubRegionRef_P;
  int Nbr_Entity;

  Message::Debug("C o n s t r a i n t   ( L i n k )");

  if(Flag_New)
    Constraint_P->Active.Active =
      (struct ConstraintActive *)Malloc(sizeof(struct ConstraintActive));

  Active = Constraint_P->Active.Active;
  Active->TimeStep = (int)Current.TimeStep;
  Active->SubTimeStep = Run.SubTimeStep;

  Group_P =
    (struct Group *)List_Pointer(Problem_S.Group, Constraint_P->EntityIndex);
  RegionRef_P = (struct Group *)List_Pointer(
    Problem_S.Group,
    Constraint_P->ConstraintPerRegion->Case.Link.RegionRefIndex);
  SubRegionRef_P =
    (Constraint_P->ConstraintPerRegion->Case.Link.SubRegionRefIndex >= 0) ?
      (struct Group *)List_Pointer(
        Problem_S.Group,
        Constraint_P->ConstraintPerRegion->Case.Link.SubRegionRefIndex) :
      NULL;

  if(Group_P->FunctionType == REGION) {
    Nbr_Entity = List_Nbr(Group_P->InitialList);
  }
  else {
    Nbr_Entity = List_Nbr(Group_P->ExtendedList);
  }

  if(Nbr_Entity) {
    if(Flag_New)
      Active->Case.Link.Couples =
        List_Create(Nbr_Entity, 1, sizeof(struct TwoNumOneDouble));
    else
      List_Reset(Active->Case.Link.Couples);
  }
  else {
    Active->Case.Link.Couples = NULL;
    return;
  }

  switch(Group_P->FunctionType) {
  case NODESOF:
    Generate_LinkNodes(
      Group_P->ExtendedList, Group_P->ExtendedSuppList, RegionRef_P,
      SubRegionRef_P, Constraint_P->ConstraintPerRegion->Case.Link.FilterIndex,
      Constraint_P->ConstraintPerRegion->Case.Link.FunctionIndex,
      Constraint_P->ConstraintPerRegion->Case.Link.FunctionRefIndex,
      Constraint_P->ConstraintPerRegion->Case.Link.CoefIndex,
      Constraint_P->ConstraintPerRegion->Case.Link.ToleranceFactor,
      Active->Case.Link.Couples);
    Keep_PeriodicNodes(Constraint_P, Group_P, RegionRef_P);
    break;
  case EDGESOF:
    Generate_LinkEdges(Constraint_P, Group_P, RegionRef_P, SubRegionRef_P,
                       Active->Case.Link.Couples);
    Keep_PeriodicNodes(Constraint_P, Group_P, RegionRef_P);
    break;
  case FACETSOF:
    Generate_LinkFacets(Constraint_P, Group_P, RegionRef_P, SubRegionRef_P,
                        Active->Case.Link.Couples);
    Keep_PeriodicNodes(Constraint_P, Group_P, RegionRef_P);
    break;
  case REGION:
    Generate_LinkRegions(Constraint_P, Group_P->InitialList,
                         RegionRef_P->InitialList,
                         Constraint_P->ConstraintPerRegion->Case.Link.CoefIndex,
                         Active->Case.Link.Couples);
    break;
  default:
    Message::Error("Bad function type for Constraint Link: %d",
                   Group_P->FunctionType);
    break;
  }
}
