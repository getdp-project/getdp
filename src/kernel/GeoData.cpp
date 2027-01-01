// GetDP - Copyright (C) 1997-2027 P. Dular and C. Geuzaine, University of Liège
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include <string.h>
#include <stdlib.h>
#include <limits.h>
#include <math.h>
#include <memory>
#include <map>
#include <set>
#include <vector>
#include <utility>
#include <unordered_set>
#include <unordered_map>
#include <algorithm>
#include "GetDPConfig.h"
#include "GeoData.h"
#include "DofData.h"
#include "GeoEntityTable.h"
#include "ProData.h"
#include "ProDefine.h"
#include "Pos_Search.h"
#include "MallocUtils.h"
#include "Message.h"
#include "OS.h"

#if defined(HAVE_MPI)
#include <mpi.h>
#endif

#if defined(HAVE_GMSH)
#include "gmsh.h"
#include "GModel.h"
#include "MElement.h"
#endif

#define SQU(a) ((a) * (a))

static FILE *File_GEO;
static const char *name;

static void Geo_ReadFileWithGmsh(struct GeoData *GeoData_P, bool part = false);
static int Geo_FindElementIndex(struct GeoData *GeoData_P,
                                long long Num_Element);
static void Geo_FreeElements(List_T *elements);

#if defined(HAVE_GMSH)
// A Gmsh model of its own to read a mesh, removed at the end (also when an
// error throws) with the model that was current made current again: the other
// models of Gmsh and its views are left alone
struct Geo_OwnGmshModel {
  GModel *previous;
  Geo_OwnGmshModel() : previous(GModel::current())
  {
    GModel::setCurrent(new GModel());
  }
  ~Geo_OwnGmshModel()
  {
    delete GModel::current();
    GModel::setCurrent(previous);
  }
};
#endif

static void swapBytes(char *array, int size, int n)
{
  int i, c;

  char *x = (char *)Malloc(size * sizeof(char));
  for(i = 0; i < n; i++) {
    char *a = &array[i * size];
    memcpy(x, a, size);
    for(c = 0; c < size; c++) a[size - 1 - c] = x[c];
  }
  Free(x);
}

// Recursive coordinate bisection: assigns the elements e[begin, end) to the
// partitions first, ..., first + n - 1, by splitting them along the direction
// in which their barycenters (x[d][element]) are the most spread out
static void Geo_Bisect(struct GeoData *GeoData_P, const std::vector<double> x[3],
                       std::vector<int> &e, int begin, int end, int first, int n)
{
  if(n == 1) {
    for(int i = begin; i < end; i++)
      ((struct Geo_Element *)List_Pointer(GeoData_P->Elements, e[i]))
        ->Partition = first;
    return;
  }
  int dir = 0;
  double size = -1.;
  for(int d = 0; d < 3; d++) {
    double min = 1e200, max = -1e200;
    for(int i = begin; i < end; i++) {
      min = std::min(min, x[d][e[i]]);
      max = std::max(max, x[d][e[i]]);
    }
    if(max - min > size) {
      size = max - min;
      dir = d;
    }
  }
  int mid = begin + (int)((long long)(end - begin) * (n / 2) / n);
  std::nth_element(e.begin() + begin, e.begin() + mid, e.begin() + end,
                   [&](int a, int b) { return x[dir][a] < x[dir][b]; });
  Geo_Bisect(GeoData_P, x, e, begin, mid, first, n / 2);
  Geo_Bisect(GeoData_P, x, e, mid, end, first + n / 2, n - n / 2);
}

// The node of a given number: its position in the list of the nodes is
// tabulated (see Geo_NumberIndex), which replaces a binary search for each
// node of each element by a direct access.
static struct Geo_Node *Geo_FindNode(struct GeoData *GeoData_P, long long Num)
{
  struct Geo_NumberIndex &index = *GeoData_P->NodeIndex;
  int n = List_Nbr(GeoData_P->Nodes);
  if(index.size != n) {
    // the positions must not change afterwards: a search sorts the list
    List_Sort(GeoData_P->Nodes, fcmp_Nod);
    struct Geo_Node *nodes =
      n ? (struct Geo_Node *)List_Pointer(GeoData_P->Nodes, 0) : NULL;
    index.build(n, [&](int i) { return nodes[i].Num; });
  }
  int i = index.find(Num);
  return (i < 0) ? NULL : (struct Geo_Node *)List_Pointer(GeoData_P->Nodes, i);
}

// Calls f(lower, top) for each element and each element of higher dimension
// that contains all its corner nodes (a surface in a volume, a line in a
// surface or a volume, ...), those of the highest dimension first, then in the
// order of the elements, until f returns false for this element. The elements
// that have a node as a corner are tabulated, so that the search for the
// elements that contain an element only goes through those of its first corner
// node.
void Geo_ForEachElementContaining(struct GeoData *GeoData_P,
                                  const std::function<bool(int, int)> &f)
{
  const int n = List_Nbr(GeoData_P->Elements), nNodes = List_Nbr(GeoData_P->Nodes);
  if(!n || !nNodes) return;
  struct Geo_Node *node0 = (struct Geo_Node *)List_Pointer(GeoData_P->Nodes, 0);
  auto element = [&](int e) {
    return (struct Geo_Element *)List_Pointer(GeoData_P->Elements, e);
  };
  // the corner nodes of an element (their positions in the list of the nodes);
  // returns their number, or -1 if the rank does not have one of them
  auto corners = [&](struct Geo_Element *ge, int *c) {
    // (its first nodes; all its nodes if its type is not known)
    int nc = Geo_GetNbrVerticesOfElementType(ge->Type);
    if(!nc) nc = std::min(ge->NbrNodes, 8);
    for(int k = 0; k < nc; k++) {
      struct Geo_Node *node = Geo_FindNode(GeoData_P, llabs(ge->NumNodes[k]));
      if(!node) return -1;
      c[k] = (int)(node - node0);
    }
    return nc;
  };

  std::vector<char> dimOf(n);
  int dim = 0;
  for(int e = 0; e < n; e++) {
    dimOf[e] = Geo_GetDimOfElement(element(e)->Type);
    dim = std::max(dim, (int)dimOf[e]);
  }
  if(!dim) return;

  // the elements that can contain another one (all but the points) that have
  // each node as a corner (compressed rows, in the order of the elements)
  std::vector<int> first(nNodes + 1, 0), list, fill;
  int c[8];
  for(int pass = 0; pass < 2; pass++) {
    for(int e = 0; e < n; e++) {
      if(!dimOf[e]) continue;
      const int nc = corners(element(e), c);
      for(int k = 0; k < nc; k++) {
        if(pass == 0)
          first[c[k] + 1]++;
        else
          list[fill[c[k]]++] = e;
      }
    }
    if(pass == 0) {
      for(int i = 0; i < nNodes; i++) first[i + 1] += first[i];
      list.resize(first[nNodes]);
      fill.assign(first.begin(), first.end() - 1);
    }
  }

  int lc[8], pc[8];
  std::vector<int> containing;
  for(int e = 0; e < n; e++) {
    if(dimOf[e] == dim) continue;
    const int nc = corners(element(e), lc);
    if(nc <= 0) continue;
    containing.clear();
    for(int j = first[lc[0]]; j < first[lc[0] + 1]; j++) {
      if(dimOf[list[j]] <= dimOf[e]) continue;
      const int npc = corners(element(list[j]), pc);
      if(npc < 0) continue;
      bool all = true;
      for(int k = 1; k < nc && all; k++)
        all = (std::find(pc, pc + npc, lc[k]) != pc + npc);
      if(all) containing.push_back(list[j]);
    }
    std::stable_sort(containing.begin(), containing.end(),
                     [&](int a, int b) { return dimOf[a] > dimOf[b]; });
    for(int top : containing)
      if(!f(e, top)) break;
  }
}

// In parallel each mesh element is assembled by the rank of its mesh partition,
// and the Dofs are numbered by partition, so that a rank owns most of the rows
// of its elements. If the mesh does not come with one partition for each rank,
// its elements are thus partitioned here, by recursive coordinate bisection of
// the elements that are in no element of higher dimension, the others following
// the element that contains them (or by merging its partitions, if their number
// is a multiple of the number of ranks, or if it is larger and their overlap or
// their interfaces are used). Partitioning the mesh with Gmsh gives better
// partitions.
static void Geo_SetPartitions(struct GeoData *GeoData_P)
{
  int np = Message::GetCommSize(), n = List_Nbr(GeoData_P->Elements);
  if(np == 1 || !n) return;
  int nbr = 0;
  for(int i = 0; i < n; i++)
    nbr = std::max(
      nbr, ((struct Geo_Element *)List_Pointer(GeoData_P->Elements, i))->Partition);
  if(nbr == np) return;
  if(nbr > np && (nbr % np == 0 || GeoData_P->Overlap)) {
    Message::Info("Merging the %d mesh partitions for %d ranks", nbr, np);
    for(int i = 0; i < n; i++) {
      struct Geo_Element *e =
        (struct Geo_Element *)List_Pointer(GeoData_P->Elements, i);
      if(e->Partition > 0) e->Partition = (e->Partition - 1) % np + 1;
    }
  }
  else {
    Message::Info("Partitioning the mesh for %d ranks (it has %d partitions)",
                  np, nbr);
    if(GeoData_P->Overlap) {
      Message::Warning("The overlap of the mesh partitions is not used (they "
                       "are not those of the ranks)");
      GeoData_P->Overlap->clear();
      Geo_FreeElements(GeoData_P->SubdomainBoundary);
      GeoData_P->SubdomainBoundary =
        List_Create(1, 1, sizeof(struct Geo_Element));
    }
    // the barycenters of the elements
    std::vector<double> x[3];
    for(int d = 0; d < 3; d++) x[d].resize(n, 0.);
    std::vector<char> dimOf(n);
    int dim = 0;
    for(int i = 0; i < n; i++) {
      struct Geo_Element *ele =
        (struct Geo_Element *)List_Pointer(GeoData_P->Elements, i);
      dimOf[i] = Geo_GetDimOfElement(ele->Type);
      dim = std::max(dim, (int)dimOf[i]);
      for(int j = 0; j < ele->NbrNodes; j++) {
        struct Geo_Node *node_P;
        if((node_P = Geo_FindNode(GeoData_P, llabs(ele->NumNodes[j])))) {
          x[0][i] += node_P->x / ele->NbrNodes;
          x[1][i] += node_P->y / ele->NbrNodes;
          x[2][i] += node_P->z / ele->NbrNodes;
        }
      }
    }
    // An element of lower dimension (a surface, a line, a point) follows the
    // first element of the highest dimension that contains it, like those of
    // the partitions of Gmsh: split on its own barycenter, it would often go to
    // another partition than the elements that contain it, and its rank would
    // not have the Dofs of its edges and facets (it only defines those of the
    // elements of its partition), whence a wrong value of the quantities
    // evaluated on it.
    std::vector<int> container(n, -1);
    Geo_ForEachElementContaining(GeoData_P, [&](int lower, int top) {
      container[lower] = top;
      return false;
    });
    // The elements that are in no element of higher dimension are split on
    // their barycenters, those of each dimension together: the elements of the
    // highest dimension, but also e.g. the surfaces of a mesh that has volumes
    // elsewhere, which would otherwise all go to the same rank. From the
    // highest dimension down, so that the partition of the element that
    // contains another one is known.
    for(int d = dim; d >= 0; d--) {
      std::vector<int> e;
      for(int i = 0; i < n; i++)
        if(dimOf[i] == d && container[i] < 0) e.push_back(i);
      if(!e.empty()) Geo_Bisect(GeoData_P, x, e, 0, (int)e.size(), 1, np);
      for(int i = 0; i < n; i++)
        if(dimOf[i] == d && container[i] >= 0)
          ((struct Geo_Element *)List_Pointer(GeoData_P->Elements, i))->Partition =
            ((struct Geo_Element *)List_Pointer(GeoData_P->Elements, container[i]))
              ->Partition;
    }
  }
  GeoData_P->NbrPartitions = np;
}

// The regions of the Link constraints of the problem (slave and reference)
void Geo_GetLinkRegions(std::unordered_set<int> &regions)
{
  for(int i = 0; i < List_Nbr(Problem_S.Constraint); i++) {
    struct Constraint *c =
      (struct Constraint *)List_Pointer(Problem_S.Constraint, i);
    for(int j = 0; j < List_Nbr(c->ConstraintPerRegion); j++) {
      struct ConstraintPerRegion *cpr =
        (struct ConstraintPerRegion *)List_Pointer(c->ConstraintPerRegion, j);
      if(cpr->Type != CST_LINK && cpr->Type != CST_LINKCPLX) continue;
      int groups[2] = {cpr->RegionIndex, cpr->Case.Link.RegionRefIndex};
      for(int g = 0; g < 2; g++) {
        if(groups[g] < 0) continue;
        List_T *l =
          ((struct Group *)List_Pointer(Problem_S.Group, groups[g]))->InitialList;
        for(int k = 0; k < List_Nbr(l); k++)
          regions.insert(*(int *)List_Pointer(l, k));
      }
    }
  }
}

// In parallel, with rank-local Dofs, the other ranks do not read the mesh: the
// first rank sends to each of them the part of the mesh it needs, i.e.
//
// - the elements whose Dofs it defines: those of its mesh partition, which it
//   assembles, and those that touch a region of a Link constraint, whose Dofs
//   are defined by all the ranks (see Treatment_FemFormulation);
// - the elements that share a node with them: to know to which regions the
//   nodes, edges and facets of these elements belong (e.g. whether a node is
//   on a surface with a boundary condition), a rank must have all the elements
//   that contain them;
//
// with their nodes. The first rank then only keeps its own part
// (WHOLE_MESH_NEVER), unless the problem has something that it still does
// alone on the whole mesh: the post-processing that is not parallel, SaveMesh
// (WHOLE_MESH_ALWAYS), or the trees that are not built over the ranks, which
// it builds in the pre-processing and sends to the others
// (WHOLE_MESH_UNTIL_TREES: it only keeps its part after that); see
// Geo_SetWholeMeshOnFirstRank.
static WholeMeshOnFirstRank WholeMesh = WHOLE_MESH_ALWAYS;
void Geo_SetWholeMeshOnFirstRank(WholeMeshOnFirstRank whole)
{
  WholeMesh = whole;
}

// The mesh in the Gmsh model. A mesh file that is read with Gmsh is first in
// the Gmsh model; it is only left there if the problem uses the mesh in Gmsh
// afterwards (a field stored in a mesh-based view, data read with GmshRead;
// see Geo_SetMeshInGmsh), as it takes about as much memory as the mesh of
// GetDP. In that case a rank that only has its part of the mesh gets a Gmsh
// model with the elements of its partition (see Geo_AddPartitionToGmsh), the
// ones on which it evaluates and stores a field, instead of the whole mesh.
static bool MeshInGmsh = true;
void Geo_SetMeshInGmsh(bool needed) { MeshInGmsh = needed; }

// whether the model in which Gmsh reads the mesh file is kept (not within the
// program that runs the ONELAB server, see Geo_ReadFileWithGmsh)
static bool KeepGmshModel = true;

static bool Geo_CanDistributeMesh(const char *Name_AdaptFile)
{
  // in the run that does the pre-processing, or in a later one that reads the
  // Dofs that each rank had
  return (Opt.Pre || Dof_ReadsOwnSectionsPRE()) && Dof_UseLocalDofs() &&
         !Name_AdaptFile;
}

// The nodes or the elements of the mesh have changed (see GeometryVersion)
void Geo_GeometryChanged(struct GeoData *GeoData_P)
{
  if(GeoData_P) GeoData_P->GeometryVersion++;
}

