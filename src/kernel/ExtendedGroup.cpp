// GetDP - Copyright (C) 1997-2027 P. Dular and C. Geuzaine, University of Liège
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include <stdlib.h>
#include <math.h>
#include <set>
#include <map>
#include <list>
#include <vector>
#include <algorithm>
#include <unordered_map>
#include <unordered_set>
#include "ProData.h"
#include "ProDefine.h"
#include "ExtendedGroup.h"
#include "GeoData.h"
#include "Get_Geometry.h"
#include "Message.h"
#include "DofData.h"
#include "GetDPConfig.h"
#include "Get_ConstraintOfElement.h"

#if defined(HAVE_MPI)
#include <mpi.h>
#endif

int fcmp_num2(const void *a, const void *b)
{
  const struct TwoNum *x = (const struct TwoNum *)a;
  const struct TwoNum *y = (const struct TwoNum *)b;
  if(x->Num1 != y->Num1) return (x->Num1 < y->Num1) ? -1 : 1;
  if(x->Num2 != y->Num2) return (x->Num2 < y->Num2) ? -1 : 1;
  return 0;
}

int fcmp_absnum2(const void *a, const void *b)
{
  const struct TwoNum *x = (const struct TwoNum *)a;
  const struct TwoNum *y = (const struct TwoNum *)b;
  if(llabs(x->Num1) != llabs(y->Num1))
    return (llabs(x->Num1) < llabs(y->Num1)) ? -1 : 1;
  if(llabs(x->Num2) != llabs(y->Num2))
    return (llabs(x->Num2) < llabs(y->Num2)) ? -1 : 1;
  return 0;
}

// Membership test in the sorted lists of integers of groups (List_Search),
// done for every Dof of every element when treating constraints: large lists
// get a bitmap, cached until the list changes or groups are (re)generated.
// The lists of regions hold int (IsIntInList), those of the entities of the
// mesh (nodes, edges, facets, elements) hold long long (IsNumInList).
struct EntityBitmap {
  const void *array = nullptr;
  int n = 0;
  long long min = 0;
  bool use = false; // false if the entity range is too sparse for a bitmap
  std::vector<bool> bits;
};
static std::unordered_map<const List_T *, EntityBitmap> EntityBitmaps;

// the bitmap of the last list tested: the same list is usually tested many
// times in a row
static const List_T *LastEntityList = nullptr;
static EntityBitmap *LastEntityBitmap = nullptr;

static void ClearEntityBitmaps()
{
  EntityBitmaps.clear();
  LastEntityBitmap = nullptr;
}

// (T is the type of the integers of the list, int or long long, and fcmp the
// function that compares them)
template <class T>
static bool IsInSortedList(List_T *List, T Entity,
                           int (*fcmp)(const void *a, const void *b))
{
  int n = List_Nbr(List);
  if(n < 64) return List_Search(List, &Entity, fcmp);
  // (without marking the list as unsorted: List_Search would sort it again)
  T *a = (T *)List_Pointer_NoChange(List, 0);
  if(List != LastEntityList || !LastEntityBitmap) {
    LastEntityList = List;
    LastEntityBitmap = &EntityBitmaps[List];
  }
  EntityBitmap &b = *LastEntityBitmap;
  if(b.array != (const void *)a || b.n != n) {
    b.array = a;
    b.n = n;
    T min = a[0], max = a[0];
    for(int i = 1; i < n; i++) {
      min = std::min(min, a[i]);
      max = std::max(max, a[i]);
    }
    b.min = min;
    b.use = ((double)max - (double)min < 64. * n + 1e6);
    b.bits.clear();
    if(b.use) {
      b.bits.assign((size_t)(max - min) + 1, false);
      for(int i = 0; i < n; i++) b.bits[a[i] - min] = true;
    }
  }
  if(!b.use) return List_Search(List, &Entity, fcmp);
  return Entity >= b.min && (size_t)(Entity - b.min) < b.bits.size() &&
         b.bits[Entity - b.min];
}

static bool IsIntInList(List_T *List, int Entity)
{ return IsInSortedList<int>(List, Entity, fcmp_int); }

static bool IsNumInList(List_T *List, long long Entity)
{ return IsInSortedList<long long>(List, Entity, fcmp_longlong); }

// Whether a group of elements can be a domain (the In of a term, a support).
// The list of ElementsOf[..., ConnectedTo ...] holds pairs for Trace (an
// element of the boundary and the index of the element connected to it), not
// elements: as a domain it was silently empty.
bool Check_IsElementsOfDomain(struct Group *Group_P)
{
  if(Group_P->FunctionType != ELEMENTSOF ||
     Group_P->SuppListType != SUPPLIST_CONNECTEDTO)
    return true;
  static MessageOnce once;
  if(once.first())
    Message::Error("Group '%s' (ElementsOf[..., ConnectedTo ...]) can only be "
                   "used as the argument of Trace, not as a domain",
                   Group_P->Name);
  return false;
}

int Check_IsEntityInExtendedGroup(struct Group *Group_P, long long Entity,
                                  int Flag)
{
  // (the entities of a group are those of the mesh for which it was first
  // used: they are not generated again for another one)
  if(Group_P->ExtendedGeoData && Group_P->ExtendedGeoData != Current.GeoData) {
    Message::Error("The entities of group '%s' are those of another mesh: a "
                   "function space or a group of entities used on several "
                   "meshes (NameOfMesh) needs a copy for each mesh",
                   Group_P->Name);
    return 0;
  }
  switch(Group_P->FunctionType) {
  case NODESOF:
  case EDGESOF:
  case FACETSOF:
  case VOLUMESOF:
    if((Group_P->InitialList && !Group_P->ExtendedList) ||
       (Group_P->InitialSuppList && !Group_P->ExtendedSuppList))
      Generate_ExtendedGroup(Group_P);
    // (with All as the main list every entity is in it, except for the edges
    // ConnectedTo, which are selected in the extended list)
    return (
      ((!Group_P->InitialList &&
        !(Group_P->FunctionType == EDGESOF &&
          Group_P->SuppListType == SUPPLIST_CONNECTEDTO)) ||
       (IsNumInList(Group_P->ExtendedList, Entity))) &&
      (!Group_P->InitialSuppList ||
       ((Group_P->SuppListType == SUPPLIST_CONNECTEDTO) ||
        // anything remaining in ExtendedSuppList is checked as an exclusion
        !IsNumInList(Group_P->ExtendedSuppList, Entity))));

  case ELEMENTSOF:
    if(!Check_IsElementsOfDomain(Group_P)) return 0;
  case EDGESOFTREEIN:
  case FACETSOFTREEIN:
    if(!Group_P->ExtendedList) Generate_ExtendedGroup(Group_P);
    return (IsNumInList(Group_P->ExtendedList, Entity));

  case GROUPSOFNODESOF:
  case GROUPSOFEDGESOF:
  case GROUPSOFFACETSOF:
  case REGION:
  case GROUPOFREGIONSOF:
  case GLOBAL:
    // (the entity is a region)
    return ((Flag) ? IsIntInList(Group_P->InitialList, (int)Entity) : 1);

  case GROUPSOFEDGESONNODESOF:
    // the entities are nodes; for a constraint (Flag), the nodes of the
    // regions of its group (in ExtendedSuppList2, which this type does not
    // otherwise use: its ExtendedList holds edges)
    if(Flag) {
      if(!Group_P->ExtendedSuppList2)
        Generate_ElementaryEntities(Group_P->InitialList,
                                    &Group_P->ExtendedSuppList2, NODESOF);
      if(!IsNumInList(Group_P->ExtendedSuppList2, Entity)) return 0;
    }
    if(!Group_P->InitialSuppList) return 1;
    if(!Group_P->ExtendedSuppList) Generate_ExtendedGroup(Group_P);
    return !IsNumInList(Group_P->ExtendedSuppList, Entity);

  default:
    Message::Error("Unknown function type for Group '%s'", Group_P->Name);
    return (-1);
  }
}

// Whether a function space of the problem has a link of edges (a periodic
// Link constraint on EdgesOf)
static bool Problem_HasLinkOfEdges()
{
  for(int i = 0; i < List_Nbr(Problem_S.FunctionSpace); i++) {
    struct FunctionSpace *FunctionSpace_P =
      (struct FunctionSpace *)List_Pointer(Problem_S.FunctionSpace, i);
    for(int j = 0; j < List_Nbr(FunctionSpace_P->Constraint); j++) {
      struct ConstraintInFS *Constraint_P =
        (struct ConstraintInFS *)List_Pointer(FunctionSpace_P->Constraint, j);
      if(!Constraint_P->ConstraintPerRegion ||
         (Constraint_P->ConstraintPerRegion->Type != CST_LINK &&
          Constraint_P->ConstraintPerRegion->Type != CST_LINKCPLX))
        continue;
      if(((struct Group *)List_Pointer(Problem_S.Group,
                                       Constraint_P->EntityIndex))
           ->FunctionType == EDGESOF)
        return true;
    }
  }
  return false;
}

