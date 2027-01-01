// GetDP - Copyright (C) 1997-2027 P. Dular and C. Geuzaine, University of Liège
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

// The substructured optimized Schwarz method (-getdp_substructured), on the
// mesh partitions.
//
// The matrix A of the system is the sum of those of the subdomains, N_i (the
// terms on the elements of partition i), and the transmission terms, the same
// as for ORAS, give a matrix for the interface between the subdomains i and j:
//
//   [ B_ij  C_ij ]   on the unknowns u_i of the interface (of the partition i)
//   [ E_ij  D_ij ]   and on auxiliary unknowns v_ij
//
// They are the terms of the formulation on SubdomainBoundary groups, on the
// interface or, if the partitions have an overlap, on the boundary of the
// overlap of i, those on Overlap groups and those of the system in this overlap
// (its elements of partition j). The auxiliary unknowns are those of the
// transmission conditions (e.g. the functions of a Pade approximation) and the
// unknowns inside the overlap, e.g. of a perfectly matched layer (see
// DofData.AuxiliaryDofs). They have no right-hand side: eliminating them gives
// the transmission operator T_ij = B_ij - C_ij D_ij^-1 E_ij.
//
// The unknowns of the method are vectors g_ij on the equations of the
// interfaces, one for each side, and the system on them is solved by a Krylov
// method:
//
//   (N_i + sum_j T_ij) u_i = f_i + sum_j g_ij
//   g_ji = - g_ij + (T_ij + T_ji) u_i
//
// When it holds for all the interfaces, the traces of u_i and u_j are the same,
// and the sum of the first equations is A u = f, whatever the right-hand side
// is split into (sum_i f_i = f): each rank takes the equations that it owns.
//
// The operators T are never formed. T_ij u_i = B_ij u_i + C_ij v_ij comes with
// the solution in the subdomain i. T_ji u_i needs the auxiliary unknowns of j,
// which can be different: i sends B_ji u_i and E_ji u_i, and j subtracts
// C_ji D_ji^-1 (E_ji u_i), with the factorization of D_ji.
//
// A transmission condition can also need data at the ends of an interface: on
// subdomains that are boxes, the auxiliary functions of the condition of a side
// have a condition at a corner, which is the transmission condition of the
// other side (the terms on the end of a part of SubdomainBoundary on another
// part, whose neighbor is that of the other part), and its data comes from the
// neighbor across that other side, for which the function goes on along the
// same line (cross-point treatment of Modave, Royer, Antoine and Geuzaine,
// 2020). Such an auxiliary equation, which has terms of the interface with j
// but whose unknown is that of another interface (see DofData.AuxiliaryDofs),
// is an equation of the interface with j like those of u_i, with its g_ij. The
// operators T_ij then depend on the data of the other interfaces, and T_ji u_i
// cannot be computed: the conditions must be the same on the two sides of an
// interface, and
//
//   g_ji = - g_ij + 2 T_ij u_i
//
// T_ij u_i being the terms of the interface with j for the solution of i and
// its auxiliary unknowns, whose values are now those of the subdomain.
//
// The g_ij are the integrals of the transmission data multiplied by the test
// functions (not their coefficients in a basis of the interface), so that no
// system is solved on the interfaces. Nothing is assembled during the
// iterations: a product by the matrix is a solve in each subdomain, with its
// factorization, a product by the sparse matrices of its interfaces, and an
// exchange between neighbors, for all the right-hand sides at once.

#include <map>
#include <string>
#include <vector>
#include <algorithm>
#include "GetDPConfig.h"
#include "LinAlg.h"
#include "SparseRows.h"
#include "LinAlg_PETSC.h"
#include "Message.h"
#include "DofData.h"

#if defined(HAVE_PETSC)

// A sparse matrix, by rows, whose columns are the positions cols
struct _Rows {
  std::vector<PetscInt> cols, ia, ja;
  std::vector<PetscScalar> a;
};

