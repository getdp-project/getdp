// GetDP - Copyright (C) 1997-2027 P. Dular and C. Geuzaine, University of Liège
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include <math.h>
#include <stdlib.h>
#include <algorithm>
#include <map>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>
#include "GeoData.h"
#include "ProData.h"
#include "TreeUtils.h"
#include "Get_Geometry.h"
#include "Message.h"
#include "GetDPConfig.h"

#if defined(HAVE_MPI)
#include <mpi.h>
#endif

static long long Tree_IndexToChange, Tree_NewIndex;

static void Geo_ChangeTreeIndex(void *a, void *b)
{
  if(((struct EntityInTree *)a)->Index == Tree_IndexToChange)
    ((struct EntityInTree *)a)->Index = Tree_NewIndex;
}

static bool testEdgeAlignedWith(double *x, double *y, double *z,
                                const int *Entity_P, int SuppListType2)
{
  bool aligned = false;
  double val1 = 0, val2 = 0;
  double tol = 1e-7;

  switch(SuppListType2) {
  case -1: // aligned with Cartesian X direction "X"
    val1 = x[abs(Entity_P[0]) - 1];
    val2 = x[abs(Entity_P[1]) - 1];
    break;
  case -2: // aligned with Cartesian Y direction "Y"
    val1 = y[abs(Entity_P[0]) - 1];
    val2 = y[abs(Entity_P[1]) - 1];
    break;
  case -3: // aligned with Cartesian Z direction "Z"
    val1 = z[abs(Entity_P[0]) - 1];
    val2 = z[abs(Entity_P[1]) - 1];
    break;
  case -4: // aligned with radius around X axis "Rx"
    val1 = atan2(y[abs(Entity_P[0]) - 1], z[abs(Entity_P[0]) - 1]);
    val2 = atan2(y[abs(Entity_P[1]) - 1], z[abs(Entity_P[1]) - 1]);
    break;
  case -5: // aligned with radius around Y axis "Ry"
    val1 = atan2(z[abs(Entity_P[0]) - 1], x[abs(Entity_P[0]) - 1]);
    val2 = atan2(z[abs(Entity_P[1]) - 1], x[abs(Entity_P[1]) - 1]);
    break;
  case -6: // aligned with radius around Z axis "Rz"
    val1 = atan2(x[abs(Entity_P[0]) - 1], y[abs(Entity_P[0]) - 1]);
    val2 = atan2(x[abs(Entity_P[1]) - 1], y[abs(Entity_P[1]) - 1]);
    break;
  default: Message::Error("Unknown 'AlignedWith parameter' %d", SuppListType2);
  }
  aligned = fabs(val2 - val1) < tol;
  return aligned;
}

// The nodes of a tree of edges, as a union-find structure where each node
// knows its sign relative to the root of its set: potential(n) = sign of n *
// potential(root). Each set also knows whether its potentials are fixed (see
// relate). The nodes are indexed by their position in the mesh.
struct Geo_TreeNodes {
  std::vector<int> parent; // -1 for a root
  std::vector<signed char> sign; // relative to the parent
  std::vector<int> size; // of the set of a root
  std::vector<char> fixed; // of the set of a root
  Geo_TreeNodes()
  {
    int n = Geo_GetNbrGeoNodes();
    parent.assign(n, -1);
    sign.assign(n, 1);
    size.assign(n, 1);
    fixed.assign(n, 0);
  }
  int index(long long num)
  { return (int)(Geo_GetGeoNodeOfNum(num) - Geo_GetGeoNode(0)); }
  // the root of the set of the node i, and the sign s of i relative to it
  int root(int i, int &s)
  {
    int r = i;
    s = 1;
    while(parent[r] >= 0) {
      s *= sign[r];
      r = parent[r];
    }
    // the nodes on the way now point to the root
    for(int u = i, su = s; parent[u] >= 0;) {
      int next = parent[u], snext = su * sign[u];
      parent[u] = r;
      sign[u] = su;
      u = next;
      su = snext;
    }
    return r;
  }
  // Adds the relation potential(i) = s * potential(j). Returns whether it
  // removes a free potential: if i and j are in different sets (unless both
  // are fixed), or if they are in the same set with the opposite relation (a
  // cycle through links whose product of signs is -1, which fixes the
  // potentials of the set, once). An edge of the tree is the relation s = 1
  // between its nodes.
  bool relate(int i, int j, int s)
  {
    int si, sj;
    int ri = root(i, si), rj = root(j, sj);
    if(ri == rj) {
      if(si == s * sj || fixed[ri]) return false;
      fixed[ri] = 1;
      return true;
    }
    bool removes = !(fixed[ri] && fixed[rj]);
    if(size[ri] < size[rj]) std::swap(ri, rj);
    parent[rj] = ri; // potential(rj) = si * s * sj * potential(ri)
    sign[rj] = si * s * sj;
    size[ri] += size[rj];
    fixed[ri] = fixed[ri] || fixed[rj];
    return removes;
  }
};