// Whether a tree is built over the ranks when they only have a part of the mesh
// (Geo_GenerateEdgesOfTreeOverRanks): a tree of edges in regions, without a
// sliding surface, in a problem without links of edges. The other trees are
// built by the first rank, on the whole mesh (with the links of edges, see
// Geo_GenerateEdgesOfTree).
bool Group_IsTreeOverRanks(struct Group *Group_P)
{
  if(Group_P->FunctionType != EDGESOFTREEIN || Group_P->InitialSuppList2 ||
     Problem_HasLinkOfEdges())
    return false;
  if(Group_P->InitialListGroupIndex != -1) {
    struct Group *RegionGroup_P = (struct Group *)List_Pointer(
      Problem_S.Group, Group_P->InitialListGroupIndex);
    if(RegionGroup_P->Type == ELEMENTLIST) return false;
  }
  return true;
}

// A tree of edges or of facets spans the whole mesh: when the ranks only have a
// part of the mesh, they build it together, or the first rank, which then has
// the whole mesh, builds it and sends it to the others. This is done for all
// the trees of the problem before the pre-processing, since a group is
// otherwise only generated by the ranks that need it, when they need it.
void Generate_TreesOverRanks()
{
#if defined(HAVE_MPI)
  for(int i = 0; i < List_Nbr(Problem_S.Group); i++) {
    struct Group *Group_P = (struct Group *)List_Pointer(Problem_S.Group, i);
    if(Group_P->FunctionType != EDGESOFTREEIN &&
       Group_P->FunctionType != FACETSOFTREEIN)
      continue;
    if(Group_P->ExtendedList) continue;
    if(Group_IsTreeOverRanks(Group_P)) {
      Message::Info("  Generate ExtendedGroup '%s' (EdgesOfTreeIn) over the "
                    "ranks", Group_P->Name);
      Geo_GenerateEdgesOfTreeOverRanks(Group_P->InitialList,
                                       Group_P->InitialSuppList,
                                       &Group_P->ExtendedList);
      Geo_AddGroupForPRE(Group_P->Num, true);
      continue;
    }
    int n = 0;
    if(!Message::GetCommRank()) {
      // the links of edges, on the whole mesh
      for(int j = 0; j < List_Nbr(Problem_S.FunctionSpace); j++)
        Generate_TreeLinks(
          (struct FunctionSpace *)List_Pointer(Problem_S.FunctionSpace, j));
      Generate_ExtendedGroup(Group_P);
      n = List_Nbr(Group_P->ExtendedList);
    }
    MPI_Bcast(&n, 1, MPI_INT, 0, MPI_COMM_WORLD);
    std::vector<long long> entities(n + 1);
    if(!Message::GetCommRank())
      for(int k = 0; k < n; k++) List_Read(Group_P->ExtendedList, k, &entities[k]);
    MPI_Bcast(&entities[0], n, MPI_LONG_LONG, 0, MPI_COMM_WORLD);
    if(Message::GetCommRank()) {
      Group_P->ExtendedList = List_Create(n + 1, 1000, sizeof(long long));
      for(int k = 0; k < n; k++) List_Add(Group_P->ExtendedList, &entities[k]);
      Geo_AddGroupForPRE(Group_P->Num);
    }
  }
#endif
}

void Generate_ExtendedGroup(struct Group *Group_P)
{
  // with rank-local Dofs only the ranks having an element that needs it get
  // here
  MessageLocalCpu localCpu(Dof_UseLocalDofs());

  ClearEntityBitmaps();
  Group_P->ExtendedGeoData = Current.GeoData;

  Message::Info(
    "  Generate ExtendedGroup '%s' (%s, %s)", Group_P->Name,
    Get_StringForDefine(FunctionForGroup_Type, Group_P->FunctionType),
    Get_StringForDefine(FunctionForGroup_SuppList, Group_P->SuppListType));

  switch(Group_P->FunctionType) {
  case NODESOF:
  case EDGESOF:
  case FACETSOF:
  case VOLUMESOF:
  case GROUPOFREGIONSOF:
    if(Group_P->FunctionType == EDGESOF &&
       Group_P->SuppListType == SUPPLIST_CONNECTEDTO) {
      Generate_ElementaryEntities(Group_P->InitialSuppList,
                                  &Group_P->ExtendedSuppList, NODESOF);
      Generate_EdgesConnectedToNodesOf(Group_P->InitialList,
                                       Group_P->ExtendedSuppList,
                                       &Group_P->ExtendedList);
    }
    else {
      Generate_ElementaryEntities(Group_P->InitialList, &Group_P->ExtendedList,
                                  Group_P->FunctionType);
      Generate_ElementaryEntities(Group_P->InitialSuppList,
                                  &Group_P->ExtendedSuppList,
                                  Group_P->FunctionType);
      if(Group_P->SuppListType != SUPPLIST_NONE &&
         Group_P->SuppListType != SUPPLIST_NOT) {
        Message::Warning("Unhandled group modifier %d", Group_P->SuppListType);
      }
    }
    break;

  case GROUPSOFEDGESONNODESOF:
    Generate_ElementaryEntities(Group_P->InitialList, &Group_P->ExtendedList,
                                EDGESOF);
    Generate_ElementaryEntities(Group_P->InitialSuppList,
                                &Group_P->ExtendedSuppList, NODESOF);
    break;

  case GROUPSOFNODESOF:
    Generate_GroupsOfNodes(Group_P->InitialList, &Group_P->ExtendedList);
    break;

  case ELEMENTSOF:
    Generate_Elements(Group_P->InitialList, Group_P->SuppListType,
                      Group_P->InitialSuppList, Group_P->SuppListType2,
                      Group_P->InitialSuppList2, &Group_P->ExtendedList);
    break;

  case GROUPSOFEDGESOF:
    Generate_GroupsOfEdges(Group_P->InitialList, Group_P->SuppListType,
                           Group_P->InitialSuppList, &Group_P->ExtendedList);
    break;

  case GROUPSOFFACETSOF:
    Generate_GroupsOfFacets(Group_P->InitialList, &Group_P->ExtendedList);
    break;

  case EDGESOFTREEIN: {
    List_T *List0 = Group_P->InitialList;
    List_T *List1 = Group_P->InitialSuppList;
    List_T *List2 = Group_P->InitialSuppList2;
    bool isElementList0 = false;
    bool isElementList1 = false;
    bool isElementList2 = false;

    if(Group_P->InitialListGroupIndex != -1) {
      struct Group *RegionGroup_P = (struct Group *)List_Pointer(
        Problem_S.Group, Group_P->InitialListGroupIndex);
      if(RegionGroup_P->Type == ELEMENTLIST) {
        if(!RegionGroup_P->ExtendedList) Generate_ExtendedGroup(RegionGroup_P);
        isElementList0 = true;
        List0 = RegionGroup_P->ExtendedList;
      }
    } // similar operation could be done for List1 and List2 if need be

    Geo_GenerateEdgesOfTree(List0, isElementList0, List1, isElementList1, List2,
                            isElementList2, Group_P->SuppListType2,
                            &Group_P->ExtendedList);

    Geo_AddGroupForPRE(Group_P->Num);
  } break;

  case FACETSOFTREEIN:
    Geo_GenerateFacetsOfTree(Group_P->InitialList, Group_P->InitialSuppList,
                             Group_P->InitialSuppList2, &Group_P->ExtendedList);
    Geo_AddGroupForPRE(Group_P->Num);
    break;

  default:
    Message::Error("Unknown function type for Group '%s'", Group_P->Name);
    break;
  }

  switch(Group_P->FunctionType) {
  case GROUPSOFNODESOF:
  case GROUPSOFEDGESOF:
  case GROUPSOFFACETSOF:
    // create multimap for fast searches in the extended group, even when
    // multi-valued
    for(int i = 0; i < List_Nbr(Group_P->ExtendedList); i++) {
      TwoNum k;
      List_Read(Group_P->ExtendedList, i, &k);
      Group_P->ExtendedListForSearch.insert(std::make_pair(llabs(k.Num1), k));
    }
    break;
  }
}

// Whether a region is in the main list of a group: a NULL list is All (every
// region)
static bool IsRegionInInitialList(List_T *InitialList, int Region)
{
  return !InitialList || List_Search(InitialList, &Region, fcmp_int);
}

void Generate_ElementaryEntities(List_T *InitialList, List_T **ExtendedList,
                                 int Type_Entity)
{
  struct Geo_Element *GeoElement;
  int Nbr_Element, i_Element;
  int Nbr_Entity = 0, i_Entity;
  long long Num_Entity, *Num_Entities = NULL, Num_Volume = 0;

  if(InitialList != NULL) {
    std::vector<long long> Entities;

    Nbr_Element = Geo_GetNbrGeoElements();
    for(i_Element = 0; i_Element < Nbr_Element; i_Element++) {
      GeoElement = Geo_GetGeoElement(i_Element);

      if(List_Search(InitialList, &GeoElement->Region, fcmp_int)) {
        switch(Type_Entity) {
        case NODESOF:
          Nbr_Entity = GeoElement->NbrNodes;
          Num_Entities = GeoElement->NumNodes;
          break;
        case EDGESOF:
          if(GeoElement->NbrEdges == 0) Geo_CreateEdgesOfElement(GeoElement);
          Nbr_Entity = GeoElement->NbrEdges;
          Num_Entities = GeoElement->NumEdges;
          break;
        case FACETSOF:
          if(GeoElement->NbrEdges == 0) Geo_CreateEdgesOfElement(GeoElement);
          if(GeoElement->NbrFacets == 0) Geo_CreateFacetsOfElement(GeoElement);
          Nbr_Entity = GeoElement->NbrFacets;
          Num_Entities = GeoElement->NumFacets;
          break;
        case VOLUMESOF:
        case GROUPOFREGIONSOF:
          Nbr_Entity = 1;
          Num_Volume = GeoElement->Num;
          Num_Entities = &Num_Volume;
          break;
        }
        for(i_Entity = 0; i_Entity < Nbr_Entity; i_Entity++) {
          Num_Entity = llabs(Num_Entities[i_Entity]);
          Entities.push_back(Num_Entity);
        }
      }
    }

    std::sort(Entities.begin(), Entities.end());
    Entities.erase(std::unique(Entities.begin(), Entities.end()),
                   Entities.end());
    *ExtendedList =
      List_Create(std::max(1, (int)Entities.size()), 1, sizeof(long long));
    for(auto e : Entities) List_Add(*ExtendedList, &e);
  }
}