// The interface with a neighbor: the positions in the subdomain of its
// equations (in the same order on both sides) and of the auxiliary equations of
// this side with terms in E_ij; the position of its first unknown on this rank;
// the matrix of what is sent (but for - g_ij), whose rows are those of the
// neighbor: B_ij + B_ji and C_ij on the equations of the interface, then E_ji;
// and C_ij
struct _Interface {
  int rank;
  std::vector<PetscInt> pos, aux;
  PetscInt start;
  _Rows S, C;
  // the values sent and received, by equation then by right-hand side
  std::vector<PetscScalar> send, recv;
};

struct _Substructured {
  int generation = -1; // of the matrix of the subdomain
  KSP ksp = NULL; // on the interfaces
  Mat S = NULL;
  PetscInt n = 0, m = 0; // number of equations of the subdomain and unknowns
  std::vector<_Interface> interfaces;
  // the solver in the subdomain
  _SubdomainSolver local;
  // the auxiliary unknowns, the last ones of the subdomain (from nu on), and
  // the solver for the matrices D_ij
  PetscInt nu = 0;
  _SubdomainSolver auxiliary;
  // whether data is exchanged for auxiliary equations (on any rank): the
  // conditions are then the same on both sides, and D_ij is not used
  bool ends = false;
  std::vector<PetscScalar> work;
};
static std::map<int, _Substructured> _substructured;

static void _drop(_Substructured &s)
{
  if(s.ksp) _try(KSPDestroy(&s.ksp));
  if(s.S) _try(MatDestroy(&s.S));
  _destroySubdomainSolver(s.local);
  _destroySubdomainSolver(s.auxiliary);
  s = _Substructured();
}

void _clearSubstructured()
{
  for(auto &s : _substructured) _drop(s.second);
  _substructured.clear();
}

// (all the ranks must agree)
bool _useSubstructured(gMatrix *A)
{
  if(!Opt.Substructured) return false;
  int ok = 0;
  if(!_isSequential()) {
    Mat M;
    std::vector<PetscInt> *rows;
    std::map<int, _Storage> *interfaces;
    int generation;
    ok = _getSubdomainWithInterfaces(A, &M, &rows, &interfaces, &generation);
    MPI_Allreduce(MPI_IN_PLACE, &ok, 1, MPI_INT, MPI_MIN, MPI_COMM_WORLD);
  }
  if(!ok)
    Message::Info("The substructured solver is not used for this system: it "
                  "needs several ranks, and transmission terms (on Overlap or "
                  "SubdomainBoundary groups)");
  return ok;
}

static PetscInt _index(const std::vector<PetscInt> &all, PetscInt e)
{
  auto it = std::lower_bound(all.begin(), all.end(), e);
  return (it == all.end() || *it != e) ? -1 : (PetscInt)(it - all.begin());
}

// The n rows of S, with the columns that it uses
static void _setRows(_Storage &S, PetscInt n, _Rows &M)
{
  M.ia.push_back(0);
  for(PetscInt i = 0; i < n; i++) {
    const std::vector<PetscInt> &cols = S.row(i).cols();
    const std::vector<PetscScalar> &vals = S.row(i).vals();
    M.ja.insert(M.ja.end(), cols.begin(), cols.end());
    M.a.insert(M.a.end(), vals.begin(), vals.end());
    M.ia.push_back((PetscInt)M.ja.size());
  }
  M.cols = M.ja;
  std::sort(M.cols.begin(), M.cols.end());
  M.cols.erase(std::unique(M.cols.begin(), M.cols.end()), M.cols.end());
  for(PetscInt &c : M.ja) c = _index(M.cols, c);
}

// y += factor * M x for p vectors, x having lx values each and y being by row
// then by vector
static void _addProduct(const _Rows &M, PetscScalar factor,
                        const PetscScalar *x, PetscInt lx, PetscScalar *y,
                        PetscInt p, std::vector<PetscScalar> &work)
{
  work.resize(M.cols.size() * p);
  for(PetscInt c = 0; c < p; c++)
    for(std::size_t k = 0; k < M.cols.size(); k++)
      work[k * p + c] = x[M.cols[k] + c * lx];
  for(std::size_t i = 0; i + 1 < M.ia.size(); i++)
    for(PetscInt e = M.ia[i]; e < M.ia[i + 1]; e++) {
      const PetscScalar a = factor * M.a[e];
      const PetscScalar *w = &work[M.ja[e] * p];
      for(PetscInt c = 0; c < p; c++) y[i * p + c] += a * w[c];
    }
}

