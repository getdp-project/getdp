// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

// The auxiliary-space Maxwell solver (AMS) of hypre for the PETSc interface
// (see LinAlg_PETSC.cpp): the discrete gradient and the coordinates of the
// nodes, from the mesh edges of the edge unknowns, the tree gauge and the
// cleaning of the right-hand side.

#include <math.h>
#include <cmath>
#include <complex>
#include <climits>
#include <map>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <algorithm>
#include <functional>
#include <string>
#include <cstring>
#include <sstream>
#include <stdio.h>
#include "GetDPConfig.h"
#include "LinAlg.h"
#include "SparseRows.h"
#include "LinAlg_PETSC.h"
#include "MallocUtils.h"
#include "Message.h"
#include "Get_ConstraintOfElement.h"
#include "DofData.h"
#include "GeoData.h"
#include "ExtendedGroup.h"
#include "BF.h"

#if defined(HAVE_PETSC)

#if defined(PETSC_HAVE_HYPRE)
// hypre's AMS (Hiptmair-Xu) preconditioner for edge unknowns needs the discrete
// gradient G, from the nodes to the edges, and the edge vectors (see
// _setupAMS)

// The mesh edges of the current system, with their row (-1 if not an
// unknown), and their nodes (G has 1 in the column of the first node and -1 in
// the column of the second). G has a column for each node with an edge unknown,
// as hypre expects when the edges of Dirichlet boundaries are eliminated: with
// the columns of the nodes of these boundaries, G x is the vector of each edge
// and AMS's nodal space reaches the boundaries, which matters when most edges
// touch them (e.g. in thin conductors). A node is outside when one of its
// edges is not an unknown (its gradient is not in the space).
//
// With periodic Link constraints, the edges of a slave entity are not unknowns
// (their row is LINKED) but their values are those of the unknowns of their
// masters, and a node and its periodic copies have the same value, up to the
// factor of the links (e.g. -1 for an antiperiodic link): G has one column for
// all of them, numbered by their final master (see _getAMSPeriodicNodes), with
// the factor of each node in the rows of its edges. G x is then the gradient
// of a periodic function, which the curl-curl matrix maps to zero.
struct AMSEdges {
  static const int LINKED = -2; // row of an edge linked to an unknown
  struct Edge {
    int num, row;
    int v[2]; // its nodes (numbers), the first one with 1 in G
    int n[2]; // the index of their final master in nodes
    double s[2]; // the factor of each node with respect to its master
    bool own; // in an element of the mesh partition of this rank
  };
  std::vector<Edge> edges;
  std::unordered_map<int, int> nodeIndex; // node number -> index in nodes
  std::vector<int> nodes, minRow;
  std::vector<char> outside;
  // node number -> (number of its final master, factor), for the periodic
  // copies of the nodes
  std::unordered_map<int, std::pair<int, double> > periodic;
  // the final master of a node and its factor
  int masterOf(int num, double &s) const
  {
    auto it = periodic.find(num);
    if(it == periodic.end()) {
      s = 1.;
      return num;
    }
    s = it->second.second;
    return it->second.first;
  }
  // the index in nodes of (the final master of) a node, or -1
  int indexOf(int num) const
  {
    double s;
    auto it = nodeIndex.find(masterOf(num, s));
    return (it == nodeIndex.end()) ? -1 : it->second;
  }
};

// Asks each rank r about the numbers ask[r] (all the ranks call it): rank r
// gives answer(number) for each of them, and these answers replace ask[r]
template <class F>
static void _askRanks(std::vector<std::vector<int> > &ask, F answer)
{
  std::vector<std::vector<int> > recv;
  Message::Exchange(ask, recv);
  for(auto &numbers : recv)
    for(int &num : numbers) num = answer(num);
  Message::Exchange(recv, ask);
}

// Replaces the rows of A by the rows of the matrix of the field, or -1 for the
// rows that are not in the field (all the ranks call it)
static void _rowsInField(const AMSField &field, std::vector<int> &rows)
{
  // the field has the rows of each rank in increasing order, after those of
  // the previous ranks
  PetscInt n, first = 0;
  const PetscInt *idx;
  _try(ISGetLocalSize(field.is, &n));
  _try(ISGetIndices(field.is, &idx));
  MPI_Comm comm = PetscObjectComm((PetscObject)field.A);
  PetscMPIInt size, rank;
  MPI_Comm_size(comm, &size);
  MPI_Comm_rank(comm, &rank);
  MPI_Exscan(&n, &first, 1, MPIU_INT, MPI_SUM, comm);
  if(!rank) first = 0;
  auto rowInField = [&](int row) {
    const PetscInt *it = std::lower_bound(idx, idx + n, (PetscInt)row);
    return (it == idx + n || *it != row) ? -1 : (int)(first + (it - idx));
  };
  // a rank asks the rows it does not own to their owner
  const PetscInt *ranges;
  _try(MatGetOwnershipRanges(field.A, &ranges));
  std::vector<std::vector<int> > ask(size), where(size);
  for(std::size_t i = 0; i < rows.size(); i++) {
    if(rows[i] < 0) continue;
    int owner = _ownerOf(ranges, size, rows[i]);
    if(owner == rank)
      rows[i] = rowInField(rows[i]);
    else {
      ask[owner].push_back(rows[i]);
      where[owner].push_back(i);
    }
  }
  if(size > 1) _askRanks(ask, rowInField);
  for(int r = 0; r < size; r++)
    for(std::size_t j = 0; j < ask[r].size(); j++) rows[where[r][j]] = ask[r][j];
  _try(ISRestoreIndices(field.is, &idx));
}