void Generate_GroupsOfNodes(List_T *InitialList, List_T **ExtendedList)
{
  Tree_T *Entity_Tr;
  struct Geo_Element *GeoElement;
  int Nbr_Element, i_Element, i_Entity;
  struct TwoNum Num_GroupOfNodes;

  Entity_Tr = Tree_Create(sizeof(struct TwoNum), fcmp_num2);

  Nbr_Element = Geo_GetNbrGeoElements();
  for(i_Element = 0; i_Element < Nbr_Element; i_Element++) {
    GeoElement = Geo_GetGeoElement(i_Element);

    if(List_Search(InitialList, &GeoElement->Region, fcmp_int)) {
      Num_GroupOfNodes.Num2 = GeoElement->Region;

      for(i_Entity = 0; i_Entity < GeoElement->NbrNodes; i_Entity++) {
        Num_GroupOfNodes.Num1 = GeoElement->NumNodes[i_Entity];

        if(!Tree_Search(Entity_Tr, &Num_GroupOfNodes)) {
          Tree_Add(Entity_Tr, &Num_GroupOfNodes);
        }
      }
    }
  }

  *ExtendedList = Tree2List(Entity_Tr);
  Tree_Delete(Entity_Tr);
}

void Generate_GroupsOfEdges(List_T *InitialList, int Type_SuppList,
                            List_T *InitialSuppList, List_T **ExtendedList)
{
  Tree_T *Entity_Tr;
  struct Geo_Element *GeoElement;
  int Nbr_Element, i_Element, i_Entity;
  long long Num_Element, Num_Node;
  const int *Num_Nodes;
  struct TwoNum Num_GroupOfEdges, *Key1_P, *Key2_P;
  List_T *ExtendedAuxList;
  struct Group *GroupForSupport_P;
  int MultiValuedGroup = 0;

  switch(Type_SuppList) {
  case SUPPLIST_INSUPPORT:
    Entity_Tr = Tree_Create(sizeof(struct TwoNum), fcmp_absnum2);
    if(List_Nbr(InitialList)) {
      Generate_GroupsOfNodes(InitialList, &ExtendedAuxList);

      // Warning: here, the Support is a list of elements!

      GroupForSupport_P = (struct Group *)List_Pointer(
        Problem_S.Group, *((int *)List_Pointer(InitialSuppList, 0)));
      if(!GroupForSupport_P->ExtendedList)
        Generate_ExtendedGroup(GroupForSupport_P);
      List_T *Elements = GroupForSupport_P->ExtendedList;

      // On a part of the mesh the elements on one side of a surface are those
      // of the partition of the rank. An element of the partition that is not
      // among them (e.g. in another region) can share an edge of the group
      // with elements of the other partitions only: the edges are thus taken
      // in the elements of the overlap too.
      bool overlap =
        Current.GeoData->IsPart &&
        GroupForSupport_P->FunctionType == ELEMENTSOF &&
        (GroupForSupport_P->SuppListType == SUPPLIST_ONPOSITIVESIDEOF ||
         GroupForSupport_P->SuppListType == SUPPLIST_ONNEGATIVESIDEOF);
      if(overlap)
        Generate_Elements(
          GroupForSupport_P->InitialList, GroupForSupport_P->SuppListType,
          GroupForSupport_P->InitialSuppList, GroupForSupport_P->SuppListType2,
          GroupForSupport_P->InitialSuppList2, &Elements, true);
      Nbr_Element = List_Nbr(Elements);

      for(i_Element = 0; i_Element < Nbr_Element; i_Element++) {
        List_Read(Elements, i_Element, &Num_Element);
        GeoElement = Geo_GetGeoElementOfNum(Num_Element);

        if(GeoElement->NbrEdges == 0) Geo_CreateEdgesOfElement(GeoElement);

        for(i_Entity = 0; i_Entity < GeoElement->NbrEdges; i_Entity++) {
          Num_Nodes = Geo_GetNodesOfEdgeInElement(GeoElement, i_Entity);
          Num_Node = GeoElement->NumNodes[abs(Num_Nodes[0]) - 1];
          Key1_P = (struct TwoNum *)List_PQuery(ExtendedAuxList, &Num_Node,
                                                fcmp_longlong);
          Num_Node = GeoElement->NumNodes[abs(Num_Nodes[1]) - 1];
          Key2_P = (struct TwoNum *)List_PQuery(ExtendedAuxList, &Num_Node,
                                                fcmp_longlong);

          if(Key1_P && (!Key2_P || (Key2_P->Num2 != Key1_P->Num2))) {
            Num_GroupOfEdges.Num1 = -GeoElement->NumEdges[i_Entity];
            Num_GroupOfEdges.Num2 = Key1_P->Num2;
            if(!Tree_Search(Entity_Tr, &Num_GroupOfEdges))
              Tree_Add(Entity_Tr, &Num_GroupOfEdges);
          }
          if(Key2_P && (!Key1_P || (Key1_P->Num2 != Key2_P->Num2))) {
            Num_GroupOfEdges.Num1 = GeoElement->NumEdges[i_Entity];
            Num_GroupOfEdges.Num2 = Key2_P->Num2;
            if(!Tree_Search(Entity_Tr, &Num_GroupOfEdges))
              Tree_Add(Entity_Tr, &Num_GroupOfEdges);
          }
        }
      }

      if(overlap) List_Delete(Elements);
      List_Delete(ExtendedAuxList);
    }
    *ExtendedList = Tree2List(Entity_Tr);
    Tree_Delete(Entity_Tr);
    break;

  case SUPPLIST_NONE:
  default:
    MultiValuedGroup = 1;
    *ExtendedList = List_Create(10, 10, sizeof(struct TwoNum));
    if(List_Nbr(InitialList)) {
      Generate_GroupsOfNodes(InitialList, &ExtendedAuxList);
      Nbr_Element = Geo_GetNbrGeoElements();
      for(i_Element = 0; i_Element < Nbr_Element; i_Element++) {
        GeoElement = Geo_GetGeoElement(i_Element);
        if(List_Search(InitialList, &GeoElement->Region, fcmp_int)) {
          // when generating edges of line elements, we assume that we want to
          // keep any multiple copy that might arise, with its sign; this is
          // required by the cohomology solver
          if(GeoElement->Type != LINE && GeoElement->Type != LINE_2)
            MultiValuedGroup = 0;
          if(GeoElement->NbrEdges == 0) Geo_CreateEdgesOfElement(GeoElement);
          for(i_Entity = 0; i_Entity < GeoElement->NbrEdges; i_Entity++) {
            Num_Nodes = Geo_GetNodesOfEdgeInElement(GeoElement, i_Entity);
            Num_Node = GeoElement->NumNodes[abs(Num_Nodes[0]) - 1];
            Key1_P = (struct TwoNum *)List_PQuery(ExtendedAuxList, &Num_Node,
                                                  fcmp_longlong);
            Num_Node = GeoElement->NumNodes[abs(Num_Nodes[1]) - 1];
            Key2_P = (struct TwoNum *)List_PQuery(ExtendedAuxList, &Num_Node,
                                                  fcmp_longlong);
            if(Key1_P && Key2_P) {
              Num_GroupOfEdges.Num1 = GeoElement->NumEdges[i_Entity];
              Num_GroupOfEdges.Num2 = GeoElement->Region;
              List_Add(*ExtendedList, &Num_GroupOfEdges);
            }
          }
        }
      }
      List_Delete(ExtendedAuxList);
    }
    // prune list if we are not in the "forced" multivalued case
    if(!MultiValuedGroup) {
      Entity_Tr = Tree_Create(sizeof(struct TwoNum), fcmp_absnum2);
      for(i_Entity = 0; i_Entity < List_Nbr(*ExtendedList); i_Entity++) {
        List_Read(*ExtendedList, i_Entity, &Num_GroupOfEdges);
        if(!Tree_Search(Entity_Tr, &Num_GroupOfEdges))
          Tree_Add(Entity_Tr, &Num_GroupOfEdges);
      }
      List_Delete(*ExtendedList);
      *ExtendedList = Tree2List(Entity_Tr);
      Tree_Delete(Entity_Tr);
    }
    break;
  }
}