// The auxiliary equations of the subdomain (from position nu on in its
// equations rows) that have terms of the interface with a rank, and whose
// unknown is that of another interface: their position, by key (owners and keys
// being the neighbor and the key of each auxiliary equation, see
// Dof_GetAuxiliaryEquations)
static void _getEndEquations(const std::vector<PetscInt> &rows, PetscInt nu,
                             PetscInt nbrDof, int rank, _Storage &T,
                             const std::vector<int> &owners,
                             const std::vector<long long> &keys,
                             std::map<std::vector<long long>, PetscInt> &ends)
{
  ends.clear();
  for(PetscInt i = nu; i < (PetscInt)rows.size(); i++) {
    if(T.row(i).cols().empty()) continue;
    const PetscInt a = rows[i] - nbrDof;
    if(owners[a] < 0 || owners[a] == rank) continue;
    ends[{keys[3 * a], keys[3 * a + 1], keys[3 * a + 2]}] = i;
  }
}

// The interfaces of the subdomain, whose transmission terms are given by
// position in its equations rows (the auxiliary ones are from nbrDof on)
static void _setupInterfaces(_Substructured &s,
                             const std::vector<PetscInt> &rows, PetscInt nbrDof,
                             std::map<int, _Storage> &terms,
                             struct DofData *DofData_P)
{
  const int np = Message::GetCommSize();
  const PetscInt nu = s.nu =
    std::lower_bound(rows.begin(), rows.end(), nbrDof) - rows.begin();

  // each side sends the keys of the auxiliary equations that it has data for,
  // at the ends of the interface
  // (a key has the number of an entity of the mesh: in 64 bits)
  std::vector<int> owners;
  std::vector<long long> keys;
  Dof_GetAuxiliaryEquations(DofData_P, owners, keys);
  std::vector<std::map<std::vector<long long>, PetscInt> > ends(np);
  std::vector<std::vector<long long> > endKeys(np), endKeys2;
  int withEnds = 0;
  for(auto &t : terms) {
    _getEndEquations(rows, nu, nbrDof, t.first, t.second, owners, keys,
                     ends[t.first]);
    for(auto &e : ends[t.first])
      endKeys[t.first].insert(endKeys[t.first].end(), e.first.begin(),
                              e.first.end());
    if(!ends[t.first].empty()) withEnds = 1;
  }
  Message::Exchange(endKeys, endKeys2);
  MPI_Allreduce(MPI_IN_PLACE, &withEnds, 1, MPI_INT, MPI_MAX, MPI_COMM_WORLD);
  s.ends = withEnds;

  // each side sends the equations of the interface in its terms (their global
  // numbers), which gives the shared ones
  std::vector<std::vector<PetscInt> > equ(np), equ2;
  for(auto &t : terms) {
    std::vector<PetscInt> &e = equ[t.first];
    for(PetscInt i = 0; i < (PetscInt)rows.size(); i++) {
      const std::vector<PetscInt> &cols = t.second.row(i).cols();
      if(i < nu && !cols.empty()) e.push_back(rows[i]);
      for(PetscInt c : cols)
        if(c < nu) e.push_back(rows[c]);
    }
    std::sort(e.begin(), e.end());
    e.erase(std::unique(e.begin(), e.end()), e.end());
  }
  Message::Exchange(equ, equ2);

  // there is an interface with each rank that has such equations, on one side
  // or the other (a neighbor may have terms on the interface that this rank
  // does not have, if the regions on the two sides are not both in the groups
  // of the terms)
  std::vector<int> ranks;
  for(int r = 0; r < np; r++) {
    if(equ[r].empty() && equ2[r].empty()) continue;
    ranks.push_back(r);
    if(!terms.count(r)) terms.emplace(r, _Storage(0, (PetscInt)rows.size()));
  }

