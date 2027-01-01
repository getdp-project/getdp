// GetDP - Copyright (C) 1997-2027 P. Dular and C. Geuzaine, University of Liège
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.
//
// Contributor(s):
//   Louis Denis

// The domain decomposition preconditioners of the PETSc interface (see
// LinAlg_PETSC.cpp) on the subdomains given by the mesh overlap
// (-getdp_mesh_overlap): the local matrices of the subdomains, assembled with
// the system, their transmission conditions (ORAS) and PCHPDDM.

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
#include "DofData.h"
#include "GeoData.h"
#include "ExtendedGroup.h"
#include "BF.h"

#if defined(HAVE_PETSC)

#include <petsc/private/pcimpl.h> // (for _setAuxiliarySolver)

// The rows of the subdomain of this rank, with -getdp_mesh_overlap: its own
// rows [lo, hi) of the matrix of n rows of the system D and the unknowns of the
// elements of its subdomain (see Dof_GetSubdomainEquations), sorted.
// Collective; false on all the ranks if one of them has not recorded its
// subdomain (the Dofs of the subdomains are recorded by the pre-processing,
// and read from the .pre file by a run on the same number of ranks).
static bool _getSubdomainRows(struct DofData *D, PetscInt n, PetscInt lo,
                              PetscInt hi, MPI_Comm comm,
                              std::vector<PetscInt> &rows)
{
  int recorded = D->HasSubdomain;
  MPI_Allreduce(MPI_IN_PLACE, &recorded, 1, MPI_INT, MPI_MIN, comm);
  if(!recorded) return false;
  std::vector<long long> equ;
  Dof_GetSubdomainEquations(D, equ);
  rows.clear();
  rows.reserve(equ.size() + hi - lo);
  for(PetscInt i = lo; i < hi; i++) rows.push_back(i);
  for(long long e : equ)
    if(e >= 0 && e < n && (e < lo || e >= hi)) rows.push_back((PetscInt)e);
  std::sort(rows.begin(), rows.end());
  return true;
}

// The local (Neumann) matrices of the subdomains, by DofData Id: the matrix of
// the last complete generation of the system, on the rows of its subdomain
// (is), the system matrix it goes with (A, or Jac with a Jacobian matrix) and
// its generation number (see _subdomainMatrixChanged)
struct _SubdomainMatrix {
  Mat N = NULL;
  // N with the transmission conditions, if any, and with their auxiliary
  // unknowns, which come after those of the system (see _setORAS)
  Mat ORAS = NULL;
  // the local matrices of the blocks with a role (SetSolverMatrix), if any:
  // that of the right-hand side of the GenEO eigenproblems, on the rows and
  // columns that the rank owns, and that of their left-hand side
  Mat GenEO = NULL, Neumann = NULL;
  IS is = NULL;
  gMatrix *of = nullptr;
  int generation = 0;
  bool transmission = false; // whether the system has transmission conditions
  // the local matrices of the blocks (MatrixIndex) of the system with
  // GenerateOnly or a role, which are kept from one generation to the next as
  // long as their subdomain is the same (rows)
  std::map<int, _Storage> blocks;
  std::vector<PetscInt> rows;
  // for the substructured solver, the transmission terms on the interfaces (see
  // _getSubdomainWithInterfaces)
  std::map<int, _Storage> interfaces;
};
static std::map<int, _SubdomainMatrix> _subdomainMatrices;

static void _dropSubdomainMatrix(int id)
{
  auto it = _subdomainMatrices.find(id);
  if(it == _subdomainMatrices.end()) return;
  if(it->second.N) _try(MatDestroy(&it->second.N));
  if(it->second.ORAS) _try(MatDestroy(&it->second.ORAS));
  if(it->second.GenEO) _try(MatDestroy(&it->second.GenEO));
  if(it->second.Neumann) _try(MatDestroy(&it->second.Neumann));
  if(it->second.is) _try(ISDestroy(&it->second.is));
  it->second.of = nullptr;
}

void _clearSubdomainMatrices()
{
  for(auto &m : _subdomainMatrices) _dropSubdomainMatrix(m.first);
  _subdomainMatrices.clear();
}