void Generate_GroupsOfFacets(List_T *InitialList, List_T **ExtendedList)
{
  Tree_T *Entity_Tr;
  struct Geo_Element *GeoElement;
  int Nbr_Element, i_Element, i_Entity;
  long long Num_Node;
  const int *Num_Nodes;
  struct TwoNum Num_GroupOfFacets;
  List_T *ExtendedAuxList;

  int MultiValuedGroup = 1;

  *ExtendedList = List_Create(10, 10, sizeof(struct TwoNum));

  if(List_Nbr(InitialList)) {
    Generate_GroupsOfNodes(InitialList, &ExtendedAuxList);
    Nbr_Element = Geo_GetNbrGeoElements();
    for(i_Element = 0; i_Element < Nbr_Element; i_Element++) {
      GeoElement = Geo_GetGeoElement(i_Element);
      if(List_Search(InitialList, &GeoElement->Region, fcmp_int)) {
        // when generating facets of surface elements, we assume that we want to
        // keep any multiple copy that might arise, with its sign; this is
        // required by the cohomology solver
        if(GeoElement->Type != TRIANGLE && GeoElement->Type != TRIANGLE_2 &&
           GeoElement->Type != QUADRANGLE && GeoElement->Type != QUADRANGLE_2 &&
           GeoElement->Type != QUADRANGLE_2_8N)
          MultiValuedGroup = 0;
        if(GeoElement->NbrEdges == 0) Geo_CreateEdgesOfElement(GeoElement);
        if(GeoElement->NbrFacets == 0) Geo_CreateFacetsOfElement(GeoElement);
        for(i_Entity = 0; i_Entity < GeoElement->NbrFacets; i_Entity++) {
          Num_Nodes = Geo_GetNodesOfFacetInElement(GeoElement, i_Entity);
          bool found = true;
          int i = 0;
          while(Num_Nodes[i]) {
            Num_Node = GeoElement->NumNodes[abs(Num_Nodes[i]) - 1];
            if(!List_PQuery(ExtendedAuxList, &Num_Node, fcmp_longlong)) {
              found = false;
              break;
            }
            i++;
          }
          if(found) {
            Num_GroupOfFacets.Num1 = GeoElement->NumFacets[i_Entity];
            Num_GroupOfFacets.Num2 = GeoElement->Region;
            List_Add(*ExtendedList, &Num_GroupOfFacets);
          }
        }
      }
    }
    List_Delete(ExtendedAuxList);
  }

  // prune list if we are not in the "forced" multivalued case
  if(!MultiValuedGroup) {
    Entity_Tr = Tree_Create(sizeof(struct TwoNum), fcmp_absnum2);
    for(i_Entity = 0; i_Entity < List_Nbr(*ExtendedList); i_Entity++) {
      List_Read(*ExtendedList, i_Entity, &Num_GroupOfFacets);
      if(!Tree_Search(Entity_Tr, &Num_GroupOfFacets))
        Tree_Add(Entity_Tr, &Num_GroupOfFacets);
    }
    List_Delete(*ExtendedList);
    *ExtendedList = Tree2List(Entity_Tr);
    Tree_Delete(Entity_Tr);
  }
}

void Generate_EdgesConnectedToNodesOf(List_T *InitialList, List_T *NodeList,
                                      List_T **ExtendedList)
{
  Tree_T *Entity_Tr = Tree_Create(sizeof(long long), fcmp_longlong);
  int Nbr_Element = Geo_GetNbrGeoElements();
  for(int i_Element = 0; i_Element < Nbr_Element; i_Element++) {
    struct Geo_Element *Geo_Element = Geo_GetGeoElement(i_Element);
    if(IsRegionInInitialList(InitialList, Geo_Element->Region)) {
      if(Geo_Element->NbrEdges == 0) Geo_CreateEdgesOfElement(Geo_Element);
      for(int i_Entity = 0; i_Entity < Geo_Element->NbrEdges; i_Entity++) {
        const int *Num_Nodes =
          Geo_GetNodesOfEdgeInElement(Geo_Element, i_Entity);
        long long N1 = Geo_Element->NumNodes[abs(Num_Nodes[0]) - 1];
        long long N2 = Geo_Element->NumNodes[abs(Num_Nodes[1]) - 1];
        if(List_Search(NodeList, &N1, fcmp_abslonglong) ^
           List_Search(NodeList, &N2, fcmp_abslonglong)) {
          long long Num_Edge = llabs(Geo_Element->NumEdges[i_Entity]);
          if(!Tree_Search(Entity_Tr, &Num_Edge)) Tree_Add(Entity_Tr, &Num_Edge);
        }
      }
    }
  }
  *ExtendedList = Tree2List(Entity_Tr);
  Tree_Delete(Entity_Tr);
}

// Classes for ElementsOf[., OnPositiveSideOf]

class Bubble {
public:
  Bubble() {}
  Bubble(int num) : _num(num), _new_bubble_P(NULL) {}
  ~Bubble() {}

  int get_numBubble()
  {
    return (_new_bubble_P) ? _new_bubble_P->get_numBubble() : _num;
  }

  void set_newBubble(class Bubble *new_bubble_P)
  {
    if(_new_bubble_P && _new_bubble_P != new_bubble_P)
      _new_bubble_P->set_newBubble(new_bubble_P);
    _new_bubble_P = new_bubble_P;
  }

public:
  int _num;
  class Bubble *_new_bubble_P;
};

class EntityInBubble {
public:
  EntityInBubble() {}
  EntityInBubble(class Bubble *bubble_P_) : bubble_P(bubble_P_) {}
  ~EntityInBubble() {}

public:
  class Bubble *bubble_P;
};

typedef std::pair<int, EntityInBubble> K_EntityInBubble;

class ElementInBubble : public EntityInBubble {
public:
  ElementInBubble() {}
  ElementInBubble(class Bubble *bubble_P_, struct Geo_Element *geoElement_)
    : EntityInBubble(bubble_P_), geoElement(geoElement_)
  {
  }
  ~ElementInBubble() {}

public:
  struct Geo_Element *geoElement;
};

typedef std::pair<long long, ElementInBubble> K_ElementInBubble;

class EntityOnSur {
public:
  EntityOnSur() {}
  ~EntityOnSur() {}

public:
  double X[3], X_normal[3];
  // its vertices (those of its first order element), in order
  int NbrNodes;
  long long NumNodes[4];
};

template <class K, class T> class Map {
public:
  Map() {}
  ~Map() {}

  T *Find(K num)
  {
    typename std::map<K, T>::iterator it;
    if((it = _ts.find(num)) != _ts.end())
      return &it->second;
    else
      return NULL;
  }

  inline T &operator[](K i) { return _ts[i]; }
  inline std::map<K, T> &get() { return _ts; }

public:
  std::map<K, T> _ts;
};

class GenEle {
public:
  GenEle() {}
  ~GenEle() {}

public:
  List_T *_elements_L;
};

class GenEle_OnPositiveSideOf : public GenEle {
public:
  GenEle_OnPositiveSideOf(int side = 1, bool withOverlap = false)
    : _withOverlap(withOverlap), _side(side), _type_Dimension_Sur(-1),
      _nb_bubble(0)
  {
    _bubble_perNum_P[0] = add_bubble(); // bubble #1
    _bubble_perNum_P[1] = add_bubble(); // bubble #2
  }
  ~GenEle_OnPositiveSideOf() {}

  List_T *gen_ExtendedList(List_T *InitialList, int Type_SuppList,
                           List_T *InitialSuppList, int Type_SuppList2,
                           List_T *InitialSuppList2);

private:
  class Bubble *add_bubble()
  {
    _bubbles.push_front(Bubble(++_nb_bubble));
    return &(*_bubbles.begin());
  }

  void get_Entities(struct Geo_Element *geoElement, int level_operator_d,
                    int *nbr_Entity, long long **num_Entities);

  void add_FacetsOnSur(struct Geo_Element *geoElement);
  void add_EdgesAndNodesOnSurBorder(struct Geo_Element *geoElement);
  void add_EdgesOfStartingOn(struct Geo_Element *geoElement);

  void add_Facets(struct Geo_Element *geoElement, int nb_nodesOnSur,
                  K_ElementInBubble *k_elementInBubble_exist_P);

  void treat_ElementsOnBorder();

  List_T *select_ElementsInBubbleNum();

  bool is_Complete(struct Geo_Element *geoElement, int i_Entity);
  bool is_Kept(struct Geo_Element *geoElement);

  int get_SideOfSurAtNodes(struct Geo_Element *geoElement);

private:
  // On a part of the mesh (in parallel, see GeoData::IsPart), the nodes of the
  // elements of the partition of the rank
  bool _isPart;
  std::unordered_set<long long> _partitionNodes;
  // whether the elements of the overlap that touch the surface at a node of
  // the partition are kept too (see is_Kept)
  bool _withOverlap;

  int _side, _type_Dimension_Sur;
  int _type_SuppList2, _flag_SuppList2_Type_Not, _flag_selectBubbleLater;
  class Map<long long, EntityOnSur> _facetsOnSur;
  // The facets on the reference surface around each of its nodes
  std::unordered_map<long long, std::vector<long long> > _facetsOnSurAroundNode;
  std::set<long long> _entitiesOnSurBorder[2];
  std::set<long long> _entitiesOnStartingOn;