// The periodic copies of the nodes, from the Links of the edges of the type of
// Dof numType: each edge (two nodes, in increasing order of their numbers, see
// edges) that is linked to another one, its master, gives the nodes of the
// master that are the periodic copies of its nodes: those in the same position
// when the nodes of both edges are sorted by Geo_NodeKey (which orients an
// entity and its periodic counterpart in the same way), with the factor
// s = c o o_m, where c is the coefficient of the link (with the relative
// orientation of the edges) and o, o_m are 1 if the edges are oriented in the
// order of the keys, -1 otherwise. A master can itself be a slave (e.g. at the
// corners of a cell periodic in several directions, linked twice): each set of
// nodes connected by links is walked from its final master (the node that the
// chain of the periodic nodes of each of them ends at, see Geo_GetNodeKey),
// which gives the factor of each of them with respect to the final master
// through all the links in between. All the ranks have the elements of the
// regions of the Link constraints and their Dofs, and get the same final
// masters.
template <class EdgeMap>
static void _getAMSPeriodicNodes(struct DofData *DofData_P, int NumType,
                                 const EdgeMap &edges, AMSEdges &a)
{
  std::unordered_map<int, std::pair<int, int> > nodesOf; // edge -> its nodes
  for(auto &e : edges) nodesOf[e.second.num] = e.first;
  // the nodes of an edge sorted by key, and 1 if it is their order in the
  // edge, -1 otherwise
  auto byKey = [](const std::pair<int, int> &n, int k[2]) {
    struct Geo_NodeKey k0, k1;
    Geo_GetNodeKey(n.first, k0);
    Geo_GetNodeKey(n.second, k1);
    bool swap = Geo_IsNodeKeyBefore(k1, k0);
    k[0] = swap ? n.second : n.first;
    k[1] = swap ? n.first : n.second;
    return swap ? -1. : 1.;
  };
  // the links of the nodes: phi(node) = factor * phi(other node), both ways
  std::unordered_map<int, std::vector<std::pair<int, double> > > links;
  for(auto &e : edges) {
    struct Dof *Dof_P = Dof_GetDofStruct(DofData_P, NumType, e.second.num, 0);
    if(!Dof_P || Dof_P->Type != DOF_LINK) continue;
    struct Dof *Master_P = Dof_P->Case.Link.Dof;
    if(!Master_P || Master_P->NumType != NumType) continue;
    auto it = nodesOf.find(Master_P->Entity);
    if(it == nodesOf.end()) continue;
    int k[2], km[2];
    double s = Dof_P->Case.Link.Coef * byKey(e.first, k) * byKey(it->second, km);
    for(int j = 0; j < 2; j++) {
      if(k[j] == km[j]) continue;
      links[k[j]].push_back(std::make_pair(km[j], s));
      links[km[j]].push_back(std::make_pair(k[j], 1. / s));
    }
  }
  if(links.empty()) return;
  // the sets of linked nodes, walked from their final master (the smallest
  // node that is its own final master, or the smallest node if there is
  // none), in increasing order of the node numbers (the same on all the ranks)
  std::vector<int> all;
  for(auto &l : links) all.push_back(l.first);
  std::sort(all.begin(), all.end());
  std::unordered_set<int> done;
  std::vector<int> set;
  for(int start : all) {
    if(done.count(start)) continue;
    set.assign(1, start);
    done.insert(start);
    for(std::size_t q = 0; q < set.size(); q++)
      for(auto &l : links[set[q]])
        if(done.insert(l.first).second) set.push_back(l.first);
    int master = -1;
    for(int num : set) {
      struct Geo_NodeKey key;
      Geo_GetNodeKey(num, key);
      if(key.tag == num && (master < 0 || num < master)) master = num;
    }
    if(master < 0) master = *std::min_element(set.begin(), set.end());
    // phi(u) = f phi(v) = s(u) phi(master)
    std::unordered_map<int, double> factor;
    factor[master] = 1.;
    set.assign(1, master);
    for(std::size_t q = 0; q < set.size(); q++) {
      int u = set[q];
      for(auto &l : links[u]) {
        if(factor.count(l.first)) continue;
        factor[l.first] = factor[u] / l.second;
        set.push_back(l.first);
      }
    }
    for(auto &f : factor)
      if(f.first != master)
        a.periodic[f.first] = std::make_pair(master, f.second);
  }
}

