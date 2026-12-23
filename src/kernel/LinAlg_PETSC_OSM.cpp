// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

// The substructured optimized Schwarz method (-getdp_substructured), on the
// mesh partitions without overlap.
//
// The matrix A of the system is the sum of those of the subdomains, N_i (the
// terms on the elements of subdomain i), and the terms of the formulation on
// OverlapBoundary groups, the same as for ORAS, give a matrix B_ij for the
// interface between the subdomains i and j. The unknowns are vectors g_ij on
// the equations of the interfaces, one for each side, and the system on them is
// solved by a Krylov method:
//
//   (N_i + sum_j B_ij) u_i = f_i + sum_j g_ij
//   g_ji = - g_ij + (B_ij + B_ji) u_i
//
// When it holds for all the interfaces, the traces of u_i and u_j are the same,
// and the sum of the first equations is A u = f, whatever the right-hand side
// is split into (sum_i f_i = f): each rank takes the equations that it owns.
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

// The interface with a neighbor: the positions in the subdomain of its
// equations (in the same order on both sides), the position of its first
// unknown on this rank, and the rows of B_ij + B_ji
struct _Interface {
  int rank;
  std::vector<PetscInt> pos;
  PetscInt start;
  std::vector<PetscInt> ia, ja;
  std::vector<PetscScalar> a;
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

// The interfaces of the subdomain, whose transmission terms are given by
// position in its equations rows: the terms of the two sides are added, on the
// equations of both, in the order of their global numbers
static void _setupInterfaces(_Substructured &s,
                             const std::vector<PetscInt> &rows,
                             std::map<int, _Storage> &terms)
{
  // (a neighbor may have terms on the interface that this rank does not have,
  // if the regions on the two sides are not both in the OverlapBoundary group)
  std::vector<int> mine(Message::GetCommSize(), 0), theirs(mine.size());
  for(auto &t : terms) mine[t.first] = 1;
  MPI_Alltoall(mine.data(), 1, MPI_INT, theirs.data(), 1, MPI_INT,
               MPI_COMM_WORLD);
  for(int r = 0; r < (int)theirs.size(); r++)
    if(theirs[r] && !terms.count(r))
      terms.emplace(r, _Storage(0, (PetscInt)rows.size()));

  std::vector<int> ranks;
  std::vector<std::vector<PetscInt> > ij, ij2; // global equations (i, j)
  std::vector<std::vector<PetscScalar> > v, v2;
  for(auto &t : terms) {
    ranks.push_back(t.first);
    ij.push_back(std::vector<PetscInt>());
    v.push_back(std::vector<PetscScalar>());
    for(PetscInt i = 0; i < (PetscInt)rows.size(); i++) {
      const std::vector<PetscInt> &cols = t.second.row(i).cols();
      const std::vector<PetscScalar> &vals = t.second.row(i).vals();
      for(std::size_t k = 0; k < cols.size(); k++) {
        ij.back().push_back(rows[i]);
        ij.back().push_back(rows[cols[k]]);
        v.back().push_back(vals[k]);
      }
    }
  }
  _exchange(ranks, ij, ij2, MPIU_INT);
  _exchange(ranks, v, v2, MPIU_SCALAR);

  s.m = 0;
  for(std::size_t b = 0; b < ranks.size(); b++) {
    _Interface I;
    I.rank = ranks[b];
    I.start = s.m;
    std::vector<PetscInt> equ(ij[b]);
    equ.insert(equ.end(), ij2[b].begin(), ij2[b].end());
    std::sort(equ.begin(), equ.end());
    equ.erase(std::unique(equ.begin(), equ.end()), equ.end());
    auto index = [](const std::vector<PetscInt> &all, PetscInt e) {
      auto it = std::lower_bound(all.begin(), all.end(), e);
      return (it == all.end() || *it != e) ? -1 : (PetscInt)(it - all.begin());
    };
    for(PetscInt e : equ) {
      const PetscInt p = index(rows, e);
      if(p < 0)
        Message::Error("Equation %ld of the interface with rank %d is not in "
                       "the subdomain", (long)e, I.rank);
      I.pos.push_back(std::max(p, (PetscInt)0));
    }
    const PetscInt n = (PetscInt)equ.size();
    _Storage sum(0, n);
    for(std::size_t k = 0; k < v[b].size(); k++)
      sum.add(index(equ, ij[b][2 * k]), index(equ, ij[b][2 * k + 1]), v[b][k]);
    for(std::size_t k = 0; k < v2[b].size(); k++)
      sum.add(index(equ, ij2[b][2 * k]), index(equ, ij2[b][2 * k + 1]),
              v2[b][k]);
    I.ia.push_back(0);
    for(PetscInt i = 0; i < n; i++) {
      const std::vector<PetscInt> &cols = sum.row(i).cols();
      const std::vector<PetscScalar> &vals = sum.row(i).vals();
      I.ja.insert(I.ja.end(), cols.begin(), cols.end());
      I.a.insert(I.a.end(), vals.begin(), vals.end());
      I.ia.push_back((PetscInt)I.ja.size());
    }
    s.m += n;
    s.interfaces.push_back(I);
  }
}

// Solves in the subdomain for F (n x p)
static void _solveInSubdomain(_Substructured &s)
{
  _try(MatAssemblyBegin(s.F, MAT_FINAL_ASSEMBLY));
  _try(MatAssemblyEnd(s.F, MAT_FINAL_ASSEMBLY));
  _try(KSPMatSolve(s.local, s.F, s.U));
}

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
  for(_Interface &I : s.interfaces) {
    I.send.resize(I.pos.size() * p);
    I.recv.resize(I.pos.size() * p);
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
    const PetscInt n = (PetscInt)I.pos.size();
    // (the values of the right-hand sides are contiguous for each equation)
    s.work.resize(n * p);
    for(PetscInt c = 0; c < p; c++)
      for(PetscInt k = 0; k < n; k++) s.work[k * p + c] = u[I.pos[k] + c * s.n];
    for(PetscInt k = 0; k < n; k++) {
      PetscScalar *v = &I.send[k * p];
      for(PetscInt c = 0; c < p; c++)
        v[c] = g ? -g[I.start + k + c * lg] : (PetscScalar)0.;
      for(PetscInt e = I.ia[k]; e < I.ia[k + 1]; e++) {
        const PetscScalar a = I.a[e];
        const PetscScalar *w = &s.work[I.ja[e] * p];
        for(PetscInt c = 0; c < p; c++) v[c] += a * w[c];
      }
    }
    r.push_back(MPI_REQUEST_NULL);
    MPI_Isend(I.send.data(), (int)I.send.size(), MPIU_SCALAR, I.rank, 2,
              MPI_COMM_WORLD, &r.back());
  }
  _try(MatDenseRestoreArrayRead(s.U, &u));
  MPI_Waitall((int)r.size(), r.data(), MPI_STATUSES_IGNORE);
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
    _setupInterfaces(s, *rows, *terms);
    // the solver in the subdomain (options with the prefix sub_, as for PCASM)
    _try(KSPCreate(PETSC_COMM_SELF, &s.local));
    _try(KSPSetOperators(s.local, M, M));
    _try(KSPSetOptionsPrefix(s.local, "sub_"));
    _try(KSPSetType(s.local, KSPPREONLY));
    PC pc;
    _try(KSPGetPC(s.local, &pc));
    _try(PCSetType(pc, PCLU));
#if defined(PETSC_HAVE_MUMPS)
    // (as for the subdomains of PCASM; with PCFactorSetMatSolverType a type of
    // preconditioner given by the options forgets the solver, or sets the
    // ordering of the LU of PETSc, which MUMPS then uses instead of its own)
    _setDefaultOption("-sub_pc_factor_mat_solver_type", "mumps");
#endif
    _try(KSPSetFromOptions(s.local));
    _try(KSPSetUp(s.local));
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