  std::list<Bubble> _bubbles;

  std::list<K_ElementInBubble> _elementsInBubbles;
  class Map<long long, EntityInBubble> _facetsInBubbles;

  int _nb_bubble;
  class Bubble *_bubble_perNum_P[2];
};

List_T *GenEle_OnPositiveSideOf::gen_ExtendedList(List_T *InitialList,
                                                  int Type_SuppList,
                                                  List_T *InitialSuppList,
                                                  int Type_SuppList2,
                                                  List_T *InitialSuppList2)
{
  int nb_Element, i_Element, nb_Node, i_Node;
  struct Geo_Element *geoElement;

  nb_Element = Geo_GetNbrGeoElements();

  _isPart = Current.GeoData->IsPart;
  for(i_Element = 0; i_Element < nb_Element && _isPart; i_Element++) {
    geoElement = Geo_GetGeoElement(i_Element);
    if(Dof_IsPartitionOfThisRank(geoElement->Partition))
      for(i_Node = 0; i_Node < geoElement->NbrNodes; i_Node++)
        _partitionNodes.insert(geoElement->NumNodes[i_Node]);
  }

  if(List_Nbr(InitialSuppList)) {
    // Create Facets (Edges/Nodes; depending on dimension) of InitialSuppList

    int type_Dimension;
    _type_SuppList2 = Type_SuppList2;
    _flag_SuppList2_Type_Not =
      (Type_SuppList2 == SUPPLIST_NOT && InitialSuppList2);
    _flag_selectBubbleLater = (_type_SuppList2 == SUPPLIST_STARTINGON);

    for(i_Element = 0; i_Element < nb_Element; i_Element++) {
      geoElement = Geo_GetGeoElement(i_Element);
      if(List_Search(InitialSuppList, &geoElement->Region, fcmp_int)) {
        // Get dimension of element
        Get_JacobianFunction(JACOBIAN_VOL, geoElement->Type, &type_Dimension);
        if(type_Dimension > DIM_2D)
          Message::Error("Bad dimension (%d>2) for 'OnPositiveSideOf'",
                         type_Dimension);
        if(_type_Dimension_Sur == -1)
          _type_Dimension_Sur = type_Dimension;
        else if(_type_Dimension_Sur != type_Dimension)
          Message::Error("Dimension %d in 'OnPositiveSideOf' incompatible with "
                         "required dim. %d",
                         type_Dimension, _type_Dimension_Sur);
        add_FacetsOnSur(geoElement);
      }
      else if(_flag_SuppList2_Type_Not &&
              List_Search(InitialSuppList2, &geoElement->Region, fcmp_int)) {
        Get_JacobianFunction(JACOBIAN_VOL, geoElement->Type, &type_Dimension);
        if(type_Dimension > DIM_1D)
          Message::Error("Bad dimension (%d>1) for 'Not' (border)",
                         type_Dimension);
        if(_type_Dimension_Sur == -1)
          _type_Dimension_Sur = type_Dimension + 1;
        else if(_type_Dimension_Sur != type_Dimension + 1)
          Message::Error(
            "Dimension %d in 'Not' border incompatible with required dim. %d",
            type_Dimension, _type_Dimension_Sur - 1);
        add_EdgesAndNodesOnSurBorder(geoElement);
      }
      else if(_type_SuppList2 == SUPPLIST_STARTINGON &&
              List_Search(InitialSuppList2, &geoElement->Region, fcmp_int)) {
        Get_JacobianFunction(JACOBIAN_VOL, geoElement->Type, &type_Dimension);
        if(type_Dimension != DIM_1D)
          Message::Error(
            "Bad dimension (%d, 1 needed) for 'StartingOn' (border)",
            type_Dimension);
        add_EdgesOfStartingOn(geoElement);
      }
    }

    // Search for Elements in contact with Nodes of InitialSuppList and place
    // them with their Facets (Edges/Nodes; depending of dimension) in a Bubble

    List_T *ExtendedSuppList;
    Generate_GroupsOfNodes(InitialSuppList, &ExtendedSuppList);

    int nb_nodesOnSur;

    for(i_Element = 0; i_Element < nb_Element; i_Element++) {
      geoElement = Geo_GetGeoElement(i_Element);

      if(IsRegionInInitialList(InitialList, geoElement->Region)) {
        nb_Node = geoElement->NbrNodes;
        nb_nodesOnSur = 0;
        for(i_Node = 0; i_Node < nb_Node; i_Node++)
          if(List_Search(ExtendedSuppList, &(geoElement->NumNodes[i_Node]),
                         fcmp_longlong)) {
            // At least one node of element is on surface Supp => element
            // selected
            //   Put the selected element in a sub-bubble
            //   (at the end, 2 sub-bubbles will exist, one on each side)
            //   Mark element with new bubble._num
            //     for each face (edge) of element: mark with new bubble._num
            //     if facet (edge) already in list, change num of bubble via
            //     bubble._new_bubble_P
            if(++nb_nodesOnSur > 1) break;
          }

        if(nb_nodesOnSur) add_Facets(geoElement, nb_nodesOnSur, NULL);
      }
    }

    // Useless (never done up to now)
    if(!_flag_SuppList2_Type_Not) treat_ElementsOnBorder();

    List_Delete(ExtendedSuppList);

    // Keep selected elements from a given bubble (OnPositiveSideOf)
    return select_ElementsInBubbleNum();
  }
  else {
    return List_Create(1, 1, sizeof(long long));
  }
}

void GenEle_OnPositiveSideOf::get_Entities(struct Geo_Element *geoElement,
                                           int level_operator_d,
                                           int *nbr_Entity,
                                           long long **num_Entities)
{
  if(_type_Dimension_Sur - level_operator_d == DIM_0D) {
    *nbr_Entity = geoElement->NbrNodes;
    *num_Entities = geoElement->NumNodes;
  }
  else {
    if(geoElement->NbrEdges == 0) Geo_CreateEdgesOfElement(geoElement);
    if(_type_Dimension_Sur - level_operator_d == DIM_1D) {
      *nbr_Entity = geoElement->NbrEdges;
      *num_Entities = geoElement->NumEdges;
    }
    else if(_type_Dimension_Sur - level_operator_d == DIM_2D) {
      if(geoElement->NbrFacets == 0) Geo_CreateFacetsOfElement(geoElement);
      *nbr_Entity = geoElement->NbrFacets;
      *num_Entities = geoElement->NumFacets;
    }
    else {
      *nbr_Entity = 0;
    }
  }
}

void GenEle_OnPositiveSideOf::add_FacetsOnSur(struct Geo_Element *geoElement)
{
  int nbr_Entity, i_Entity;
  long long *num_Entities, num_Entity;
  int i;

  class EntityOnSur entityOnSur;
  double x[NBR_MAX_NODES_IN_ELEMENT];
  double y[NBR_MAX_NODES_IN_ELEMENT];
  double z[NBR_MAX_NODES_IN_ELEMENT];
  double X, Y, Z;

  get_Entities(geoElement, 0, &nbr_Entity, &num_Entities);

  // Facet (or Edge/Node) on reference surface (in general: nbr_Entity = 1)

  for(i_Entity = 0; i_Entity < nbr_Entity; i_Entity++) {
    num_Entity = llabs(num_Entities[i_Entity]);
    if(!_facetsOnSur.Find(num_Entity)) {
      Geo_GetNodesCoordinates(geoElement->NbrNodes, geoElement->NumNodes, x, y,
                              z);
      X = 0.;
      Y = 0.;
      Z = 0.;
      for(i = 0; i < geoElement->NbrNodes; i++) {
        X += x[i];
        Y += y[i];
        Z += z[i];
      }
      X /= geoElement->NbrNodes;
      Y /= geoElement->NbrNodes;
      Z /= geoElement->NbrNodes;

      entityOnSur.X[0] = X;
      entityOnSur.X[1] = Y;
      entityOnSur.X[2] = Z;
      if(geoElement->Type == POINT_ELEMENT) {
        // FIXME: hack so that we can use OnPositiveSide of for line elements
        // connected to points, in 3D models. Assumes that the lines are not in
        // the z=0 plane.
        entityOnSur.X_normal[0] = 0;
        entityOnSur.X_normal[1] = 0;
        entityOnSur.X_normal[2] = 1;
      }
      else {
        Geo_CreateNormal(geoElement->Type, x, y, z, entityOnSur.X_normal);
      }
      switch(Geo_GetFirstOrderElementType(geoElement->Type)) {
      case LINE: entityOnSur.NbrNodes = 2; break;
      case TRIANGLE: entityOnSur.NbrNodes = 3; break;
      case QUADRANGLE: entityOnSur.NbrNodes = 4; break;
      default: entityOnSur.NbrNodes = 1; break;
      }
      for(i = 0; i < entityOnSur.NbrNodes; i++)
        entityOnSur.NumNodes[i] = geoElement->NumNodes[i];
      _facetsOnSur[num_Entity] = entityOnSur;
      for(i = 0; i < entityOnSur.NbrNodes; i++)
        _facetsOnSurAroundNode[geoElement->NumNodes[i]].push_back(num_Entity);
    }
  }
}