// GenEO (the coarse space of PCHPDDM from local generalized eigenproblems)
// needs the matrix of each subdomain with natural (Neumann) conditions on its
// artificial boundary: the contributions of the elements of the subdomain
// only, not the matrix of the system restricted to its rows. It is assembled
// with the system, without an assembly of its own: the rank adds the entries
// of its elements to it as it adds them to the system matrix, and treats the
// elements of the rest of its subdomain (the overlap, and the elements of
// lower dimension in the subdomain, e.g. on a boundary with a Robin term) for
// it only (see Treatment_LocalTerms). The fixed Dofs are not in it, and the
// links are followed as for the system matrix. The global terms only add the
// rows that the rank owns, as for the system.
//
// With transmission conditions (the terms of the formulation on Overlap and
// SubdomainBoundary groups, in the overlap of the subdomain and on its
// boundary, which are only assembled in the local matrices, see
// Treatment_SubdomainTerms), the Neumann matrix with these terms is the local
// matrix of the optimized restricted additive Schwarz method (ORAS): PCASM uses
// it instead of the restriction of the system matrix to the subdomain, and so
// does the first level of PCHPDDM, whose coarse space (GenEO) is computed from
// the Neumann matrix. These terms can have unknowns of their own (see
// DofData.AuxiliaryDofs), numbered after those of the system: they are the last
// rows of the subdomain.
//
// With GenerateOnly, the local matrix is the sum of those of the blocks of the
// system (MatrixIndex), which are kept with the blocks: block 0 is _sub.local,
// and the local matrices of the other blocks are rebuilt with them. The terms
// of a block with a role (SetSolverMatrix) are not in the system: they are only
// assembled in the local matrix of their block, which is given to PCHPDDM for
// its role (see _setMeshOverlapSubdomains).
//
// It is only assembled with -getdp_mesh_overlap, for PCHPDDM, or for PCASM
// with transmission conditions (-pc_type hpddm or asm, without prefix), by the
// generations that build the whole matrix (not GenerateSeparate, cumulative
// or group generations: they forget the previous one, A being NULL; a
// generation of the right-hand side only does not come here, and keeps it).
bool LinAlg_StartSubdomainMatrix(struct DofData *D, gMatrix *A, gMatrix *Jac,
                                 bool transmission)
{
  _sub.A = nullptr;
  if(!Opt.MeshSubdomains || _isSequential() || !D) return false;
  _dropSubdomainMatrix(D->Id);
  if(!A) return false;
  _SubdomainMatrix &m = _subdomainMatrices[D->Id];
  char type[64] = "";
  PetscBool set = PETSC_FALSE;
  _try(PetscOptionsGetString(NULL, NULL, "-pc_type", type, sizeof(type), &set));
  PetscInt n, lo, hi;
  _try(MatGetSize(A->M, &n, NULL));
  _try(MatGetOwnershipRange(A->M, &lo, &hi));
#if defined(HAVE_PCHPDDM)
  const bool hpddm = !strcmp(type, PCHPDDM);
#else
  const bool hpddm = false;
#endif
  const bool needed = Opt.Substructured ?
    transmission :
    (set && (hpddm || (!strcmp(type, PCASM) && transmission)));
  if(!needed || D->NbrDof != n ||
     !_getSubdomainRows(D, n, lo, hi, PetscObjectComm((PetscObject)A->M),
                        _sub.rows)) {
    m.blocks.clear();
    return false;
  }
  for(int i = 0; i < D->NbrAuxiliaryDofs; i++) _sub.rows.push_back(n + i);
  // the local matrices of the blocks rebuilt by this generation are dropped:
  // all of them without GenerateOnly
  if(!D->Flag_Only || m.rows != _sub.rows)
    m.blocks.clear();
  else
    for(int i = 0; i < List_Nbr(D->OnlyTheseMatrices); i++) {
      int k;
      List_Read(D->OnlyTheseMatrices, i, &k);
      m.blocks.erase(k);
    }
  _sub.D = D;
  _sub.A = A;
  _sub.Jac = Jac;
  _sub.lo = lo;
  _sub.hi = hi;
  m.transmission = transmission;
  _sub.only = _sub.transmission = _sub.apart = false;
  _sub.block = nullptr;
  _sub.local = _Storage(0, (PetscInt)_sub.rows.size());
  _sub.interfaces.clear();
  _sub.neighbor = -1;
  _sub.blocks = std::move(m.blocks);
  m.blocks.clear();
  return true;
}

bool LinAlg_AssemblesSubdomainMatrix() { return _sub.A != nullptr; }

void LinAlg_SubdomainMatrixOnly(bool only) { _sub.only = only; }

void LinAlg_SubdomainTransmissionTerms(bool transmission, int neighbor)
{
  _sub.transmission = transmission;
  _sub.neighbor = neighbor;
}

void LinAlg_SubdomainBlock(int k, bool apart)
{
  _sub.block = nullptr;
  _sub.apart = false;
  if(!_sub.A || !k) return;
  auto it = _sub.blocks.find(k);
  if(it == _sub.blocks.end())
    it = _sub.blocks.emplace(k, _Storage(0, (PetscInt)_sub.rows.size())).first;
  _sub.block = &it->second;
  _sub.apart = apart;
}

// Whether the rank owns the row at position i in its subdomain
static bool _ownsRow(PetscInt i)
{ return _sub.rows[i] >= _sub.lo && _sub.rows[i] < _sub.hi; }