// The edges of the unknowns of the field, or of the system if there is none
static bool _getAMSEdges(struct DofData *DofData_P, AMSEdges &a,
                         const AMSField *field = nullptr)
{
  int NumType = field ? field->numType : 0;
  for(int i = 0; i < List_Nbr(DofData_P->DofList) && !field; i++) {
    struct Dof *Dof_P = (struct Dof *)List_Pointer(DofData_P->DofList, i);
    if(!i) NumType = Dof_P->NumType;
    else if(Dof_P->NumType != NumType) {
      Message::Error("AMS needs a system with the edge unknowns of a single "
                     "basis function (or a field of fieldsplit)");
      return false;
    }
  }
  // the row of an edge, LINKED if it is linked (through any number of links)
  // to an unknown, -1 if it is not an unknown
  auto rowOf = [&](int num) {
    struct Dof *Dof_P = Dof_GetDofStruct(DofData_P, NumType, num, 0);
    if(!Dof_P) return -1;
    bool linked = false;
    while(Dof_P->Type == DOF_LINK && Dof_P->Case.Link.Dof) {
      Dof_P = Dof_P->Case.Link.Dof;
      linked = true;
    }
    if(Dof_P->Type != DOF_UNKNOWN && Dof_P->Type != DOF_UNKNOWN_INIT)
      return -1;
    return linked ? AMSEdges::LINKED : Dof_P->Case.Unknown.NumDof - 1;
  };
  // the edges of the elements, from their first to their second node in
  // increasing order of the node numbers, sorted by nodes (they are taken from
  // the elements, as the table of the edges is not there when the edges were
  // read from the .pre file): their number, whether they are in an element of
  // the partition of this rank, and otherwise the rank of an element that
  // has them
  struct EdgeInfo {
    int num = 0, other = -1;
    bool own = false;
  };
  const int np = Message::GetCommSize();
  std::map<std::pair<int, int>, EdgeInfo> edges;
  for(int i = 0; i < Geo_GetNbrGeoElements(); i++) {
    struct Geo_Element *ge = Geo_GetGeoElement(i);
    const bool own = Dof_IsPartitionOfThisRank(ge->Partition);
    for(int k = 0; k < ge->NbrEdges; k++) {
      const int *local = Geo_GetNodesOfEdgeInElement(ge, k);
      if(!local[0] || !local[1] || local[2]) continue;
      int n0 = abs(ge->NumNodes[abs(local[0]) - 1]);
      int n1 = abs(ge->NumNodes[abs(local[1]) - 1]);
      EdgeInfo &e = edges[std::make_pair(std::min(n0, n1), std::max(n0, n1))];
      e.num = abs(ge->NumEdges[k]);
      if(own) e.own = true;
      e.other = Geo_RankOfPartition(ge->Partition);
    }
  }

  // the rows of the edges: with rank-local Dofs a rank only has the Dofs of
  // the edges of its own elements, and asks the rows of the others to the
  // rank of an element that has them
  std::vector<int> rows(edges.size(), -1);
  std::vector<std::vector<int> > send(np), asked(np);
  int i = 0;
  for(auto &e : edges) {
    if(e.second.own || !Dof_UseLocalDofs())
      rows[i] = rowOf(e.second.num);
    else {
      send[e.second.other].push_back(e.second.num);
      asked[e.second.other].push_back(i);
    }
    i++;
  }
  if(Dof_UseLocalDofs()) {
    _askRanks(send, rowOf);
    for(int r = 0; r < np; r++)
      for(std::size_t j = 0; j < send[r].size(); j++)
        rows[asked[r][j]] = send[r][j];
  }
  if(field) _rowsInField(*field, rows);
  _getAMSPeriodicNodes(DofData_P, NumType, edges, a);

  i = 0;
  for(auto &e : edges) {
    const int nodes[2] = {e.first.first, e.first.second};
    AMSEdges::Edge ed;
    ed.num = e.second.num;
    ed.own = e.second.own;
    ed.row = rows[i++];
    for(int j = 0; j < 2; j++) {
      ed.v[j] = nodes[j];
      int num = a.masterOf(nodes[j], ed.s[j]);
      auto it = a.nodeIndex.find(num);
      if(it == a.nodeIndex.end()) {
        it = a.nodeIndex.insert(std::make_pair(num, (int)a.nodes.size())).first;
        a.nodes.push_back(num);
        a.minRow.push_back(INT_MAX);
        a.outside.push_back(0);
      }
      ed.n[j] = it->second;
      if(ed.row >= 0)
        a.minRow[it->second] = std::min(a.minRow[it->second], ed.row);
      else if(ed.row != AMSEdges::LINKED)
        a.outside[it->second] = 1;
    }
    a.edges.push_back(ed);
  }
  return true;
}