// The side of the reference surface (1: positive, 2: negative; 0 if unknown)
// of an element that only touches it by nodes (or edges, in 3D): the side of
// the point of the surface that is the closest to the barycenter of the
// element, among the facets around these nodes. Around a node the facets are
// taken as the cones that they span from it: the closest point is inside a
// facet, on one of the edges from the node, or the node itself, and the side
// is given by the normal of the facet, by the sum of the normals of the two
// facets of the edge, or by the sum of the normals of all the facets around
// the node, weighted by their angles at the node (which gives the right side
// whatever the shape of the surface around the node, whereas the normal of
// one facet does not: next to a corner, an element in front of the surface
// can be behind the plane of the facet whose center is the closest).
int GenEle_OnPositiveSideOf::get_SideOfSurAtNodes(
  struct Geo_Element *geoElement)
{
  double x[NBR_MAX_NODES_IN_ELEMENT];
  double y[NBR_MAX_NODES_IN_ELEMENT];
  double z[NBR_MAX_NODES_IN_ELEMENT];
  Geo_GetNodesCoordinates(geoElement->NbrNodes, geoElement->NumNodes, x, y, z);
  double P[3] = {0., 0., 0.};
  for(int i = 0; i < geoElement->NbrNodes; i++) {
    P[0] += x[i];
    P[1] += y[i];
    P[2] += z[i];
  }
  for(int c = 0; c < 3; c++) P[c] /= geoElement->NbrNodes;

  auto cross = [](const double a[3], const double b[3], double c[3]) {
    c[0] = a[1] * b[2] - a[2] * b[1];
    c[1] = a[2] * b[0] - a[0] * b[2];
    c[2] = a[0] * b[1] - a[1] * b[0];
  };

  struct Ray { // an edge of the surface from the node, with its normal
    long long Node;
    double e[3], N[3];
  };
  std::vector<Ray> rays;

  int side = 0;
  double dmin = 1.e200;
  auto candidate = [&](double d, const double v[3], const double N[3]) {
    if(d >= dmin) return;
    dmin = d;
    side = (v[0] * N[0] + v[1] * N[1] + v[2] * N[2] > 0.) ? 1 : 2;
  };

  for(int i = 0; i < geoElement->NbrNodes; i++) {
    auto it = _facetsOnSurAroundNode.find(geoElement->NumNodes[i]);
    if(it == _facetsOnSurAroundNode.end()) continue;
    const long long node = geoElement->NumNodes[i];
    const double v[3] = {P[0] - x[i], P[1] - y[i], P[2] - z[i]};
    const double v2 = v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
    double Nnode[3] = {0., 0., 0.};
    rays.clear();

    for(long long num : it->second) {
      class EntityOnSur *F = _facetsOnSur.Find(num);
      const double *N = F->X_normal;
      // the unit vectors of the (one or two) edges of the facet from the node
      double e[2][3];
      long long other[2];
      int nbrEdges = 0;
      for(int k = 0; k < F->NbrNodes; k++) {
        if(F->NumNodes[k] != node) continue;
        if(F->NbrNodes == 2)
          other[nbrEdges++] = F->NumNodes[1 - k];
        else if(F->NbrNodes > 2) {
          other[nbrEdges++] = F->NumNodes[(k + F->NbrNodes - 1) % F->NbrNodes];
          other[nbrEdges++] = F->NumNodes[(k + 1) % F->NbrNodes];
        }
      }
      for(int k = 0; k < nbrEdges; k++) {
        double xo, yo, zo;
        Geo_GetNodesCoordinates(1, &other[k], &xo, &yo, &zo);
        e[k][0] = xo - x[i];
        e[k][1] = yo - y[i];
        e[k][2] = zo - z[i];
        const double norm =
          sqrt(e[k][0] * e[k][0] + e[k][1] * e[k][1] + e[k][2] * e[k][2]);
        for(int c = 0; c < 3; c++) e[k][c] /= norm;
      }

      // the angle of the facet at the node
      double angle = 1.;
      if(nbrEdges == 2) {
        double cosine =
          e[0][0] * e[1][0] + e[0][1] * e[1][1] + e[0][2] * e[1][2];
        angle = acos(std::max(-1., std::min(1., cosine)));
      }
      for(int c = 0; c < 3; c++) Nnode[c] += angle * N[c];

      // the edges
      for(int k = 0; k < nbrEdges; k++) {
        auto r = std::find_if(rays.begin(), rays.end(), [&](const Ray &ray) {
          return ray.Node == other[k];
        });
        if(r == rays.end()) {
          rays.push_back({other[k],
                          {e[k][0], e[k][1], e[k][2]},
                          {N[0], N[1], N[2]}});
        }
        else {
          for(int c = 0; c < 3; c++) r->N[c] += N[c];
        }
      }

      // the inside of the facet
      if(nbrEdges == 2) {
        const double vN = v[0] * N[0] + v[1] * N[1] + v[2] * N[2];
        const double w[3] = {v[0] - vN * N[0], v[1] - vN * N[1],
                             v[2] - vN * N[2]};
        // (w is between the two edges if it is on the same side of each as
        // the other one)
        double n[3], c0[3], c1[3];
        cross(e[0], e[1], n);
        cross(e[0], w, c0);
        cross(w, e[1], c1);
        if(c0[0] * n[0] + c0[1] * n[1] + c0[2] * n[2] > 0. &&
           c1[0] * n[0] + c1[1] * n[1] + c1[2] * n[2] > 0.)
          candidate(vN * vN, v, N);
      }
    }

    for(auto &r : rays) {
      const double t = v[0] * r.e[0] + v[1] * r.e[1] + v[2] * r.e[2];
      if(t > 0.) candidate(v2 - t * t, v, r.N);
    }
    candidate(v2, v, Nnode);
  }
  return side;
}

void GenEle_OnPositiveSideOf::add_EdgesAndNodesOnSurBorder(
  struct Geo_Element *geoElement)
{
  int nbr_Entity[2], i_Entity;
  long long *num_Entities[2], num_Entity;

  get_Entities(geoElement, 1, &nbr_Entity[0], &num_Entities[0]);
  get_Entities(geoElement, 2, &nbr_Entity[1], &num_Entities[1]);

  // Edge (or Node) on border (in general: nbr_Entity[0] = 1)
  for(i_Entity = 0; i_Entity < nbr_Entity[0]; i_Entity++) {
    num_Entity = llabs(num_Entities[0][i_Entity]);
    _entitiesOnSurBorder[0].insert(num_Entity);
  }
  // Nodes
  if(_type_Dimension_Sur == DIM_2D) {
    for(i_Entity = 0; i_Entity < nbr_Entity[1]; i_Entity++) {
      num_Entity = llabs(num_Entities[1][i_Entity]);
      _entitiesOnSurBorder[1].insert(num_Entity);
    }
  }
}

void GenEle_OnPositiveSideOf::add_EdgesOfStartingOn(
  struct Geo_Element *geoElement)
{
  int i_Entity;
  long long num_Entity;

  // Edge on StartingOn (in general: nbr_Entity = 1)
  if(geoElement->NbrEdges == 0) Geo_CreateEdgesOfElement(geoElement);
  for(i_Entity = 0; i_Entity < geoElement->NbrEdges; i_Entity++) {
    num_Entity = llabs(geoElement->NumEdges[i_Entity]);
    _entitiesOnStartingOn.insert(num_Entity);
  }
}