// Calls f(element, edge, its two nodes, its number) for each edge of the
// elements of a list of regions or of elements, of one dimension (all with dim
// < 0), in the order of the elements
template <class F>
static void Geo_ForEachEdge(List_T *List, bool isElementList, int dim, F f)
{
  if(!List) return;
  int n = isElementList ? List_Nbr(List) : Geo_GetNbrGeoElements();
  for(int i = 0; i < n; i++) {
    struct Geo_Element *ge;
    if(isElementList) {
      long long num;
      List_Read(List, i, &num);
      ge = Geo_GetGeoElementOfNum(num);
    }
    else {
      ge = Geo_GetGeoElement(i);
      if(!List_Search(List, &ge->Region, fcmp_int)) continue;
    }
    int d, nbr;
    Get_JacobianFunction(JACOBIAN_VOL, ge->Type, &d);
    if(dim >= 0 && d != dim) continue;
    if(ge->NbrEdges == 0) Geo_CreateEdgesOfElement(ge);
    const int *D = Geo_GetIM_Den(ge->Type, &nbr);
    for(int k = 0; k < ge->NbrEdges; k++) {
      const int *ends = D + k * NBR_MAX_SUBENTITIES_IN_ELEMENT;
      f(ge, ends, llabs(ge->NumNodes[abs(ends[0]) - 1]),
        llabs(ge->NumNodes[abs(ends[1]) - 1]), llabs(ge->NumEdges[k]));
    }
  }
}