// The columns of G: the nodes with an edge unknown, owned by the rank of their
// first edge unknown and numbered by rank, then by node number. Gets the column
// of each node of a, or -1, and the nodes of the columns this rank owns, and
// returns the number of columns, and in gradients the number of nodes whose
// edges are all unknowns (all the ranks call it).
static PetscInt _numberAMSNodes(Mat A, const AMSEdges &a, std::vector<int> &col,
                                std::vector<int> &myNodes, PetscInt &gradients)
{
  const std::vector<int> &nodes = a.nodes, &minRow = a.minRow;
  const std::vector<char> &outside = a.outside;
  auto inG = [&](std::size_t i) { return minRow[i] != INT_MAX; };
  PetscInt nin = 0;
  PetscMPIInt size, rank;
  MPI_Comm comm = PetscObjectComm((PetscObject)A);
  MPI_Comm_size(comm, &size);
  MPI_Comm_rank(comm, &rank);
  const PetscInt *ranges;
  _try(MatGetOwnershipRanges(A, &ranges));
  col.assign(nodes.size(), -1);
  PetscInt ncols = 0;
  if(Dof_UseLocalDofs()) {
    // A rank may only have a part of the mesh: it knows all the edges of the
    // nodes of its own elements, and thus whether these nodes are in the space
    // and who owns them. Each rank numbers the nodes it owns after those of
    // the previous ranks, and asks the owners the numbers of the other nodes
    // of the edges of its rows.
    std::vector<char> complete(nodes.size(), 0);
    for(int e = 0; e < Geo_GetNbrGeoElements(); e++) {
      struct Geo_Element *ge = Geo_GetGeoElement(e);
      if(!Dof_IsPartitionOfThisRank(ge->Partition)) continue;
      for(int k = 0; k < ge->NbrNodes; k++) {
        int i = a.indexOf(abs(ge->NumNodes[k]));
        if(i >= 0) complete[i] = 1;
      }
    }
    for(std::size_t i = 0; i < nodes.size(); i++) {
      if(!complete[i] || !inG(i) || minRow[i] < ranges[rank] ||
         minRow[i] >= ranges[rank + 1])
        continue;
      myNodes.push_back(nodes[i]);
      if(!outside[i]) nin++;
    }
    std::sort(myNodes.begin(), myNodes.end());
    PetscInt nloc = myNodes.size(), first = 0;
    MPI_Exscan(&nloc, &first, 1, MPIU_INT, MPI_SUM, comm);
    if(!rank) first = 0;
    MPI_Allreduce(&nloc, &ncols, 1, MPIU_INT, MPI_SUM, comm);
    auto columnOf = [&](int num) {
      auto it = std::lower_bound(myNodes.begin(), myNodes.end(), num);
      return (it == myNodes.end() || *it != num) ?
               -1 :
               (int)(first + (it - myNodes.begin()));
    };
    std::vector<std::vector<int> > send(size), asked(size);
    std::vector<char> requested(nodes.size(), 0);
    for(auto &ed : a.edges) {
      if(ed.row < ranges[rank] || ed.row >= ranges[rank + 1]) continue;
      for(int j = 0; j < 2; j++) {
        int k = ed.n[j];
        if(requested[k]) continue; // (the nodes of an edge unknown are in G)
        requested[k] = 1;
        int owner = _ownerOf(ranges, size, minRow[k]);
        if(owner == rank)
          col[k] = columnOf(nodes[k]);
        else {
          send[owner].push_back(nodes[k]);
          asked[owner].push_back(k);
        }
      }
    }
    _askRanks(send, columnOf);
    for(int r = 0; r < size; r++)
      for(std::size_t j = 0; j < send[r].size(); j++)
        col[asked[r][j]] = send[r][j];
  }
  else {
    std::vector<std::pair<int, int> > cols; // (owner, node number) -> index
    for(std::size_t i = 0; i < nodes.size(); i++) {
      if(!inG(i)) continue;
      int owner = _ownerOf(ranges, size, minRow[i]);
      cols.push_back(std::make_pair(owner, nodes[i]));
      if(!outside[i] && owner == rank) nin++;
    }
    std::sort(cols.begin(), cols.end());
    ncols = cols.size();
    for(std::size_t i = 0; i < cols.size(); i++) {
      col[a.nodeIndex.at(cols[i].second)] = i;
      if(cols[i].first == rank) myNodes.push_back(cols[i].second);
    }
  }
  MPI_Allreduce(&nin, &gradients, 1, MPIU_INT, MPI_SUM,
                PetscObjectComm((PetscObject)A));
  return ncols;
}

// With -getdp_ams_check: prints |A G x| / (|A| |G x|) for a random x on the
// nodes whose edges are all unknowns (inside[i] for the i-th column of this
// rank), which is round-off for a correct G and a matrix without mass term
static void _checkAMS(Mat A, Mat G, const std::vector<char> &inside)
{
  Vec x, Gx, AGx;
  _try(MatCreateVecs(G, &x, &Gx));
  _try(VecDuplicate(Gx, &AGx));
  _try(VecSetRandom(x, NULL));
  PetscScalar *px;
  _try(VecGetArray(x, &px));
  for(std::size_t i = 0; i < inside.size(); i++)
    if(!inside[i]) px[i] = 0.;
  _try(VecRestoreArray(x, &px));
  _try(MatMult(G, x, Gx));
  _try(MatMult(A, Gx, AGx));
  PetscReal nA, nGx, nAGx;
  _try(MatNorm(A, NORM_INFINITY, &nA));
  _try(VecNorm(Gx, NORM_INFINITY, &nGx));
  _try(VecNorm(AGx, NORM_INFINITY, &nAGx));
  Message::Info("AMS check: |A G x| / (|A| |G x|) = %g", nAGx / (nA * nGx));
  _try(VecDestroy(&x));
  _try(VecDestroy(&Gx));
  _try(VecDestroy(&AGx));
}

