// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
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
// They are the terms of the formulation on OverlapBoundary groups, on the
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
  KSP local = NULL; // in the subdomain
  Mat S = NULL;
  PetscInt n = 0, m = 0; // number of equations of the subdomain and unknowns
  std::vector<_Interface> interfaces;
  Mat F = NULL, U = NULL; // work space for the solves in the subdomain
  // the auxiliary unknowns, the last ones of the subdomain (from nu on): the
  // solver for the matrices D_ij, and its work space
  PetscInt nu = 0;
  KSP auxiliary = NULL;
  Mat H = NULL, V = NULL;
  std::vector<PetscScalar> work;
};
static std::map<int, _Substructured> _substructured;

static void _drop(_Substructured &s)
{
  if(s.ksp) _try(KSPDestroy(&s.ksp));
  if(s.local) _try(KSPDestroy(&s.local));
  if(s.S) _try(MatDestroy(&s.S));
  if(s.F) _try(MatDestroy(&s.F));
  if(s.U) _try(MatDestroy(&s.U));
  if(s.auxiliary) _try(KSPDestroy(&s.auxiliary));
  if(s.H) _try(MatDestroy(&s.H));
  if(s.V) _try(MatDestroy(&s.V));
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
  if(!Opt.Substructured || Message::GetCommSize() < 2) return false;
  Mat M;
  std::vector<PetscInt> *rows;
  std::map<int, _Storage> *interfaces;
  int generation;
  int ok = _getSubdomainWithInterfaces(A, &M, &rows, &interfaces, &generation);
  MPI_Allreduce(MPI_IN_PLACE, &ok, 1, MPI_INT, MPI_MIN, MPI_COMM_WORLD);
  return ok;
}