// The sequential matrix of the sum of local matrices on the n first rows of
// the subdomain (on the rows and columns that the rank owns only, with owned)
static Mat _subdomainSum(const std::vector<_Storage *> &parts, PetscInt n,
                         bool owned)
{
  std::vector<PetscInt> nnz(n + 1, 0);
  for(PetscInt i = 0; i < n; i++) {
    if(owned && !_ownsRow(i)) continue;
    for(_Storage *S : parts) nnz[i] += (PetscInt)S->row(i).cols().size();
    nnz[i] = std::min(nnz[i], n);
  }
  Mat M;
  _try(MatCreateSeqAIJ(PETSC_COMM_SELF, n, n, 0, nnz.data(), &M));
  std::vector<PetscInt> c;
  std::vector<PetscScalar> v;
  for(PetscInt i = 0; i < n; i++) {
    if(owned && !_ownsRow(i)) continue;
    for(_Storage *S : parts) {
      if(!owned) {
        _setRow(M, i, S->row(i));
        continue;
      }
      const std::vector<PetscInt> &cols = S->row(i).cols();
      const std::vector<PetscScalar> &vals = S->row(i).vals();
      c.clear();
      v.clear();
      for(std::size_t j = 0; j < cols.size(); j++) {
        if(!_ownsRow(cols[j])) continue;
        c.push_back(cols[j]);
        v.push_back(vals[j]);
      }
      if(!c.empty())
        _try(MatSetValues(M, 1, &i, (PetscInt)c.size(), c.data(), v.data(),
                          ADD_VALUES));
    }
  }
  _try(MatAssemblyBegin(M, MAT_FINAL_ASSEMBLY));
  _try(MatAssemblyEnd(M, MAT_FINAL_ASSEMBLY));
  return M;
}

void LinAlg_EndSubdomainMatrix()
{
  if(!_sub.A) return;
  const PetscInt n = (PetscInt)_sub.rows.size();
  // (without the auxiliary unknowns)
  const PetscInt ns = n - _sub.D->NbrAuxiliaryDofs;
  _SubdomainMatrix &m = _subdomainMatrices[_sub.D->Id];
  // the Neumann matrix of the system: block 0 and the blocks of GenerateOnly
  std::vector<_Storage *> parts(1, &_sub.local);
  for(auto &b : _sub.blocks)
    if(!Dof_GetBlockRoles(_sub.D, b.first)) parts.push_back(&b.second);
  m.N = _subdomainSum(parts, ns, false);
  // the matrices of the blocks with a role (empty if the subdomain has none of
  // their terms)
  _Storage empty(0, n);
  auto blockWithRole = [&](int role) -> _Storage * {
    auto it = _sub.blocks.find(Dof_GetBlockWithRole(_sub.D, role));
    return it == _sub.blocks.end() ? &empty : &it->second;
  };
  if(Dof_GetBlockWithRole(_sub.D, SOLVERMATRIX_GENEO))
    m.GenEO = _subdomainSum({blockWithRole(SOLVERMATRIX_GENEO)}, ns, true);
  if(Dof_GetBlockWithRole(_sub.D, SOLVERMATRIX_NEUMANN))
    m.Neumann = _subdomainSum({blockWithRole(SOLVERMATRIX_NEUMANN)}, ns, false);
  if(m.transmission) {
    for(auto &s : _sub.interfaces) parts.push_back(&s.second);
    m.ORAS = _subdomainSum(parts, n, false);
  }
  _try(ISCreateGeneral(PETSC_COMM_SELF, ns, _sub.rows.data(), PETSC_COPY_VALUES,
                       &m.is));
  m.of = _sub.Jac ? _sub.Jac : _sub.A;
  m.generation++;
  m.blocks = std::move(_sub.blocks);
  _sub.blocks.clear();
  m.rows = _sub.rows;
  // (the transmission terms of each interface, for the substructured solver)
  if(Opt.Substructured) m.interfaces = std::move(_sub.interfaces);
  _sub.interfaces.clear();
  _sub.A = _sub.Jac = nullptr;
  _sub.only = _sub.transmission = _sub.apart = false;
  _sub.block = nullptr;
  _sub.local = _Storage();
  std::vector<PetscInt>().swap(_sub.rows);
}

bool _getSubdomainWithInterfaces(gMatrix *A, Mat *M,
                                 std::vector<PetscInt> **rows,
                                 std::map<int, _Storage> **interfaces,
                                 int *generation)
{
  auto it = A->D ? _subdomainMatrices.find(A->D->Id) : _subdomainMatrices.end();
  if(it == _subdomainMatrices.end() || !it->second.ORAS || it->second.of != A)
    return false;
  *M = it->second.ORAS;
  *rows = &it->second.rows;
  *interfaces = &it->second.interfaces;
  *generation = it->second.generation;
  return true;
}