  // then B_ij and E_ij, as (row, column, value): the positions among these
  // equations, followed for the rows by those of its auxiliary equations with
  // terms in E_ij, and the number of rows first
  std::vector<std::vector<PetscInt> > ij(np), ij2;
  std::vector<std::vector<PetscScalar> > v(np), v2;
  s.m = 0;
  for(int r : ranks) {
    _Storage &T = terms.find(r)->second;
    std::vector<PetscInt> &e = equ[r];
    e.insert(e.end(), equ2[r].begin(), equ2[r].end());
    std::sort(e.begin(), e.end());
    e.erase(std::unique(e.begin(), e.end()), e.end());
    const PetscInt n = (PetscInt)e.size();
    _Interface I;
    I.rank = r;
    I.start = s.m;
    for(PetscInt q : e) {
      const PetscInt p = _index(rows, q);
      if(p < 0)
        Message::Error("Equation %ld of the interface with rank %d is not in "
                       "the subdomain", (long)q, I.rank);
      I.pos.push_back(std::max(p, (PetscInt)0));
    }
    // then the auxiliary equations that both sides have data for, in the order
    // of their keys
    for(std::size_t k = 0; k + 2 < endKeys2[r].size(); k += 3) {
      auto it =
        ends[r].find({endKeys2[r][k], endKeys2[r][k + 1], endKeys2[r][k + 2]});
      if(it != ends[r].end()) I.pos.push_back(it->second);
    }
    ij[r].push_back(0);
    if(s.ends) {
      // (the neighbor only needs the number of equations)
      ij[r][0] = (PetscInt)I.pos.size();
      s.m += (PetscInt)I.pos.size();
      s.interfaces.push_back(I);
      continue;
    }
    for(PetscInt i = 0; i < (PetscInt)rows.size(); i++) {
      const std::vector<PetscInt> &cols = T.row(i).cols();
      const std::vector<PetscScalar> &vals = T.row(i).vals();
      PetscInt row = (i < nu) ? _index(e, rows[i]) : -1;
      for(std::size_t k = 0; k < cols.size(); k++) {
        if(cols[k] >= nu) continue;
        if(row < 0) {
          row = n + (PetscInt)I.aux.size();
          I.aux.push_back(i);
        }
        ij[r].push_back(row);
        ij[r].push_back(_index(e, rows[cols[k]]));
        v[r].push_back(vals[k]);
      }
    }
    ij[r][0] = n + (PetscInt)I.aux.size();
    s.m += n;
    s.interfaces.push_back(I);
  }
  Message::Exchange(ij, ij2);
  Message::Exchange(v, v2);

  for(_Interface &I : s.interfaces) {
    _Storage &T = terms.find(I.rank)->second;
    // (what the neighbor sent)
    const std::vector<PetscInt> &ij_ji = ij2[I.rank];
    const std::vector<PetscScalar> &v_ji = v2[I.rank];
    const PetscInt n = (PetscInt)I.pos.size();
    _Storage S(0, ij_ji[0]), C(0, n);
    for(PetscInt i = 0; i < n; i++) {
      const std::vector<PetscInt> &cols = T.row(I.pos[i]).cols();
      const std::vector<PetscScalar> &vals = T.row(I.pos[i]).vals();
      for(std::size_t k = 0; k < cols.size(); k++) {
        // (2 T_ij with data at the ends, the same conditions being on the
        // other side)
        S.add(i, cols[k], s.ends ? 2. * vals[k] : vals[k]);
        if(cols[k] >= nu && !s.ends) C.add(i, cols[k] - nu, vals[k]);
      }
    }
    for(std::size_t k = 0; k < v_ji.size(); k++)
      S.add(ij_ji[1 + 2 * k], I.pos[ij_ji[2 + 2 * k]], v_ji[k]);
    _setRows(S, ij_ji[0], I.S);
    _setRows(C, n, I.C);
  }
}

// The work space for p right-hand sides
static void _setWorkSpace(_Substructured &s, PetscInt p)
{
  _setNumberOfRHS(s.local, p);
  if(s.auxiliary.ksp) _setNumberOfRHS(s.auxiliary, p);
  for(_Interface &I : s.interfaces) {
    I.send.resize((I.S.ia.size() - 1) * p);
    I.recv.resize((I.pos.size() + I.aux.size()) * p);
  }
}