// Gives hypre's AMS (Hiptmair-Xu) preconditioner, selected with -pc_type hypre
// -pc_hypre_type ams, the discrete gradient and the edge constant vectors of
// the current system, whose unknowns must all be edge unknowns of one basis
// function. G has one row per edge unknown and one column per node with an edge
// unknown, also on Dirichlet boundaries, the periodic copies of a node having
// the column of their final master (see AMSEdges); at least one node must
// have all its edges in the unknowns. Each rank sets its own rows; the nodes are
// numbered the same way by all the ranks, or by their owner (see
// _numberAMSNodes).
// Options read here: -getdp_ams_zero_beta for a matrix without mass term,
// -getdp_ams_check (see _checkAMS). With a field, pc and A are those of the
// field (see _setupAMSOfFields).
void _setupAMS(struct DofData *D, PC pc, Mat A, const AMSField *field)
{
  AMSEdges a;
  if(!_getAMSEdges(D, a, field)) return;
  std::vector<int> col, myNodes;
  PetscInt gradients = 0;
  PetscInt ncols = _numberAMSNodes(A, a, col, myNodes, gradients);
  if(!gradients) { // (the same on all the ranks)
    Message::Error("AMS: no node has all its edges in the unknowns (e.g. because "
                   "of a tree gauge), so there is no discrete gradient");
    return;
  }
  PetscInt nloc = myNodes.size();

  PetscInt rstart, rend;
  _try(MatGetOwnershipRange(A, &rstart, &rend));
  Mat G;
  _try(MatCreateAIJ(PetscObjectComm((PetscObject)A), rend - rstart, nloc,
                    PETSC_DETERMINE, ncols, 2, NULL, 2, NULL, &G));
  // the rows of G, and the edge constant vectors: the values of the constant
  // fields (1, 0, 0), (0, 1, 0) and (0, 0, 1) on the edges, from the
  // coordinates of their nodes (G applied to the coordinates of the nodes,
  // which hypre computes when it is given the coordinates, would need one
  // position per column, which the periodic copies of a node do not have)
  Vec cst[3];
  _try(MatCreateVecs(G, NULL, &cst[0]));
  _try(VecDuplicate(cst[0], &cst[1]));
  _try(VecDuplicate(cst[0], &cst[2]));
  for(auto &ed : a.edges) {
    if(ed.row < rstart || ed.row >= rend) continue;
    PetscInt r = ed.row;
    for(int j = 0; j < 2; j++) {
      PetscInt c = col[ed.n[j]];
      // (added: both nodes of an edge can be copies of the same node)
      PetscScalar v = (j ? -1. : 1.) * ed.s[j];
      if(c >= 0) _try(MatSetValues(G, 1, &r, 1, &c, &v, ADD_VALUES));
    }
    struct Geo_Node *n0 = Geo_GetGeoNodeOfNum(ed.v[0]);
    struct Geo_Node *n1 = Geo_GetGeoNodeOfNum(ed.v[1]);
    PetscScalar d[3] = {n0->x - n1->x, n0->y - n1->y, n0->z - n1->z};
    for(int k = 0; k < 3; k++)
      _try(VecSetValues(cst[k], 1, &r, &d[k], INSERT_VALUES));
  }
  _try(MatAssemblyBegin(G, MAT_FINAL_ASSEMBLY));
  _try(MatAssemblyEnd(G, MAT_FINAL_ASSEMBLY));
  for(int k = 0; k < 3; k++) {
    _try(VecAssemblyBegin(cst[k]));
    _try(VecAssemblyEnd(cst[k]));
  }
  _try(PCHYPRESetDiscreteGradient(pc, G));
  _try(PCHYPRESetEdgeConstantVectors(pc, cst[0], cst[1], cst[2]));
  for(int k = 0; k < 3; k++) _try(VecDestroy(&cst[k]));
  PetscBool zeroBeta = PETSC_FALSE, check = PETSC_FALSE;
  _try(PetscOptionsGetBool(NULL, NULL, "-getdp_ams_zero_beta",
                           &zeroBeta, NULL));
  _try(PetscOptionsGetBool(NULL, NULL, "-getdp_ams_check", &check,
                           NULL));
  if(zeroBeta) _try(PCHYPRESetBetaPoissonMatrix(pc, NULL));
  PetscInt nrows;
  _try(MatGetSize(A, &nrows, NULL));
  Message::Info("AMS: discrete gradient with %d edge unknowns and %d nodes%s%s",
                (int)nrows, (int)ncols,
                a.periodic.empty() ? "" : " (periodic copies merged)",
                zeroBeta ? ", no mass term" : "");
  if(check) {
    std::vector<char> inside(nloc);
    for(PetscInt i = 0; i < nloc; i++)
      inside[i] = !a.outside[a.nodeIndex.at(myNodes[i])];
    _checkAMS(A, G, inside);
  }
  _try(PetscObjectCompose((PetscObject)pc, "getdp_ams_G", (PetscObject)G));
  _try(MatDestroy(&G)); // referenced by the preconditioner
}

// whether the preconditioner is one of hypre's
bool _isHypre(PC pc)
{
  PetscBool hypre;
  _try(PetscObjectTypeCompare((PetscObject)pc, PCHYPRE, &hypre));
  return hypre;
}

// The discrete gradient given to AMS by _setupAMS, or NULL
static Mat _getAMSGradient(PC pc)
{
  PetscObject G = NULL;
  _try(PetscObjectQuery((PetscObject)pc, "getdp_ams_G", &G));
  return (Mat)G;
}

// Whether pc is hypre's AMS and has not been set up yet: _setupAMS is done once
// per preconditioner, to which it attaches G
bool _needsAMSSetup(PC pc)
{
  if(!_isHypre(pc) || _getAMSGradient(pc)) return false;
  const char *hypreType = "";
  _try(PCHYPREGetType(pc, &hypreType));
  return !strcmp(hypreType, "ams");
}

// The numbers of the edges of the group name, which must be defined with
// EdgesOfTreeIn; the tree is built with the periodic links of the edges of the
// function spaces of the system D, as the tree of a constraint would be (see
// Geo_GenerateEdgesOfTree)
static bool _getTreeEdges(char *name, struct DofData *D, std::set<int> &tree)
{
  int i = List_ISearchSeq(Problem_S.Group, name, fcmp_Group_Name);
  if(i < 0) {
    Message::Error("Unknown group '%s' for -getdp_ams_tree_group", name);
    return false;
  }
  struct Group *Group_P = (struct Group *)List_Pointer(Problem_S.Group, i);
  if(Group_P->FunctionType != EDGESOFTREEIN) {
    Message::Error("Group '%s' is not defined with EdgesOfTreeIn", name);
    return false;
  }
  for(int j = 0; j < List_Nbr(D->FunctionSpaceIndex); j++)
    Generate_TreeLinks((struct FunctionSpace *)List_Pointer(
      Problem_S.FunctionSpace, *(int *)List_Pointer(D->FunctionSpaceIndex, j)));
  if(!Group_P->ExtendedList) Generate_ExtendedGroup(Group_P);
  for(int j = 0; j < List_Nbr(Group_P->ExtendedList); j++) {
    int num;
    List_Read(Group_P->ExtendedList, j, &num);
    tree.insert(abs(num));
  }
  return true;
}