// Leaves on the first rank the elements of its part of the mesh (those that
// Geo_SendParts found for it), with their nodes, edges and facets, if it still
// has the whole mesh until the trees are built (see Geo_SetFirstRankPart).
void Geo_KeepPartOnFirstRank(struct GeoData *GeoData_P)
{
  if(!GeoData_P->HasParts || !GeoData_P->FirstRankPart) return;
  Geo_GeometryChanged(GeoData_P);
  const int nElements = List_Nbr(GeoData_P->Elements);
  const int nNodes = List_Nbr(GeoData_P->Nodes);
  struct Geo_Node *node0 =
    nNodes ? (struct Geo_Node *)List_Pointer(GeoData_P->Nodes, 0) : NULL;
  std::vector<char> keepElement(nElements, 0), keepNode(nNodes, 0);
  std::vector<char> keepEdge(GeoData_P->NumCurrentEdge + 1, 0),
    keepFacet(GeoData_P->NumCurrentFacet + 1, 0);
  for(int e : *GeoData_P->FirstRankPart) {
    keepElement[e] = 1;
    struct Geo_Element *ge =
      (struct Geo_Element *)List_Pointer(GeoData_P->Elements, e);
    for(int k = 0; k < ge->NbrNodes; k++)
      keepNode[Geo_FindNode(GeoData_P, llabs(ge->NumNodes[k])) - node0] = 1;
    for(int k = 0; k < ge->NbrEdges; k++) keepEdge[llabs(ge->NumEdges[k])] = 1;
    for(int k = 0; k < ge->NbrFacets; k++)
      keepFacet[llabs(ge->NumFacets[k])] = 1;
  }
  List_T *elements = List_Create(GeoData_P->FirstRankPart->size() + 1, 1000,
                                 sizeof(struct Geo_Element));
  for(int e = 0; e < nElements; e++) {
    struct Geo_Element *ge =
      (struct Geo_Element *)List_Pointer(GeoData_P->Elements, e);
    if(keepElement[e])
      List_Add(elements, ge);
    else {
      Free(ge->NumNodes);
      Free(ge->NumEdges);
      Free(ge->NumFacets);
    }
  }
  List_T *nodes = List_Create(List_Nbr(elements) + 1, 1000, sizeof(struct Geo_Node));
  for(int i = 0; i < nNodes; i++)
    if(keepNode[i]) List_Add(nodes, &node0[i]);
  {
    // (with -cpu a message asks all the ranks for their time and memory)
    MessageLocalCpu localCpu(true);
    Message::Info("The first rank keeps its part of the mesh (%d elements out "
                  "of %d)", List_Nbr(elements), nElements);
  }
  List_Delete(GeoData_P->Elements);
  List_Delete(GeoData_P->Nodes);
  GeoData_P->Elements = elements;
  GeoData_P->Nodes = nodes;
  GeoData_P->NodeIndex->size = GeoData_P->ElementIndex->size = -1;
  GeoData_P->ElementOrder->clear();
  if(GeoData_P->EdgesXNodes) GeoData_P->EdgesXNodes->keepOnly(keepEdge);
  if(GeoData_P->FacetsXEdges) GeoData_P->FacetsXEdges->keepOnly(keepFacet);
  if(GeoData_P->Overlap) {
    auto &o = *GeoData_P->Overlap;
    o.erase(std::remove_if(o.begin(), o.end(),
                           [](const std::pair<int, long long> &p) {
                             return Geo_RankOfPartition(p.first) != 0;
                           }),
            o.end());
  }
  if(GeoData_P->SubdomainBoundary) {
    List_T *mine = List_Create(1000, 1000, sizeof(struct Geo_Element));
    List_T *others = List_Create(1000, 1000, sizeof(struct Geo_Element));
    for(int i = 0; i < List_Nbr(GeoData_P->SubdomainBoundary); i++) {
      struct Geo_Element *ge =
        (struct Geo_Element *)List_Pointer(GeoData_P->SubdomainBoundary, i);
      List_Add(Geo_RankOfPartition(ge->Partition) ? others : mine, ge);
    }
    List_Delete(GeoData_P->SubdomainBoundary);
    Geo_FreeElements(others);
    GeoData_P->SubdomainBoundary = mine;
  }
  delete GeoData_P->FirstRankPart;
  GeoData_P->FirstRankPart = NULL;
  GeoData_P->HasParts = false;
  GeoData_P->IsPart = true;
}

// The rank of a mesh partition, which assembles its elements and numbers its
// Dofs (see Dof_IsPartitionOfThisRank): the elements without partition go to
// the last rank, like the global equations
int Geo_RankOfPartition(int partition)
{
  int np = Message::GetCommSize();
  return (partition > 0) ? (partition - 1) % np : np - 1;
}

// The number of nodes of the whole mesh, when the ranks only have a part of
// it. A node between partitions is on several ranks: it is counted by the
// lowest of the ranks of the partitions of the elements that contain it. A
// rank that has one of these elements in its partitions has them all (it has
// the elements that share a node with its own, see Geo_SendParts), and thus
// knows whether it is this lowest rank, without asking the others. The nodes
// that are in no element of the rank that has them (in no element of the
// mesh, on a rank that has it all) are counted together on the first rank.
double Geo_CountNodesOverRanks(struct GeoData *GeoData_P)
{
  const int np = Message::GetCommSize(), me = Message::GetCommRank();
  const int nNodes = List_Nbr(GeoData_P->Nodes);
  struct Geo_Node *node0 =
    nNodes ? (struct Geo_Node *)List_Pointer(GeoData_P->Nodes, 0) : NULL;
  std::vector<int> lowest(nNodes, np);
  for(int e = 0; e < List_Nbr(GeoData_P->Elements); e++) {
    struct Geo_Element *ge =
      (struct Geo_Element *)List_Pointer(GeoData_P->Elements, e);
    const int rank = Geo_RankOfPartition(ge->Partition);
    for(int k = 0; k < ge->NbrNodes; k++) {
      int i = (int)(Geo_FindNode(GeoData_P, llabs(ge->NumNodes[k])) - node0);
      lowest[i] = std::min(lowest[i], rank);
    }
  }
  std::vector<double> count(1, 0.);
  std::vector<long long> inNoElement;
  for(int i = 0; i < nNodes; i++) {
    if(lowest[i] == me)
      count[0] += 1.;
    else if(lowest[i] == np)
      inNoElement.push_back(node0[i].Num);
  }
  Message::Gather(inNoElement, false);
  if(!me) {
    std::sort(inNoElement.begin(), inNoElement.end());
    count[0] += std::unique(inNoElement.begin(), inNoElement.end()) -
                inNoElement.begin();
  }
  Message::Gather(count, true);
  double total = 0.;
  for(double c : count) total += c;
  return total;
}

#if defined(HAVE_MPI)
// The positions of the elements of the part of the mesh of each rank, in the
// whole mesh
static std::vector<std::vector<int> >
Geo_ElementsOfRanks(struct GeoData *GeoData_P)
{
  const int np = Message::GetCommSize();
  const int nElements = List_Nbr(GeoData_P->Elements);
  const int nNodes = List_Nbr(GeoData_P->Nodes);
  struct Geo_Node *node0 = nNodes ?
    (struct Geo_Node *)List_Pointer(GeoData_P->Nodes, 0) : NULL;
  auto element = [&](int e) {
    return (struct Geo_Element *)List_Pointer(GeoData_P->Elements, e);
  };
  auto nodeIndex = [&](long long num) {
    return (int)(Geo_FindNode(GeoData_P, llabs(num)) - node0);
  };

  // the nodes of the regions of the Link constraints
  std::vector<char> onLink(nNodes, 0);
  std::unordered_set<int> linkRegions;
  Geo_GetLinkRegions(linkRegions);
  for(int e = 0; e < nElements && !linkRegions.empty(); e++) {
    struct Geo_Element *ge = element(e);
    if(!linkRegions.count(ge->Region)) continue;
    for(int k = 0; k < ge->NbrNodes; k++) onLink[nodeIndex(ge->NumNodes[k])] = 1;
  }

  // the ranks that define the Dofs of each element: the one of its partition,
  // or all of them if it touches a region of a Link constraint; this gives the
  // ranks that have each node in such an element ("all the ranks" is a flag)
  std::vector<std::vector<int> > ranksOfNode(nNodes);
  std::vector<char> allRanksOfNode(nNodes, 0);
  for(int e = 0; e < nElements; e++) {
    struct Geo_Element *ge = element(e);
    int rank = Geo_RankOfPartition(ge->Partition);
    bool all = false;
    for(int k = 0; k < ge->NbrNodes && !all; k++)
      all = onLink[nodeIndex(ge->NumNodes[k])];
    for(int k = 0; k < ge->NbrNodes; k++) {
      int i = nodeIndex(ge->NumNodes[k]);
      if(all)
        allRanksOfNode[i] = 1;
      else {
        std::vector<int> &r = ranksOfNode[i];
        if(std::find(r.begin(), r.end(), rank) == r.end()) r.push_back(rank);
      }
    }
  }

  // and the elements of higher dimension that contain an element of lower
  // dimension of the partition of a rank (e.g. a surface where it evaluates a
  // quantity with Trace, in the element on one side of it, which is not
  // always in the same partition), as they are elements whose Dofs it defines
  Geo_ForEachElementContaining(GeoData_P, [&](int lower, int top) {
    int rank = Geo_RankOfPartition(element(lower)->Partition);
    if(Geo_RankOfPartition(element(top)->Partition) != rank) {
      struct Geo_Element *ge = element(top);
      for(int k = 0; k < ge->NbrNodes; k++) {
        std::vector<int> &r = ranksOfNode[nodeIndex(ge->NumNodes[k])];
        if(std::find(r.begin(), r.end(), rank) == r.end()) r.push_back(rank);
      }
    }
    return true;
  });

  // and the elements of the overlap of its partition (see GeoData.Overlap),
  // whose Dofs it defines to extend its partition
  if(GeoData_P->Overlap) {
    for(auto &o : *GeoData_P->Overlap) {
      int e = Geo_FindElementIndex(GeoData_P, o.second);
      int rank = Geo_RankOfPartition(o.first);
      if(e < 0 || Geo_RankOfPartition(element(e)->Partition) == rank) continue;
      struct Geo_Element *ge = element(e);
      for(int k = 0; k < ge->NbrNodes; k++) {
        std::vector<int> &r = ranksOfNode[nodeIndex(ge->NumNodes[k])];
        if(std::find(r.begin(), r.end(), rank) == r.end()) r.push_back(rank);
      }
    }
  }

  // the elements of each rank: those that share a node with an element whose
  // Dofs it defines
  // (the ranks of an element are a few: no loop on all the ranks for each
  // element, which takes minutes for millions of elements on thousands of
  // ranks)
  std::vector<std::vector<int> > elementsOfRank(np);
  std::vector<int> ranks;
  for(int e = 0; e < nElements; e++) {
    struct Geo_Element *ge = element(e);
    bool all = false;
    ranks.clear();
    for(int k = 0; k < ge->NbrNodes && !all; k++) {
      int i = nodeIndex(ge->NumNodes[k]);
      if(allRanksOfNode[i]) all = true;
      for(int rank : ranksOfNode[i])
        if(std::find(ranks.begin(), ranks.end(), rank) == ranks.end())
          ranks.push_back(rank);
    }
    if(all) {
      for(int rank = 0; rank < np; rank++) elementsOfRank[rank].push_back(e);
    }
    else {
      for(int rank : ranks) elementsOfRank[rank].push_back(e);
    }
  }
  return elementsOfRank;
}

// The first rank keeps the whole mesh, or only until the trees are built (they
// are read from the .pre file after the pre-processing), or not at all
static void Geo_SetFirstRankPart(struct GeoData *GeoData_P,
                                 const std::vector<int> &part)
{
  GeoData_P->HasParts = true;
  if(WholeMesh == WHOLE_MESH_ALWAYS) return;
  GeoData_P->FirstRankPart = new std::vector<int>(part);
  if(WholeMesh == WHOLE_MESH_NEVER || !Opt.Pre)
    Geo_KeepPartOnFirstRank(GeoData_P);
}

static void Geo_SendParts(struct GeoData *GeoData_P)
{
  const int np = Message::GetCommSize();
  const int nNodes = List_Nbr(GeoData_P->Nodes);
  struct Geo_Node *node0 = nNodes ?
    (struct Geo_Node *)List_Pointer(GeoData_P->Nodes, 0) : NULL;
  auto element = [&](int e) {
    return (struct Geo_Element *)List_Pointer(GeoData_P->Elements, e);
  };
  auto nodeIndex = [&](long long num) {
    return (int)(Geo_FindNode(GeoData_P, llabs(num)) - node0);
  };
  std::vector<std::vector<int> > elementsOfRank =
    Geo_ElementsOfRanks(GeoData_P);

  // the overlap of the partitions of each rank, (partition, element number)
  // pairs, and the positions of the elements of the boundaries of its
  // subdomains (sorted by rank once, instead of a loop on all of them for each
  // rank)
  std::vector<std::vector<long long> > overlapOfRank(np);
  std::vector<std::vector<int> > boundaryOfRank(np);
  if(GeoData_P->Overlap) {
    for(auto &o : *GeoData_P->Overlap) {
      std::vector<long long> &overlap =
        overlapOfRank[Geo_RankOfPartition(o.first)];
      overlap.push_back(o.first);
      overlap.push_back(o.second);
    }
  }
  for(int i = 0; i < List_Nbr(GeoData_P->SubdomainBoundary); i++) {
    struct Geo_Element *ge =
      (struct Geo_Element *)List_Pointer(GeoData_P->SubdomainBoundary, i);
    boundaryOfRank[Geo_RankOfPartition(ge->Partition)].push_back(i);
  }

  std::vector<int> stamp(nNodes, 0);
  for(int rank = 1; rank < np; rank++) {
    // (the numbers of the elements and of their nodes are in 64 bits)
    std::vector<long long> ints;
    std::vector<int> nodes;
    for(int e : elementsOfRank[rank]) {
      struct Geo_Element *ge = element(e);
      long long head[6] = {ge->Num,       ge->Type,
                           ge->Region,    ge->ElementaryRegion,
                           ge->Partition, ge->NbrNodes};
      ints.insert(ints.end(), head, head + 6);
      ints.insert(ints.end(), ge->NumNodes, ge->NumNodes + ge->NbrNodes);
      for(int k = 0; k < ge->NbrNodes; k++) {
        int i = nodeIndex(ge->NumNodes[k]);
        if(stamp[i] != rank) {
          stamp[i] = rank;
          nodes.push_back(i);
        }
      }
    }
    std::sort(nodes.begin(), nodes.end());
    std::vector<long long> nums(nodes.size());
    std::vector<double> reals(3 * nodes.size() + 7);
    for(std::size_t i = 0; i < nodes.size(); i++) {
      nums[i] = node0[nodes[i]].Num;
      reals[3 * i] = node0[nodes[i]].x;
      reals[3 * i + 1] = node0[nodes[i]].y;
      reals[3 * i + 2] = node0[nodes[i]].z;
    }
    double box[7] = {GeoData_P->Xmin, GeoData_P->Xmax, GeoData_P->Ymin,
                     GeoData_P->Ymax, GeoData_P->Zmin, GeoData_P->Zmax,
                     GeoData_P->CharacteristicLength};
    std::copy(box, box + 7, reals.end() - 7);
    // the overlap of its partitions
    const std::vector<long long> &overlap = overlapOfRank[rank];
    // and the elements of the boundaries of its subdomains (as the elements)
    std::vector<long long> boundary;
    for(int i : boundaryOfRank[rank]) {
      struct Geo_Element *ge =
        (struct Geo_Element *)List_Pointer(GeoData_P->SubdomainBoundary, i);
      long long head[6] = {ge->Num,       ge->Type,
                           ge->Region,    ge->ElementaryRegion,
                           ge->Partition, ge->NbrNodes};
      boundary.insert(boundary.end(), head, head + 6);
      boundary.insert(boundary.end(), ge->NumNodes, ge->NumNodes + ge->NbrNodes);
    }
    long long sizes[7] = {(long long)elementsOfRank[rank].size(),
                          (long long)ints.size(), (long long)nodes.size(),
                          (long long)GeoData_P->Dimension,
                          (long long)GeoData_P->NbrPartitions,
                          GeoData_P->Overlap ? (long long)overlap.size() : -1,
                          (long long)boundary.size()};
    if(ints.size() > 2000000000u || reals.size() > 2000000000u) {
      Message::Error("The part of the mesh of rank %d is too large to be sent",
                     rank);
      return;
    }
    MPI_Send(sizes, 7, MPI_LONG_LONG, rank, 0, MPI_COMM_WORLD);
    MPI_Send(ints.empty() ? NULL : &ints[0], (int)ints.size(), MPI_LONG_LONG,
             rank, 0, MPI_COMM_WORLD);
    MPI_Send(nums.empty() ? NULL : &nums[0], (int)nums.size(), MPI_LONG_LONG,
             rank, 0, MPI_COMM_WORLD);
    MPI_Send(&reals[0], (int)reals.size(), MPI_DOUBLE, rank, 0, MPI_COMM_WORLD);
    if(!overlap.empty())
      MPI_Send(&overlap[0], (int)overlap.size(), MPI_LONG_LONG, rank, 0,
               MPI_COMM_WORLD);
    if(!boundary.empty())
      MPI_Send(&boundary[0], (int)boundary.size(), MPI_LONG_LONG, rank, 0,
               MPI_COMM_WORLD);
  }
  Geo_SetFirstRankPart(GeoData_P, elementsOfRank[0]);
}