// whether the preconditioner of a solver uses the local matrix of an older
// generation of the system of A (generation is the one it uses, -1 if none):
// it must then be set up anew, with the new one (PCHPDDM gets its local
// matrices before its setup)
bool _subdomainMatrixChanged(int generation, gMatrix *A)
{
  if(generation < 0) return false;
  auto m = _subdomainMatrices.find(A->D->Id);
  return m == _subdomainMatrices.end() || m->second.generation != generation;
}

// Creates the direct solver of the matrix M of a subdomain, whose options have
// the prefix of the solver of the subdomain of PCASM (sub_)
KSP _createSubdomainSolver(Mat M, const std::string &prefix)
{
  KSP ksp;
  PC pc;
  _try(KSPCreate(PETSC_COMM_SELF, &ksp));
  _try(KSPSetOperators(ksp, M, M));
  _try(KSPSetOptionsPrefix(ksp, prefix.c_str()));
  _try(KSPSetType(ksp, KSPPREONLY));
  _try(KSPGetPC(ksp, &pc));
  _try(PCSetType(pc, PCLU));
#if defined(PETSC_HAVE_MUMPS)
  // (the factorization of PETSc is much slower on the subdomains of a 3D mesh.
  // An option: with PCFactorSetMatSolverType a type of preconditioner given by
  // the options forgets the solver, or sets the ordering of the LU of PETSc,
  // which MUMPS then uses instead of its own)
  _setDefaultOption("-" + prefix + "pc_factor_mat_solver_type", "mumps");
#endif
  _try(KSPSetFromOptions(ksp));
  _try(KSPSetUp(ksp));
  return ksp;
}

void _setNumberOfRHS(_SubdomainSolver &s, PetscInt p)
{
  Mat M;
  PetscInt n, current = -1;
  _try(KSPGetOperators(s.ksp, &M, NULL));
  _try(MatGetSize(M, &n, NULL));
  if(s.F) _try(MatGetSize(s.F, NULL, &current));
  if(current == p) return;
  if(s.F) _try(MatDestroy(&s.F));
  if(s.U) _try(MatDestroy(&s.U));
  _try(MatCreateSeqDense(PETSC_COMM_SELF, n, p, NULL, &s.F));
  _try(MatCreateSeqDense(PETSC_COMM_SELF, n, p, NULL, &s.U));
}

void _solveSubdomain(_SubdomainSolver &s)
{
  _try(MatAssemblyBegin(s.F, MAT_FINAL_ASSEMBLY));
  _try(MatAssemblyEnd(s.F, MAT_FINAL_ASSEMBLY));
  _try(KSPMatSolve(s.ksp, s.F, s.U));
}

void _destroySubdomainSolver(_SubdomainSolver &s)
{
  if(s.ksp) _try(KSPDestroy(&s.ksp));
  if(s.F) _try(MatDestroy(&s.F));
  if(s.U) _try(MatDestroy(&s.U));
}

// The solver in the subdomain when its transmission conditions have auxiliary
// unknowns, which PCASM does not know: it solves the system of the subdomain
// with these unknowns (s), with a zero right-hand side for them, and gives the
// n unknowns of the system to PCASM, for p right-hand sides
static void _solveWithAuxiliary(_SubdomainSolver *s, const PetscScalar *x,
                                PetscInt lx, PetscScalar *y, PetscInt ly,
                                PetscInt n, PetscInt p)
{
  _setNumberOfRHS(*s, p);
  PetscInt all;
  _try(MatGetSize(s->F, &all, NULL));
  PetscScalar *f;
  const PetscScalar *u;
  _try(MatZeroEntries(s->F));
  _try(MatDenseGetArray(s->F, &f));
  for(PetscInt c = 0; c < p; c++)
    std::copy(x + c * lx, x + c * lx + n, f + c * all);
  _try(MatDenseRestoreArray(s->F, &f));
  _solveSubdomain(*s);
  _try(MatDenseGetArrayRead(s->U, &u));
  for(PetscInt c = 0; c < p; c++)
    std::copy(u + c * all, u + c * all + n, y + c * ly);
  _try(MatDenseRestoreArrayRead(s->U, &u));
}

static PetscErrorCode _applyAuxiliary(PC pc, Vec X, Vec Y)
{
  PetscFunctionBeginUser;
  _SubdomainSolver *s;
  _try(PCShellGetContext(pc, &s));
  PetscInt n;
  const PetscScalar *x;
  PetscScalar *y;
  _try(VecGetSize(X, &n));
  _try(VecGetArrayRead(X, &x));
  _try(VecGetArrayWrite(Y, &y));
  _solveWithAuxiliary(s, x, n, y, n, n, 1);
  _try(VecRestoreArrayWrite(Y, &y));
  _try(VecRestoreArrayRead(X, &x));
  PetscFunctionReturn(0);
}