// Replaces the 4 integers (in ints) and 3 values (in vals) of each item of
// each rank of comm by those of all the ranks, one rank after the other, on
// the first rank, and by nothing on the others
static void _gatherOnFirstRank(MPI_Comm comm, std::vector<int> &ints,
                               std::vector<double> &vals)
{
  PetscMPIInt np, me;
  MPI_Comm_size(comm, &np);
  MPI_Comm_rank(comm, &me);
  std::vector<int> counts(np), displs(np);
  int count = (int)vals.size() / 3, total = 0;
  MPI_Gather(&count, 1, MPI_INT, counts.data(), 1, MPI_INT, 0, comm);
  for(int r = 0; r < np; r++) {
    displs[r] = total;
    total += counts[r];
  }
  std::vector<int> allInts(me ? 0 : 4 * total);
  std::vector<double> allVals(me ? 0 : 3 * total);
  for(int r = 0; r < np; r++) {
    counts[r] *= 3;
    displs[r] *= 3;
  }
  MPI_Gatherv(vals.data(), 3 * count, MPI_DOUBLE, allVals.data(),
              counts.data(), displs.data(), MPI_DOUBLE, 0, comm);
  for(int r = 0; r < np; r++) {
    counts[r] = counts[r] / 3 * 4;
    displs[r] = displs[r] / 3 * 4;
  }
  MPI_Gatherv(ints.data(), 4 * count, MPI_INT, allInts.data(), counts.data(),
              displs.data(), MPI_INT, 0, comm);
  ints.swap(allInts);
  vals.swap(allVals);
}

// On the first rank: the nodes of the tree, sorted by number, and psi by
// breadth-first walks from the nodes outside G, then from any node left (a
// tree of its own, with psi = 0 at its first node). The nodes outside G (those
// of the fixed edges, e.g. on Dirichlet boundaries) are not free, but psi can
// be a constant on each set of them that the tree connects by its edges
// between them (e.g. on each connected Dirichlet boundary: the tree starts on
// them), whose gradient leaves the fixed edges unchanged: 0 on the first set
// reached, and on the others what the tree edges between the sets give (the
// tree then joins two separate boundaries by one path, whose circulation is
// set to zero). The tree edge e has 4 integers in allInts, the numbers of (the
// final masters of) its two nodes (replaced here by their index in nodes) and
// whether these are outside G, and 3 values in allVals: the value of a and the
// factors of its two nodes with respect to their masters (periodic links),
// i.e. their entries in G.
static void _walkTree(std::vector<int> &allInts,
                      const std::vector<double> &allVals,
                      std::vector<int> &nodes, std::vector<double> &psi)
{
  const int total = (int)allVals.size() / 3;
  for(int e = 0; e < total; e++) {
    nodes.push_back(allInts[4 * e]);
    nodes.push_back(allInts[4 * e + 1]);
  }
  std::sort(nodes.begin(), nodes.end());
  nodes.erase(std::unique(nodes.begin(), nodes.end()), nodes.end());
  auto index = [&](int num) {
    return (int)(std::lower_bound(nodes.begin(), nodes.end(), num) -
                 nodes.begin());
  };
  std::vector<char> outside(nodes.size(), 0), done(nodes.size(), 0);
  std::vector<std::vector<int> > adj(nodes.size());
  for(int e = 0; e < total; e++) {
    for(int j = 0; j < 2; j++) {
      int k = index(allInts[4 * e + j]);
      allInts[4 * e + j] = k;
      if(allInts[4 * e + 2 + j]) outside[k] = 1;
      adj[k].push_back(e);
    }
  }
  // the sets of nodes outside G connected by tree edges
  std::vector<int> parent(nodes.size());
  for(std::size_t n = 0; n < nodes.size(); n++) parent[n] = (int)n;
  std::function<int(int)> root = [&](int n) {
    return (parent[n] == n) ? n : (parent[n] = root(parent[n]));
  };
  for(int e = 0; e < total; e++) {
    int k0 = allInts[4 * e], k1 = allInts[4 * e + 1];
    if(outside[k0] && outside[k1]) parent[root(k0)] = root(k1);
  }
  std::vector<std::vector<int> > members(nodes.size());
  for(std::size_t n = 0; n < nodes.size(); n++)
    if(outside[n]) members[root(n)].push_back((int)n);
  psi.assign(nodes.size(), 0.);
  std::vector<int> queue;
  // reaching a node: psi there, and the same on its whole set if it is outside
  auto reach = [&](int u, double value) {
    if(!outside[u]) {
      done[u] = 1;
      psi[u] = value;
      queue.push_back(u);
      return;
    }
    for(int m : members[root(u)]) {
      done[m] = 1;
      psi[m] = value;
      queue.push_back(m);
    }
  };
  for(int pass = 0; pass < 2; pass++) {
    for(std::size_t n = 0; n < nodes.size(); n++) {
      if(done[n] || (!pass && !outside[n])) continue;
      queue.clear();
      reach((int)n, 0.);
      for(std::size_t q = 0; q < queue.size(); q++) {
        int k = queue[q];
        for(int e : adj[k]) {
          // an edge goes from its first node (entry s_0 in G) to its second
          // (entry -s_1): j is the end of the edge at u
          int j = (allInts[4 * e] == k) ? 1 : 0, u = allInts[4 * e + j];
          if(done[u]) continue;
          // (G psi)_e = s_k psi_k + s_u psi_u must equal a_e (0 if fixed)
          double sk = j ? allVals[3 * e + 1] : -allVals[3 * e + 2];
          double su = j ? -allVals[3 * e + 2] : allVals[3 * e + 1];
          reach(u, (allVals[3 * e] - sk * psi[k]) / su);
        }
      }
    }
  }
}

