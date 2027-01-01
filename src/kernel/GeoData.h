// GetDP - Copyright (C) 1997-2027 P. Dular and C. Geuzaine, University of Liège
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#ifndef GEO_DATA_H
#define GEO_DATA_H

#include "ListUtils.h"
#include "TreeUtils.h"
#include <map>
#include <unordered_map>
#include <vector>
#include <algorithm>
#include <functional>
#include <unordered_set>

// The position in a list of the item (node, element) of each number: a table
// indexed by the number if the numbers are dense enough (the usual case), and
// otherwise (e.g. in a part of a mesh, which has few of the numbers of the
// whole mesh) a hash table. The numbers are in 64 bits, as those of the
// elements are (see Geo_Element).
struct Geo_NumberIndex {
  int size = -1; // number of items in the list when the index was built
  bool dense = true;
  std::vector<int> table;
  std::unordered_map<long long, int> hash;
  // builds the index of the n items whose numbers are given by num(i)
  template <class Num> void build(int n, Num num)
  {
    size = n;
    table.clear();
    hash.clear();
    long long min = 0, max = 0;
    for(int i = 0; i < n; i++) {
      min = std::min(min, (long long)num(i));
      max = std::max(max, (long long)num(i));
    }
    dense = (min >= 0 && max / 4 <= n + 1000);
    if(dense) {
      table.resize(max + 1, -1);
      for(int i = 0; i < n; i++) table[num(i)] = i;
    }
    else {
      hash.reserve(n);
      for(int i = 0; i < n; i++) hash[num(i)] = i;
    }
  }
  // the position of the item of a given number, or -1 if there is none
  int find(long long num) const
  {
    if(dense)
      return (num < 0 || num >= (long long)table.size()) ? -1 : table[num];
    auto it = hash.find(num);
    return (it == hash.end()) ? -1 : it->second;
  }
};

// The periodic links of edges of the function spaces, for the trees of edges:
// the relations between the potentials of the nodes, potential(slave) = coef *
// potential(master) for each (slave, master), and the edges of the slave
// groups, whose values are given by the links
struct Geo_TreeLinks {
  std::map<std::pair<long long, long long>, double> relations;
  std::unordered_set<long long> slaveEdges;
  std::unordered_set<int> spaces; // (the function spaces already treated)
};

struct GeoData {
  int Num;
  const char *Name;
  List_T *Nodes, *Elements;
  long long NumCurrentEdge, NumCurrentFacet;
  class GeoEntityTable *EdgesXNodes, *FacetsXEdges;

  Tree_T *NodesXElements;

  // the groups written in the .pre file: by the first rank, or by each rank in
  // its section for those that each one has its own part of (ByRank)
  List_T *GroupForPRE, *GroupForPREByRank;

  double Xmin, Xmax, Ymin, Ymax, Zmin, Zmax;
  double Dimension, CharacteristicLength;

  // the tree of the boxes of the elements, to find the element that contains
  // a point (built by the first search, see InWhichElement)
  struct ElementSearch *ElementSearch;

  double *H, *P;

  // slave node -> (master node, link), the link being identified by the index
  // of its slave group (filled from the facet links, see Generate_Link)
  std::map<long long, std::pair<long long, int> > *PeriodicNodes;

  // the periodic links of edges, for the trees of edges (see
  // Generate_TreeLinks and Geo_GenerateEdgesOfTree)
  struct Geo_TreeLinks *TreeLinks;

  int NbrPartitions;
  bool HasMovingBand;

  // position in Nodes of the node of each number, to find a node without a
  // search (see Geo_FindNode), and the same for the elements (see
  // Geo_GetGeoElementOfNum)
  struct Geo_NumberIndex *NodeIndex, *ElementIndex;

  // the positions of the elements sorted by their smallest node number, the
  // order in which the systems are assembled (see Geo_GetElementOrder)
  std::vector<int> *ElementOrder;

  // incremented when the geometry changes: the coordinates of nodes, or the
  // elements (e.g. those of a moving band), so that what is kept from the
  // geometry (e.g. the points of the sources of integral quantities, see
  // Cal_IntegralQuantity.cpp) is computed again
  std::size_t GeometryVersion;

  // the nodes have been moved or the elements changed during the run
  // (ChangeOfCoordinates, moving band): Prints appended to a file are then
  // list-based, as a mesh-based Gmsh file has one mesh for all its steps
  bool Moved;

  // In parallel, with rank-local Dofs, each rank only has the part of the mesh
  // it needs: the first rank reads the mesh and sends their part to the other
  // ranks (Geo_SendParts, Geo_ReceivePart), or each rank reads the mesh file of
  // its partition (Geo_ReadPartFile). IsPart is set on the ranks that only
  // have their part, and HasParts on the first rank if it keeps the whole
  // mesh (see Geo_IsDistributed); EntitiesLevel tells which entities of the
  // elements of the parts have been numbered over the ranks (1: edges, 2:
  // edges and facets).
  bool HasParts, IsPart;
  int EntitiesLevel;
  // the positions of the elements of the part of the first rank, as long as it
  // keeps the whole mesh to build the trees (see Geo_KeepPartOnFirstRank)
  std::vector<int> *FirstRankPart;