// The right-hand sides of the subdomain += the unknowns g (m x p, lg being the
// leading dimension)
static void _addInterfaces(_Substructured &s, const PetscScalar *g, PetscInt lg,
                           PetscInt p)
{
  PetscScalar *f;
  _try(MatDenseGetArray(s.local.F, &f));
  for(PetscInt c = 0; c < p; c++)
    for(const _Interface &I : s.interfaces)
      for(std::size_t k = 0; k < I.pos.size(); k++)
        f[I.pos[k] + c * s.n] += g[I.start + k + c * lg];
  _try(MatDenseRestoreArray(s.local.F, &f));
}

// y = the data that the neighbors send, from the solutions in the subdomains
// and their unknowns g (0 if NULL)
static void _transmit(_Substructured &s, const PetscScalar *g, PetscInt lg,
                      PetscScalar *y, PetscInt ly, PetscInt p)
{
  const PetscScalar *u;
  _try(MatDenseGetArrayRead(s.local.U, &u));
  std::vector<MPI_Request> r;
  for(_Interface &I : s.interfaces) {
    r.push_back(MPI_REQUEST_NULL);
    MPI_Irecv(I.recv.data(), (int)I.recv.size(), MPIU_SCALAR, I.rank, 2,
              MPI_COMM_WORLD, &r.back());
  }
  for(_Interface &I : s.interfaces) {
    std::fill(I.send.begin(), I.send.end(), (PetscScalar)0.);
    if(g)
      for(PetscInt c = 0; c < p; c++)
        for(std::size_t k = 0; k < I.pos.size(); k++)
          I.send[k * p + c] = -g[I.start + k + c * lg];
    _addProduct(I.S, 1., u, s.n, I.send.data(), p, s.work);
    r.push_back(MPI_REQUEST_NULL);
    MPI_Isend(I.send.data(), (int)I.send.size(), MPIU_SCALAR, I.rank, 2,
              MPI_COMM_WORLD, &r.back());
  }
  _try(MatDenseRestoreArrayRead(s.local.U, &u));
  MPI_Waitall((int)r.size(), r.data(), MPI_STATUSES_IGNORE);
  if(s.auxiliary.ksp) {
    PetscScalar *h;
    const PetscScalar *v;
    _try(MatZeroEntries(s.auxiliary.F));
    _try(MatDenseGetArray(s.auxiliary.F, &h));
    for(const _Interface &I : s.interfaces)
      for(PetscInt c = 0; c < p; c++)
        for(std::size_t k = 0; k < I.aux.size(); k++)
          h[I.aux[k] - s.nu + c * (s.n - s.nu)] =
            I.recv[(I.pos.size() + k) * p + c];
    _try(MatDenseRestoreArray(s.auxiliary.F, &h));
    _solveSubdomain(s.auxiliary);
    _try(MatDenseGetArrayRead(s.auxiliary.U, &v));
    for(_Interface &I : s.interfaces)
      _addProduct(I.C, -1., v, s.n - s.nu, I.recv.data(), p, s.work);
    _try(MatDenseRestoreArrayRead(s.auxiliary.U, &v));
  }
  for(const _Interface &I : s.interfaces)
    for(PetscInt c = 0; c < p; c++)
      for(std::size_t k = 0; k < I.pos.size(); k++)
        y[I.start + k + c * ly] = I.recv[k * p + c];
}

// y = g - T g for p vectors
static void _multiply(_Substructured &s, const PetscScalar *g, PetscInt lg,
                      PetscScalar *y, PetscInt ly, PetscInt p)
{
  _setWorkSpace(s, p);
  _try(MatZeroEntries(s.local.F));
  _addInterfaces(s, g, lg, p);
  _solveSubdomain(s.local);
  _transmit(s, g, lg, y, ly, p);
  for(PetscInt c = 0; c < p; c++)
    for(PetscInt i = 0; i < s.m; i++)
      y[i + c * ly] = g[i + c * lg] - y[i + c * ly];
}

static PetscErrorCode _multVector(Mat S, Vec X, Vec Y)
{
  PetscFunctionBeginUser;
  _Substructured *s;
  _try(MatShellGetContext(S, &s));
  const PetscScalar *x;
  PetscScalar *y;
  _try(VecGetArrayRead(X, &x));
  _try(VecGetArrayWrite(Y, &y));
  _multiply(*s, x, s->m, y, s->m, 1);
  _try(VecRestoreArrayWrite(Y, &y));
  _try(VecRestoreArrayRead(X, &x));
  PetscFunctionReturn(0);
}