// With -getdp_ams_tree_group <group> (a Group defined with EdgesOfTreeIn),
// bring the solution of the ungauged problem back to the gauge of that tree:
// a <- a - grad psi, with psi such that a - grad psi vanishes on the tree
// edges, computed by walking the tree from the nodes outside G (psi is a
// constant on each set of them, e.g. on each Dirichlet boundary, see
// _walkTree). The curl is unchanged, and the result is the solution of the
// problem gauged by the tree.
//
// The walk is done by the first rank, on the tree alone: each rank sends it
// the tree edges of the elements of its partition, with the value of a, and
// gets psi at the nodes of the tree, with which it corrects the rows of the
// edges of its elements.
void _gaugeOnTreeForAMS(PC pc, gVector *X)
{
  char name[256];
  PetscBool set = PETSC_FALSE;
  _try(PetscOptionsGetString(NULL, NULL, "-getdp_ams_tree_group",
                             name, sizeof(name), &set));
  if(!set || !_getAMSGradient(pc)) return;
  std::set<int> tree;
  if(!_getTreeEdges(name, X->D, tree)) return;

  AMSEdges a;
  if(!_getAMSEdges(X->D, a)) return;
  auto value = [&](const AMSEdges::Edge &ed) {
    return (ed.row >= 0) ? PetscRealPart(_getValue(X, ed.row)) : 0.;
  };

  // the tree edges of this rank: the numbers of (the final masters of) their
  // two nodes, whether these are outside G, the value of a and the factors of
  // the nodes; an edge linked to another one (a periodic copy) is left out:
  // its value is that of its master, which the gauge does not set, and its
  // nodes, those of its master, are reached through the master if it is in
  // the tree
  std::vector<int> ints;
  std::vector<double> vals;
  for(auto &ed : a.edges) {
    if(!ed.own || !tree.count(ed.num) || ed.row == AMSEdges::LINKED)
      continue;
    for(int j = 0; j < 2; j++) ints.push_back(a.nodes[ed.n[j]]);
    for(int j = 0; j < 2; j++) ints.push_back(a.outside[ed.n[j]]);
    vals.push_back(value(ed));
    for(int j = 0; j < 2; j++) vals.push_back(ed.s[j]);
  }
  MPI_Comm comm = PetscObjectComm((PetscObject)X->V);
  PetscMPIInt me;
  MPI_Comm_rank(comm, &me);
  _gatherOnFirstRank(comm, ints, vals);

  // psi at the nodes of the tree, computed by the first rank
  std::vector<int> nodes;
  std::vector<double> psi;
  if(!me) _walkTree(ints, vals, nodes, psi);
  int nbNodes = (int)nodes.size();
  MPI_Bcast(&nbNodes, 1, MPI_INT, 0, comm);
  nodes.resize(nbNodes);
  psi.resize(nbNodes);
  MPI_Bcast(nodes.data(), nbNodes, MPI_INT, 0, comm);
  MPI_Bcast(psi.data(), nbNodes, MPI_DOUBLE, 0, comm);
  auto psiOf = [&](int num) {
    auto it = std::lower_bound(nodes.begin(), nodes.end(), num);
    return (it == nodes.end() || *it != num) ? 0. : psi[it - nodes.begin()];
  };

  // a <- a - G psi on the rows of the edges of the elements of this rank
  std::vector<PetscInt> rows;
  std::vector<PetscScalar> newVals;
  double treeMax = 0.;
  for(auto &ed : a.edges) {
    if(!ed.own || ed.row < 0) continue;
    double g = 0.;
    for(int j = 0; j < 2; j++)
      g += (j ? -1. : 1.) * ed.s[j] * psiOf(a.nodes[ed.n[j]]);
    double v = value(ed) - g;
    if(tree.count(ed.num)) treeMax = std::max(treeMax, fabs(v));
    rows.push_back(ed.row);
    newVals.push_back(v);
  }
  _try(VecSetValues(X->V, rows.size(), rows.data(), newVals.data(),
                    INSERT_VALUES));
  _try(VecAssemblyBegin(X->V));
  _try(VecAssemblyEnd(X->V));
  _fillseq(X);
  double glob;
  MPI_Allreduce(&treeMax, &glob, 1, MPI_DOUBLE, MPI_MAX, comm);
  Message::Info("AMS: solution gauged on tree '%s' (%d edges), max |a| on the "
                "tree %g", name, (int)tree.size(), glob);
}