void GenEle_OnPositiveSideOf::add_Facets(
  struct Geo_Element *geoElement, int nb_nodesOnSur,
  K_ElementInBubble *k_elementInBubble_exist_P)
{
  int nbr_Entity[3], i_Entity[3];
  long long *num_Entities[3], num_Entity[3];
  int sideOfSur_perEntity[NBR_MAX_ENTITIES_IN_ELEMENT];

  class Bubble *bubble_P;
  K_ElementInBubble *k_elementInBubble_P;

  get_Entities(geoElement, 0, &nbr_Entity[0], &num_Entities[0]);

  if(!k_elementInBubble_exist_P) {
    // New element
    bubble_P = add_bubble();

    _elementsInBubbles.push_front(K_ElementInBubble(
      geoElement->Num, ElementInBubble(bubble_P, geoElement)));
    k_elementInBubble_P = &(*_elementsInBubbles.begin());

    get_Entities(geoElement, 1, &nbr_Entity[1], &num_Entities[1]);
    get_Entities(geoElement, 2, &nbr_Entity[2], &num_Entities[2]);
  }
  else {
    // The element already exists (in its initial bubble)
    bubble_P =
      (k_elementInBubble_P = k_elementInBubble_exist_P)->second.bubble_P;
  }

  int flag_onSur = 0, flag_OnBorder = 0, sideOfSur_closest = 0, i;

  // For a newly added element: study its position wrt reference surface
  if(!_flag_selectBubbleLater && !k_elementInBubble_exist_P) {
    class EntityOnSur *entityOnSur_P;
    int flag_X_vol = 0;
    double x[NBR_MAX_NODES_IN_ELEMENT];
    double y[NBR_MAX_NODES_IN_ELEMENT];
    double z[NBR_MAX_NODES_IN_ELEMENT];
    double X = 0., Y = 0., Z = 0., val_XYZxNormal;

    // For all facets of selected element
    for(i_Entity[0] = 0; i_Entity[0] < nbr_Entity[0]; i_Entity[0]++) {
      num_Entity[0] = llabs(num_Entities[0][i_Entity[0]]);

      if((entityOnSur_P = _facetsOnSur.Find(num_Entity[0]))) {
        flag_onSur = 1; // Facet on reference surface
        if(!flag_X_vol) {
          flag_X_vol = 1; // Calculate only once
          Geo_GetNodesCoordinates(geoElement->NbrNodes, geoElement->NumNodes, x,
                                  y, z);
          X = 0.;
          Y = 0.;
          Z = 0.;
          for(i = 0; i < geoElement->NbrNodes; i++) {
            X += x[i];
            Y += y[i];
            Z += z[i];
          }
          X /= geoElement->NbrNodes;
          Y /= geoElement->NbrNodes;
          Z /= geoElement->NbrNodes;
        }

        val_XYZxNormal =
          (X - entityOnSur_P->X[0]) * entityOnSur_P->X_normal[0] +
          (Y - entityOnSur_P->X[1]) * entityOnSur_P->X_normal[1] +
          (Z - entityOnSur_P->X[2]) * entityOnSur_P->X_normal[2];
        sideOfSur_perEntity[i_Entity[0]] = (val_XYZxNormal > 0.) ? 1 : 2;
      }
      else {
        sideOfSur_perEntity[i_Entity[0]] = 0;
      }
    }

    if(!flag_onSur) {
      // An Edge/Node of current element could be on Sur border
      for(i_Entity[1] = 0; i_Entity[1] < nbr_Entity[1]; i_Entity[1]++) {
        num_Entity[1] = llabs(num_Entities[1][i_Entity[1]]);
        if(_entitiesOnSurBorder[0].find(num_Entity[1]) !=
           _entitiesOnSurBorder[0].end()) {
          flag_OnBorder = 1;
          break;
        }
      }
      // ... or else only one node could be on Sur border
      if(!flag_OnBorder && nb_nodesOnSur == 1 &&
         _type_Dimension_Sur == DIM_2D) {
        for(i_Entity[2] = 0; i_Entity[2] < nbr_Entity[2]; i_Entity[2]++) {
          num_Entity[2] = llabs(num_Entities[2][i_Entity[2]]);
          if(_entitiesOnSurBorder[1].find(num_Entity[2]) !=
             _entitiesOnSurBorder[1].end()) {
            flag_OnBorder = 1;
          }
        }
      }
    }

    if(flag_OnBorder) {
      // Element will be treated later (bubble connections): marked as negative
      // -> no need to treat even later up to now
      k_elementInBubble_P->first *= -1;
      return;
    }

    if(!flag_onSur) {
      // The element only touches the surface by nodes (or edges, in 3D): it is
      // on the side of the closest point of the surface around these nodes.
      // Connecting it to the bubbles of its neighbors instead would connect
      // both sides of the surface if it is curved on itself (e.g. a spiral
      // with one or two elements between its turns), the neighbors touching
      // another sheet of the surface; cf. gmsh#1750.
      sideOfSur_closest = get_SideOfSurAtNodes(geoElement);
    }
  }

  if(_flag_selectBubbleLater && !k_elementInBubble_exist_P) {
    // An Edge (for _type_Dimension_Sur == 1 or 0) of current element could be
    // on StartingOn
    for(i_Entity[0] = 0; i_Entity[0] < nbr_Entity[0]; i_Entity[0]++) {
      num_Entity[0] = llabs(num_Entities[0][i_Entity[0]]);
      if(_type_Dimension_Sur == DIM_1D) {
        if(_entitiesOnStartingOn.find(num_Entity[0]) !=
           _entitiesOnStartingOn.end()) {
          sideOfSur_perEntity[i_Entity[0]] =
            1; // Only one side (#1) is considered
        }
        else {
          sideOfSur_perEntity[i_Entity[0]] = 0;
        }
      }
      else if(_type_Dimension_Sur == DIM_0D) {
        if(geoElement->NbrEdges == 0) Geo_CreateEdgesOfElement(geoElement);
        if(geoElement->NbrEdges >= 1 &&
           _entitiesOnStartingOn.find(llabs(geoElement->NumEdges[0])) !=
             _entitiesOnStartingOn.end()) {
          sideOfSur_perEntity[i_Entity[0]] =
            1; // Only one side (#1) is considered
        }
        else {
          sideOfSur_perEntity[i_Entity[0]] = 0;
        }
      }
      else
        sideOfSur_perEntity[i_Entity[0]] = 0;
    }
  }

  int sideOfSur = 0;
  K_EntityInBubble k_bubble_exist[NBR_MAX_ENTITIES_IN_ELEMENT];
  class EntityInBubble entityInBubble, *entityInBubble_P;
  class Bubble *bubble_min_P;
  int num_, num_bubble_min, nb_k_bubble_exist = 0;

  bubble_min_P = bubble_P;
  num_bubble_min = bubble_P->_num;
  if(sideOfSur_closest) {
    num_bubble_min = sideOfSur_closest;
    bubble_min_P = _bubble_perNum_P[num_bubble_min - 1];
  }

  entityInBubble.bubble_P = bubble_P;

  for(i_Entity[0] = 0; i_Entity[0] < nbr_Entity[0]; i_Entity[0]++) {
    num_Entity[0] = llabs(num_Entities[0][i_Entity[0]]);

    if(!_flag_selectBubbleLater && !k_elementInBubble_exist_P &&
       sideOfSur_perEntity[i_Entity[0]]) {
      // Facet (of new element) on reference surface
      num_bubble_min = sideOfSur_perEntity[i_Entity[0]];
      if(!sideOfSur) { sideOfSur = num_bubble_min; }
      else if(sideOfSur != num_bubble_min) {
        Message::Warning("OnPositiveSideOf: non-unique orientation of surface "
                         "or ambiguous orientation for multiple surfaces");
      }
      bubble_min_P = _bubble_perNum_P[num_bubble_min - 1];
    }

    else if(_flag_selectBubbleLater && _facetsOnSur.Find(num_Entity[0])) {
      // Nothing now
    }

    else if(_flag_selectBubbleLater && sideOfSur_perEntity[i_Entity[0]]) {
      num_bubble_min = sideOfSur_perEntity[i_Entity[0]];
      bubble_min_P = _bubble_perNum_P[num_bubble_min - 1];
    }

    else if(!is_Complete(geoElement, i_Entity[0])) {
      // (does not connect bubbles)
    }

    else if(!(entityInBubble_P = _facetsInBubbles.Find(num_Entity[0]))) {
      _facetsInBubbles[num_Entity[0]] = entityInBubble; // New Facet
    }

    else {
      // Existing Facet -> already in a Bubble
      num_ = entityInBubble_P->bubble_P->get_numBubble();

      k_bubble_exist[nb_k_bubble_exist++] =
        K_EntityInBubble(num_, EntityInBubble(entityInBubble_P->bubble_P));

      if(!flag_onSur && !sideOfSur_closest) {
        if(num_ != num_bubble_min &&
           ((num_ <= 2 || num_ < num_bubble_min) && num_bubble_min != 2)) {
          num_bubble_min = num_;
          bubble_min_P = entityInBubble_P->bubble_P;
        }
      }
    }
  }

  if(bubble_min_P != bubble_P) {
    bubble_P->set_newBubble(bubble_min_P);
  }

  for(i = 0; i < nb_k_bubble_exist; i++) {
    if(k_bubble_exist[i].first != num_bubble_min &&
       !(k_bubble_exist[i].first == 1 && num_bubble_min == 2) &&
       !(k_bubble_exist[i].first == 2 && num_bubble_min == 1)
       // ... means that bubble #1 cannot become #2, and bubble #2 cannot become
       // #1
    ) {
      k_bubble_exist[i].second.bubble_P->set_newBubble(bubble_min_P);
    }
  }
}

List_T *GenEle_OnPositiveSideOf::select_ElementsInBubbleNum()
{
  int num_bubble, nbrElementsInBubbleNum[2];
  int num_bubble_selected = 1; // bubble #1 selected
  int num_bubble_other = 2; // bubble #2 not selected

  if(_flag_selectBubbleLater) {
    num_bubble_selected = 1;
    num_bubble_other = -1;
  }

  nbrElementsInBubbleNum[0] = nbrElementsInBubbleNum[1] = 0;

  for(std::list<K_ElementInBubble>::iterator it = _elementsInBubbles.begin();
      it != _elementsInBubbles.end(); ++it) {
    if(!is_Kept(it->second.geoElement)) continue;
    num_bubble = it->second.bubble_P->get_numBubble();
    if(num_bubble == num_bubble_selected)
      nbrElementsInBubbleNum[0]++;
    else if(num_bubble == num_bubble_other)
      nbrElementsInBubbleNum[1]++;
    else if(num_bubble_other == -1) {
      num_bubble_other = num_bubble;
      nbrElementsInBubbleNum[1]++;
    }
    else if(!_flag_SuppList2_Type_Not)
      Message::Warning("OnPositiveSideOf: unexpected bubble (%d) for element "
                       "%lld (not %d nor %d)",
                       num_bubble, it->first, num_bubble_selected,
                       num_bubble_other);
  }

  num_bubble = (_side > 0) ? num_bubble_selected : num_bubble_other;
  int Nb = nbrElementsInBubbleNum[0];
  if(!Nb) Nb = 1;

  _elements_L = List_Create(Nb, 1, sizeof(long long));
  long long num_element;

  for(std::list<K_ElementInBubble>::iterator it = _elementsInBubbles.begin();
      it != _elementsInBubbles.end(); ++it) {
    if(is_Kept(it->second.geoElement) &&
       it->second.bubble_P->get_numBubble() == num_bubble) {
      num_element = it->first;
      List_Add(_elements_L, &num_element);
    }
  }

  return _elements_L;
}