static PetscErrorCode _applyAuxiliaryToMatrix(PC pc, Mat X, Mat Y)
{
  PetscFunctionBeginUser;
  _SubdomainSolver *s;
  _try(PCShellGetContext(pc, &s));
  PetscInt n, p, lx, ly;
  const PetscScalar *x;
  PetscScalar *y;
  _try(MatGetSize(X, &n, &p));
  _try(MatDenseGetLDA(X, &lx));
  _try(MatDenseGetLDA(Y, &ly));
  _try(MatDenseGetArrayRead(X, &x));
  _try(MatDenseGetArrayWrite(Y, &y));
  _solveWithAuxiliary(s, x, lx, y, ly, n, p);
  _try(MatDenseRestoreArrayWrite(Y, &y));
  _try(MatDenseRestoreArrayRead(X, &x));
  PetscFunctionReturn(0);
}

static PetscErrorCode _destroyAuxiliary(PC pc)
{
  PetscFunctionBeginUser;
  _SubdomainSolver *s;
  _try(PCShellGetContext(pc, &s));
  _destroySubdomainSolver(*s);
  delete s;
  PetscFunctionReturn(0);
}

// Gives this solver, for the matrix M, to the subdomain of a PCASM, whose
// options are kept from changing it
static void _setAuxiliarySolver(PC pc, Mat M)
{
  KSP *sub;
  PC spc;
  // PCASMGetSubKSP wants a complete setup, but the solvers are already created
  // here. Later is too late: PCHPDDM only sets its first level up in the first
  // solve, and factorizes the matrix without the auxiliary unknowns there.
  auto setupcalled = pc->setupcalled;
  pc->setupcalled = PETSC_TRUE;
  _try(PCASMGetSubKSP(pc, NULL, NULL, &sub));
  pc->setupcalled = setupcalled;
  const char *p = NULL;
  _try(KSPGetOptionsPrefix(sub[0], &p));
  _SubdomainSolver *s = new _SubdomainSolver;
  s->ksp = _createSubdomainSolver(M, p ? p : "");
  _try(KSPSetType(sub[0], KSPPREONLY));
  _try(KSPSetSkipPCSetFromOptions(sub[0], PETSC_TRUE));
  _try(KSPGetPC(sub[0], &spc));
  _try(PCSetType(spc, PCNONE)); // (forgets the one of a previous setup)
  _try(PCSetType(spc, PCSHELL));
  _try(PCShellSetContext(spc, s));
  _try(PCShellSetApply(spc, _applyAuxiliary));
  _try(PCShellSetMatApply(spc, _applyAuxiliaryToMatrix));
  _try(PCShellSetDestroy(spc, _destroyAuxiliary));
  _try(PCShellSetName(spc, "Subdomain with auxiliary unknowns"));
}