// The tree of edges of EdgesOfTreeIn[Region, StartingOn SubRegion] (with
// SubRegion2 and AlignedWith for a sliding surface): the edges are taken in
// passes, each one in the order of the elements, and an edge is kept if it
// relates two nodes not yet related (Kruskal's algorithm):
// 1. the edges of the sliding surface (SubRegion2) aligned with the given
//    direction, and only these on that surface, so that its tree is the same
//    whatever the position of the rotor;
// 2. the edges of the lines, then of the surfaces of SubRegion;
// 3. the edges of Region.
//
// With periodic links of edges (Geo_TreeLinks), the potential of a copy of a
// node is that of its master times the coefficient (the sign) of the link: the
// tree is that of the nodes related in this way, so that it removes the free
// potentials of the problem with its links. The edges of the copies are left
// out (their values are given by the links), and so is an edge that relates
// two nodes already related through the links: taking it would set a flux to
// zero, e.g. that through a ring of the sliding surface closed by positive
// links, not remove a gauge freedom; a cycle through negative links fixes the
// potentials of its nodes, and one of its edges is kept.
//
// This needs the whole mesh. When the ranks only have their part of it (with
// rank-local Dofs and a distributed mesh), the tree is built by all the ranks
// together, by Geo_GenerateEdgesOfTreeOverRanks: the same tree (the order of
// the elements makes it unique), without any rank having the whole mesh. That
// algorithm knows neither sliding surfaces nor periodic links: such trees are
// built here by the first rank, which then has the whole mesh until the trees
// are built, and sent to the others (see Group_IsTreeOverRanks and
// Generate_TreesOverRanks).
void Geo_GenerateEdgesOfTree(List_T *InitialList, bool isInitialListEL,
                             List_T *InitialSuppList, bool isInitialSuppListEL,
                             List_T *InitialSuppList2,
                             bool isInitialSuppList2EL, int SuppListType2,
                             List_T **ExtendedList)
{
  *ExtendedList = List_Create(2000, 2000, sizeof(long long));

  Geo_TreeNodes nodes;
  struct Geo_TreeLinks *links = Current.GeoData ? Current.GeoData->TreeLinks : NULL;
  if(links && links->relations.empty()) links = NULL;
  if(links) {
    for(auto &r : links->relations) {
      // (a node that is its own copy, e.g. on the axis of a sector, is not
      // related to itself by a positive link, and is fixed by a negative one)
      if(r.first.first == r.first.second && r.second > 0) continue;
      nodes.relate(nodes.index(r.first.first), nodes.index(r.first.second),
                   (r.second < 0) ? -1 : 1);
    }
  }

  auto take = [&](long long n1, long long n2, long long num) {
    if(links && links->slaveEdges.count(num)) return;
    if(nodes.relate(nodes.index(n1), nodes.index(n2), 1))
      List_Add(*ExtendedList, &num);
  };

  // 1. the aligned edges of the sliding surface (SubRegion2), whose other
  // edges are not taken by the next passes
  std::unordered_set<long long> sliding;
  if(InitialSuppList2) {
    struct Geo_Element *last = NULL;
    double x[NBR_MAX_NODES_IN_ELEMENT], y[NBR_MAX_NODES_IN_ELEMENT],
      z[NBR_MAX_NODES_IN_ELEMENT];
    Geo_ForEachEdge(InitialSuppList2, isInitialSuppList2EL, -1,
                    [&](struct Geo_Element *ge, const int *ends, long long n1,
                        long long n2, long long num) {
                      if(ge != last) {
                        Geo_GetNodesCoordinates(ge->NbrNodes, ge->NumNodes, x,
                                                y, z);
                        last = ge;
                      }
                      sliding.insert(num);
                      if(testEdgeAlignedWith(x, y, z, ends, SuppListType2))
                        take(n1, n2, num);
                    });
  }
  // 2. the lines, then the surfaces of SubRegion, and 3. Region
  auto other = [&](struct Geo_Element *, const int *, long long n1,
                   long long n2, long long num) {
    if(!sliding.count(num)) take(n1, n2, num);
  };
  Geo_ForEachEdge(InitialSuppList, isInitialSuppListEL, 1, other);
  Geo_ForEachEdge(InitialSuppList, isInitialSuppListEL, 2, other);
  Geo_ForEachEdge(InitialList, isInitialListEL, -1, other);

  List_Sort(*ExtendedList, fcmp_longlong);
}

#if defined(HAVE_MPI)
// The tree of edges when each rank only has its part of the mesh: the elements
// of its partition and those of the other partitions that touch them. No rank
// can then run Geo_GenerateEdgesOfTree, which needs all the edges, but the
// ranks build its tree together, so that the results do not depend on the
// number of ranks.
//
// If each edge has as weight the position at which Geo_GenerateEdgesOfTree
// meets it (pass, element, edge in the element), that algorithm is Kruskal's:
// its tree is the minimum spanning forest for these weights. As the weights
// are all different, an edge is in this forest if and only if it is not the
// heaviest edge of a cycle. Any rank that sees a cycle can thus remove its
// heaviest edge, and what is left once all the cycles are broken is the tree.
//
// The cycles are broken in two steps:
//
// 1. Cycles within a rank. Each edge is given to one rank, its owner: the
//    lowest rank of the partitions of its elements, which has all of them and
//    thus knows its weight. Each rank applies Kruskal's algorithm to the edges
//    that it owns (Geo_ForestOfRank), which breaks the cycles made of its own
//    edges and leaves a forest.
//
// 2. Cycles across the ranks. A cycle that remains goes from the forest of a
//    rank to that of another through shared nodes (nodes whose elements are in
//    several partitions). Each rank simplifies its forest (Geo_PathsOfForest):
//    a branch that leads to no shared node cannot be on such a cycle and is in
//    the tree; what is left is made of paths between shared nodes or forks, and
//    each path becomes a single link between its two ends, as heavy as its
//    heaviest edge. The first rank applies Kruskal's algorithm to the links of
//    all the ranks (Geo_KeptPaths), a small graph: a link that it does not
//    keep is the heaviest part of a cycle, and the rank of its path removes
//    the heaviest edge of the path.
//
// Each rank then has the edges of the tree that it owns, and gets the other
// edges of the tree in its part of the mesh from their owners
// (Geo_AddTreeEdgesOfOtherRanks).