static PetscErrorCode _multMatrix(Mat S, Mat X, Mat Y, void *)
{
  PetscFunctionBeginUser;
  _Substructured *s;
  _try(MatShellGetContext(S, &s));
  const PetscScalar *x;
  PetscScalar *y;
  PetscInt lx, ly, p;
  _try(MatGetSize(X, NULL, &p));
  _try(MatDenseGetLDA(X, &lx));
  _try(MatDenseGetLDA(Y, &ly));
  _try(MatDenseGetArrayRead(X, &x));
  _try(MatDenseGetArrayWrite(Y, &y));
  _multiply(*s, x, lx, y, ly, p);
  _try(MatDenseRestoreArrayWrite(Y, &y));
  _try(MatDenseRestoreArrayRead(X, &x));
  PetscFunctionReturn(0);
}

// The right-hand sides of the subdomain = those of the system (B), for the
// equations that the rank owns (lo to hi); returns the position of the first
// one in the equations of the subdomain (rows)
static PetscInt _setRightHandSides(_Substructured &s,
                                   const std::vector<PetscInt> &rows,
                                   PetscInt lo, PetscInt hi,
                                   const std::vector<Vec> &B)
{
  const PetscInt p = (PetscInt)B.size();
  _setWorkSpace(s, p);
  _try(MatZeroEntries(s.local.F));
  PetscScalar *f;
  _try(MatDenseGetArray(s.local.F, &f));
  const PetscInt first =
    std::lower_bound(rows.begin(), rows.end(), lo) - rows.begin();
  for(PetscInt c = 0; c < p; c++) {
    const PetscScalar *b;
    _try(VecGetArrayRead(B[c], &b));
    std::copy(b, b + hi - lo, f + first + c * s.n);
    _try(VecRestoreArrayRead(B[c], &b));
  }
  _try(MatDenseRestoreArray(s.local.F, &f));
  return first;
}