static void Geo_ReceivePart(struct GeoData *GeoData_P)
{
  long long sizes[7];
  MPI_Recv(sizes, 7, MPI_LONG_LONG, 0, 0, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
  std::vector<long long> ints(sizes[1] + 1), nums(sizes[2] + 1);
  std::vector<double> reals(3 * sizes[2] + 7);
  MPI_Recv(&ints[0], (int)sizes[1], MPI_LONG_LONG, 0, 0, MPI_COMM_WORLD,
           MPI_STATUS_IGNORE);
  MPI_Recv(&nums[0], (int)sizes[2], MPI_LONG_LONG, 0, 0, MPI_COMM_WORLD,
           MPI_STATUS_IGNORE);
  MPI_Recv(&reals[0], (int)reals.size(), MPI_DOUBLE, 0, 0, MPI_COMM_WORLD,
           MPI_STATUS_IGNORE);
  if(sizes[5] >= 0) {
    std::vector<long long> overlap(sizes[5]);
    if(sizes[5])
      MPI_Recv(&overlap[0], (int)sizes[5], MPI_LONG_LONG, 0, 0, MPI_COMM_WORLD,
               MPI_STATUS_IGNORE);
    GeoData_P->Overlap = new std::vector<std::pair<int, long long> >;
    for(long long i = 0; i + 1 < sizes[5]; i += 2)
      GeoData_P->Overlap->push_back({(int)overlap[i], overlap[i + 1]});
  }
  if(sizes[6] > 0) {
    std::vector<long long> b(sizes[6]);
    MPI_Recv(&b[0], (int)sizes[6], MPI_LONG_LONG, 0, 0, MPI_COMM_WORLD,
             MPI_STATUS_IGNORE);
    GeoData_P->SubdomainBoundary =
      List_Create(1000, 1000, sizeof(struct Geo_Element));
    for(long long i = 0; i < sizes[6];) {
      struct Geo_Element ge;
      ge.Num = b[i];
      ge.Type = (int)b[i + 1];
      ge.Region = (int)b[i + 2];
      ge.ElementaryRegion = (int)b[i + 3];
      ge.Partition = (int)b[i + 4];
      ge.NbrNodes = (int)b[i + 5];
      ge.NumNodes = (long long *)Malloc(ge.NbrNodes * sizeof(long long));
      memcpy(ge.NumNodes, &b[i + 6], ge.NbrNodes * sizeof(long long));
      ge.NbrEdges = ge.NbrFacets = 0;
      ge.NumEdges = ge.NumFacets = NULL;
      List_Add(GeoData_P->SubdomainBoundary, &ge);
      i += 6 + ge.NbrNodes;
    }
  }

  GeoData_P->Nodes = List_Create(sizes[2] + 1, 1000, sizeof(struct Geo_Node));
  for(long long i = 0; i < sizes[2]; i++) {
    struct Geo_Node node;
    node.Num = nums[i];
    node.x = reals[3 * i];
    node.y = reals[3 * i + 1];
    node.z = reals[3 * i + 2];
    List_Add(GeoData_P->Nodes, &node);
  }
  const double *box = &reals[3 * sizes[2]];
  GeoData_P->Xmin = box[0];
  GeoData_P->Xmax = box[1];
  GeoData_P->Ymin = box[2];
  GeoData_P->Ymax = box[3];
  GeoData_P->Zmin = box[4];
  GeoData_P->Zmax = box[5];
  GeoData_P->CharacteristicLength = box[6];
  GeoData_P->Dimension = (int)sizes[3];
  GeoData_P->NbrPartitions = (int)sizes[4];

  GeoData_P->Elements =
    List_Create(sizes[0] + 1, 1000, sizeof(struct Geo_Element));
  const long long *p = &ints[0];
  for(long long e = 0; e < sizes[0]; e++) {
    struct Geo_Element ge;
    ge.Num = p[0];
    ge.Type = (int)p[1];
    ge.Region = (int)p[2];
    ge.ElementaryRegion = (int)p[3];
    ge.Partition = (int)p[4];
    ge.NbrNodes = (int)p[5];
    ge.NumNodes = (long long *)Malloc(ge.NbrNodes * sizeof(long long));
    memcpy(ge.NumNodes, p + 6, ge.NbrNodes * sizeof(long long));
    ge.NbrEdges = ge.NbrFacets = 0;
    ge.NumEdges = ge.NumFacets = NULL;
    List_Add(GeoData_P->Elements, &ge);
    p += 6 + ge.NbrNodes;
  }
  GeoData_P->IsPart = true;
}

#if defined(HAVE_GMSH)
// A mesh that Gmsh has partitioned in one file for each partition, with its
// ghost cells (gmsh -part n -part_split -part_ghosts -setnumber
// Mesh.PartitionSplitLocalBrep 1, which writes name_1.msh, ..., name_n.msh for
// name.msh), is read without the first rank: each rank reads the file of its
// partition, which has its elements and those of the other partitions that
// share a node with them, i.e. the part of the mesh that Geo_SendParts gives
// it. With PartitionSplitLocalBrep, a file only has the entities of the model
// that its partition needs, instead of those of the whole model.
//
// These files are used if there is one for each rank, unless the problem needs
// more: the whole mesh on the first rank (see Geo_SetWholeMeshOnFirstRank),
// which these files do not give it, or the regions of the Link constraints on
// all the ranks.
static std::string Geo_NameOfPartFile(const char *Name, int part)
{
  std::string base(Name);
  std::size_t dot = base.rfind('.');
  std::string ext = (dot == std::string::npos) ? "" : base.substr(dot);
  if(dot != std::string::npos) base.resize(dot);
  return base + "_" + std::to_string(part) + ext;
}

static bool Geo_FileExists(const std::string &name)
{
  FILE *fp = FOpen(name.c_str(), "rb");
  if(fp) fclose(fp);
  return fp != NULL;
}

// Whether the problem lets each rank read the file of its partition (on the
// first rank, which tells it to the user if not): not if the first rank needs
// the whole mesh, for the whole run or to build the trees that are not built
// over the ranks in the pre-processing (see Generate_TreesOverRanks)
static bool Geo_CanReadPart()
{
  std::unordered_set<int> linkRegions;
  Geo_GetLinkRegions(linkRegions);
  const char *need = NULL;
  if(WholeMesh == WHOLE_MESH_ALWAYS)
    need = "the whole mesh on the first rank";
  else if(WholeMesh == WHOLE_MESH_UNTIL_TREES && Opt.Pre)
    need = "a tree, built on the whole mesh";
  else if(!linkRegions.empty())
    need = "a Link constraint";
  if(need)
    Message::Info("The mesh files of the partitions are not used (the problem "
                  "has %s)", need);
  return !need;
}

static bool Geo_HasPartFiles(const char *Name)
{
  int use = 0;
  if(!Message::GetCommRank()) {
    int np = Message::GetCommSize();
    if(Geo_FileExists(Geo_NameOfPartFile(Name, np)) &&
       !Geo_FileExists(Geo_NameOfPartFile(Name, np + 1)))
      use = Geo_CanReadPart();
  }
  MPI_Bcast(&use, 1, MPI_INT, 0, MPI_COMM_WORLD);
  return use;
}

// Completes the part of the mesh that a rank has read, with its elements (of
// its partition) and its ghost cells (of other partitions)
static void Geo_EndReadPart(struct GeoData *GeoData_P, const char *Name,
                            const char *how)
{
  const int np = Message::GetCommSize(), me = Message::GetCommRank();
  long long count[2] = {0, 0};
  for(int e = 0; e < List_Nbr(GeoData_P->Elements); e++)
    count[Geo_RankOfPartition(((struct Geo_Element *)List_Pointer(
                                 GeoData_P->Elements, e))
                                ->Partition) == me ? 0 : 1]++;
  long long mine = count[0];
  MPI_Allreduce(MPI_IN_PLACE, count, 2, MPI_LONG_LONG, MPI_SUM, MPI_COMM_WORLD);
  if(!mine || !count[1])
    Message::Error("'%s' is not the mesh of partition %d out of %d with its "
                   "ghost cells (%s)", Name, me + 1, np, how);
  Message::Info("%lld elements in the %d partitions", count[0], np);

  // the box and the dimension of the whole mesh
  double low[3] = {GeoData_P->Xmin, GeoData_P->Ymin, GeoData_P->Zmin};
  double high[3] = {GeoData_P->Xmax, GeoData_P->Ymax, GeoData_P->Zmax};
  if(!List_Nbr(GeoData_P->Nodes))
    for(int i = 0; i < 3; i++) {
      low[i] = 1e200;
      high[i] = -1e200;
    }
  MPI_Allreduce(MPI_IN_PLACE, low, 3, MPI_DOUBLE, MPI_MIN, MPI_COMM_WORLD);
  MPI_Allreduce(MPI_IN_PLACE, high, 3, MPI_DOUBLE, MPI_MAX, MPI_COMM_WORLD);
  MPI_Allreduce(MPI_IN_PLACE, &GeoData_P->Dimension, 1, MPI_DOUBLE, MPI_MAX,
                MPI_COMM_WORLD);
  GeoData_P->Xmin = low[0];
  GeoData_P->Ymin = low[1];
  GeoData_P->Zmin = low[2];
  GeoData_P->Xmax = high[0];
  GeoData_P->Ymax = high[1];
  GeoData_P->Zmax = high[2];
  GeoData_P->CharacteristicLength =
    sqrt(SQU(high[0] - low[0]) + SQU(high[1] - low[1]) + SQU(high[2] - low[2]));
  if(!GeoData_P->CharacteristicLength) GeoData_P->CharacteristicLength = 1.;
  GeoData_P->NbrPartitions = np;
  GeoData_P->IsPart = true;
}

// Reads the file of the partition of the rank, if the files of all the ranks
// have their ghost cells. With the overlap of the mesh partitions as well, if
// it is used (gmsh -part n -part_split -part_ghosts -overlap 1), the ghost
// cells are those of the partition and its overlap, i.e. all the elements that
// share a node with an element of the subdomain of the rank, which it needs
// (see Geo_ElementsOfRanks). Files with an overlap instead of the ghost cells
// only have the elements of the other partitions that are of the dimension of
// the mesh: not those on a boundary or on an electrode that share a node with
// the partition.
static bool Geo_ReadPartFile(struct GeoData *GeoData_P, const char *Name)
{
  const int np = Message::GetCommSize(), part = Message::GetCommRank() + 1;
  std::string partName = Geo_NameOfPartFile(Name, part);
  std::string how = "gmsh -part " + std::to_string(np) +
                    " -part_split -part_ghosts -setnumber "
                    "Mesh.PartitionSplitLocalBrep 1";
  // (not with gmsh::clear(), which would also remove the views that Gmsh
  // already has, e.g. those read with -gmshread)
  Geo_OwnGmshModel own;
  gmsh::merge(partName);
  std::vector<std::size_t> ghosts;
  std::vector<int> partitions;
  gmsh::model::mesh::getGhostElements(part, ghosts, partitions);
  int all = !ghosts.empty();
  MPI_Allreduce(MPI_IN_PLACE, &all, 1, MPI_INT, MPI_MIN, MPI_COMM_WORLD);
  if(!all) {
    if(part == 1)
      Message::Warning("The mesh files of the partitions are not used (they "
                       "do not all have ghost cells: %s)", how.c_str());
    return false;
  }
  Geo_ReadFileWithGmsh(GeoData_P, true);
  Geo_EndReadPart(GeoData_P, partName.c_str(), how.c_str());
  return true;
}
#endif
#endif

// A new Gmsh model with the elements of the partition of this rank (with
// their numbers, in the entities and the physical groups of their regions)
// and their nodes: the mesh in Gmsh of a rank that only has its part of the
// mesh, whether it has read it, in the file of its partition or in the whole
// mesh, or received it. The model that Gmsh reads from a file is not used for
// that: removing the other elements from it would leave those of the partition
// scattered in memory, which would hardly be released.
static void Geo_AddPartitionToGmsh(struct GeoData *GeoData_P)
{
#if defined(HAVE_GMSH)
  if(Opt.CalledWithOnelabServer) return;
  const int me = Message::GetCommRank();
  // the elements by entity (dimension, tag) and type, and the entities of the
  // regions (dimension, physical tag)
  std::map<std::vector<int>,
           std::pair<std::vector<std::size_t>, std::vector<std::size_t> > >
    elements;
  std::map<std::pair<int, int>, std::set<int> > regions;
  std::vector<std::size_t> nodeTags;
  for(int i = 0; i < List_Nbr(GeoData_P->Elements); i++) {
    struct Geo_Element *e =
      (struct Geo_Element *)List_Pointer(GeoData_P->Elements, i);
    if(Geo_RankOfPartition(e->Partition) != me) continue;
    const int type = GetDP2Gmsh(e->Type);
    if(type <= 0 || e->ElementaryRegion <= 0) continue;
    const int dim = Geo_GetDimOfElement(e->Type);
    auto &block = elements[{dim, e->ElementaryRegion, type}];
    block.first.push_back(e->Num);
    for(int j = 0; j < e->NbrNodes; j++) {
      block.second.push_back(llabs(e->NumNodes[j]));
      nodeTags.push_back(llabs(e->NumNodes[j]));
    }
    if(e->Region > 0) regions[{dim, e->Region}].insert(e->ElementaryRegion);
  }
  std::sort(nodeTags.begin(), nodeTags.end());
  nodeTags.erase(std::unique(nodeTags.begin(), nodeTags.end()), nodeTags.end());
  std::vector<double> coord;
  coord.reserve(3 * nodeTags.size());
  for(std::size_t tag : nodeTags) {
    struct Geo_Node *n = Geo_FindNode(GeoData_P, (long long)tag);
    if(!n) {
      Message::Error("Unknown node %lld in the mesh", (long long)tag);
      return;
    }
    coord.insert(coord.end(), {n->x, n->y, n->z});
  }

  gmsh::model::add(GeoData_P->Name ? GeoData_P->Name : "");
  std::set<std::pair<int, int> > entities;
  for(auto &b : elements) entities.insert({b.first[0], b.first[1]});
  for(auto &e : entities) gmsh::model::addDiscreteEntity(e.first, e.second);
  if(!entities.empty()) {
    // (all the nodes in the last entity, of the highest dimension, then each
    // one in the entity of lowest dimension that has it)
    gmsh::model::mesh::addNodes(entities.rbegin()->first,
                                entities.rbegin()->second, nodeTags, coord);
    for(auto &b : elements)
      gmsh::model::mesh::addElementsByType(b.first[1], b.first[2],
                                           b.second.first, b.second.second);
    gmsh::model::mesh::reclassifyNodes();
  }
  for(auto &r : regions)
    gmsh::model::addPhysicalGroup(
      r.first.first, std::vector<int>(r.second.begin(), r.second.end()),
      r.first.second);
  if(!me)
    Message::Info("Each rank has the elements of its partition in Gmsh");
#endif
}

int Geo_AddGeoData(List_T *GeoData_L, const char *Name_MshFile,
                   const char *Name_DefaultMshFile, const char *Name_AdaptFile,
                   const char *Name_DefaultAdaptFile)
{
  struct GeoData GeoData_S;
  int i;

  if(!Name_MshFile) Name_MshFile = Name_DefaultMshFile;
  if(!Name_AdaptFile) Name_AdaptFile = Name_DefaultAdaptFile;

  if((i = List_ISearchSeq(GeoData_L, (void *)Name_MshFile, fcmp_GeoData_Name)) <
     0) {
    Message::Info("Loading Geometric data '%s'", Name_MshFile);
    i = List_Nbr(GeoData_L);
    Geo_InitGeoData(&GeoData_S, i, Name_MshFile);
    if(Message::GetInfoCpu()) Message::MarkOperationCpu("ReadMeshFile");
    bool distribute = Geo_CanDistributeMesh(Name_AdaptFile);
    // the messages of the first rank (with -cpu they ask all the ranks for
    // their time and memory) are then not reached by the others
    MessageLocalCpu localCpu(distribute);
    bool partFiles = false;
#if defined(HAVE_MPI) && defined(HAVE_GMSH)
    if(distribute && Geo_HasPartFiles(Name_MshFile))
      partFiles = Geo_ReadPartFile(&GeoData_S, Name_MshFile);
#endif
    // a rank that keeps the whole mesh has it in Gmsh as it is read; one that
    // only keeps its part has its partition there
    const bool partInGmsh =
      distribute && (partFiles || Message::GetCommRank() ||
                     WholeMesh != WHOLE_MESH_ALWAYS);
    if(!partFiles && (!distribute || !Message::GetCommRank())) {
      KeepGmshModel = MeshInGmsh && !partInGmsh;
      Geo_OpenFile(Name_MshFile, "rb");
      Geo_ReadFile(&GeoData_S);
      Geo_CloseFile();
      Geo_SetPartitions(&GeoData_S);
    }
#if defined(HAVE_MPI)
    if(distribute && !partFiles) {
      if(!Message::GetCommRank()) {
        Message::Info("Sending their part of the mesh to the other ranks");
        Geo_SendParts(&GeoData_S);
      }
      else
        Geo_ReceivePart(&GeoData_S);
    }
#endif
    if(MeshInGmsh && partInGmsh) Geo_AddPartitionToGmsh(&GeoData_S);
    if(Message::GetInfoCpu()) Message::MarkOperationCpu("");

    if(Name_AdaptFile) {
      Message::Info("Loading Adaptation data '%s'", Name_AdaptFile);
      Geo_OpenFile(Name_AdaptFile, "r");
      // (the adaptation data are attached to the elements of the current mesh)
      struct GeoData *Previous = Current.GeoData;
      Current.GeoData = &GeoData_S;
      Geo_ReadFileAdapt(&GeoData_S);
      Current.GeoData = Previous;
      Geo_CloseFile();
    }
    List_Add(GeoData_L, &GeoData_S);
  }

  return (i);
}

int fcmp_GeoData_Name(const void *a, const void *b)
{
  return (strcmp((char *)a, ((struct GeoData *)b)->Name));
}

void Geo_InitGeoData(struct GeoData *GeoData_P, int Num, const char *Name)
{
  GeoData_P->Num = Num;
  GeoData_P->Name = Name;

  GeoData_P->Nodes = NULL;
  GeoData_P->Elements = NULL;
  GeoData_P->GeometryVersion = 0;
  GeoData_P->Moved = false;

  GeoData_P->NumCurrentEdge = GeoData_P->NumCurrentFacet = 0;
  GeoData_P->EdgesXNodes = new GeoEntityTable;
  GeoData_P->FacetsXEdges = new GeoEntityTable;

  GeoData_P->NodesXElements = NULL;

  GeoData_P->GroupForPRE = GeoData_P->GroupForPREByRank = NULL;

  GeoData_P->ElementSearch = NULL;

  GeoData_P->H = GeoData_P->P = NULL;

  GeoData_P->PeriodicNodes = NULL;
  GeoData_P->TreeLinks = NULL;

  GeoData_P->HasMovingBand = false;

  GeoData_P->NodeIndex = new Geo_NumberIndex;
  GeoData_P->ElementIndex = new Geo_NumberIndex;
  GeoData_P->ElementOrder = new std::vector<int>;

  GeoData_P->HasParts = GeoData_P->IsPart = false;
  GeoData_P->FirstRankPart = NULL;
  GeoData_P->Overlap = NULL;
  GeoData_P->SubdomainBoundary = NULL;
  GeoData_P->EntitiesLevel = 0;
}

// frees a list of elements
static void Geo_FreeElements(List_T *elements)
{
  for(int i = 0; i < List_Nbr(elements); i++) {
    Geo_Element *e = (Geo_Element *)List_Pointer(elements, i);
    Free(e->NumNodes);
    Free(e->NumEdges);
    Free(e->NumFacets);
  }
  List_Delete(elements);
}

void Geo_FreeGeoData(struct GeoData *GeoData_P)
{
  Message::Debug("Freeing GeoData %d", GeoData_P->Num);
  List_Delete(GeoData_P->Nodes);
  Geo_FreeElements(GeoData_P->Elements);
  delete GeoData_P->EdgesXNodes;
  delete GeoData_P->FacetsXEdges;
  delete GeoData_P->NodeIndex;
  delete GeoData_P->ElementIndex;
  delete GeoData_P->ElementOrder;
  delete GeoData_P->FirstRankPart;
  delete GeoData_P->Overlap;
  delete GeoData_P->PeriodicNodes;
  delete GeoData_P->TreeLinks;
  Geo_FreeElements(GeoData_P->SubdomainBoundary);
  if(GeoData_P->NodesXElements) {
    Tree_Action(GeoData_P->NodesXElements, free_E2XE1);
    Tree_Delete(GeoData_P->NodesXElements);
  }
  List_Delete(GeoData_P->GroupForPRE);
  List_Delete(GeoData_P->GroupForPREByRank);
  Free_ElementSearch(GeoData_P);
  Free(GeoData_P->H);
  Free(GeoData_P->P);
}

void Geo_OpenFile(const char *Name, const char *Mode)
{
  File_GEO = FOpen(Name, Mode);
  name = Name;

  if(!File_GEO) Message::Error("Unable to open file '%s'", Name);
}

void Geo_CloseFile(void) { fclose(File_GEO); }

int Geo_GetNbNodesPerElement(int Type)
{
  switch(Type) {
  case POINT_ELEMENT: return 1;

  case LINE: return 2;
  case TRIANGLE: return 3;
  case QUADRANGLE: return 4;
  case TETRAHEDRON: return 4;
  case HEXAHEDRON: return 8;
  case PRISM: return 6;
  case PYRAMID: return 5;

  case LINE_2: return 3;
  case TRIANGLE_2: return 6;
  case QUADRANGLE_2: return 9;
  case TETRAHEDRON_2: return 10;
  case HEXAHEDRON_2: return 27;
  case PRISM_2: return 18;
  case PYRAMID_2: return 14;
  case QUADRANGLE_2_8N: return 8;
  case HEXAHEDRON_2_20N: return 20;
  case PRISM_2_15N: return 15;
  case PYRAMID_2_13N: return 13;

  case LINE_3: return 4;
  case TRIANGLE_3: return 10;
  case QUADRANGLE_3: return 16;
  case TETRAHEDRON_3: return 20;
  case HEXAHEDRON_3: return 64;
  case PRISM_3: return 40;
  case PYRAMID_3: return 30;

  case LINE_4: return 5;
  case TRIANGLE_4: return 15;
  case QUADRANGLE_4: return 25;
  case TETRAHEDRON_4: return 35;
  case HEXAHEDRON_4: return 125;
  case PRISM_4:
    return 75;

  default: Message::Error("Unknown type of Element"); return -1;
  }
}

int Geo_GetDimOfElement(int Type)
{
  switch(Type) {
  case POINT_ELEMENT: return 0;

  case LINE: return 1;
  case TRIANGLE: return 2;
  case QUADRANGLE: return 2;
  case TETRAHEDRON: return 3;
  case HEXAHEDRON: return 3;
  case PRISM: return 3;
  case PYRAMID: return 3;

  case LINE_2: return 1;
  case TRIANGLE_2: return 2;
  case QUADRANGLE_2: return 2;
  case TETRAHEDRON_2: return 3;
  case HEXAHEDRON_2: return 3;
  case PRISM_2: return 3;
  case PYRAMID_2: return 3;
  case QUADRANGLE_2_8N: return 2;
  case HEXAHEDRON_2_20N: return 3;
  case PRISM_2_15N: return 3;
  case PYRAMID_2_13N: return 3;

  case LINE_3: return 1;
  case TRIANGLE_3: return 2;
  case QUADRANGLE_3: return 2;
  case TETRAHEDRON_3: return 3;
  case HEXAHEDRON_3: return 3;
  case PRISM_3: return 3;
  case PYRAMID_3: return 3;

  case LINE_4: return 1;
  case TRIANGLE_4: return 2;
  case QUADRANGLE_4: return 2;
  case TETRAHEDRON_4: return 3;
  case HEXAHEDRON_4: return 3;
  case PRISM_4: return 3;
  default: Message::Error("Unknown type of Element"); return -1;
  }
}

void Geo_ReverseElement(Geo_Element *Geo_Element)
{
  long long tmp;
  switch(Geo_Element->Type) {
  case POINT_ELEMENT: break;
  case LINE:
  case LINE_2:
    tmp = Geo_Element->NumNodes[0];
    Geo_Element->NumNodes[0] = Geo_Element->NumNodes[1];
    Geo_Element->NumNodes[1] = tmp;
    break;
  case TRIANGLE:
    tmp = Geo_Element->NumNodes[1];
    Geo_Element->NumNodes[1] = Geo_Element->NumNodes[2];
    Geo_Element->NumNodes[2] = tmp;
    break;
  case TRIANGLE_2:
    tmp = Geo_Element->NumNodes[1];
    Geo_Element->NumNodes[1] = Geo_Element->NumNodes[2];
    Geo_Element->NumNodes[2] = tmp;
    tmp = Geo_Element->NumNodes[3 + 0];
    Geo_Element->NumNodes[3] = Geo_Element->NumNodes[5];
    Geo_Element->NumNodes[5] = tmp;
    break;
  case QUADRANGLE:
    tmp = Geo_Element->NumNodes[1];
    Geo_Element->NumNodes[1] = Geo_Element->NumNodes[3];
    Geo_Element->NumNodes[3] = tmp;
    break;
  case QUADRANGLE_2:
  case QUADRANGLE_2_8N:
    tmp = Geo_Element->NumNodes[1];
    Geo_Element->NumNodes[1] = Geo_Element->NumNodes[3];
    Geo_Element->NumNodes[3] = tmp;
    tmp = Geo_Element->NumNodes[4 + 0];
    Geo_Element->NumNodes[4] = Geo_Element->NumNodes[7];
    Geo_Element->NumNodes[7] = tmp;
    tmp = Geo_Element->NumNodes[5];
    Geo_Element->NumNodes[5] = Geo_Element->NumNodes[6];
    Geo_Element->NumNodes[6] = tmp;
    break;
  default:
    Message::Error("Unknown type of element (%d) to reverse",
                   Geo_Element->Type);
    break;
  }
}

void Geo_SaveMesh(struct GeoData *GeoData_P, List_T *InitialList,
                  char *FileName)
{
  FILE *file;
  struct Geo_Node Geo_Node;
  struct Geo_Node *Geo_Node_P;
  struct Geo_Element Geo_Element;
  struct GeoData GeoData;
  int fcmp_int(const void *a, const void *b);

  GeoData.Nodes = List_Create(1000, 1000, sizeof(struct Geo_Node));
  GeoData.Elements = List_Create(1000, 1000, sizeof(struct Geo_Element));

  for(int i = 0; i < List_Nbr(GeoData_P->Elements); i++) {
    List_Read(GeoData_P->Elements, i, &Geo_Element);
    if(List_Search(InitialList, &Geo_Element.Region, fcmp_int)) {
      List_Add(GeoData.Elements, &Geo_Element);
      for(int j = 0; j < Geo_Element.NbrNodes; j++)
        if(!List_Search(GeoData.Nodes,
                        Geo_Node_P =
                          Geo_GetGeoNodeOfNum(Geo_Element.NumNodes[j]),
                        fcmp_Nod))
          List_Add(GeoData.Nodes, Geo_Node_P);
    }
  }

  file = FOpen(FileName, "w");
  if(!file) {
    Message::Error("Could not open file '%s'", FileName);
    return;
  }
  Message::Info("Saving mesh in file \"%s\" (%d nodes, %d elements)", FileName,
                List_Nbr(GeoData.Nodes), List_Nbr(GeoData.Elements));
  fprintf(file, "$NOD\n%d\n", List_Nbr(GeoData.Nodes));
  for(int i = 0; i < List_Nbr(GeoData.Nodes); i++) {
    List_Read(GeoData.Nodes, i, &Geo_Node);
    fprintf(file, "%lld %.16g %.16g %.16g\n", Geo_Node.Num, Geo_Node.x,
            Geo_Node.y, Geo_Node.z);
  }
  fprintf(file, "$ENDNOD\n$ELM\n%d\n", List_Nbr(GeoData.Elements));
  for(int i = 0; i < List_Nbr(GeoData.Elements); i++) {
    List_Read(GeoData.Elements, i, &Geo_Element);
    int Type = GetDP2Gmsh(Geo_Element.Type);
    fprintf(file, "%lld %d %d %d %d ", Geo_Element.Num, Type,
            Geo_Element.Region, Geo_Element.Region, Geo_Element.NbrNodes);
    for(int j = 0; j < Geo_Element.NbrNodes; j++)
      fprintf(file, "%lld ", Geo_Element.NumNodes[j]);
    fprintf(file, "\n");
  }
  fprintf(file, "$ENDELM\n");
  fclose(file);

  List_Delete(GeoData.Nodes);
  List_Delete(GeoData.Elements);
}

static std::string ExtractDoubleQuotedString(const char *str, int len)
{
  char *c = strstr((char *)str, "\"");
  if(!c) return "";
  std::string ret;
  for(int i = 1; i < len; i++) {
    if(c[i] == '"' || c[i] == EOF || c[i] == '\n' || c[i] == '\r') break;
    ret.push_back(c[i]);
  }
  return ret;
}

static void Geo_SnapNodes(struct GeoData *GeoData_P)
{
  // 2D meshes used for axisymmetric calculations should have the minimum
  // x-coordinate *exactly* equal to 0: snap x coordinate of all vertices of 2D
  // meshes with fabs(x) < 1e-13 to 0.
  if(GeoData_P->Dimension != DIM_2D || fabs(GeoData_P->Xmin) > 1e-13) return;
  int snaps = 0;
  for(int i = 0; i < List_Nbr(GeoData_P->Nodes); i++) {
    Geo_Node *n = (Geo_Node *)List_Pointer(GeoData_P->Nodes, i);
    if(fabs(n->x) < 1e-13) {
      n->x = 0.;
      snaps++;
    }
  }
  if(snaps)
    Message::Info(3, "Snapped x coordinate of %d node%s to 0", snaps,
                  (snaps > 1) ? "s" : "");
}

// The overlap of the mesh partitions (gmsh -part n -overlap k): for each
// partition, the elements of the other partitions that it extends to, k layers
// of elements of the dimension of the mesh around it (sharing a node). Gmsh
// stores them in overlap entities, one for each partition and each entity of
// the model, with copies of the elements: same numbers, and no physical group,
// so that they are not read as elements of the mesh (they would have the
// numbers of the originals). Only the (partition, number) of the originals are
// kept, in GeoData.Overlap: the elements of the mesh are not changed.
//
// Gmsh also creates the boundaries of the overlaps, i.e. of the subdomains
// (Gamma_i, where an optimized Schwarz method has its transmission
// conditions), with new elements of the dimension of the mesh minus one, in
// entities of the partition of the subdomain: those inside an entity of the
// model (getOverlapBoundary) and those on an interface between two of them
// (getOverlapInterfaceBoundary). They are kept in GeoData.SubdomainBoundary,
// apart from the mesh. (The overlaps of the entities of lower dimension, also
// new elements, are not used.) Without overlap in the mesh, or when it is not
// asked for (Opt.MeshOverlap), the subdomains are the partitions and their
// boundaries the interfaces between two partitions, once for each of them.
//
// A rank that reads the file of its partition (part) only reads the overlap
// and the boundary of its own subdomain, which is all that this file has of
// them.
#if defined(HAVE_GMSH)
static void Geo_ReadOverlap(struct GeoData *GeoData_P,
                            const gmsh::vectorpair &dimTags, std::size_t maxTag,
                            bool part)
{
  if(GeoData_P->NbrPartitions < 2 || Message::GetCommSize() < 2) return;
  const int dim = gmsh::model::getDimension();
  // the partitions whose overlap and boundary are read
  const int firstPartition = part ? Message::GetCommRank() + 1 : 1;
  const int lastPartition =
    part ? Message::GetCommRank() + 1 : GeoData_P->NbrPartitions;
  if(!GeoData_P->Overlap)
    GeoData_P->Overlap = new std::vector<std::pair<int, long long> >;
  std::vector<int> elementTypes;
  std::vector<std::vector<std::size_t> > elementTags, elementNodeTags;
  std::vector<std::pair<int, int> > boundaries; // (entity, partition)
  // The overlap is that of the mesh, if it has one and is asked for
  // (-getdp_mesh_overlap); the subdomains are the partitions otherwise. (Gmsh
  // gives an error for the boundaries of a mesh without overlap.)
  bool hasOverlap = false;
  for(const auto &dt : dimTags) {
    std::vector<int> partitions, entities, overlaps;
    if(!Opt.MeshOverlap || dt.first != dim || hasOverlap) continue;
    gmsh::model::getPartitions(dt.first, dt.second, partitions);
    for(int p = firstPartition; p <= lastPartition && partitions.empty();
        p++) {
      gmsh::model::mesh::getPartitionEntities(dt.first, dt.second, p, entities,
                                              overlaps);
      if(!overlaps.empty()) hasOverlap = true;
    }
  }
  for(const auto &dt : dimTags) {
    if(!hasOverlap || (dt.first != dim && dt.first != dim - 1)) continue;
    // the entities of the model (not partitioned)
    std::vector<int> partitions, physicals;
    gmsh::model::getPartitions(dt.first, dt.second, partitions);
    if(!partitions.empty()) continue;
    if(dt.first == dim - 1) {
      for(int p = firstPartition; p <= lastPartition; p++) {
        std::vector<int> tags;
        gmsh::model::mesh::getOverlapInterfaceBoundary(dt.first, dt.second, p,
                                                       tags);
        for(int t : tags) boundaries.push_back({t, p});
      }
      continue;
    }
    // (with physical groups: the overlap entities have none)
    gmsh::model::getPhysicalGroupsForEntity(dt.first, dt.second, physicals);
    if(physicals.empty()) continue;
    for(int p = firstPartition; p <= lastPartition; p++) {
      std::vector<int> entities, overlaps, tags;
      gmsh::model::mesh::getOverlapBoundary(dt.first, dt.second, p, tags);
      for(int t : tags) boundaries.push_back({t, p});
      gmsh::model::mesh::getPartitionEntities(dt.first, dt.second, p, entities,
                                              overlaps);
      for(int o : overlaps) {
        gmsh::model::mesh::getElements(elementTypes, elementTags,
                                       elementNodeTags, dim, o);
        // (an element in several physical groups is one element of GetDP for
        // each, see below)
        for(auto &tags : elementTags)
          for(std::size_t tag : tags)
            for(std::size_t phys = 0; phys < physicals.size(); phys++)
              GeoData_P->Overlap->push_back(
                {p, (long long)(tag + phys * maxTag)});
      }
    }
  }
  // without overlap, the boundary of a subdomain is the interface of its
  // partition with the others
  if(!hasOverlap) {
    for(const auto &dt : dimTags) {
      std::vector<int> p;
      if(dt.first == dim - 1)
        gmsh::model::getPartitions(dt.first, dt.second, p);
      if(p.size() == 2)
        for(int partition : p)
          if(partition >= firstPartition && partition <= lastPartition)
            boundaries.push_back({dt.second, partition});
    }
  }
  if(!GeoData_P->SubdomainBoundary)
    GeoData_P->SubdomainBoundary =
      List_Create(1000, 1000, sizeof(struct Geo_Element));
  struct Geo_Element e;
  e.NbrEdges = e.NbrFacets = 0;
  e.NumEdges = e.NumFacets = NULL;
  for(const auto &b : boundaries) {
    gmsh::model::mesh::getElements(elementTypes, elementTags, elementNodeTags,
                                   dim - 1, b.first);
    for(std::size_t i = 0; i < elementTypes.size(); i++) {
      e.Type = Gmsh2GetDP(elementTypes[i]);
      e.NbrNodes = elementNodeTags[i].size() / elementTags[i].size();
      for(std::size_t j = 0; j < elementTags[i].size(); j++) {
        e.Num = (long long)elementTags[i][j];
        // (the region is set by Geo_GetSubdomainBoundaryOfThisRank)
        e.Region = 0;
        e.ElementaryRegion = 0;
        e.Partition = b.second;
        e.NumNodes = (long long *)Malloc(e.NbrNodes * sizeof(long long));
        for(int k = 0; k < e.NbrNodes; k++)
          e.NumNodes[k] = (long long)elementNodeTags[i][e.NbrNodes * j + k];
        List_Add(GeoData_P->SubdomainBoundary, &e);
      }
    }
  }
  // (the numbers of all the ranks, if each one has read its own)
  long long nbr[3] = {hasOverlap, (long long)GeoData_P->Overlap->size(),
                      List_Nbr(GeoData_P->SubdomainBoundary)};
#if defined(HAVE_MPI)
  if(part)
    MPI_Allreduce(MPI_IN_PLACE, nbr, 3, MPI_LONG_LONG, MPI_SUM, MPI_COMM_WORLD);
#endif
  if(!nbr[0]) {
    if(Opt.MeshOverlap)
      Message::Warning("The mesh partitions have no overlap (gmsh -part n "
                       "-overlap k): the subdomains are the partitions");
    Message::Info("%lld elements on the interfaces of the %d mesh partitions",
                  nbr[2] / 2, GeoData_P->NbrPartitions);
  }
  else
    Message::Info("%lld elements in the overlaps of the %d mesh partitions, "
                  "%lld on their boundaries", nbr[1], GeoData_P->NbrPartitions,
                  nbr[2]);
}
#endif

// Reads the mesh file 'name' with Gmsh or, if part is set, the file of the
// partition of the rank that Geo_ReadPartFile has already loaded (the ranks
// then read their part of the mesh together)
static void Geo_ReadFileWithGmsh(struct GeoData *GeoData_P, bool part)
{
#if defined(HAVE_GMSH)
  // within the program that runs the ONELAB server (the mobile and web apps),
  // read the mesh in a model of its own, and leave the one Gmsh shows alone;
  // also if the mesh is not used in Gmsh afterwards (see Geo_SetMeshInGmsh)
  std::unique_ptr<Geo_OwnGmshModel> own;
  if(part) {} // already loaded
  else if(Opt.CalledWithOnelabServer || !KeepGmshModel) {
    own.reset(new Geo_OwnGmshModel);
    gmsh::merge(name);
  }
  else
    gmsh::open(name);

  // Nodes

  struct Geo_Node Geo_Node;

  std::vector<std::size_t> nodeTags;
  std::vector<double> coord;
  std::vector<double> parametricCoord;
  gmsh::model::mesh::getNodes(nodeTags, coord, parametricCoord, -1, -1);

  if(GeoData_P->Nodes == NULL)
    GeoData_P->Nodes =
      List_Create(nodeTags.size(), 1000, sizeof(struct Geo_Node));

  for(unsigned int i = 0; i < nodeTags.size(); i++) {
    Geo_Node.Num = (long long)nodeTags[i];
    Geo_Node.x = coord[3 * i + 0];
    Geo_Node.y = coord[3 * i + 1];
    Geo_Node.z = coord[3 * i + 2];
    if(Opt.MshScaling != 1.0) {
      Geo_Node.x *= Opt.MshScaling;
      Geo_Node.y *= Opt.MshScaling;
      Geo_Node.z *= Opt.MshScaling;
    }
    List_Add(GeoData_P->Nodes, &Geo_Node);

    if(!i) {
      GeoData_P->Xmin = GeoData_P->Xmax = Geo_Node.x;
      GeoData_P->Ymin = GeoData_P->Ymax = Geo_Node.y;
      GeoData_P->Zmin = GeoData_P->Zmax = Geo_Node.z;
    }
    else {
      GeoData_P->Xmin = std::min(GeoData_P->Xmin, Geo_Node.x);
      GeoData_P->Xmax = std::max(GeoData_P->Xmax, Geo_Node.x);
      GeoData_P->Ymin = std::min(GeoData_P->Ymin, Geo_Node.y);
      GeoData_P->Ymax = std::max(GeoData_P->Ymax, Geo_Node.y);
      GeoData_P->Zmin = std::min(GeoData_P->Zmin, Geo_Node.z);
      GeoData_P->Zmax = std::max(GeoData_P->Zmax, Geo_Node.z);
    }
  }

  if(GeoData_P->Xmin != GeoData_P->Xmax && GeoData_P->Ymin != GeoData_P->Ymax &&
     GeoData_P->Zmin != GeoData_P->Zmax)
    GeoData_P->Dimension = DIM_3D;
  else if(GeoData_P->Xmin != GeoData_P->Xmax &&
          GeoData_P->Ymin != GeoData_P->Ymax)
    GeoData_P->Dimension = DIM_2D;
  else if(GeoData_P->Xmin != GeoData_P->Xmax &&
          GeoData_P->Zmin != GeoData_P->Zmax)
    GeoData_P->Dimension = DIM_2D;
  else if(GeoData_P->Ymin != GeoData_P->Ymax &&
          GeoData_P->Zmin != GeoData_P->Zmax)
    GeoData_P->Dimension = DIM_2D;
  else if(GeoData_P->Xmin != GeoData_P->Xmax)
    GeoData_P->Dimension = DIM_1D;
  else if(GeoData_P->Ymin != GeoData_P->Ymax)
    GeoData_P->Dimension = DIM_1D;
  else if(GeoData_P->Zmin != GeoData_P->Zmax)
    GeoData_P->Dimension = DIM_1D;
  else
    GeoData_P->Dimension = DIM_0D;

  GeoData_P->CharacteristicLength =
    sqrt(SQU(GeoData_P->Xmax - GeoData_P->Xmin) +
         SQU(GeoData_P->Ymax - GeoData_P->Ymin) +
         SQU(GeoData_P->Zmax - GeoData_P->Zmin));
  if(!GeoData_P->CharacteristicLength) GeoData_P->CharacteristicLength = 1.;

  coord.clear();
  parametricCoord.clear();

  // Elements

  struct Geo_Element Geo_Element;

  std::vector<int> elementTypes;
  std::vector<std::vector<std::size_t> > elementTags;
  std::vector<std::vector<std::size_t> > elementNodeTags;

  // (without a copy of all the elements: they are copied entity by entity
  // below)
  std::size_t nbr = 0, maxTag = 0;
  {
    std::vector<GEntity *> entities;
    GModel::current()->getEntities(entities);
    for(GEntity *ge : entities) {
      const std::size_t n = ge->getNumMeshElements();
      nbr += n;
      for(std::size_t i = 0; i < n; i++)
        maxTag = std::max(maxTag, ge->getMeshElement(i)->getNum());
    }
  }

#if defined(HAVE_MPI)
  if(part) { // (the tags of the copies below depend on the whole mesh)
    long long max = maxTag;
    MPI_Allreduce(MPI_IN_PLACE, &max, 1, MPI_LONG_LONG, MPI_MAX, MPI_COMM_WORLD);
    maxTag = max;
  }
#endif

  if(GeoData_P->Elements == NULL)
    GeoData_P->Elements = List_Create(nbr, 1000, sizeof(struct Geo_Element));

  Geo_Element.NbrEdges = Geo_Element.NbrFacets = 0;
  Geo_Element.NumEdges = Geo_Element.NumFacets = NULL;

  GeoData_P->NbrPartitions = gmsh::model::getNumberOfPartitions();

  gmsh::vectorpair dimTags;
  gmsh::model::getEntities(dimTags, -1);

  for(unsigned int entity = 0; entity < dimTags.size(); entity++) {
    gmsh::model::mesh::getElements(elementTypes, elementTags, elementNodeTags,
                                   dimTags[entity].first,
                                   dimTags[entity].second);
    std::vector<int> physicalsTags;
    gmsh::model::getPhysicalGroupsForEntity(
      dimTags[entity].first, dimTags[entity].second, physicalsTags);

    std::vector<int> partitions;
    int elementary = dimTags[entity].second;
    if(GeoData_P->NbrPartitions > 1) {
      gmsh::model::getPartitions(dimTags[entity].first, dimTags[entity].second,
                                 partitions);
      // the elementary region of a partition entity is its parent entity
      int parentDim, parentTag;
      gmsh::model::getParent(dimTags[entity].first, dimTags[entity].second,
                             parentDim, parentTag);
      if(parentDim == dimTags[entity].first && parentTag > 0)
        elementary = parentTag;
    }

    for(unsigned int phys = 0; phys < physicalsTags.size(); phys++) {
      for(unsigned int i = 0; i < elementTypes.size(); i++) {
        Geo_Element.Type = Gmsh2GetDP(elementTypes[i]);
        Geo_Element.NbrNodes =
          elementNodeTags[i].size() / elementTags[i].size();
        for(unsigned int j = 0; j < elementTags[i].size(); j++) {
          // if more than one physical group, create new elements (with new
          // tags) for all additional groups - this is consistent with the
          // behavior of the old MSH2 file format; their tags only depend on
          // the element, also when each rank reads its part of the mesh
          Geo_Element.Num = (long long)(elementTags[i][j] + phys * maxTag);
          Geo_Element.Region = physicalsTags[phys];
          Geo_Element.ElementaryRegion = elementary;
          Geo_Element.Partition = partitions.empty() ? 0 : partitions[0];
          Geo_Element.NumNodes =
            (long long *)Malloc(Geo_Element.NbrNodes * sizeof(long long));
          for(int k = 0; k < Geo_Element.NbrNodes; k++)
            Geo_Element.NumNodes[k] =
              (long long)elementNodeTags[i][Geo_Element.NbrNodes * j + k];
          if(Geo_Element.Region < 0) {
            Geo_ReverseElement(&Geo_Element);
            Geo_Element.Region = -Geo_Element.Region;
          }
          List_Add(GeoData_P->Elements, &Geo_Element);
        }
      }
    }

  }

  if(Opt.MeshSubdomains) Geo_ReadOverlap(GeoData_P, dimTags, maxTag, part);

  List_Sort(GeoData_P->Elements, fcmp_Elm);

  Geo_SnapNodes(GeoData_P);

#else
  Message::Error("You need to compile GetDP with Gmsh support to open '%s'",
                 name);
#endif
}

void Geo_ReadFile(struct GeoData *GeoData_P)
{
  int Nbr, i, j, Type, iDummy, Format, Size, NbTags;
  double Version = 1.0;
  struct Geo_Node Geo_Node;
  struct Geo_Element Geo_Element;
  char String[256] = "";
  int binary = 0, swap = 0;
  std::map<int, std::vector<int> > entities[4];

  while(1) {
    do {
      if(!fgets(String, sizeof(String), File_GEO) || feof(File_GEO)) break;
    } while(String[0] != '$');

    if(feof(File_GEO)) break;

    // Format

    if(!strncmp(&String[1], "MeshFormat", 10)) {
      if(!fgets(String, sizeof(String), File_GEO)) return;
      if(sscanf(String, "%lf %d %d", &Version, &Format, &Size) != 3) return;
      if(Version < 2.0) {
        Message::Error("Unsupported or unknown mesh file version (%g)",
                       Version);
        return;
      }
      else if(Version > 3.1) {
        Geo_ReadFileWithGmsh(GeoData_P);
        return;
      }

      if(Format) {
        binary = 1;
        Message::Info("Mesh is in binary format");
        int one;
        if(fread(&one, sizeof(int), 1, File_GEO) != 1) return;
        if(one != 1) {
          swap = 1;
          Message::Info("Swapping bytes from binary file");
        }
      }
    }

    // Physical names

    else if(!strncmp(&String[1], "PhysicalNames", 13)) {
      // GetDP does not currently use the name information

      if(!fgets(String, sizeof(String), File_GEO)) return;
      int numNames;
      if(sscanf(String, "%d", &numNames) != 1) return;
      for(int i = 0; i < numNames; i++) {
        int dim = -1, num;
        if(Version > 2.0) {
          if(fscanf(File_GEO, "%d", &dim) != 1) return;
        }
        if(fscanf(File_GEO, "%d", &num) != 1) return;
        if(!fgets(String, sizeof(String), File_GEO)) return;
        std::string name = ExtractDoubleQuotedString(String, 256);
        Message::Debug("Physical group %d (dim %d) has name %s", num, dim,
                       name.c_str());
      }
    }

    // Entities

    else if(!strncmp(&String[1], "Entities", 8)) {
      if(!fgets(String, sizeof(String), File_GEO)) return;
      int num[4];
      if(sscanf(String, "%d %d %d %d", &num[0], &num[1], &num[2], &num[3]) != 4)
        return;
      for(int dim = 0; dim < 4; dim++) {
        for(int j = 0; j < num[dim]; j++) {
          int num;
          if(fscanf(File_GEO, "%d", &num) != 1) return;
          int nbound = 0;
          if(dim > 0) {
            if(fscanf(File_GEO, "%d", &nbound) != 1) return;
            for(int k = 0; k < nbound; k++) {
              int dummy;
              if(fscanf(File_GEO, "%d", &dummy) != 1) return;
            }
          }
          int nphys;
          if(fscanf(File_GEO, "%d", &nphys) != 1) return;
          std::vector<int> physicals(nphys);
          for(int k = 0; k < nphys; k++) {
            if(fscanf(File_GEO, "%d", &physicals[k]) != 1) return;
          }
          entities[dim][num] = physicals;
          if(nphys > 1) {
            Message::Error(
              "GetDP does not support multiple physical groups per element:"
              " elementary entity %d belongs to %d physical groups",
              num, nphys);
            return;
          }
        }
      }
    }

    // Nodes

    else if(!strncmp(&String[1], "NOE", 3) || !strncmp(&String[1], "NOD", 3) ||
            !strncmp(&String[1], "Nodes", 5) ||
            !strncmp(&String[1], "ParametricNodes", 15)) {
      bool parametric =
        !strncmp(&String[1], "ParametricNodes", 15) || (Version >= 3.0);

      if(!fgets(String, sizeof(String), File_GEO)) return;
      if(sscanf(String, "%d", &Nbr) != 1) return;
      Message::Debug("%d nodes", Nbr);

      if(GeoData_P->Nodes == NULL)
        GeoData_P->Nodes = List_Create(Nbr, 1000, sizeof(struct Geo_Node));

      for(i = 0; i < Nbr; i++) {
        if(!parametric) {
          if(!binary) {
            if(fscanf(File_GEO, "%lld %lf %lf %lf", &Geo_Node.Num, &Geo_Node.x,
                      &Geo_Node.y, &Geo_Node.z) != 4)
              return;
            if(Opt.MshScaling != 1.0) {
              Geo_Node.x *= Opt.MshScaling;
              Geo_Node.y *= Opt.MshScaling;
              Geo_Node.z *= Opt.MshScaling;
            }
          }
          else {
            // (the numbers are in 32 bits in these formats)
            int num;
            if(fread(&num, sizeof(int), 1, File_GEO) != 1) return;
            if(swap) swapBytes((char *)&num, sizeof(int), 1);
            Geo_Node.Num = num;
            double xyz[3];
            if(fread(xyz, sizeof(double), 3, File_GEO) != 3) return;
            if(swap) swapBytes((char *)xyz, sizeof(double), 3);
            Geo_Node.x = xyz[0];
            Geo_Node.y = xyz[1];
            Geo_Node.z = xyz[2];
            if(Opt.MshScaling != 1.0) {
              Geo_Node.x *= Opt.MshScaling;
              Geo_Node.y *= Opt.MshScaling;
              Geo_Node.z *= Opt.MshScaling;
            }
          }
        }
        else {
          int dim = -1, entity;
          if(!binary) {
            if(Version < 3.0) {
              if(fscanf(File_GEO, "%lld %lf %lf %lf %d %d", &Geo_Node.Num,
                        &Geo_Node.x, &Geo_Node.y, &Geo_Node.z, &dim,
                        &entity) != 6)
                return;
              if(Opt.MshScaling != 1.0) {
                Geo_Node.x *= Opt.MshScaling;
                Geo_Node.y *= Opt.MshScaling;
                Geo_Node.z *= Opt.MshScaling;
              }
            }
            else {
              if(fscanf(File_GEO, "%lld %lf %lf %lf %d", &Geo_Node.Num,
                        &Geo_Node.x, &Geo_Node.y, &Geo_Node.z, &entity) != 5)
                return;
              if(Opt.MshScaling != 1.0) {
                Geo_Node.x *= Opt.MshScaling;
                Geo_Node.y *= Opt.MshScaling;
                Geo_Node.z *= Opt.MshScaling;
              }
              if(entity) {
                if(fscanf(File_GEO, "%d", &dim) != 1) return;
              }
            }
          }
          else {
            // (the numbers are in 32 bits in these formats)
            int num;
            if(fread(&num, sizeof(int), 1, File_GEO) != 1) return;
            if(swap) swapBytes((char *)&num, sizeof(int), 1);
            Geo_Node.Num = num;
            double xyz[3];
            if(fread(xyz, sizeof(double), 3, File_GEO) != 3) return;
            if(swap) swapBytes((char *)xyz, sizeof(double), 3);
            if(Version < 3.0) {
              if(fread(&dim, sizeof(int), 1, File_GEO) != 1) return;
              if(swap) swapBytes((char *)&dim, sizeof(int), 1);
              if(fread(&entity, sizeof(int), 1, File_GEO) != 1) return;
              if(swap) swapBytes((char *)&entity, sizeof(int), 1);
            }
            else {
              if(fread(&entity, sizeof(int), 1, File_GEO) != 1) return;
              if(swap) swapBytes((char *)&entity, sizeof(int), 1);
              if(entity) {
                if(fread(&dim, sizeof(int), 1, File_GEO) != 1) return;
                if(swap) swapBytes((char *)&dim, sizeof(int), 1);
              }
            }
            Geo_Node.x = xyz[0];
            Geo_Node.y = xyz[1];
            Geo_Node.z = xyz[2];
            if(Opt.MshScaling != 1.0) {
              Geo_Node.x *= Opt.MshScaling;
              Geo_Node.y *= Opt.MshScaling;
              Geo_Node.z *= Opt.MshScaling;
            }
          }
          if(dim == 1 && (Version < 3.0 || entity)) {
            double u[1];
            if(!binary) {
              if(fscanf(File_GEO, "%lf", &u[0]) != 1) return;
            }
            else {
              if(fread(u, sizeof(double), 1, File_GEO) != 1) return;
              if(swap) swapBytes((char *)u, sizeof(double), 1);
            }
          }
          else if(dim == 2 && (Version < 3.0 || entity)) {
            double uv[2];
            if(!binary) {
              if(fscanf(File_GEO, "%lf %lf", &uv[0], &uv[1]) != 2) return;
            }
            else {
              if(fread(uv, sizeof(double), 2, File_GEO) != 2) return;
              if(swap) swapBytes((char *)uv, sizeof(double), 2);
            }
          }
          else if(dim == 3 && Version >= 3.0 && entity) {
            if(!binary) {
              double uvw[3];
              if(fscanf(File_GEO, "%lf %lf %lf", &uvw[0], &uvw[1], &uvw[2]) !=
                 3)
                return;
            }
            else {
              // (Gmsh writes 3 zeros as integers, and not as double precision
              // numbers: the next integer is then the number of the next node)
              int zero[3], next[3];
              if(fread(zero, sizeof(int), 3, File_GEO) != 3) return;
              long pos = ftell(File_GEO);
              if(fread(next, sizeof(int), 3, File_GEO) != 3 || next[0])
                fseek(File_GEO, pos, SEEK_SET);
            }
          }
        }
        List_Add(GeoData_P->Nodes, &Geo_Node);
        if(!i) {
          GeoData_P->Xmin = GeoData_P->Xmax = Geo_Node.x;
          GeoData_P->Ymin = GeoData_P->Ymax = Geo_Node.y;
          GeoData_P->Zmin = GeoData_P->Zmax = Geo_Node.z;
        }
        else {
          GeoData_P->Xmin = std::min(GeoData_P->Xmin, Geo_Node.x);
          GeoData_P->Xmax = std::max(GeoData_P->Xmax, Geo_Node.x);
          GeoData_P->Ymin = std::min(GeoData_P->Ymin, Geo_Node.y);
          GeoData_P->Ymax = std::max(GeoData_P->Ymax, Geo_Node.y);
          GeoData_P->Zmin = std::min(GeoData_P->Zmin, Geo_Node.z);
          GeoData_P->Zmax = std::max(GeoData_P->Zmax, Geo_Node.z);
        }
      }

      if(GeoData_P->Xmin != GeoData_P->Xmax &&
         GeoData_P->Ymin != GeoData_P->Ymax &&
         GeoData_P->Zmin != GeoData_P->Zmax)
        GeoData_P->Dimension = DIM_3D;
      else if(GeoData_P->Xmin != GeoData_P->Xmax &&
              GeoData_P->Ymin != GeoData_P->Ymax)
        GeoData_P->Dimension = DIM_2D;
      else if(GeoData_P->Xmin != GeoData_P->Xmax &&
              GeoData_P->Zmin != GeoData_P->Zmax)
        GeoData_P->Dimension = DIM_2D;
      else if(GeoData_P->Ymin != GeoData_P->Ymax &&
              GeoData_P->Zmin != GeoData_P->Zmax)
        GeoData_P->Dimension = DIM_2D;
      else if(GeoData_P->Xmin != GeoData_P->Xmax)
        GeoData_P->Dimension = DIM_1D;
      else if(GeoData_P->Ymin != GeoData_P->Ymax)
        GeoData_P->Dimension = DIM_1D;
      else if(GeoData_P->Zmin != GeoData_P->Zmax)
        GeoData_P->Dimension = DIM_1D;
      else
        GeoData_P->Dimension = DIM_0D;

      GeoData_P->CharacteristicLength =
        sqrt(SQU(GeoData_P->Xmax - GeoData_P->Xmin) +
             SQU(GeoData_P->Ymax - GeoData_P->Ymin) +
             SQU(GeoData_P->Zmax - GeoData_P->Zmin));
      if(!GeoData_P->CharacteristicLength) GeoData_P->CharacteristicLength = 1.;
    }

    // Elements

    else if(!strncmp(&String[1], "ELM", 3) ||
            !strncmp(&String[1], "Elements", 8)) {
      if(!fgets(String, sizeof(String), File_GEO)) return;
      if(sscanf(String, "%d", &Nbr) != 1) return;
      Message::Debug("%d elements", Nbr);

      if(GeoData_P->Elements == NULL)
        GeoData_P->Elements =
          List_Create(Nbr, 1000, sizeof(struct Geo_Element));

      Geo_Element.NbrEdges = Geo_Element.NbrFacets = 0;
      Geo_Element.NumEdges = Geo_Element.NumFacets = NULL;
      Geo_Element.Partition = 0;

      if(!binary) {
        for(i = 0; i < Nbr; i++) {
          if(Version == 1.0) {
            if(fscanf(File_GEO, "%lld %d %d %d %d", &Geo_Element.Num, &Type,
                      &Geo_Element.Region, &Geo_Element.ElementaryRegion,
                      &Geo_Element.NbrNodes) != 5)
              return;
            Geo_Element.Type = Gmsh2GetDP(Type);
          }
          else if(Version < 3.0) {
            if(fscanf(File_GEO, "%lld %d %d", &Geo_Element.Num, &Type,
                      &NbTags) != 3)
              return;
            Geo_Element.Region = Geo_Element.ElementaryRegion = 1;
            for(j = 0; j < NbTags; j++) {
              if(fscanf(File_GEO, "%d", &iDummy) != 1) return;
              if(j == 0)
                Geo_Element.Region = iDummy;
              else if(j == 1)
                Geo_Element.ElementaryRegion = iDummy;
              // ignore any other tags for now
            }
            Geo_Element.Type = Gmsh2GetDP(Type);
            Geo_Element.NbrNodes = Geo_GetNbNodesPerElement(Geo_Element.Type);
          }
          else {
            int numData;
            if(fscanf(File_GEO, "%lld %d %d %d", &Geo_Element.Num, &Type,
                      &Geo_Element.ElementaryRegion, &numData) != 4)
              return;
            Geo_Element.Type = Gmsh2GetDP(Type);
            Geo_Element.NbrNodes = Geo_GetNbNodesPerElement(Geo_Element.Type);
            std::vector<int> phys =
              entities[Geo_GetDimOfElement(Geo_Element.Type)]
                      [Geo_Element.ElementaryRegion];
            if(phys.empty()) {
              Message::Error("No physical group provided for element %lld",
                             Geo_Element.Num);
              return;
            }
            else
              Geo_Element.Region = phys[0];

            // ignore any other tags for now
            for(j = 0; j < numData - Geo_Element.NbrNodes; j++) {
              if(fscanf(File_GEO, "%d", &iDummy) != 1) return;
            }
          }

          Geo_Element.NumNodes =
            (long long *)Malloc(Geo_Element.NbrNodes * sizeof(long long));
          for(j = 0; j < Geo_Element.NbrNodes; j++) {
            if(fscanf(File_GEO, "%lld", &Geo_Element.NumNodes[j]) != 1) return;
          }
          if(Geo_Element.Region < 0) {
            Geo_ReverseElement(&Geo_Element);
            Geo_Element.Region = -Geo_Element.Region;
          }

          List_Add(GeoData_P->Elements, &Geo_Element);
        }
      }
      else {
        if(Version < 3.0) {
          int numElementsPartial = 0;
          while(numElementsPartial < Nbr) {
            int header[3];
            if(fread(header, sizeof(int), 3, File_GEO) != 3) return;
            if(swap) swapBytes((char *)header, sizeof(int), 3);
            Type = header[0];
            int numElms = header[1];
            int numTags = header[2];
            Geo_Element.Type = Gmsh2GetDP(Type);
            Geo_Element.NbrNodes = Geo_GetNbNodesPerElement(Geo_Element.Type);
            unsigned int n = 1 + numTags + Geo_Element.NbrNodes;
            int *data = (int *)Malloc(n * sizeof(int));
            for(i = 0; i < numElms; i++) {
              if(fread(data, sizeof(int), n, File_GEO) != n) return;
              if(swap) swapBytes((char *)data, sizeof(int), n);
              Geo_Element.Num = data[0];
              Geo_Element.Region = (numTags > 0) ? data[1] : 0;
              Geo_Element.ElementaryRegion = (numTags > 1) ? data[2] : 0;
              Geo_Element.NumNodes =
                (long long *)Malloc(Geo_Element.NbrNodes * sizeof(long long));
              for(j = 0; j < Geo_Element.NbrNodes; j++)
                Geo_Element.NumNodes[j] = data[numTags + 1 + j];
              List_Add(GeoData_P->Elements, &Geo_Element);
            }
            Free(data);
            numElementsPartial += numElms;
          }
        }
        else {
          for(i = 0; i < Nbr; i++) {
            int numData, num; // (the number is in 32 bits in this format)
            if(fread(&num, sizeof(int), 1, File_GEO) != 1) return;
            if(swap) swapBytes((char *)&num, sizeof(int), 1);
            Geo_Element.Num = num;
            if(fread(&Type, sizeof(int), 1, File_GEO) != 1) return;
            if(swap) swapBytes((char *)&Type, sizeof(int), 1);
            if(fread(&Geo_Element.ElementaryRegion, sizeof(int), 1, File_GEO) !=
               1)
              return;
            if(swap)
              swapBytes((char *)&Geo_Element.ElementaryRegion, sizeof(int), 1);
            if(fread(&numData, sizeof(int), 1, File_GEO) != 1) return;
            if(swap) swapBytes((char *)&numData, sizeof(int), 1);
            std::vector<int> data;
            if(numData > 0) {
              data.resize(numData);
              if((int)fread(&data[0], sizeof(int), numData, File_GEO) !=
                 numData)
                return;
              if(swap) swapBytes((char *)&data[0], sizeof(int), numData);
            }
            Geo_Element.Type = Gmsh2GetDP(Type);
            Geo_Element.NbrNodes = Geo_GetNbNodesPerElement(Geo_Element.Type);
            Geo_Element.NumNodes =
              (long long *)Malloc(Geo_Element.NbrNodes * sizeof(long long));
            if((int)data.size() >= Geo_Element.NbrNodes) {
              for(j = 0; j < Geo_Element.NbrNodes; j++) {
                Geo_Element.NumNodes[j] =
                  data[numData - Geo_Element.NbrNodes + j];
              }
            }
            else {
              Message::Error("Missing node tags in element %lld",
                             Geo_Element.Num);
              return;
            }
            std::vector<int> phys =
              entities[Geo_GetDimOfElement(Geo_Element.Type)]
                      [Geo_Element.ElementaryRegion];
            if(phys.empty()) {
              Message::Error("No physical group provided for element %lld",
                             Geo_Element.Num);
              return;
            }
            else
              Geo_Element.Region = phys[0];

            if(Geo_Element.Region < 0) {
              Geo_ReverseElement(&Geo_Element);
              Geo_Element.Region = -Geo_Element.Region;
            }

            List_Add(GeoData_P->Elements, &Geo_Element);
          }
        }
      }

      List_Sort(GeoData_P->Elements, fcmp_Elm);
    }

    do {
      if(!fgets(String, sizeof(String), File_GEO) || feof(File_GEO)) break;
    } while(String[0] != '$');
  } // while 1 ...

  GeoData_P->NbrPartitions = 1;

  Geo_SnapNodes(GeoData_P);
}

void Geo_ReadFileAdapt(struct GeoData *GeoData_P)
{
  struct Geo_Element Geo_Element, *Geo_Element_P;
  int Nbr, i, Index_GeoElement;
  double E, H, P, Max_Order = -1.0;
  char String[256];

  Nbr = List_Nbr(GeoData_P->Elements);

  if(!GeoData_P->H) {
    GeoData_P->H = (double *)Malloc((Nbr + 2) * sizeof(double));
    for(i = 0; i < Nbr; i++) GeoData_P->H[i + 1] = -1.0;
  }
  if(!GeoData_P->P) {
    GeoData_P->P = (double *)Malloc((Nbr + 2) * sizeof(double));
    for(i = 0; i < Nbr; i++) GeoData_P->P[i + 1] = -1.0;
  }

  while(1) {
    do {
      if(!fgets(String, sizeof(String), File_GEO) || feof(File_GEO)) break;
    } while(String[0] != '$');

    if(feof(File_GEO)) break;

    if(!strncmp(&String[1], "Adapt", 5)) {
      if(fscanf(File_GEO, "%d", &Nbr) != 1) {
        Message::Error("Could not read adapation data");
        break;
      }
      for(i = 0; i < Nbr; i++) {
        if(fscanf(File_GEO, "%lld %lf %lf %lf", &Geo_Element.Num, &E, &H, &P) !=
           4) {
          Message::Error("Could not read adaptation data");
          break;
        }
        if(!(Geo_Element_P = (struct Geo_Element *)List_PQuery(
               GeoData_P->Elements, &Geo_Element, fcmp_Elm))) {
          Message::Error("Element %lld not found in database", Geo_Element.Num);
          break;
        }
        Index_GeoElement = Geo_GetGeoElementIndex(Geo_Element_P);
        GeoData_P->H[Index_GeoElement + 1] = H;
        GeoData_P->P[Index_GeoElement + 1] = P;
        if(P > Max_Order) Max_Order = P;
      }
    }

    do {
      if(!fgets(String, sizeof(String), File_GEO) || feof(File_GEO)) break;
    } while(String[0] != '$');
  } // while 1 ...

  if(Run.MaxOrder < 0) Run.MaxOrder = Max_Order;

  Message::Info("Maximum interpolation order = %g", Run.MaxOrder);
}

int fcmp_Elm(const void *a, const void *b)
{
  const long long na = ((struct Geo_Element *)a)->Num;
  const long long nb = ((struct Geo_Element *)b)->Num;
  return (na < nb) ? -1 : (na > nb) ? 1 : 0;
}

int fcmp_Nod(const void *a, const void *b)
{
  const long long x = ((struct Geo_Node *)a)->Num;
  const long long y = ((struct Geo_Node *)b)->Num;
  return (x < y) ? -1 : (x > y) ? 1 : 0;
}

// The types of the elements of the mesh (the bits of all of them), over all the
// ranks when each one only has its part of the mesh
int Geo_GetElementTypes(struct GeoData *GeoData_P)
{
  int types = 0;
  for(int e = 0; e < List_Nbr(GeoData_P->Elements); e++)
    types |= ((struct Geo_Element *)List_Pointer(GeoData_P->Elements, e))->Type;
#if defined(HAVE_MPI)
  if(Geo_IsDistributed(GeoData_P))
    MPI_Allreduce(MPI_IN_PLACE, &types, 1, MPI_INT, MPI_BOR, MPI_COMM_WORLD);
#endif
  return types;
}

int Geo_GetNbrGeoElements(void)
{ return (List_Nbr(Current.GeoData->Elements)); }

struct Geo_Element *Geo_GetGeoElement(int Index_Element)
{
  return ((struct Geo_Element *)List_Pointer(Current.GeoData->Elements,
                                             Index_Element));
}

// The positions of the elements, sorted by the smallest of their node
// numbers: the order in which the systems are assembled (see
// Treatment_LocalTerms). Successive elements of a mesh are often far from
// each other: they then add to rows of the matrix that are far apart in
// memory, and the processor mostly waits for them. In this order the elements
// around a node follow each other, so that most of the rows of an element are
// still in the cache of the processor from the previous ones.
//
// The order is computed once for a mesh. It is kept if the nodes of the
// elements change (moving band): any order is valid.
const std::vector<int> &Geo_GetElementOrder()
{
  std::vector<int> &order = *Current.GeoData->ElementOrder;
  const int n = Geo_GetNbrGeoElements();
  if((int)order.size() == n) return order;
  // (the smallest node number of each element, and its position)
  std::vector<std::pair<long long, int> > key(n);
  for(int i = 0; i < n; i++) {
    struct Geo_Element *e = Geo_GetGeoElement(i);
    long long node = LLONG_MAX;
    for(int k = 0; k < e->NbrNodes; k++)
      node = std::min(node, llabs(e->NumNodes[k]));
    key[i] = {node, i};
  }
  std::sort(key.begin(), key.end());
  order.resize(n);
  for(int i = 0; i < n; i++) order[i] = key[i].second;
  return order;
}

int Geo_GetGeoElementIndex(struct Geo_Element *GeoElement)
{
  return (GeoElement -
          (struct Geo_Element *)List_Pointer(Current.GeoData->Elements, 0));
}

// The element of a given number: as for the nodes (see Geo_FindNode), the
// positions of the elements are tabulated, instead of a binary search (which
// first sorts the list, each time)
static int Geo_FindElementIndex(struct GeoData *GeoData_P,
                                long long Num_Element)
{
  struct Geo_NumberIndex &index = *GeoData_P->ElementIndex;
  int n = List_Nbr(GeoData_P->Elements);
  if(index.size != n) {
    struct Geo_Element *elements =
      n ? (struct Geo_Element *)List_Pointer(GeoData_P->Elements, 0) : NULL;
    index.build(n, [&](int i) { return elements[i].Num; });
  }
  return index.find(Num_Element);
}

struct Geo_Element *Geo_GetGeoElementOfNum(long long Num_Element)
{
  int i = Geo_FindElementIndex(Current.GeoData, Num_Element);
  return (i < 0) ? NULL :
                   (struct Geo_Element *)List_Pointer(Current.GeoData->Elements, i);
}

// (computed for all the elements when the mesh or its part changes)
bool Geo_IsElementInOverlapOfThisRank(int Index_Element)
{
  static const struct GeoData *geo = NULL;
  static std::vector<char> in;
  struct GeoData *GeoData_P = Current.GeoData;
  if(!GeoData_P->Overlap) return false;
  const int n = List_Nbr(GeoData_P->Elements);
  if(geo != GeoData_P || (int)in.size() != n) {
    geo = GeoData_P;
    in.assign(n, 0);
    const int me = Message::GetCommRank();
    for(auto &o : *GeoData_P->Overlap) {
      if(Geo_RankOfPartition(o.first) != me) continue;
      struct Geo_Element *e = Geo_GetGeoElementOfNum(o.second);
      if(e && Geo_RankOfPartition(e->Partition) != me)
        in[Geo_GetGeoElementIndex(e)] = 1;
    }
  }
  return in[Index_Element];
}

static bool Geo_IsElementInSubdomainOfThisRank(int Index_Element)
{
  return Geo_RankOfPartition(Geo_GetGeoElement(Index_Element)->Partition) ==
           Message::GetCommRank() ||
         Geo_IsElementInOverlapOfThisRank(Index_Element);
}

// Whether the element has all the nodes nodes
static bool Geo_HasNodes(const struct Geo_Element *ge, const long long *nodes,
                         int n)
{
  for(int k = 0; k < n; k++) {
    bool found = false;
    for(int l = 0; l < ge->NbrNodes && !found; l++)
      found = (llabs(ge->NumNodes[l]) == llabs(nodes[k]));
    if(!found) return false;
  }
  return true;
}

// Adds to ends a point (one node) or a line (its two vertices, then its other
// nodes in their order from the first one) of the boundary of the subdomain of
// this rank, numbered after num
static void Geo_AddEnd(const std::vector<long long> &nodes, int region,
                       int partition, long long &num,
                       std::vector<struct Geo_Element> &ends)
{
  struct Geo_Element e;
  e.Num = ++num;
  switch(nodes.size()) {
  case 1: e.Type = POINT_ELEMENT; break;
  case 2: e.Type = LINE; break;
  case 3: e.Type = LINE_2; break;
  case 4: e.Type = LINE_3; break;
  default: e.Type = LINE_4; break;
  }
  e.Region = region;
  e.ElementaryRegion = 0;
  e.Partition = partition;
  e.NbrNodes = (int)nodes.size();
  e.NumNodes = (long long *)Malloc(nodes.size() * sizeof(long long));
  std::copy(nodes.begin(), nodes.end(), e.NumNodes);
  e.NbrEdges = e.NbrFacets = 0;
  e.NumEdges = e.NumFacets = NULL;
  if(nodes.size() > 1 && Current.GeoData->NumCurrentEdge)
    Geo_CreateEdgesOfElement(&e);
  ends.push_back(e);
}

// The part of the boundary of the subdomain that its element b is on: 1, 2 or
// 4 if its normal is closest to the x, y or z axis, i.e. if x, y or z is the
// coordinate that is constant along it when the boundary is made of planes
// that are normal to the axes (a box). inside is an element of the subdomain
// that has b as a facet (the normal of a line is taken in its plane).
static int Geo_GetPartOfSubdomainBoundary(const struct Geo_Element *b,
                                          const struct Geo_Element *inside)
{
  const struct Geo_Node *p = Geo_GetGeoNodeOfNum(llabs(b->NumNodes[0]));
  double t[2][3] = {{0., 0., 0.}, {0., 0., 0.}}, n[3] = {0., 0., 0.};
  const int dim = Geo_GetDimOfElement(b->Type);
  for(int i = 0; i < dim && i < 2; i++) {
    const struct Geo_Node *q = Geo_GetGeoNodeOfNum(llabs(b->NumNodes[i + 1]));
    t[i][0] = q->x - p->x;
    t[i][1] = q->y - p->y;
    t[i][2] = q->z - p->z;
  }
  if(dim == 2) {
    n[0] = t[0][1] * t[1][2] - t[0][2] * t[1][1];
    n[1] = t[0][2] * t[1][0] - t[0][0] * t[1][2];
    n[2] = t[0][0] * t[1][1] - t[0][1] * t[1][0];
  }
  else {
    // towards the vertex of the element of the subdomain that is the farthest
    // from the line (or from the point)
    const double tt = t[0][0] * t[0][0] + t[0][1] * t[0][1] + t[0][2] * t[0][2];
    double farthest = -1.;
    for(int k = 0; k < inside->NbrNodes; k++) {
      const struct Geo_Node *q =
        Geo_GetGeoNodeOfNum(llabs(inside->NumNodes[k]));
      double d[3] = {q->x - p->x, q->y - p->y, q->z - p->z};
      const double dt = d[0] * t[0][0] + d[1] * t[0][1] + d[2] * t[0][2];
      if(tt > 0.)
        for(int c = 0; c < 3; c++) d[c] -= dt / tt * t[0][c];
      const double dd = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
      if(dd > farthest) {
        farthest = dd;
        for(int c = 0; c < 3; c++) n[c] = d[c];
      }
    }
  }
  int axis = 0;
  for(int c = 1; c < 3; c++)
    if(std::abs(n[c]) > std::abs(n[axis])) axis = c;
  return 1 << axis;
}

// The first element of the list (positions in mine) that is on the part of the
// boundary and in the partition, -1 if none is
static int Geo_GetElementOfPart(const std::vector<struct Geo_Element *> &mine,
                                const std::vector<int> &elements,
                                const std::vector<int> &parts, int part,
                                int partition)
{
  for(int e : elements)
    if(parts[e] == part && mine[e]->Partition == partition) return e;
  return -1;
}

// The partitions of the elements of the list (positions in mine)
static std::set<int>
Geo_GetPartitions(const std::vector<struct Geo_Element *> &mine,
                  const std::vector<int> &elements)
{
  std::set<int> partitions;
  for(int e : elements) partitions.insert(mine[e]->Partition);
  return partitions;
}

// The ends of the parts of the boundary of the subdomain of this rank (see
// Geo_GetPartOfSubdomainBoundary) on its other parts, i.e. the corners of the
// boundary: the points (dim = 2) or the lines (dim = 3) that an element of the
// boundary on a part shares with one on another part and, in 3D, the ends of
// these lines on a third part (points). They are where the auxiliary functions
// of a transmission condition that are defined on a part need a condition,
// which is the transmission condition of the other part: an end is thus
// created for each part, in ends, with the region and the partition of the
// element of this part, and with the neighbor of the element of the other
// part, which the substructured solver exchanges the data of this condition
// with. Its parts are the part, 8 times the other one and, for the end of a
// line, 64 times the third one (whose element gives the neighbor). The two
// elements are those of the same partition, so that the subdomain of a rank
// with several partitions has the corners of each of them, and none where two
// partitions meet. Only the first nbr elements of mine, those of the boundary,
// are looked at.
static void Geo_AddEndsOfParts(int dim,
                               const std::vector<struct Geo_Element *> &mine,
                               int nbr, std::vector<int> &neighbors,
                               std::vector<int> &parts, long long &num,
                               std::vector<struct Geo_Element> &ends)
{
  if(dim < 2) return;
  // the elements of the boundary (their position in mine) around each vertex
  // and, in 3D, around each edge (its two vertices)
  std::map<long long, std::vector<int> > aroundVertex;
  std::map<std::pair<long long, long long>, std::vector<int> > aroundEdge;
  for(int i = 0; i < nbr; i++) {
    int nbrVertices = 2;
    if(dim == 3) Geo_GetIM_Den(mine[i]->Type, &nbrVertices);
    for(int k = 0; k < nbrVertices; k++)
      aroundVertex[llabs(mine[i]->NumNodes[k])].push_back(i);
    if(dim < 3) continue;
    for(int k = 0; k < nbrVertices; k++) {
      const int *edge = Geo_GetNodesOfEdgeInElement(mine[i], k);
      const long long v0 = llabs(mine[i]->NumNodes[abs(edge[0]) - 1]);
      const long long v1 = llabs(mine[i]->NumNodes[abs(edge[1]) - 1]);
      aroundEdge[{std::min(v0, v1), std::max(v0, v1)}].push_back(i);
    }
  }
  std::vector<long long> nodes;
  if(dim == 3) {
    for(auto &a : aroundEdge) {
      // the vertices of the line, then the other nodes that its elements share
      // for a curved line, from the first vertex to the second one
      nodes = {a.first.first, a.first.second};
      std::vector<long long> inner;
      const struct Geo_Element *any = mine[a.second[0]];
      for(int k = 0; k < any->NbrNodes; k++) {
        const long long v = llabs(any->NumNodes[k]);
        if(v == nodes[0] || v == nodes[1]) continue;
        bool shared = true;
        for(int e : a.second) shared = shared && Geo_HasNodes(mine[e], &v, 1);
        if(shared) inner.push_back(v);
      }
      const struct Geo_Node *p = Geo_GetGeoNodeOfNum(nodes[0]);
      std::sort(inner.begin(), inner.end(), [&](long long a, long long b) {
        const struct Geo_Node *na = Geo_GetGeoNodeOfNum(a);
        const struct Geo_Node *nb = Geo_GetGeoNodeOfNum(b);
        return std::hypot(std::hypot(na->x - p->x, na->y - p->y),
                          na->z - p->z) <
               std::hypot(std::hypot(nb->x - p->x, nb->y - p->y), nb->z - p->z);
      });
      nodes.insert(nodes.end(), inner.begin(), inner.end());
      for(int partition : Geo_GetPartitions(mine, a.second))
        for(int part = 1; part <= 4; part *= 2)
          for(int other = 1; other <= 4; other *= 2) {
            const int e =
              Geo_GetElementOfPart(mine, a.second, parts, part, partition);
            const int o =
              Geo_GetElementOfPart(mine, a.second, parts, other, partition);
            if(part == other || e < 0 || o < 0) continue;
            Geo_AddEnd(nodes, mine[e]->Region, partition, num, ends);
            neighbors.push_back(neighbors[o]);
            parts.push_back(part + 8 * other);
          }
    }
  }
  for(auto &a : aroundVertex) {
    nodes = {a.first};
    for(int partition : Geo_GetPartitions(mine, a.second))
      for(int part = 1; part <= 4; part *= 2)
        for(int other = 1; other <= 4; other *= 2) {
          const int e =
            Geo_GetElementOfPart(mine, a.second, parts, part, partition);
          const int o =
            Geo_GetElementOfPart(mine, a.second, parts, other, partition);
          if(part == other || e < 0 || o < 0) continue;
          if(dim == 2) {
            Geo_AddEnd(nodes, mine[e]->Region, partition, num, ends);
            neighbors.push_back(neighbors[o]);
            parts.push_back(part + 8 * other);
            continue;
          }
          // (in 3D, the end of the line between the two parts on the third
          // one)
          const int third = 7 - part - other;
          const int t =
            Geo_GetElementOfPart(mine, a.second, parts, third, partition);
          if(t < 0) continue;
          Geo_AddEnd(nodes, mine[e]->Region, partition, num, ends);
          neighbors.push_back(neighbors[t]);
          parts.push_back(part + 8 * other + 64 * third);
        }
  }
}

// The ends, on the boundary of the subdomain of this rank (its elements mine),
// of the surfaces of the mesh in the subdomain (whose dimension is dim, around
// being its elements around each node): the points (dim = 2) or the lines (dim
// = 3) that are in one element only of a region of the surfaces, and in an
// element of the boundary. They are where the boundary of the subdomain cuts a
// surface, e.g. one with an absorbing condition, on which the auxiliary
// functions of a transmission condition have a condition of their own. They are
// created here, with the region of the surface, in ends, with the neighbor and
// the part of the element of the boundary that they are in (neighbors and parts
// have those of each element of mine), and numbered after num.
static void Geo_AddEndsOfSurfaces(
  int dim, const std::unordered_map<long long, std::vector<int> > &around,
  const std::vector<struct Geo_Element *> &mine, std::vector<int> &neighbors,
  std::vector<int> &parts, long long &num,
  std::vector<struct Geo_Element> &ends)
{
  if(dim < 2) return;
  // the elements of the boundary (their position in mine) around each node
  std::unordered_map<long long, std::vector<int> > boundary;
  for(int i = 0; i < (int)mine.size(); i++) {
    for(int k = 0; k < mine[i]->NbrNodes; k++)
      boundary[llabs(mine[i]->NumNodes[k])].push_back(i);
  }

  // the ends of the elements of the surfaces that touch the boundary: their
  // number for each region and each end (its vertices)
  struct End {
    int nbr;
    struct Geo_Element *surface;
    int boundary; // (position in mine)
    long long first, second; // the vertices, in the order of the surface
  };
  std::map<std::vector<long long>, End> all;
  std::set<std::vector<long long> > surfaces; // (each one once)
  for(int i = 0; i < Geo_GetNbrGeoElements(); i++) {
    struct Geo_Element *s = Geo_GetGeoElement(i);
    if(Geo_GetDimOfElement(s->Type) != dim - 1) continue;
    bool touches = false;
    for(int k = 0; k < s->NbrNodes && !touches; k++)
      touches = boundary.count(llabs(s->NumNodes[k]));
    if(!touches) continue;
    bool in = false;
    auto top = around.find(llabs(s->NumNodes[0]));
    if(top != around.end())
      for(std::size_t k = 0; k < top->second.size() && !in; k++)
        in = Geo_IsElementInSubdomainOfThisRank(top->second[k]) &&
             Geo_HasNodes(Geo_GetGeoElement(top->second[k]), s->NumNodes,
                          s->NbrNodes);
    if(!in) continue;
    std::vector<long long> key(s->NumNodes, s->NumNodes + s->NbrNodes);
    for(long long &v : key) v = llabs(v);
    // (not a surface that is on the boundary of the subdomain)
    bool on = false;
    auto near = boundary.find(key[0]);
    if(near != boundary.end())
      for(int b : near->second)
        on = on || Geo_HasNodes(mine[b], s->NumNodes, s->NbrNodes);
    if(on) continue;
    std::sort(key.begin(), key.end());
    key.push_back(s->Region);
    if(!surfaces.insert(key).second) continue;

    int nbr;
    Geo_GetIM_Den(s->Type, &nbr);
    if(dim == 2) nbr = 2;
    for(int k = 0; k < nbr; k++) {
      // (the positions of the vertices in the element, then their numbers)
      int position[2] = {k, k};
      if(dim == 3) {
        const int *edge = Geo_GetNodesOfEdgeInElement(s, k);
        position[0] = abs(edge[0]) - 1;
        position[1] = abs(edge[1]) - 1;
      }
      long long v[2] = {llabs(s->NumNodes[position[0]]),
                        llabs(s->NumNodes[position[1]])};
      auto it = boundary.find(v[0]);
      if(it == boundary.end()) continue;
      int b = -1;
      for(int e : it->second)
        if(b < 0 && Geo_HasNodes(mine[e], v, 2)) b = e;
      if(b < 0) continue;
      End end = {0, s, b, v[0], v[1]};
      all
        .insert(
          {{(long long)s->Region, std::min(v[0], v[1]), std::max(v[0], v[1])},
           end})
        .first->second.nbr++;
    }
  }

  for(auto &a : all) {
    const End &end = a.second;
    if(end.nbr != 1) continue;
    // the nodes of the end: its vertices, and the other nodes that the surface
    // and the boundary share for a curved line
    std::vector<long long> nodes(1, end.first);
    if(dim == 3) {
      nodes.push_back(end.second);
      std::vector<long long> inner;
      for(int k = 0; k < end.surface->NbrNodes; k++) {
        const long long v = llabs(end.surface->NumNodes[k]);
        if(v != end.first && v != end.second &&
           Geo_HasNodes(mine[end.boundary], &v, 1))
          inner.push_back(v);
      }
      // (from the first vertex to the second one)
      std::sort(inner.begin(), inner.end(), [&](long long a, long long b) {
        const struct Geo_Node *p = Geo_GetGeoNodeOfNum(end.first);
        const struct Geo_Node *na = Geo_GetGeoNodeOfNum(a);
        const struct Geo_Node *nb = Geo_GetGeoNodeOfNum(b);
        return std::hypot(std::hypot(na->x - p->x, na->y - p->y),
                          na->z - p->z) <
               std::hypot(std::hypot(nb->x - p->x, nb->y - p->y), nb->z - p->z);
      });
      nodes.insert(nodes.end(), inner.begin(), inner.end());
    }
    Geo_AddEnd(nodes, end.surface->Region, mine[end.boundary]->Partition, num,
               ends);
    neighbors.push_back(neighbors[end.boundary]);
    parts.push_back(parts[end.boundary]);
  }
}

// The elements of SubdomainBoundary of the partitions of this rank that bound
// its subdomain (its partitions and their overlap), each one with the region
// of the element of the subdomain on its side: a function of the regions (e.g.
// the wave number of the transmission condition of the subdomain) is then
// evaluated in the material of the subdomain along its boundary, also where
// it lies on an interface between two regions. Each one is a facet of one
// element of the subdomain exactly: the facets between two elements of the
// subdomain (between partitions merged on a rank) are left out, and a facet on
// the boundary of the overlaps of several partitions of the rank is given once.
// (An element of the subdomain in several regions gives the first one.) Their
// edges and facets get their numbers in the mesh.
//
// The elements are followed by the ends of the surfaces of the subdomain (lines
// in 2D) that its boundary cuts, i.e. their boundary on it: points in 2D, lines
// in 3D, with the region of the surface (see Geo_AddEndsOfSurfaces).
//
// Each one has a neighbor (see Geo_GetNeighborsOfSubdomainBoundaryOfThisRank),
// the partition that the substructured solver couples it with: that of the
// element of the subdomain on its side if it is in the overlap, that of the
// element on the other side otherwise.
//
// Each one is on a part of the boundary (see
// Geo_GetPartsOfSubdomainBoundaryOfThisRank): the one whose normal is closest
// to the x (1), y (2) or z (4) axis. The last elements are the ends of each
// part on the other ones: points in 2D, lines and their end points in 3D, with
// the region of the element of the part and the neighbor of the element of the
// other part, which is added to their part, times 8 (see Geo_AddEndsOfParts),
// if a SubdomainBoundary group of the problem is on such ends.
//
// Computed when the mesh or its part changes.
static std::vector<struct Geo_Element *> SubdomainBoundaryOfThisRank;
static std::vector<int> NeighborsOfSubdomainBoundaryOfThisRank;
static std::vector<int> PartsOfSubdomainBoundaryOfThisRank;

const std::vector<struct Geo_Element *> &Geo_GetSubdomainBoundaryOfThisRank()
{
  static const struct GeoData *geo = NULL;
  static int nbr = -1;
  static std::vector<struct Geo_Element> ends;
  std::vector<struct Geo_Element *> &mine = SubdomainBoundaryOfThisRank;
  std::vector<int> &neighbors = NeighborsOfSubdomainBoundaryOfThisRank;
  std::vector<int> &parts = PartsOfSubdomainBoundaryOfThisRank;
  struct GeoData *GeoData_P = Current.GeoData;
  const int n = List_Nbr(GeoData_P->Elements);
  if(geo == GeoData_P && nbr == n) return mine;
  geo = GeoData_P;
  nbr = n;
  mine.clear();
  neighbors.clear();
  parts.clear();
  for(struct Geo_Element &e : ends) {
    Free(e.NumNodes);
    if(e.NbrEdges) Free(e.NumEdges);
  }
  ends.clear();
  const int nb = List_Nbr(GeoData_P->SubdomainBoundary);
  if(!nb) return mine;
  const int me = Message::GetCommRank();
  struct Geo_Element *b0 =
    (struct Geo_Element *)List_Pointer(GeoData_P->SubdomainBoundary, 0);
  int dim = -1;
  for(int i = 0; i < nb; i++)
    if(Geo_RankOfPartition(b0[i].Partition) == me)
      dim = Geo_GetDimOfElement(b0[i].Type) + 1;
  if(dim < 0) return mine;

  // the elements of the dimension of the subdomains around each node
  std::unordered_map<long long, std::vector<int> > around;
  for(int e = 0; e < n; e++) {
    struct Geo_Element *ge = Geo_GetGeoElement(e);
    if(Geo_GetDimOfElement(ge->Type) != dim) continue;
    for(int k = 0; k < ge->NbrNodes; k++)
      around[llabs(ge->NumNodes[k])].push_back(e);
  }
  std::vector<long long> top, nodes;
  std::set<std::vector<long long> > done; // the nodes of the elements of mine
  for(int i = 0; i < nb; i++) {
    struct Geo_Element *b = &b0[i];
    if(Geo_RankOfPartition(b->Partition) != me || !b->NbrNodes) continue;
    b->Region = 0;
    // the elements of the subdomain that have all its nodes (the copies of an
    // element in several regions, which have the same nodes, count once)
    std::vector<std::vector<long long> > keys;
    int first = -1, outside = -1;
    for(int e : around[llabs(b->NumNodes[0])]) {
      struct Geo_Element *ge = Geo_GetGeoElement(e);
      top.assign(ge->NumNodes, ge->NumNodes + ge->NbrNodes);
      for(long long &t : top) t = llabs(t);
      std::sort(top.begin(), top.end());
      bool all = true;
      for(int k = 1; k < b->NbrNodes && all; k++)
        all = std::binary_search(top.begin(), top.end(), llabs(b->NumNodes[k]));
      if(!all) continue;
      if(!Geo_IsElementInSubdomainOfThisRank(e)) {
        outside = e;
        continue;
      }
      if(std::find(keys.begin(), keys.end(), top) != keys.end()) continue;
      keys.push_back(top);
      if(first < 0) first = e;
    }
    // (without an element on its other side, a facet is on the boundary of the
    // domain: Gmsh also gives those that have no element of lower dimension,
    // e.g. with a natural boundary condition. The elements around the subdomain
    // are always on this rank, see Geo_ElementsOfRanks.)
    if(keys.size() != 1 || outside < 0) continue;
    nodes.assign(b->NumNodes, b->NumNodes + b->NbrNodes);
    for(long long &t : nodes) t = llabs(t);
    std::sort(nodes.begin(), nodes.end());
    if(!done.insert(nodes).second) continue;
    b->Region = Geo_GetGeoElement(first)->Region;
    int neighbor = Geo_GetGeoElement(first)->Partition;
    if(Geo_RankOfPartition(neighbor) == me)
      neighbor = Geo_GetGeoElement(outside)->Partition;
    if(GeoData_P->NumCurrentEdge && !b->NbrEdges) Geo_CreateEdgesOfElement(b);
    if(GeoData_P->NumCurrentFacet && !b->NbrFacets) Geo_CreateFacetsOfElement(b);
    mine.push_back(b);
    neighbors.push_back(neighbor);
    parts.push_back(
      Geo_GetPartOfSubdomainBoundary(b, Geo_GetGeoElement(first)));
  }
  // the ends and the corners, numbered after the elements
  long long num = 0;
  for(int e = 0; e < n; e++) num = std::max(num, Geo_GetGeoElement(e)->Num);
  for(struct Geo_Element *b : mine) num = std::max(num, b->Num);
  const int nbrBoundary = (int)mine.size();
  Geo_AddEndsOfSurfaces(dim, around, mine, neighbors, parts, num, ends);
  // (the ends of the parts only if a group is on some of them)
  bool endsOfParts = false;
  for(int i = 0; i < List_Nbr(Problem_S.Group); i++) {
    const struct Group *Group_P =
      (struct Group *)List_Pointer(Problem_S.Group, i);
    if(Group_P->FunctionType == SUBDOMAINBOUNDARY &&
       Group_P->BoundaryParts >= 8)
      endsOfParts = true;
  }
  if(endsOfParts)
    Geo_AddEndsOfParts(dim, mine, nbrBoundary, neighbors, parts, num, ends);
  for(struct Geo_Element &e : ends) mine.push_back(&e);
  return mine;
}

const std::vector<int> &Geo_GetNeighborsOfSubdomainBoundaryOfThisRank()
{
  Geo_GetSubdomainBoundaryOfThisRank();
  return NeighborsOfSubdomainBoundaryOfThisRank;
}

const std::vector<int> &Geo_GetPartsOfSubdomainBoundaryOfThisRank()
{
  Geo_GetSubdomainBoundaryOfThisRank();
  return PartsOfSubdomainBoundaryOfThisRank;
}

int Geo_GetNbrGeoNodes(void) { return (List_Nbr(Current.GeoData->Nodes)); }

struct Geo_Node *Geo_GetGeoNode(int Index_Node)
{
  return ((struct Geo_Node *)List_Pointer(Current.GeoData->Nodes, Index_Node));
}

struct Geo_Node *Geo_GetGeoNodeOfNum(long long Num_Node)
{ return Geo_FindNode(Current.GeoData, Num_Node); }

void Geo_GetNodesCoordinates(int Nbr_Node, long long *Num_Node, double *x,
                             double *y, double *z)
{
  int i;
  struct Geo_Node *Geo_Node_P;

  for(i = 0; i < Nbr_Node; i++) {
    if(!(Geo_Node_P = Geo_FindNode(Current.GeoData, llabs(Num_Node[i])))) {
      Message::Error("Node %lld does not exist", llabs(Num_Node[i]));
      break;
    }

    x[i] = Geo_Node_P->x;
    y[i] = Geo_Node_P->y;
    z[i] = Geo_Node_P->z;
  }
}

void Geo_SetNodesCoordinates(int Nbr_Node, long long *Num_Node, double *x,
                             double *y, double *z)
{
  Geo_GeometryChanged(Current.GeoData);
  if(Current.GeoData) Current.GeoData->Moved = true;
  int i;
  struct Geo_Node *Geo_Node_P;

  for(i = 0; i < Nbr_Node; i++) {
    if(!(Geo_Node_P = Geo_FindNode(Current.GeoData, llabs(Num_Node[i])))) {
      Message::Error("Node %lld does not exist", llabs(Num_Node[i]));
      break;
    }

    Geo_Node_P->x = x[i];
    Geo_Node_P->y = y[i];
    Geo_Node_P->z = z[i];
  }
}

void Geo_SetNodesCoordinatesX(int Nbr_Node, long long *Num_Node, double *x)
{
  Geo_GeometryChanged(Current.GeoData);
  if(Current.GeoData) Current.GeoData->Moved = true;
  int i;
  struct Geo_Node *Geo_Node_P;

  for(i = 0; i < Nbr_Node; i++) {
    if(!(Geo_Node_P = Geo_FindNode(Current.GeoData, llabs(Num_Node[i])))) {
      Message::Error("Node %lld does not exist", llabs(Num_Node[i]));
      break;
    }

    Geo_Node_P->x = x[i];
  }
}

void Geo_SetNodesCoordinatesY(int Nbr_Node, long long *Num_Node, double *y)
{
  Geo_GeometryChanged(Current.GeoData);
  if(Current.GeoData) Current.GeoData->Moved = true;
  int i;
  struct Geo_Node *Geo_Node_P;

  for(i = 0; i < Nbr_Node; i++) {
    if(!(Geo_Node_P = Geo_FindNode(Current.GeoData, llabs(Num_Node[i])))) {
      Message::Error("Node %lld does not exist", llabs(Num_Node[i]));
      break;
    }

    Geo_Node_P->y = y[i];
  }
}

void Geo_SetNodesCoordinatesZ(int Nbr_Node, long long *Num_Node, double *z)
{
  Geo_GeometryChanged(Current.GeoData);
  if(Current.GeoData) Current.GeoData->Moved = true;
  int i;
  struct Geo_Node *Geo_Node_P;

  for(i = 0; i < Nbr_Node; i++) {
    if(!(Geo_Node_P = Geo_FindNode(Current.GeoData, llabs(Num_Node[i])))) {
      Message::Error("Node %lld does not exist", llabs(Num_Node[i]));
      break;
    }

    Geo_Node_P->z = z[i];
  }
}