namespace {
struct Geo_UnionFind {
  std::vector<int> parent;
  int add()
  {
    parent.push_back((int)parent.size());
    return (int)parent.size() - 1;
  }
  int root(int i)
  {
    while(parent[i] != i) i = parent[i] = parent[parent[i]];
    return i;
  }
  bool merge(int i, int j)
  {
    i = root(i);
    j = root(j);
    if(i == j) return false;
    parent[j] = i;
    return true;
  }
};

// the index of a node from its number, in a union-find structure
struct Geo_NodesOfForest {
  std::unordered_map<long long, int> index;
  std::vector<long long> num;
  Geo_UnionFind sets;
  int get(long long n)
  {
    auto it = index.find(n);
    if(it != index.end()) return it->second;
    num.push_back(n);
    return index[n] = sets.add();
  }
};

// An edge of the forest of a rank: its weight (see Geo_ForestOfRank), its
// nodes (their index in Geo_NodesOfForest) and its number
struct Geo_ForestEdge {
  long long weight;
  int a, b; // (the nodes, in Geo_NodesOfForest)
  long long num;
};

// The paths of the forest of a rank between shared nodes or forks: the
// numbers of the nodes at both ends of each path (links), and the heaviest
// edge of each path (its position in the forest) with its weight
struct Geo_ForestPaths {
  std::vector<long long> links;
  std::vector<int> heaviest;
  std::vector<long long> weights;
};
} // namespace

// The lowest rank of the elements of the part of the mesh that contain each
// edge (its owner if it is this rank, which then has all these elements), and
// the rank of the elements around each node (-1 if several)
static void
Geo_RanksOfEdgesAndNodes(std::unordered_map<long long, int> &lowest,
                         std::unordered_map<long long, int> &rankOfNode)
{
  for(int i = 0; i < Geo_GetNbrGeoElements(); i++) {
    struct Geo_Element *ge = Geo_GetGeoElement(i);
    int rank = Geo_RankOfPartition(ge->Partition);
    for(int k = 0; k < ge->NbrEdges; k++) {
      auto it = lowest.emplace(llabs(ge->NumEdges[k]), rank).first;
      it->second = std::min(it->second, rank);
    }
    for(int k = 0; k < ge->NbrNodes; k++) {
      auto it = rankOfNode.emplace(llabs(ge->NumNodes[k]), rank).first;
      if(it->second != rank) it->second = -1;
    }
  }
}

// 1. The minimum spanning forest of the edges of this rank, with as weight of
// an edge its first position (pass, element number, edge in the element), the
// edges being taken in this order
static void Geo_ForestOfRank(List_T *InitialList, List_T *InitialSuppList,
                             std::unordered_map<long long, int> &lowest,
                             std::vector<Geo_ForestEdge> &forest,
                             Geo_NodesOfForest &nodes)
{
  const int me = Message::GetCommRank();
  auto pass = [&](int p, int dim, List_T *List) {
    for(int i = 0; i < Geo_GetNbrGeoElements(); i++) {
      struct Geo_Element *ge = Geo_GetGeoElement(i);
      if(!ge->NbrEdges || !List_Search(List, &ge->Region, fcmp_int)) continue;
      int d, n;
      Get_JacobianFunction(JACOBIAN_VOL, ge->Type, &d);
      if(dim >= 0 && d != dim) continue;
      const int *D = Geo_GetIM_Den(ge->Type, &n);
      for(int k = 0; k < ge->NbrEdges; k++) {
        long long num = llabs(ge->NumEdges[k]);
        if(lowest[num] != me) continue;
        const int *ends = D + k * NBR_MAX_SUBENTITIES_IN_ELEMENT;
        int a = nodes.get(llabs(ge->NumNodes[abs(ends[0]) - 1]));
        int b = nodes.get(llabs(ge->NumNodes[abs(ends[1]) - 1]));
        if(nodes.sets.merge(a, b))
          // (the number of the element in 46 bits)
          forest.push_back(
            {((long long)p << 50) | (ge->Num << 4) | k, a, b, num});
      }
    }
  };
  if(InitialSuppList) { // StartingOn
    pass(0, 1, InitialSuppList);
    pass(1, 2, InitialSuppList);
  }
  if(InitialList) pass(2, -1, InitialList);
}