  // The overlap of the mesh partitions (gmsh -part n -overlap k), read with
  // Opt.MeshOverlap: (partition, element number) for each element of another
  // partition that a partition extends to (see Geo_ReadOverlap). In parallel
  // a rank defines the Dofs of the elements of the overlap of its partition,
  // which make its subdomain with those of its partition (see
  // Dof_GetSubdomainEquations); a rank that only has its part of the mesh
  // only has its overlap. NULL if not read.
  std::vector<std::pair<int, long long> > *Overlap;

  // The boundaries of the subdomains (Gamma_i, gmsh -overlap): elements of the
  // dimension of the mesh minus one (new ones, created by Gmsh), of the
  // partition of the subdomain they bound, kept apart from the mesh. Their
  // region is that of the element of the subdomain they bound (see
  // Geo_GetSubdomainBoundaryOfThisRank). NULL if not read.
  List_T *SubdomainBoundary;
};

// whether the mesh is split over the ranks (see HasParts and IsPart)
inline bool Geo_IsDistributed(const struct GeoData *GeoData_P)
{
  return GeoData_P->HasParts || GeoData_P->IsPart;
}

// what the first rank keeps of the mesh when it sends their part to the other
// ranks: only its part, the whole mesh until the trees are built (in the
// pre-processing), or the whole mesh
enum WholeMeshOnFirstRank {
  WHOLE_MESH_NEVER,
  WHOLE_MESH_UNTIL_TREES,
  WHOLE_MESH_ALWAYS
};
void Geo_SetWholeMeshOnFirstRank(WholeMeshOnFirstRank whole);

// whether the problem uses the mesh in the Gmsh model after it is read
void Geo_SetMeshInGmsh(bool needed);

void Geo_GetLinkRegions(std::unordered_set<int> &regions);
void Geo_KeepPartOnFirstRank(struct GeoData *GeoData_P);
int Geo_GetElementTypes(struct GeoData *GeoData_P);
void Geo_GeometryChanged(struct GeoData *GeoData_P);
int Geo_RankOfPartition(int partition);
double Geo_CountNodesOverRanks(struct GeoData *GeoData_P);
int Geo_AddGeoData(List_T *GeoData_L, const char *Name_MshFile,
                   const char *Name_DefaultMshFile, const char *Name_AdaptFile,
                   const char *Name_DefaultAdaptFile);
void Geo_InitGeoData(struct GeoData *GeoData_P, int Num, const char *Name);
void Geo_FreeGeoData(struct GeoData *GeoData_P);

void Geo_OpenFile(const char *Name, const char *Mode);
void Geo_CloseFile(void);
void Geo_ReadFile(struct GeoData *GeoData_P);
void Geo_ReadFileAdapt(struct GeoData *GeoData_P);

void Geo_SaveMesh(struct GeoData *GeoData_P, List_T *InitialList,
                  char *FileName);

int Geo_GetNbrGeoElements(void);
struct Geo_Element *Geo_GetGeoElement(int Index_Element);
const std::vector<int> &Geo_GetElementOrder();
int Geo_GetGeoElementIndex(struct Geo_Element *GeoElement);
struct Geo_Element *Geo_GetGeoElementOfNum(long long Num_Element);
// whether the element of the current mesh at this position is in the overlap
// of the partition of this rank (and not in the partition: see Overlap)
bool Geo_IsElementInOverlapOfThisRank(int Index_Element);
// the elements of the boundary of the subdomain of this rank (SubdomainBoundary
// group function), with the region of the element of the subdomain on their
// side, the ends on it of the surfaces of the subdomain, with their region, and
// the ends of its parts on the other parts
const std::vector<struct Geo_Element *> &Geo_GetSubdomainBoundaryOfThisRank();
// the partition of the neighbor of each of these elements, i.e. on the other
// side of the interface that the substructured solver puts it on
const std::vector<int> &Geo_GetNeighborsOfSubdomainBoundaryOfThisRank();
// the part of the boundary that each of these elements is on: 1, 2 or 4 for
// the part whose normal is closest to the x, y or z axis; for the ends of a
// part on another one, which are the last elements, 8 times the other part is
// added (and 64 times a third part for the ends of these ends)
const std::vector<int> &Geo_GetPartsOfSubdomainBoundaryOfThisRank();
int Geo_GetDimOfElement(int Type);
// Calls f(lower, top) for each element and each element of higher dimension
// that contains all its corner nodes, those of the highest dimension first,
// then in the order of the elements; f returns false to go to the next element
void Geo_ForEachElementContaining(struct GeoData *GeoData_P,
                                  const std::function<bool(int, int)> &f);