// Exchanges a vector with each neighbor
template <class T>
static void _exchange(const std::vector<int> &ranks,
                      const std::vector<std::vector<T> > &send,
                      std::vector<std::vector<T> > &recv, MPI_Datatype type)
{
  const std::size_t nb = ranks.size();
  std::vector<int> ns(nb), nr(nb);
  std::vector<MPI_Request> r(2 * nb);
  for(std::size_t i = 0; i < nb; i++) {
    ns[i] = (int)send[i].size();
    MPI_Irecv(&nr[i], 1, MPI_INT, ranks[i], 0, MPI_COMM_WORLD, &r[2 * i]);
    MPI_Isend(&ns[i], 1, MPI_INT, ranks[i], 0, MPI_COMM_WORLD, &r[2 * i + 1]);
  }
  MPI_Waitall((int)r.size(), r.data(), MPI_STATUSES_IGNORE);
  recv.resize(nb);
  for(std::size_t i = 0; i < nb; i++) {
    recv[i].resize(nr[i]);
    MPI_Irecv(recv[i].data(), nr[i], type, ranks[i], 1, MPI_COMM_WORLD,
              &r[2 * i]);
    MPI_Isend(send[i].data(), ns[i], type, ranks[i], 1, MPI_COMM_WORLD,
              &r[2 * i + 1]);
  }
  MPI_Waitall((int)r.size(), r.data(), MPI_STATUSES_IGNORE);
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

// The interfaces of the subdomain, whose transmission terms are given by
// position in its equations rows (the auxiliary ones are from nbrDof on)
static void _setupInterfaces(_Substructured &s,
                             const std::vector<PetscInt> &rows, PetscInt nbrDof,
                             std::map<int, _Storage> &terms)
{
  // (a neighbor may have terms on the interface that this rank does not have,
  // if the regions on the two sides are not both in the groups of the terms)
  std::vector<int> mine(Message::GetCommSize(), 0), theirs(mine.size());
  for(auto &t : terms) mine[t.first] = 1;
  MPI_Alltoall(mine.data(), 1, MPI_INT, theirs.data(), 1, MPI_INT,
               MPI_COMM_WORLD);
  for(int r = 0; r < (int)theirs.size(); r++)
    if(theirs[r] && !terms.count(r))
      terms.emplace(r, _Storage(0, (PetscInt)rows.size()));

  const PetscInt nu = s.nu =
    std::lower_bound(rows.begin(), rows.end(), nbrDof) - rows.begin();

  // each side sends the equations of the interface in its terms (their global
  // numbers), which gives the shared ones
  std::vector<int> ranks;
  std::vector<std::vector<PetscInt> > equ, equ2;
  for(auto &t : terms) {
    ranks.push_back(t.first);
    std::vector<PetscInt> e;
    for(PetscInt i = 0; i < (PetscInt)rows.size(); i++) {
      const std::vector<PetscInt> &cols = t.second.row(i).cols();
      if(i < nu && !cols.empty()) e.push_back(rows[i]);
      for(PetscInt c : cols)
        if(c < nu) e.push_back(rows[c]);
    }
    std::sort(e.begin(), e.end());
    e.erase(std::unique(e.begin(), e.end()), e.end());
    equ.push_back(e);
  }
  _exchange(ranks, equ, equ2, MPIU_INT);

  // then B_ij and E_ij, as (row, column, value): the positions among these
  // equations, followed for the rows by those of its auxiliary equations with
  // terms in E_ij, and the number of rows first
  std::vector<std::vector<PetscInt> > ij(ranks.size()), ij2;
  std::vector<std::vector<PetscScalar> > v(ranks.size()), v2;
  s.m = 0;
  std::size_t b = 0;
  for(auto &t : terms) {
    equ[b].insert(equ[b].end(), equ2[b].begin(), equ2[b].end());
    std::sort(equ[b].begin(), equ[b].end());
    equ[b].erase(std::unique(equ[b].begin(), equ[b].end()), equ[b].end());
    const PetscInt n = (PetscInt)equ[b].size();
    _Interface I;
    I.rank = ranks[b];
    I.start = s.m;
    for(PetscInt e : equ[b]) {
      const PetscInt p = _index(rows, e);
      if(p < 0)
        Message::Error("Equation %ld of the interface with rank %d is not in "
                       "the subdomain", (long)e, I.rank);
      I.pos.push_back(std::max(p, (PetscInt)0));
    }
    ij[b].push_back(0);
    for(PetscInt i = 0; i < (PetscInt)rows.size(); i++) {
      const std::vector<PetscInt> &cols = t.second.row(i).cols();
      const std::vector<PetscScalar> &vals = t.second.row(i).vals();
      PetscInt row = (i < nu) ? _index(equ[b], rows[i]) : -1;
      for(std::size_t k = 0; k < cols.size(); k++) {
        if(cols[k] >= nu) continue;
        if(row < 0) {
          row = n + (PetscInt)I.aux.size();
          I.aux.push_back(i);
        }
        ij[b].push_back(row);
        ij[b].push_back(_index(equ[b], rows[cols[k]]));
        v[b].push_back(vals[k]);
      }
    }
    ij[b][0] = n + (PetscInt)I.aux.size();
    s.m += n;
    s.interfaces.push_back(I);
    b++;
  }
  _exchange(ranks, ij, ij2, MPIU_INT);
  _exchange(ranks, v, v2, MPIU_SCALAR);

  b = 0;
  for(auto &t : terms) {
    _Interface &I = s.interfaces[b];
    const PetscInt n = (PetscInt)I.pos.size();
    _Storage S(0, ij2[b][0]), C(0, n);
    for(PetscInt i = 0; i < n; i++) {
      const std::vector<PetscInt> &cols = t.second.row(I.pos[i]).cols();
      const std::vector<PetscScalar> &vals = t.second.row(I.pos[i]).vals();
      for(std::size_t k = 0; k < cols.size(); k++) {
        S.add(i, cols[k], vals[k]);
        if(cols[k] >= nu) C.add(i, cols[k] - nu, vals[k]);
      }
    }
    for(std::size_t k = 0; k < v2[b].size(); k++)
      S.add(ij2[b][1 + 2 * k], I.pos[ij2[b][2 + 2 * k]], v2[b][k]);
    _setRows(S, ij2[b][0], I.S);
    _setRows(C, n, I.C);
    b++;
  }
}

static void _solveFor(KSP ksp, Mat F, Mat U)
{
  _try(MatAssemblyBegin(F, MAT_FINAL_ASSEMBLY));
  _try(MatAssemblyEnd(F, MAT_FINAL_ASSEMBLY));
  _try(KSPMatSolve(ksp, F, U));
}

// Solves in the subdomain for F (n x p)
static void _solveInSubdomain(_Substructured &s)
{ _solveFor(s.local, s.F, s.U); }

// The work space for p right-hand sides
static void _setNumberOfRHS(_Substructured &s, PetscInt p)
{
  PetscInt current = -1;
  if(s.F) _try(MatGetSize(s.F, NULL, &current));
  if(current == p) return;
  if(s.F) _try(MatDestroy(&s.F));
  if(s.U) _try(MatDestroy(&s.U));
  _try(MatCreateSeqDense(PETSC_COMM_SELF, s.n, p, NULL, &s.F));
  _try(MatCreateSeqDense(PETSC_COMM_SELF, s.n, p, NULL, &s.U));
  if(s.auxiliary) {
    if(s.H) _try(MatDestroy(&s.H));
    if(s.V) _try(MatDestroy(&s.V));
    _try(MatCreateSeqDense(PETSC_COMM_SELF, s.n - s.nu, p, NULL, &s.H));
    _try(MatCreateSeqDense(PETSC_COMM_SELF, s.n - s.nu, p, NULL, &s.V));
  }
  for(_Interface &I : s.interfaces) {
    I.send.resize((I.S.ia.size() - 1) * p);
    I.recv.resize((I.pos.size() + I.aux.size()) * p);
  }
}

// F += the unknowns g (m x p, lg being the leading dimension)
static void _addInterfaces(_Substructured &s, const PetscScalar *g, PetscInt lg,
                           PetscInt p)
{
  PetscScalar *f;
  _try(MatDenseGetArray(s.F, &f));
  for(PetscInt c = 0; c < p; c++)
    for(const _Interface &I : s.interfaces)
      for(std::size_t k = 0; k < I.pos.size(); k++)
        f[I.pos[k] + c * s.n] += g[I.start + k + c * lg];
  _try(MatDenseRestoreArray(s.F, &f));
}

// y = the data that the neighbors send, from the solutions U in the subdomains
// and their unknowns g (0 if NULL)
static void _transmit(_Substructured &s, const PetscScalar *g, PetscInt lg,
                      PetscScalar *y, PetscInt ly, PetscInt p)
{
  const PetscScalar *u;
  _try(MatDenseGetArrayRead(s.U, &u));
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
  _try(MatDenseRestoreArrayRead(s.U, &u));
  MPI_Waitall((int)r.size(), r.data(), MPI_STATUSES_IGNORE);
  if(s.auxiliary) {
    PetscScalar *h;
    const PetscScalar *v;
    _try(MatZeroEntries(s.H));
    _try(MatDenseGetArray(s.H, &h));
    for(const _Interface &I : s.interfaces)
      for(PetscInt c = 0; c < p; c++)
        for(std::size_t k = 0; k < I.aux.size(); k++)
          h[I.aux[k] - s.nu + c * (s.n - s.nu)] =
            I.recv[(I.pos.size() + k) * p + c];
    _try(MatDenseRestoreArray(s.H, &h));
    _solveFor(s.auxiliary, s.H, s.V);
    _try(MatDenseGetArrayRead(s.V, &v));
    for(_Interface &I : s.interfaces)
      _addProduct(I.C, -1., v, s.n - s.nu, I.recv.data(), p, s.work);
    _try(MatDenseRestoreArrayRead(s.V, &v));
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
  _setNumberOfRHS(s, p);
  _try(MatZeroEntries(s.F));
  _addInterfaces(s, g, lg, p);
  _solveInSubdomain(s);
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

static PetscErrorCode _monitor(KSP, PetscInt it, PetscReal rnorm, void *)
{
  PetscFunctionBeginUser;
  Message::Info("%3ld KSP Residual norm %14.12e", (long)it, (double)rnorm);
  Current.KSPIteration = it;
  Current.KSPResidual = rnorm;
  PetscFunctionReturn(0);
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
    _setupInterfaces(s, *rows, A->D->NbrDof, *terms);
    // (options with the prefix sub_, as for PCASM)
    s.local = _createSubdomainSolver(M, "sub_");
    if(s.nu < s.n) {
      IS is;
      Mat D;
      _try(ISCreateStride(PETSC_COMM_SELF, s.n - s.nu, s.nu, 1, &is));
      _try(MatCreateSubMatrix(M, is, is, MAT_INITIAL_MATRIX, &D));
      s.auxiliary = _createSubdomainSolver(D, "sub_");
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
    _try(KSPMonitorSet(s.ksp, _monitor, NULL, NULL));
    _try(KSPGetPC(s.ksp, &pc));
    _try(PCSetType(pc, PCNONE));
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
  if(p > 1) Message::Info("%d right-hand sides", (int)p);
  m = std::max(s.m, (PetscInt)1);

  // the right-hand side of the subdomain: the equations that the rank owns
  auto setF = [&]() {
    _setNumberOfRHS(s, p);
    _try(MatZeroEntries(s.F));
    PetscScalar *f;
    _try(MatDenseGetArray(s.F, &f));
    const PetscInt first =
      std::lower_bound(rows->begin(), rows->end(), lo) - rows->begin();
    for(PetscInt c = 0; c < p; c++) {
      const PetscScalar *b;
      _try(VecGetArrayRead(B[c], &b));
      std::copy(b, b + hi - lo, f + first + c * s.n);
      _try(VecRestoreArrayRead(B[c], &b));
    }
    _try(MatDenseRestoreArray(s.F, &f));
    return first;
  };

  Mat G, R;
  _try(MatCreateDense(PETSC_COMM_WORLD, s.m, PETSC_DECIDE, size, p, NULL, &R));
  _try(MatCreateDense(PETSC_COMM_WORLD, s.m, PETSC_DECIDE, size, p, NULL, &G));
  PetscScalar *r;
  PetscInt ld;
  setF();
  _solveInSubdomain(s);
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
  const PetscInt first = setF();
  const PetscScalar *g, *u;
  _try(MatDenseGetLDA(G, &ld));
  _try(MatDenseGetArrayRead(G, &g));
  _addInterfaces(s, g, ld, p);
  _try(MatDenseRestoreArrayRead(G, &g));
  _solveInSubdomain(s);
  _try(MatDenseGetArrayRead(s.U, &u));
  for(PetscInt c = 0; c < p; c++) {
    PetscScalar *x;
    _try(VecGetArrayWrite(X[c], &x));
    std::copy(u + first + c * s.n, u + first + c * s.n + hi - lo, x);
    _try(VecRestoreArrayWrite(X[c], &x));
  }
  _try(MatDenseRestoreArrayRead(s.U, &u));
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
                     "something else than their interfaces", res);
  return s.ksp;
}

#endif