// 2. The paths of the forest between shared nodes or forks, after removing the
// branches without shared nodes: degree counts the edges of a node that are
// still on such paths
static Geo_ForestPaths
Geo_PathsOfForest(const std::vector<Geo_ForestEdge> &forest,
                  const Geo_NodesOfForest &nodes,
                  std::unordered_map<long long, int> &rankOfNode)
{
  const int nNodes = (int)nodes.num.size();
  auto shared = [&](int i) { return rankOfNode[nodes.num[i]] < 0; };
  std::vector<std::vector<int> > edgesOfNode(nNodes);
  for(int e = 0; e < (int)forest.size(); e++) {
    edgesOfNode[forest[e].a].push_back(e);
    edgesOfNode[forest[e].b].push_back(e);
  }
  auto other = [&](int e, int i) {
    return (forest[e].a == i) ? forest[e].b : forest[e].a;
  };
  std::vector<int> degree(nNodes), leaves;
  std::vector<char> onPath(forest.size(), 1);
  for(int i = 0; i < nNodes; i++) {
    degree[i] = (int)edgesOfNode[i].size();
    if(degree[i] == 1 && !shared(i)) leaves.push_back(i);
  }
  while(!leaves.empty()) {
    int i = leaves.back();
    leaves.pop_back();
    for(int e : edgesOfNode[i]) {
      if(!onPath[e]) continue;
      onPath[e] = 0;
      degree[i]--;
      int j = other(e, i);
      if(--degree[j] == 1 && !shared(j)) leaves.push_back(j);
    }
  }
  auto end = [&](int i) { return shared(i) || degree[i] != 2; };
  Geo_ForestPaths paths;
  std::vector<char> walked(forest.size(), 0);
  for(int i = 0; i < nNodes; i++) {
    if(!degree[i] || !end(i)) continue;
    for(int e0 : edgesOfNode[i]) {
      if(!onPath[e0] || walked[e0]) continue;
      int j = i, e = e0, max = e0;
      while(1) {
        walked[e] = 1;
        if(forest[e].weight > forest[max].weight) max = e;
        j = other(e, j);
        if(end(j)) break;
        for(int f : edgesOfNode[j])
          if(onPath[f] && f != e) {
            e = f;
            break;
          }
      }
      paths.links.push_back(nodes.num[i]);
      paths.links.push_back(nodes.num[j]);
      paths.heaviest.push_back(max);
      paths.weights.push_back(forest[max].weight);
    }
  }
  return paths;
}

// The first rank applies Kruskal's algorithm to the links of the paths of all
// the ranks, and tells each rank which of its paths it keeps
static std::vector<int> Geo_KeptPaths(const Geo_ForestPaths &paths)
{
  const int np = Message::GetCommSize(), me = Message::GetCommRank();
  int count = (int)paths.weights.size(), total = 0;
  std::vector<int> counts(np), displs(np);
  std::vector<long long> allLinks, allWeights;
  MPI_Gather(&count, 1, MPI_INT, &counts[0], 1, MPI_INT, 0, MPI_COMM_WORLD);
  if(!me) {
    for(int r = 1; r < np; r++) displs[r] = displs[r - 1] + counts[r - 1];
    total = displs[np - 1] + counts[np - 1];
  }
  allWeights.resize(total + 1);
  MPI_Gatherv(paths.weights.data(), count, MPI_LONG_LONG, &allWeights[0],
              &counts[0], &displs[0], MPI_LONG_LONG, 0, MPI_COMM_WORLD);
  for(int r = 0; r < np; r++) {
    counts[r] *= 2;
    displs[r] *= 2;
  }
  allLinks.resize(2 * total + 1);
  MPI_Gatherv(paths.links.data(), 2 * count, MPI_LONG_LONG, &allLinks[0],
              &counts[0], &displs[0], MPI_LONG_LONG, 0, MPI_COMM_WORLD);
  std::vector<int> keep(total + 1), kept(count + 1), order(total);
  for(int j = 0; j < total; j++) order[j] = j;
  std::sort(order.begin(), order.end(),
            [&](int x, int y) { return allWeights[x] < allWeights[y]; });
  Geo_NodesOfForest ends;
  for(int j : order)
    keep[j] = ends.sets.merge(ends.get(allLinks[2 * j]),
                              ends.get(allLinks[2 * j + 1]));
  for(int r = 0; r < np; r++) {
    counts[r] /= 2;
    displs[r] /= 2;
  }
  MPI_Scatterv(&keep[0], &counts[0], &displs[0], MPI_INT, &kept[0], count,
               MPI_INT, 0, MPI_COMM_WORLD);
  return kept;
}