int Geo_GetNbrGeoNodes(void);
struct Geo_Node *Geo_GetGeoNode(int Index_Node);
struct Geo_Node *Geo_GetGeoNodeOfNum(long long Num_Node);

void Geo_GetNodesCoordinates(int Nbr_Node, long long *Num_Node, double *x,
                             double *y, double *z);
void Geo_SetNodesCoordinates(int Nbr_Node, long long *Num_Node, double *x,
                             double *y, double *z);

void Geo_SetNodesCoordinatesX(int Nbr_Node, long long *Num_Node, double *x);
void Geo_SetNodesCoordinatesY(int Nbr_Node, long long *Num_Node, double *y);
void Geo_SetNodesCoordinatesZ(int Nbr_Node, long long *Num_Node, double *z);

// The key of a node for the orientation of the edges and facets of an element
// from the order of their nodes, so that an entity and its periodic
// counterpart are oriented in the same way, and that the elements sharing an
// entity agree:
// - the tag of the final master of the node: the chain of periodic copies is
//   followed to the end, since a node on an edge of a periodic cell can be a
//   copy of a copy (PeriodicNodes keeps one master per node);
// - for two periodic images of the same node in an entity (in a cell one
//   element wide), the number of copies followed, then the links applied along
//   the way (sorted): each node of a slave entity has one more link than the
//   corresponding node of its master entity, so that both are ordered in the
//   same way (e.g. with periodicity in three directions, (0, Ly, 0) and
//   (0, 0, Lz) are as many copies away but through different links);
// - the tag of the node itself, for the remaining ties (inside the cell).
struct Geo_NodeKey {
  long long tag;
  std::vector<int> links;
  long long orig;
};
void Geo_GetNodeKey(long long Num_Node, struct Geo_NodeKey &Key);
bool Geo_IsNodeKeyBefore(const struct Geo_NodeKey &a,
                         const struct Geo_NodeKey &b);

// the first order type of a type of element, and its number of nodes (the
// vertices of the element, which are its first nodes)
int Geo_GetFirstOrderElementType(int Type);
int Geo_GetNbrVerticesOfElementType(int Type);
void Geo_CreateEdgesOfElement(struct Geo_Element *Geo_Element);
const int *Geo_GetNodesOfEdgeInElement(struct Geo_Element *Geo_Element,
                                       int Num_Edge);
void Geo_CreateFacetsOfElement(struct Geo_Element *Geo_Element);
void Geo_CreateEdgesAndFacets(bool facets);
const int *Geo_GetNodesOfFacetInElement(struct Geo_Element *Geo_Element,
                                        int Num_Facet);

const int *Geo_GetIM_Den(int Type_Element, int *Nbe);
const int *Geo_GetIM_Dfe(int Type_Element, int *Nbf);
const int *Geo_GetIM_Dfn(int Type_Element, int *Nbf);
const int *Geo_GetIM_Den_Xp(int Type_Element, int *Nbe, int *Nbn);
const int *Geo_GetIM_Dfe_Xp(int Type_Element, int *Nbf, int *Nbe);

void Geo_CreateEntitiesOfElement(int Nbr_Entities2, const int *D_Element,
                                 int Geo_Element_NbrEntities1,
                                 long long *Geo_Element_NumEntities1,
                                 int *Geo_Element_NbrEntities2,
                                 long long **Geo_Element_NumEntities2,
                                 long long *Geo_NumCurrentEntity2,
                                 class GeoEntityTable *Geo_Entities2XEntities1);

void Geo_GenerateEdgesOfTree(List_T *InitialList, bool isInitialListEL,
                             List_T *InitialSuppList, bool isInitialSuppListEL,
                             List_T *InitialSuppList2,
                             bool isInitialSuppList2EL, int SuppListType2,
                             List_T **ExtendedList);
void Geo_GenerateEdgesOfTreeOverRanks(List_T *InitialList,
                                      List_T *InitialSuppList,
                                      List_T **ExtendedList);
void Geo_GenerateFacetsOfTree(List_T *InitialList, List_T *InitialSuppList,
                              List_T *InitialSuppList2, List_T **ExtendedList);

int fcmp_GeoData_Name(const void *a, const void *b);
int fcmp_Elm(const void *a, const void *b);
int fcmp_Nod(const void *a, const void *b);
void free_E2XE1(void *a, void *b);

void Geo_WriteFilePRE(struct GeoData *GeoData_P, List_T *Group_L);
void Geo_ReadFilePRE(struct GeoData *GeoData_P, int NbrGeoData,
                     List_T *Group_L);


void Geo_AddGroupForPRE(int Num, bool byRank = false);

void Geo_CreateNodesXElements(long long NumNode, int InIndex, int *NbrElements,
                              long long **NumElements);

void Geo_CreateNormal(int Type, double *x, double *y, double *z, double *N);

#endif