// Without a gauge the curl-curl matrix is singular, its kernel being the
// gradients G x, and CG needs a compatible right-hand side, G^T b = 0. With
// -getdp_ams_clean_rhs, remove the incompatible part of b (e.g. from a source
// current density that is not exactly divergence-free):
// b <- b - G (G^T G)^-1 G^T b, with CG + BoomerAMG on the nodal Laplacian G^T G
// (options prefix -getdp_ams_clean_)
void _cleanRHSForAMS(PC pc, gVector *B)
{
  PetscBool clean = PETSC_FALSE;
  _try(PetscOptionsGetBool(NULL, NULL, "-getdp_ams_clean_rhs",
                           &clean, NULL));
  Mat G = _getAMSGradient(pc), L;
  if(!clean || !G) return;
  Vec b = B->V;
  Vec r, phi, Gphi;
  _try(MatCreateVecs(G, &r, &Gphi));
  _try(VecDuplicate(r, &phi));
  _try(MatMultTranspose(G, b, r));
  PetscReal nb, nr0, nr1;
  _try(VecNorm(b, NORM_2, &nb));
  _try(VecNorm(r, NORM_2, &nr0));
  _try(MatTransposeMatMult(G, G, MAT_INITIAL_MATRIX, PETSC_DETERMINE, &L));
  KSP ksp;
  PC lpc;
  _try(KSPCreate(PetscObjectComm((PetscObject)G), &ksp));
  _try(KSPSetOperators(ksp, L, L));
  _try(KSPSetType(ksp, KSPCG));
  _try(KSPGetPC(ksp, &lpc));
  _try(PCSetType(lpc, PCHYPRE));
  _try(PCHYPRESetType(lpc, "boomeramg"));
  _try(KSPSetTolerances(ksp, 1e-12, PETSC_DEFAULT, PETSC_DEFAULT, 1000));
  _try(KSPSetOptionsPrefix(ksp, "getdp_ams_clean_"));
  _try(KSPSetFromOptions(ksp));
  _try(KSPSolve(ksp, r, phi));
  PetscInt its;
  _try(KSPGetIterationNumber(ksp, &its));
  _try(MatMult(G, phi, Gphi));
  _try(VecAXPY(b, -1., Gphi));
  _markseq(B);
  _try(MatMultTranspose(G, b, r));
  _try(VecNorm(r, NORM_2, &nr1));
  Message::Info("AMS: |G^T b| / |b| = %g -> %g (%d iterations)", nr0 / nb,
                nr1 / nb, (int)its);
  _try(KSPDestroy(&ksp));
  _try(MatDestroy(&L));
  _try(VecDestroy(&r));
  _try(VecDestroy(&phi));
  _try(VecDestroy(&Gphi));
}
#else
// (no AMS without hypre)
bool _isHypre(PC pc) { return false; }
bool _needsAMSSetup(PC pc) { return false; }
void _setupAMS(struct DofData *D, PC pc, Mat A, const AMSField *) {}
void _gaugeOnTreeForAMS(PC pc, gVector *X) {}
void _cleanRHSForAMS(PC pc, gVector *B) {}
#endif

#if defined(PETSC_HAVE_HYPRE)
// With -pc_type fieldsplit, gives the discrete gradient to the preconditioner
// of each field that is hypre's AMS, e.g. with -fieldsplit_he_pc_type hypre
// -fieldsplit_he_pc_hypre_type ams for the edge unknowns of the coefficients he
// (the fields are set up here, their preconditioners in the solve)
void _setupAMSOfFields(struct DofData *D, KSP ksp, PC pc, Mat A)
{
  PetscBool split;
  _try(PetscObjectTypeCompare((PetscObject)pc, PCFIELDSPLIT, &split));
  if(!split) return;
  _try(KSPSetUp(ksp));
  PetscInt n;
  KSP *sub;
  _try(PCFieldSplitGetSubKSP(pc, &n, &sub));
  std::vector<DofField> fields;
  for(PetscInt i = 0; i < n; i++) {
    PC subpc;
    _try(KSPGetPC(sub[i], &subpc));
    if(!_needsAMSSetup(subpc)) continue;
    if(fields.empty()) { // the fields set by _setFields
      std::map<int, std::vector<PetscInt> > rows;
      fields = _fieldsOfTypes(_typesOfUnknowns(D, A, rows));
    }
    if(fields[i].types.size() != 1) {
      Message::Error("AMS needs a field of a single type of edge unknowns "
                     "(field '%s')", fields[i].name.c_str());
      continue;
    }
    AMSField field = {fields[i].types[0], A, NULL};
    _try(PCFieldSplitGetISByIndex(pc, i, &field.is));
    Mat subA;
    _try(KSPGetOperators(sub[i], &subA, NULL));
    _setupAMS(D, subpc, subA, &field);
  }
  _try(PetscFree(sub));
}

// Whether the preconditioner of ksp, or that of one of its fields, is hypre's
// AMS set up by _setupAMS
bool _usesAMS(KSP ksp)
{
  PC pc;
  _try(KSPGetPC(ksp, &pc));
  if(_getAMSGradient(pc)) return true;
  PetscBool split;
  _try(PetscObjectTypeCompare((PetscObject)pc, PCFIELDSPLIT, &split));
  if(!split) return false;
  PetscInt n;
  KSP *sub;
  _try(PCFieldSplitGetSubKSP(pc, &n, &sub));
  bool ams = false;
  for(PetscInt i = 0; i < n && !ams; i++) {
    PC subpc;
    _try(KSPGetPC(sub[i], &subpc));
    ams = (_getAMSGradient(subpc) != NULL);
  }
  _try(PetscFree(sub));
  return ams;
}
#else
void _setupAMSOfFields(struct DofData *D, KSP ksp, PC pc, Mat A) {}
bool _usesAMS(KSP ksp) { return false; }
#endif

#endif