// Adds to the edges of the tree that this rank owns those of the other edges
// of its part of the mesh: each edge is asked to the rank chosen from its
// number, to which its owner sent it if it is in the tree
static void
Geo_AddTreeEdgesOfOtherRanks(std::vector<long long> &tree,
                             std::unordered_map<long long, int> &lowest)
{
  const int np = Message::GetCommSize(), me = Message::GetCommRank();
  const long long nEdges = Current.GeoData->NumCurrentEdge;
  if(!nEdges) return;
  auto rankOfEdge = [&](long long num) {
    return (int)((num - 1) * np / nEdges);
  };
  std::vector<std::vector<long long> > send(np), recv;
  for(long long num : tree) send[rankOfEdge(num)].push_back(num);
  Message::Exchange(send, recv);
  std::vector<long long> known;
  for(int r = 0; r < np; r++)
    known.insert(known.end(), recv[r].begin(), recv[r].end());
  std::sort(known.begin(), known.end());
  for(int r = 0; r < np; r++) send[r].clear();
  for(auto &it : lowest)
    if(it.second != me) send[rankOfEdge(it.first)].push_back(it.first);
  Message::Exchange(send, recv);
  for(int r = 0; r < np; r++) {
    send[r].clear();
    for(long long num : recv[r])
      if(std::binary_search(known.begin(), known.end(), num))
        send[r].push_back(num);
  }
  Message::Exchange(send, recv);
  for(int r = 0; r < np; r++)
    tree.insert(tree.end(), recv[r].begin(), recv[r].end());
}

void Geo_GenerateEdgesOfTreeOverRanks(List_T *InitialList,
                                      List_T *InitialSuppList,
                                      List_T **ExtendedList)
{
  std::unordered_map<long long, int> lowest, rankOfNode;
  Geo_RanksOfEdgesAndNodes(lowest, rankOfNode);

  std::vector<Geo_ForestEdge> forest;
  Geo_NodesOfForest nodes;
  Geo_ForestOfRank(InitialList, InitialSuppList, lowest, forest, nodes);

  // the tree edges of this rank: its forest, without the heaviest edge of each
  // path whose link the first rank does not keep
  Geo_ForestPaths paths = Geo_PathsOfForest(forest, nodes, rankOfNode);
  std::vector<int> kept = Geo_KeptPaths(paths);
  const int count = (int)paths.weights.size();
  std::vector<long long> tree;
  std::vector<char> removed(forest.size(), 0);
  long long stats[3] = {0, count, 0}; // edges, paths, paths cut
  for(int j = 0; j < count; j++) {
    if(kept[j]) continue;
    removed[paths.heaviest[j]] = 1;
    stats[2]++;
  }
  for(std::size_t e = 0; e < forest.size(); e++)
    if(!removed[e]) tree.push_back(forest[e].num);
  stats[0] = tree.size();
  MPI_Allreduce(MPI_IN_PLACE, stats, 3, MPI_LONG_LONG, MPI_SUM, MPI_COMM_WORLD);
  Message::Info("  %lld edges in the tree, %lld paths between the ranks "
                "checked (%lld cut)", stats[0], stats[1], stats[2]);

  Geo_AddTreeEdgesOfOtherRanks(tree, lowest);
  std::sort(tree.begin(), tree.end());
  *ExtendedList = List_Create((int)tree.size() + 1, 1000, sizeof(long long));
  for(long long num : tree) List_Add(*ExtendedList, &num);
}
#endif