// Solves the system of A for the right-hand sides B; returns the solver on the
// interfaces, for its number of iterations
KSP _solveSubstructured(gMatrix *A, const std::vector<Vec> &B,
                        const std::vector<Vec> &X)
{
  Mat M;
  std::vector<PetscInt> *rows;
  std::map<int, _Storage> *terms;
  int generation = -1;
  _getSubdomainWithInterfaces(A, &M, &rows, &terms, &generation);
  _Substructured &s = _substructured[A->D->Id];
  if(s.generation != generation) {
    _drop(s);
    s.generation = generation;
    s.n = (PetscInt)rows->size();
    _setupInterfaces(s, *rows, (PetscInt)A->D->NbrDof, *terms, A->D);
    // (options with the prefix sub_, as for PCASM)
    s.local.ksp = _createSubdomainSolver(M, "sub_");
    if(s.nu < s.n && !s.ends) {
      IS is;
      Mat D;
      _try(ISCreateStride(PETSC_COMM_SELF, s.n - s.nu, s.nu, 1, &is));
      _try(MatCreateSubMatrix(M, is, is, MAT_INITIAL_MATRIX, &D));
      s.auxiliary.ksp = _createSubdomainSolver(D, "sub_");
      _try(MatDestroy(&D)); // (kept by the solver)
      _try(ISDestroy(&is));
    }
    PC pc;
    // the solver on the interfaces
    _try(MatCreateShell(PETSC_COMM_WORLD, s.m, s.m, PETSC_DETERMINE,
                        PETSC_DETERMINE, &s, &s.S));
    _try(MatShellSetOperation(s.S, MATOP_MULT, (void (*)(void))_multVector));
    _try(MatShellSetMatProductOperation(s.S, MATPRODUCT_AB, NULL, _multMatrix,
                                        NULL, MATDENSE, MATDENSE));
    _try(KSPCreate(PETSC_COMM_WORLD, &s.ksp));
    _try(KSPSetOperators(s.ksp, s.S, s.S));
    _try(KSPSetType(s.ksp, KSPGMRES));
    _try(KSPMonitorSet(s.ksp, _myKspMonitor, NULL, NULL));
    _try(KSPGetPC(s.ksp, &pc));
    _try(PCSetType(pc, PCNONE));
    // (the options of the preconditioners of the other solvers, e.g. -pc_type
    // asm, are not for the problem on the interfaces)
    _try(KSPSetSkipPCSetFromOptions(s.ksp, PETSC_TRUE));
    _try(KSPSetFromOptions(s.ksp));
  }

  const PetscInt p = (PetscInt)B.size();
  PetscInt lo, hi, m, size;
  _try(MatGetOwnershipRange(A->M, &lo, &hi));
  _try(MatGetSize(s.S, &size, NULL));
  const char *type;
  _try(KSPGetType(s.ksp, &type));
  Message::Info("N: %ld - substructured, %ld unknowns on the interfaces - %s",
                (long)A->D->NbrDof, (long)size, type);
  if(s.ends)
    Message::Info("Data is exchanged at the ends of the interfaces: the "
                  "transmission conditions must be the same on both sides");
  if(p > 1) Message::Info("%d right-hand sides", (int)p);
  m = std::max(s.m, (PetscInt)1);

  Mat G, R;
  _try(MatCreateDense(PETSC_COMM_WORLD, s.m, PETSC_DECIDE, size, p, NULL, &R));
  _try(MatCreateDense(PETSC_COMM_WORLD, s.m, PETSC_DECIDE, size, p, NULL, &G));
  PetscScalar *r;
  PetscInt ld;
  _setRightHandSides(s, *rows, lo, hi, B);
  _solveSubdomain(s.local);
  _try(MatDenseGetLDA(R, &ld));
  _try(MatDenseGetArrayWrite(R, &r));
  _transmit(s, NULL, m, r, ld, p);
  _try(MatDenseRestoreArrayWrite(R, &r));
  for(Mat D : {R, G}) {
    _try(MatAssemblyBegin(D, MAT_FINAL_ASSEMBLY));
    _try(MatAssemblyEnd(D, MAT_FINAL_ASSEMBLY));
  }

  _try(KSPMatSolve(s.ksp, R, G));

  // the solution in the subdomains
  const PetscInt first = _setRightHandSides(s, *rows, lo, hi, B);
  const PetscScalar *g, *u;
  _try(MatDenseGetLDA(G, &ld));
  _try(MatDenseGetArrayRead(G, &g));
  _addInterfaces(s, g, ld, p);
  _try(MatDenseRestoreArrayRead(G, &g));
  _solveSubdomain(s.local);
  _try(MatDenseGetArrayRead(s.local.U, &u));
  for(PetscInt c = 0; c < p; c++) {
    PetscScalar *x;
    _try(VecGetArrayWrite(X[c], &x));
    std::copy(u + first + c * s.n, u + first + c * s.n + hi - lo, x);
    _try(VecRestoreArrayWrite(X[c], &x));
  }
  _try(MatDenseRestoreArrayRead(s.local.U, &u));
  _try(MatDestroy(&G));
  _try(MatDestroy(&R));

  // The residual of the system itself, for the first right-hand side: it is not
  // small if subdomains share equations but no interface (e.g. through a Link
  // constraint or a global quantity), as nothing then makes their solutions
  // the same
  Vec d;
  PetscReal norm, norm0, rtol;
  _try(VecDuplicate(B[0], &d));
  _try(MatMult(A->M, X[0], d));
  _try(VecAXPY(d, -1., B[0]));
  _try(VecNorm(d, NORM_2, &norm));
  _try(VecNorm(B[0], NORM_2, &norm0));
  _try(VecDestroy(&d));
  _try(KSPGetTolerances(s.ksp, &rtol, NULL, NULL, NULL));
  const double res = norm0 ? norm / norm0 : norm;
  Message::Info("Relative residual of the system: %g", res);
  if(res > 1000. * rtol && !Message::GetCommRank())
    Message::Warning("The solution on the interfaces does not solve the system "
                     "(relative residual %g): the subdomains may be coupled by "
                     "something else than their interfaces%s", res,
                     s.ends ? ", or the transmission conditions differ on the "
                              "two sides of an interface" : "");
  return s.ksp;
}

#endif