// Replaces the entries of the matrix S that PCASM extracted from the system
// matrix by those of the local matrix N, in place (S itself cannot be replaced:
// PETSc keeps data of its own with it). The nonzeros of N are mostly among
// those of S (the system matrix couples the unknowns of each element of the
// subdomain, and of each facet of its boundary), but not all: e.g. in real
// arithmetic the imaginary part of a transmission condition couples the real
// and imaginary parts of unknowns that the system only couples on the boundary
// of the domain, and for a PML these are all the unknowns of the overlap.
// Adding them one by one reallocates S again and again (27 s for 35,000
// unknowns): S is thus allocated anew for its own nonzeros, which PCASM fills
// when it extracts the matrix again, and for those of N.
static PetscErrorCode _replaceEntries(Mat S, Mat N)
{
  PetscFunctionBeginUser;
  PetscErrorCode ierr;
  PetscBool aij = PETSC_FALSE;
  ierr = PetscObjectTypeCompare((PetscObject)S, MATSEQAIJ, &aij);
  CHKERRQ(ierr);
  if(!aij) {
    // (another type of matrix, asked for with -pc_asm_sub_mat_type)
    ierr = MatZeroEntries(S);
    CHKERRQ(ierr);
    ierr = MatSetOption(S, MAT_NEW_NONZERO_ALLOCATION_ERR, PETSC_FALSE);
    CHKERRQ(ierr);
    ierr = MatAXPY(S, 1., N, SUBSET_NONZERO_PATTERN);
    CHKERRQ(ierr);
    PetscFunctionReturn(0);
  }
  // the nonzeros of S (the new allocation frees them)
  PetscInt n = 0, nIJ = 0;
  ierr = MatGetSize(S, &n, NULL);
  CHKERRQ(ierr);
  const PetscInt *ia = NULL, *ja = NULL;
  PetscBool done = PETSC_FALSE;
  ierr = MatGetRowIJ(S, 0, PETSC_FALSE, PETSC_FALSE, &nIJ, &ia, &ja, &done);
  CHKERRQ(ierr);
  if(!done || nIJ != n)
    SETERRQ(PETSC_COMM_SELF, PETSC_ERR_SUP, "No rows of the matrix");
  std::vector<PetscInt> rows(ia, ia + n + 1), cols(ja, ja + ia[n]);
  ierr = MatRestoreRowIJ(S, 0, PETSC_FALSE, PETSC_FALSE, &nIJ, &ia, &ja, &done);
  CHKERRQ(ierr);
  // room for the nonzeros of both matrices in each row
  std::vector<PetscInt> nnz(n);
  PetscInt most = 0;
  for(PetscInt i = 0; i < n; i++) {
    PetscInt nN = 0;
    ierr = MatGetRow(N, i, &nN, NULL, NULL);
    CHKERRQ(ierr);
    nnz[i] = std::min(n, rows[i + 1] - rows[i] + nN);
    most = std::max(most, rows[i + 1] - rows[i]);
    ierr = MatRestoreRow(N, i, &nN, NULL, NULL);
    CHKERRQ(ierr);
  }
  ierr = MatSeqAIJSetPreallocation(S, 0, nnz.data());
  CHKERRQ(ierr);
  // zeros in the nonzeros of S, then the entries of N
  std::vector<PetscScalar> zeros(most, 0.);
  for(PetscInt i = 0; i < n; i++) {
    ierr = MatSetValues(S, 1, &i, rows[i + 1] - rows[i], &cols[rows[i]],
                        zeros.data(), INSERT_VALUES);
    CHKERRQ(ierr);
  }
  ierr = MatAssemblyBegin(S, MAT_FLUSH_ASSEMBLY);
  CHKERRQ(ierr);
  ierr = MatAssemblyEnd(S, MAT_FLUSH_ASSEMBLY);
  CHKERRQ(ierr);
  for(PetscInt i = 0; i < n; i++) {
    PetscInt nN = 0;
    const PetscInt *c = NULL;
    const PetscScalar *v = NULL;
    ierr = MatGetRow(N, i, &nN, &c, &v);
    CHKERRQ(ierr);
    ierr = MatSetValues(S, 1, &i, nN, c, v, ADD_VALUES);
    CHKERRQ(ierr);
    ierr = MatRestoreRow(N, i, &nN, &c, &v);
    CHKERRQ(ierr);
  }
  ierr = MatAssemblyBegin(S, MAT_FINAL_ASSEMBLY);
  CHKERRQ(ierr);
  ierr = MatAssemblyEnd(S, MAT_FINAL_ASSEMBLY);
  CHKERRQ(ierr);
  ierr = MatSetOption(S, MAT_NEW_NONZERO_ALLOCATION_ERR, PETSC_FALSE);
  CHKERRQ(ierr);
  PetscFunctionReturn(0);
}

// The ORAS local matrix replaces the one that PCASM extracts from the system
// matrix (on the same rows: the subdomain is that of the local matrix)
static PetscErrorCode _setORASMatrix(PC pc, PetscInt n, const IS *row,
                                     const IS *col, Mat *sub, void *ctx)
{
  PetscFunctionBeginUser;
  // (the PCASM of the first level of PCHPDDM gets this function from PCHPDDM:
  // the matrix comes with it, see _setMeshOverlapSubdomains)
  Mat N = (Mat)ctx;
  PetscInt size = 0, all = 0;
  if(N && n == 1) {
    _try(MatGetSize(N, &all, NULL));
    _try(MatGetSize(sub[0], &size, NULL));
  }
  if(all != size) {
    // (the matrix has auxiliary unknowns: the solver of the subdomain is
    // replaced instead)
    _setAuxiliarySolver(pc, N);
  }
  else if(all) {
    PetscErrorCode ierr = _replaceEntries(sub[0], N);
    CHKERRQ(ierr);
  }
  PetscFunctionReturn(0);
}

// (the matrix is kept with the preconditioner)
static void _setORAS(struct DofData *D, PC pc, Mat ORAS)
{
  long long aux = D->NbrAuxiliaryDofs;
  MPI_Allreduce(MPI_IN_PLACE, &aux, 1, MPI_LONG_LONG, MPI_SUM,
                PetscObjectComm((PetscObject)pc));
  if(aux)
    Message::Info("%lld auxiliary unknowns of the transmission conditions",
                  aux);
  _try(PetscObjectCompose((PetscObject)pc, "getdp_oras", (PetscObject)ORAS));
  _try(PCSetModifySubMatrices(pc, _setORASMatrix, (void *)ORAS));
}