static void Geo_GenerateFacetsOfSubTree(List_T *InitialList,
                                        List_T *ExtendedList,
                                        Tree_T *EntitiesInTree_T)
{
  int Nbr_Element, i_Element, Nbr_Entities2, i;
  long long Num_Entity1, Num_Entity2;
  struct Geo_Element *Geo_Element;
  int i_Entity2, Entity, Flag_Change;
  const int *D_Element, *Entity_P;
  struct EntityInTree *EntitiesInTree_P[NBR_MAX_ENTITIES_IN_ELEMENT];
  struct EntityInTree EntityInTree_S;

  Nbr_Element = Geo_GetNbrGeoElements();
  for(i_Element = 0; i_Element < Nbr_Element; i_Element++) {
    Geo_Element = Geo_GetGeoElement(i_Element);

    if(List_Search(InitialList, &Geo_Element->Region, fcmp_int)) {
      if(Geo_Element->NbrEdges == 0) Geo_CreateEdgesOfElement(Geo_Element);
      if(Geo_Element->NbrFacets == 0) Geo_CreateFacetsOfElement(Geo_Element);
      D_Element = Geo_GetIM_Dfe(Geo_Element->Type, &Nbr_Entities2);

      for(i = 0; i < Geo_Element->NbrEdges; i++) {
        Num_Entity1 = llabs(Geo_Element->NumEdges[i]);
        EntitiesInTree_P[i] =
          (struct EntityInTree *)Tree_PQuery(EntitiesInTree_T, &Num_Entity1);
      }

      for(i_Entity2 = 0; i_Entity2 < Geo_Element->NbrFacets; i_Entity2++) {
        Entity_P = D_Element + i_Entity2 * NBR_MAX_SUBENTITIES_IN_ELEMENT;

        i = 0;
        EntityInTree_S.Index = -1;
        while((Entity = abs(Entity_P[i++])) && (EntityInTree_S.Index < 0))
          if(EntitiesInTree_P[Entity - 1] != NULL)
            EntityInTree_S.Index = EntitiesInTree_P[Entity - 1]->Index;
        if(EntityInTree_S.Index < 0) EntityInTree_S.Index = Geo_Element->Num;

        Flag_Change = 0;

        while((Entity = abs(*(Entity_P++)))) {
          if(EntitiesInTree_P[--Entity] != NULL) {
            if(EntitiesInTree_P[Entity]->Index != EntityInTree_S.Index) {
              Tree_IndexToChange = EntitiesInTree_P[Entity]->Index;
              Tree_NewIndex = EntityInTree_S.Index;
              Tree_Action(EntitiesInTree_T, Geo_ChangeTreeIndex);
              Flag_Change = 1;
            }
            else if(Geo_Element->NbrFacets == 1)
              Flag_Change = 1;
          }
          else {
            EntityInTree_S.Num = llabs(Geo_Element->NumEdges[Entity]);
            EntitiesInTree_P[Entity] = (struct EntityInTree *)Tree_Add(
              EntitiesInTree_T, &EntityInTree_S);
            Flag_Change = 1;
          }
        }

        if(Flag_Change) {
          Num_Entity2 = llabs(Geo_Element->NumFacets[i_Entity2]);
          List_Add(ExtendedList, &Num_Entity2);
        }
      } // for i_Entity2 ...
    } // if Region ...
  } // for i_Element ...
}

void Geo_GenerateFacetsOfTree(List_T *InitialList, List_T *InitialSuppList,
                              List_T *InitialSuppList2, List_T **ExtendedList)
{
  Tree_T *EntitiesInTree_T;

  *ExtendedList = List_Create(2000, 2000, sizeof(long long));

  EntitiesInTree_T = Tree_Create(sizeof(struct EntityInTree), fcmp_longlong);

  if(InitialSuppList2 != NULL)
    Geo_GenerateFacetsOfSubTree(InitialSuppList2, *ExtendedList,
                                EntitiesInTree_T);
  if(InitialSuppList != NULL)
    Geo_GenerateFacetsOfSubTree(InitialSuppList, *ExtendedList,
                                EntitiesInTree_T);
  if(InitialList != NULL)
    Geo_GenerateFacetsOfSubTree(InitialList, *ExtendedList, EntitiesInTree_T);

  Tree_Delete(EntitiesInTree_T);

  List_Sort(*ExtendedList, fcmp_longlong);
}