// On a part of the mesh, the rank has all the elements that contain a node of
// an element of its partition, but not all those that contain the other nodes
// of its overlap: a facet of an element of the overlap may be on the surface
// without the element of the surface on it, and would then connect the bubbles
// of both sides. The bubbles are thus only connected through the facets (edges,
// nodes) that have a node of an element of the partition, around which the
// rank has all the elements and all the facets on the surface; this gives the
// side of the elements of the partition, which are the only ones kept.
bool GenEle_OnPositiveSideOf::is_Complete(struct Geo_Element *geoElement,
                                          int i_Entity)
{
  if(!_isPart) return true;
  if(_type_Dimension_Sur == DIM_0D)
    return _partitionNodes.count(geoElement->NumNodes[i_Entity]);
  bool edge = (_type_Dimension_Sur == DIM_1D);
  const int *nodes = edge ? Geo_GetNodesOfEdgeInElement(geoElement, i_Entity) :
                            Geo_GetNodesOfFacetInElement(geoElement, i_Entity);
  for(int k = 0; (edge ? k < 2 : nodes[k] != 0); k++)
    if(_partitionNodes.count(geoElement->NumNodes[abs(nodes[k]) - 1]))
      return true;
  return false;
}

// With the overlap, the elements of the other partitions that touch the surface
// at a node of the partition are kept too: the rank has all the facets of the
// surface around this node, which give their side. They are needed for the
// entities that these elements share with elements of the partition that are
// not selected (see Generate_GroupsOfEdges).
bool GenEle_OnPositiveSideOf::is_Kept(struct Geo_Element *geoElement)
{
  if(!_isPart || Dof_IsPartitionOfThisRank(geoElement->Partition)) return true;
  if(!_withOverlap) return false;
  for(int i = 0; i < geoElement->NbrNodes; i++) {
    long long n = geoElement->NumNodes[i];
    if(_partitionNodes.count(n) && _facetsOnSurAroundNode.count(n))
      return true;
  }
  return false;
}

void GenEle_OnPositiveSideOf::treat_ElementsOnBorder()
{
  for(std::list<K_ElementInBubble>::iterator it = _elementsInBubbles.begin();
      it != _elementsInBubbles.end(); ++it)
    if(it->first < 0) add_Facets(it->second.geoElement, 0, &(*it));
}

void Generate_Elements(List_T *InitialList, int Type_SuppList,
                       List_T *InitialSuppList, int Type_SuppList2,
                       List_T *InitialSuppList2, List_T **ExtendedList,
                       bool WithOverlap)
{
  Tree_T *Entity_Tr;
  struct Geo_Element *GeoElement, *GeoElement2;
  struct TwoNum Pair;
  int k, side = 1;
  int Nbr_Element, i_Element, i_Element2, Nbr_Node, i_Node, i_Node2;
  List_T *ExtendedSuppList;

  Nbr_Element = Geo_GetNbrGeoElements();

  // TODO: Add a warning when the initial group is not empty (i.e. there are
  // some candidate elements) but and Generate_Elements() returns an empty list
  // of elements? Cf. debugging of OnPositiveSideOf of a curve located on the
  // boundary :-)

  switch(Type_SuppList) {
  case SUPPLIST_ONONESIDEOF:
    Entity_Tr = Tree_Create(sizeof(long long), fcmp_longlong);
    if(List_Nbr(InitialSuppList)) {
      Generate_GroupsOfNodes(InitialSuppList, &ExtendedSuppList);

      for(i_Element = 0; i_Element < Nbr_Element; i_Element++) {
        GeoElement = Geo_GetGeoElement(i_Element);
        if(IsRegionInInitialList(InitialList, GeoElement->Region)) {
          Nbr_Node = GeoElement->NbrNodes;
          for(i_Node = 0; i_Node < Nbr_Node; i_Node++)
            if(List_Search(ExtendedSuppList, &(GeoElement->NumNodes[i_Node]),
                           fcmp_longlong)) {
              long long Num_Element = GeoElement->Num;
              Tree_Add(Entity_Tr, &Num_Element);
              break; // at least one node of element is on surface Supp
            }
        }
      }
      // Also: keep only some of the elements that have just been grouped
      // Now: rather done with SUPPLIST_ONPOSITIVESIDEOF (to be unified later)
      List_Delete(ExtendedSuppList);
    }

    *ExtendedList = Tree2List(Entity_Tr);
    Tree_Delete(Entity_Tr);
    break;

  case SUPPLIST_DISJOINTOF:
    // with an empty support, all the elements of InitialList are disjoint
    Entity_Tr = Tree_Create(sizeof(long long), fcmp_longlong);
    ExtendedSuppList = NULL;
    if(List_Nbr(InitialSuppList))
      Generate_ElementaryEntities(InitialSuppList, &ExtendedSuppList, NODESOF);

    for(i_Element = 0; i_Element < Nbr_Element; i_Element++) {
      GeoElement = Geo_GetGeoElement(i_Element);
      if(IsRegionInInitialList(InitialList, GeoElement->Region)) {
        Nbr_Node = GeoElement->NbrNodes;
        bool touch = false;
        for(i_Node = 0; i_Node < Nbr_Node && ExtendedSuppList; i_Node++) {
          if(List_Search(ExtendedSuppList, &(GeoElement->NumNodes[i_Node]),
                         fcmp_longlong)) {
            touch = true;
            break;
          }
        }
        if(!touch) {
          long long Num_Element = GeoElement->Num;
          Tree_Add(Entity_Tr, &Num_Element);
        }
      }
    }
    List_Delete(ExtendedSuppList);

    *ExtendedList = Tree2List(Entity_Tr);
    Tree_Delete(Entity_Tr);
    break;

  case SUPPLIST_ONNEGATIVESIDEOF: side = -1;
  case SUPPLIST_ONPOSITIVESIDEOF: {
    class GenEle_OnPositiveSideOf genEle(side, WithOverlap);
    *ExtendedList =
      genEle.gen_ExtendedList(InitialList, Type_SuppList, InitialSuppList,
                              Type_SuppList2, InitialSuppList2);
    break;
  }

  case SUPPLIST_CONNECTEDTO:
    Entity_Tr = Tree_Create(sizeof(struct TwoNum), fcmp_num2);
    ExtendedSuppList = List_Create(100, 100, sizeof(int));

    for(i_Element = 0; i_Element < Nbr_Element; i_Element++) {
      GeoElement = Geo_GetGeoElement(i_Element);
      if(List_Search(InitialSuppList, &GeoElement->Region, fcmp_int))
        List_Add(ExtendedSuppList, &i_Element);
    }

    for(i_Element = 0; i_Element < Nbr_Element; i_Element++) {
      GeoElement = Geo_GetGeoElement(i_Element);

      if(IsRegionInInitialList(InitialList, GeoElement->Region)) {
        for(i_Element2 = 0; i_Element2 < List_Nbr(ExtendedSuppList);
            i_Element2++) {
          GeoElement2 = Geo_GetGeoElement(
            *(int *)List_Pointer(ExtendedSuppList, i_Element2));

          k = 0;
          for(i_Node2 = 0; i_Node2 < GeoElement2->NbrNodes; i_Node2++) {
            for(i_Node = 0; i_Node < GeoElement->NbrNodes; i_Node++) {
              if(GeoElement2->NumNodes[i_Node2] == GeoElement->NumNodes[i_Node])
                k++;
            }
          }
          if(k == GeoElement2->NbrNodes) {
            // Number of the element on the boundary
            Pair.Num1 = GeoElement2->Num;
            Pair.Num2 = i_Element; // Index of the element connected to all the
                                   // nodes of the element on the boundary
            Tree_Add(Entity_Tr, &Pair);
          }
        }
      }
    }

    List_Delete(ExtendedSuppList);

    *ExtendedList = Tree2List(Entity_Tr);
    Tree_Delete(Entity_Tr);
    break;

  case SUPPLIST_NONE:
  default:
    Entity_Tr = Tree_Create(sizeof(long long), fcmp_longlong);
    for(i_Element = 0; i_Element < Nbr_Element; i_Element++) {
      GeoElement = Geo_GetGeoElement(i_Element);
      if(IsRegionInInitialList(InitialList, GeoElement->Region)) {
        long long Num_Element = GeoElement->Num;
        Tree_Add(Entity_Tr, &Num_Element);
      }
    }
    *ExtendedList = Tree2List(Entity_Tr);
    Tree_Delete(Entity_Tr);
    break;
  }
}