// With -getdp_mesh_overlap, the subdomain of each rank for the domain
// decomposition preconditioners PCASM and PCHPDDM is its mesh partition
// extended by the overlap of the mesh partitions (gmsh -part n -overlap k),
// i.e. layers of elements, instead of rows added algebraically from the graph
// of the matrix (see _getSubdomainRows). PCASM gets it as its single local
// subdomain, the owned rows being the non-overlapping part (for the restricted
// variant, the default), without algebraic overlap (unless -pc_asm_overlap is
// given); PCHPDDM as the subdomain of its first level, with its local Neumann
// matrix if it was assembled with A (see LinAlg_StartSubdomainMatrix), which
// gives the GenEO coarse space of -pc_hpddm_levels_1_eps_nev, and otherwise
// without coarse space (the algebraic coarse spaces of PCHPDDM, e.g. with
// -pc_hpddm_harmonic_overlap, build their own subdomains and ignore it). Done
// once for a preconditioner.
void _setMeshOverlapSubdomains(gMatrix *A, PC pc, int *generation)
{
  struct DofData *D = A->D;
  if(!Opt.MeshSubdomains || _isSequential() || !D) return;
  PetscBool asm_ = PETSC_FALSE, hpddm = PETSC_FALSE;
  _try(PetscObjectTypeCompare((PetscObject)pc, PCASM, &asm_));
  _try(PetscObjectTypeCompare((PetscObject)pc, PCHPDDM, &hpddm));
  if(!asm_ && !hpddm) return;
  PetscObject done = NULL;
  _try(PetscObjectQuery((PetscObject)pc, "getdp_mesh_overlap", &done));
  if(done) return;

  PetscInt n, lo, hi;
  _try(MatGetSize(A->M, &n, NULL));
  _try(MatGetOwnershipRange(A->M, &lo, &hi));
  if(D->NbrDof != n) {
    Message::Warning("No subdomains from the mesh overlap for a matrix that is "
                     "not that of the unknowns of its system");
    return;
  }
  std::vector<PetscInt> rows;
  if(!_getSubdomainRows(D, n, lo, hi, PetscObjectComm((PetscObject)pc), rows)) {
    if(!Message::GetCommRank())
      Message::Warning("No subdomains from the mesh overlap: the "
                       "pre-processing was done without -getdp_mesh_overlap, "
                       "or on another number of ranks");
    return;
  }
  long long count[2] = {(long long)rows.size(), (long long)(hi - lo)};
  MPI_Allreduce(MPI_IN_PLACE, count, 2, MPI_LONG_LONG, MPI_SUM,
                PetscObjectComm((PetscObject)pc));
  Message::Info("Subdomains from the mesh overlap: %lld rows (%g times the "
                "%lld unknowns)", count[0], (double)count[0] / count[1],
                count[1]);

  IS is;
  _try(ISCreateGeneral(PETSC_COMM_SELF, rows.size(), rows.data(),
                       PETSC_COPY_VALUES, &is));
  const char *p = NULL;
  _try(PCGetOptionsPrefix(pc, &p));
  const std::string prefix = std::string("-") + (p ? p : "");
  // the local matrix of the last generation of the system of A, if any
  auto m = _subdomainMatrices.find(D->Id);
  int local = (m != _subdomainMatrices.end() && m->second.N &&
               m->second.of == A);
  // (all the ranks must agree)
  MPI_Allreduce(MPI_IN_PLACE, &local, 1, MPI_INT, MPI_MIN,
                PetscObjectComm((PetscObject)pc));
  if(asm_) {
    IS own;
    _try(ISCreateStride(PETSC_COMM_SELF, hi - lo, lo, 1, &own));
    _try(PCASMSetLocalSubdomains(pc, 1, &is, &own));
    _try(ISDestroy(&own));
    PetscBool set = PETSC_FALSE;
    _try(PetscOptionsHasName(NULL, NULL, (prefix + "pc_asm_overlap").c_str(),
                             &set));
    if(!set) _try(PCASMSetOverlap(pc, 0));
#if defined(PETSC_HAVE_MUMPS)
    // (the factorization of PETSc is much slower on the subdomains of a 3D
    // mesh; the option is ignored if the subdomains are not factorized)
    _setDefaultOption(prefix + "sub_pc_factor_mat_solver_type", "mumps");
#endif
    if(local && m->second.ORAS) {
      Message::Info("Local matrices of the subdomains with transmission "
                    "conditions (ORAS)");
      _setORAS(D, pc, m->second.ORAS);
      *generation = m->second.generation;
    }
  }
#if defined(HAVE_PCHPDDM)
  else {
    // (without it the PC of the first level ignores the subdomain)
    _setDefaultOption(prefix + "pc_hpddm_define_subdomains", "true");
#if defined(PETSC_HAVE_MUMPS)
    // MUMPS on the subdomains (see above), and for the eigensolver of GenEO
    _setDefaultOption(prefix + "pc_hpddm_levels_1_sub_pc_factor_mat_solver_type",
                      "mumps");
    _setDefaultOption(prefix + "pc_hpddm_levels_1_st_pc_factor_mat_solver_type",
                      "mumps");
    // with null pivot detection: the Neumann matrix of a subdomain is
    // singular when the subdomain floats (e.g. the constant of a scalar
    // potential of an h-phi formulation, also on a part of the overlap that
    // is cut off from the rest); the eigensolver factorizes it with the
    // options of prefix sub_ when it shares the factorization of the
    // subdomain, st_ otherwise
    _setDefaultOption(prefix + "pc_hpddm_levels_1_sub_mat_mumps_icntl_24", "1");
    _setDefaultOption(prefix + "pc_hpddm_levels_1_st_mat_mumps_icntl_24", "1");
#endif
    // -getdp_coarse_constant: a coarse space of one constant per subdomain
    // (Nicolaides) instead of GenEO, given to PCHPDDM as the deflation
    // vector of its subdomain (PCHPDDM weights it by the partition of unity)
    PetscBool constant = PETSC_FALSE;
    _try(PetscOptionsGetBool(NULL, NULL, "-getdp_coarse_constant", &constant,
                             NULL));
    if(constant) {
      // (a rank that owns no row would have a zero vector, its subdomain
      // being weighted by the partition of unity)
      int owns = (hi > lo);
      MPI_Allreduce(MPI_IN_PLACE, &owns, 1, MPI_INT, MPI_MIN,
                    PetscObjectComm((PetscObject)pc));
      if(!owns) {
        if(!Message::GetCommRank())
          Message::Warning("No coarse space of one constant per subdomain: "
                           "a rank owns no unknown");
        constant = PETSC_FALSE;
      }
    }
    if(constant) {
      PetscInt nr;
      _try(ISGetLocalSize(is, &nr));
      Mat U;
      _try(MatCreateSeqDense(PETSC_COMM_SELF, nr, 1, NULL, &U));
      PetscScalar *u;
      _try(MatDenseGetArrayWrite(U, &u));
      for(PetscInt i = 0; i < nr; i++) u[i] = 1.;
      _try(MatDenseRestoreArrayWrite(U, &u));
      _try(MatAssemblyBegin(U, MAT_FINAL_ASSEMBLY));
      _try(MatAssemblyEnd(U, MAT_FINAL_ASSEMBLY));
      Message::Info("Coarse space of PCHPDDM: one constant per subdomain");
      _try(PCHPDDMSetDeflationMat(pc, is, U));
      _try(MatDestroy(&U));
      // (PCHPDDM counts its levels when it reads its options, which it did
      // before it had the deflation matrix)
      _try(PCSetFromOptions(pc));
    }
    else if(local) {
      // the GenEO eigenproblems N v = lambda B v: N is the Neumann matrix of
      // the system, or the local matrix of the block with the role Neumann
      // (SetSolverMatrix), and B is the local matrix of the block with the
      // role GenEO, if any (by default PCHPDDM takes the restriction of the
      // system matrix to the rows and columns that the rank owns)
      _SubdomainMatrix &s = m->second;
      Message::Info("Local %s matrices of the subdomains for PCHPDDM%s%s",
                    s.Neumann ? "auxiliary" : "Neumann",
                    s.GenEO ? ", with the right-hand side of GenEO" : "",
                    s.ORAS ? ", with transmission conditions (ORAS)" : "");
      _try(PCHPDDMSetAuxiliaryMat(pc, s.is, s.Neumann ? s.Neumann : s.N, NULL,
                                  NULL));
      _try(PCHPDDMHasNeumannMat(pc, s.Neumann ? PETSC_FALSE : PETSC_TRUE));
      // the eigensolver uses the factorization of the subdomain matrix of the
      // first level if it is the Neumann matrix of the eigenproblems (not with
      // transmission conditions or a block with the role Neumann), unless
      // -pc_hpddm_levels_1_st_share_sub_ksp is given (the option is already
      // read: PCHPDDMSetSTShareSubKSP sets it)
      PetscBool given = PETSC_FALSE;
      _try(PetscOptionsHasName(
        NULL, NULL, (prefix + "pc_hpddm_levels_1_st_share_sub_ksp").c_str(),
        &given));
      if(!given && !s.Neumann && !s.ORAS)
        _try(PCHPDDMSetSTShareSubKSP(pc, PETSC_TRUE));
      if(s.GenEO) _try(PCHPDDMSetRHSMat(pc, s.GenEO));
      if(m->second.ORAS) _setORAS(D, pc, m->second.ORAS);
      *generation = m->second.generation;
    }
    else
      _try(PCHPDDMSetAuxiliaryMat(pc, is, NULL, NULL, NULL));
  }
#else
  else {
    if(!Message::GetCommRank())
      Message::Warning("No subdomains from the mesh overlap for PCHPDDM: it "
                       "needs PETSc 3.25 or newer");
    _try(ISDestroy(&is));
    return;
  }
#endif
  // (kept with the preconditioner, which marks it as done)
  _try(PetscObjectCompose((PetscObject)pc, "getdp_mesh_overlap",
                          (PetscObject)is));
  _try(ISDestroy(&is));
}

#endif
