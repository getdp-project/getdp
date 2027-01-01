// GetDP - Copyright (C) 1997-2027 P. Dular and C. Geuzaine, University of Liège
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.
//
// Contributor(s):
//   David Colignon
//   Ruth Sabariego
//   José Geraldo A. Brito Neto

#include <math.h>
#include <cmath>
#include <complex>
#include <climits>
#include <limits>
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

#if defined(HAVE_SLEPC)
#include <slepc.h>
#endif

// The problem, which this interface knows on purpose:
// - DofData.h (and through it ProData.h): a matrix or a vector keeps its
//   system (see LinAlg.h), which gives the distribution of its rows over the
//   ranks, the dummy Dofs, the non-local equations and the ghosts of the
//   vectors; the solves report to Current (KSP iterations, convergence) and
//   read Run (adaptive time loop, LinearSolverTolerance); the fields of
//   fieldsplit are the types of the Dofs, named by the coefficients of the
//   function spaces (Problem_S);
// - GeoData.h: AMS needs the mesh edges of the edge unknowns, their nodes,
//   the periodic copies of the nodes and the coordinates of the nodes
//   (_getAMSPeriodicNodes, _getAMSEdges, _numberAMSNodes, _setupAMS);
// - ExtendedGroup.h: the tree of -getdp_ams_tree_group (_getTreeEdges);
// - BF.h: -getdp_solver auto chooses the preconditioners from the basis
//   functions of the unknowns (_kindOfDofType).
#include "DofData.h"
#include "GeoData.h"
#include "ExtendedGroup.h"
#include "BF.h"

#if defined(HAVE_PETSC)

// Options for PETSc can be provided on the command line, or in the file
// ~/.petscrc.
//
// By default we use a direct solver (MUMPS, UMFPACK or the PETSc LU).
//
// All these options can be changed at runtime. For example you could
// use
//
//   -pc_type ilu
//   -pc_factor_levels 0
//   -ksp_type gmres
//   -ksp_rtol 1.e-6
//   -ksp_gmres_restart 500
//   -ksp_monitor
//
// for GMRES with ILU(0), with a restart of 500 and a stopping
// criterion of 1e-6.

static MPI_Comm MyComm = PETSC_COMM_SELF;

void _try(int ierr)
{
  CHKERRCONTINUE(ierr);
  if(PetscUnlikely(ierr)) {
    const char *text;
    PetscErrorMessage(ierr, &text, 0);
    // TimeLoopAdaptive tries again with a smaller time step (it checks
    // Message::GetLastPETScError())
    if(Run.InTimeLoopAdaptive)
      Message::Warning("PETSc error: %s", text);
    else
      Message::Error("PETSc error: %s", text);
    Message::SetLastPETScError(ierr);
  }
}

static int SolverInitialized = 0;

void LinAlg_InitializeSolver(int *argc, char ***argv)
{
  if(SolverInitialized) return;
  SolverInitialized = 1;

  // This function detects if MPI is initialized
  PetscInitialize(argc, argv, NULL, NULL);
  PetscPopSignalHandler();
  MyComm = PETSC_COMM_WORLD;
#if defined(HAVE_SLEPC)
  SlepcInitialize(argc, argv, NULL, NULL);
#endif

  // get additional petsc options from specified file (useful e.g. on
  // Windows where we don't know where to search for ~/.petscrc)
  for(int i = 0; i < *argc - 1; i++) {
    if(!strcmp((*argv)[i], "-solver")) {
      _try(PetscOptionsInsertFile(MyComm, NULL, (*argv)[i + 1], PETSC_TRUE));
      // (read here: not an option that PETSc would report as unused)
      _try(PetscOptionsClearValue(NULL, "-solver"));
    }
  }

  // PCHPDDM loads the HPDDM library of SLEPc from the directory of
  // -hpddm_dir, by default that of the SLEPc library GetDP was built with
  PetscBool dir = PETSC_FALSE;
  PetscOptionsHasName(NULL, NULL, "-hpddm_dir", &dir);
  if(!dir && strlen(GETDP_SLEPC_LIB_DIR)) {
    for(const char *ext : {".dylib", ".so"}) {
      std::string lib =
        std::string(GETDP_SLEPC_LIB_DIR) + "/libhpddm_petsc" + ext;
      if(FILE *fp = fopen(lib.c_str(), "rb")) {
        fclose(fp);
        PetscOptionsSetValue(NULL, "-hpddm_dir", GETDP_SLEPC_LIB_DIR);
        // (looked up once, so that it is not reported as an unused option when
        // PCHPDDM is not used)
        PetscOptionsHasName(NULL, NULL, "-hpddm_dir", &dir);
        break;
      }
    }
  }

  // The subdomains of PCASM and PCHPDDM can be the mesh partitions extended
  // by their overlap (see _setMeshOverlapSubdomains). The overlap is read with
  // the mesh, and its elements are treated by the pre-processing: the option
  // must be known before, i.e. given here (not by SetSolverOptions).
  PetscBool overlap = PETSC_FALSE;
  PetscOptionsGetBool(NULL, NULL, "-getdp_mesh_overlap", &overlap, NULL);
  Opt.MeshOverlap = overlap;
  // The substructured solver has the same subdomains: the partitions, or with
  // -getdp_mesh_overlap the partitions and their overlap, which is then part of
  // the transmission operator.
  PetscBool substructured = PETSC_FALSE;
  PetscOptionsGetBool(NULL, NULL, "-getdp_substructured", &substructured, NULL);
  Opt.Substructured = substructured;
  Opt.MeshSubdomains = overlap || substructured;
}

static void _clearGhosts();

void LinAlg_FinalizeSolver()
{
  if(SolverInitialized) {
    _clearGhosts();
    _clearSubstructured();
    _clearSubdomainMatrices();
#if defined(HAVE_SLEPC)
    SlepcFinalize();
#endif
    PetscFinalize();
    SolverInitialized = 0;
  }
}

void LinAlg_SetCommSelf()
{
  Message::Info("Set communicator to SELF");
  MyComm = PETSC_COMM_SELF;
  Message::SetIsCommWorld(0);
}

void LinAlg_SetCommWorld()
{
  Message::Info("Set communicator to WORLD");
  MyComm = PETSC_COMM_WORLD;
  Message::SetIsCommWorld(1);
}

// What a solver keeps from one solve to the next, beside its PETSc objects
struct gSolverState {
  // for each linear solver
  struct {
    // the convergence rate of the solve after the last setup of its
    // preconditioner (see _reuseFactor), 0 if it is set up for the next solve
    double reuseRate = 0.;
    // the generation of the local matrices of the subdomains that its
    // preconditioner uses (-1: none, see _subdomainMatrixChanged)
    int subdomainMatrix = -1;
    // whether its relative tolerance was changed by LinearSolverTolerance, and
    // the one it had before, put back after the loop
    bool rtolChanged = false;
    double rtol = 0.;
  } ksp[10];
  // the last tolerance of the inexact Newton method (see
  // _setLinearSolverTolerance)
  int loop = 0;
  double norm = 0., eta = 0.;
};

void LinAlg_CreateSolver(gSolver *Solver, const char *SolverDataFileName)
{
  for(int i = 0; i < 10; i++) {
    Solver->ksp[i] = NULL;
    Solver->snes[i] = NULL;
  }
  Solver->state = new gSolverState;
}

// Destroys the linear solver i of a solver: the next solve creates it again
static void _destroyKSP(gSolver *Solver, int i)
{
  _try(KSPDestroy(&Solver->ksp[i]));
  Solver->ksp[i] = NULL;
  Solver->state->ksp[i].subdomainMatrix = -1;
  Solver->state->ksp[i].rtolChanged = false;
}

// whether each rank works on its own: on a single rank, or after SetCommSelf
bool _isSequential()
{
  return Message::GetCommSize() == 1 || MyComm == PETSC_COMM_SELF;
}

// whether the unknowns of the system D are numbered by partition, with one
// partition per rank
static bool _usePartitions(const struct DofData *D)
{
  if(_isSequential()) return false;

  if((int)D->PartitionSplit.size() == Message::GetCommSize() + 1)
    return true; // local equations only

  if((int)D->PartitionSplit.size() == Message::GetCommSize() + 2)
    return true; // local equations + non-partitioned/global equations

  return false; // partitioning does not match the number of ranks
}

// The unknowns are numbered in 64 bits in GetDP, and with PetscInt in PETSc:
// in 32 bits unless PETSc is configured with --with-64-bit-indices
static void _checkSize(long long n)
{
  if(n > (long long)std::numeric_limits<PetscInt>::max())
    Message::Fatal("%lld unknowns: beyond %lld PETSc must be configured with "
                   "--with-64-bit-indices",
                   n, (long long)std::numeric_limits<PetscInt>::max());
}

// the number of entries owned by this rank in a vector of n entries (or the
// number of its rows in a matrix of n rows) of the system D
static PetscInt _getLocalSize(const struct DofData *D, PetscInt n)
{
  PetscInt s = PETSC_DECIDE;

  if(_usePartitions(D)) {
    const std::vector<long long> &split = D->PartitionSplit;
    if(split.back() != n) {
      // the partition split of the system describes a different number of
      // DoFs than the object being created; using its local sizes would
      // silently produce an inconsistent parallel layout (PETSc only checks
      // that the local sizes sum to the global size in debug builds)
      Message::Warning("Partition split total %lld of the system does not "
                       "match requested global size %lld - using default "
                       "layout",
                       split.back(), (long long)n);
      return s;
    }
    int r = Message::GetCommRank();
    if(r == Message::GetCommSize() - 1) {
      // add any non-partitioned/global equations in the last partition
      s = (PetscInt)(split.back() - split[r]);
    }
    else {
      s = (PetscInt)(split[r + 1] - split[r]);
    }
    Message::Debug("localsize = %lld", (long long)s);
  }
  return s;
}

// whether row i of a vector or of a matrix is owned by this rank
static bool _isInLocalRange(gVector *V, long long i)
{
  if(Message::GetCommSize() == 1) return true;
  long long imin, imax;
  LinAlg_GetLocalVectorRange(V, &imin, &imax);
  return (i >= imin && i < imax);
}

static bool _isInLocalRange(gMatrix *M, long long i)
{
  if(Message::GetCommSize() == 1) return true;
  long long imin, imax;
  LinAlg_GetLocalMatrixRange(M, &imin, &imax);
  return (i >= imin && i < imax);
}

// In parallel the element loop adds all the entries of the elements of the
// rank, whoever owns their row (see Dof_IsPartitionOfThisRank); the other terms
// (e.g. global terms), which every rank computes, only add the entries of the
// rows the rank owns
template <class T> static bool _addsRow(T *MV, long long i)
{ return Run.AddAllRows || _isInLocalRange(MV, i); }

// The matrices are assembled in a storage of our own (see SparseRows.h), and
// given to PETSc when they are assembled (LinAlg_AssembleMatrix). The element
// loop adds the elementary matrices row by row (or entry by entry for the
// terms that cannot be added as a whole): giving them to PETSc (MatSetValues)
// costs a search in the PETSc row for each entry, and PETSc needs the number
// of nonzeros of each row before the first entry is added, not to reallocate
// the matrix again and again. With the
// storage the nonzero pattern is built on the fly by each assembly, the PETSc
// matrix is preallocated exactly, and its rows are set in one call each.
//
// The rows of the non-local equations (global quantities, e.g. circuit
// unknowns coupled to all the edges of a conductor) can have millions of
// entries, which the element loop adds a few at a time in mesh order. Inserted
// directly, each new column shifts the rest of the row in the storage, so
// filling such a row costs its length squared. Their contributions are thus
// accumulated apart, sorted by column, and added to the storage when the
// matrix is assembled.
//
// In parallel the rows of the storage that belong to another rank and the
// non-local rows are first sent to their owner.
// (_Storage: see LinAlg_PETSC.h)

struct _Assembly {
  _Storage rows;
  std::unordered_map<PetscInt, std::map<PetscInt, PetscScalar> > nonLocalRows;
  bool isNew = false; // the PETSc matrix was just created: preallocate it
  // the matrix that this one replaces, while the rows are added in its array
  // (see _addInPrevious): its pattern (ia, ja) and its array
  Mat previous = NULL;
  const PetscInt *ia = nullptr, *ja = nullptr;
  PetscScalar *array = nullptr;
};

static std::map<Mat, _Assembly> _assembly;
static Mat _lastMat = NULL;
static _Assembly *_lastAssembly = nullptr;

static _Assembly &_getAssembly(Mat M)
{
  if(M == _lastMat) return *_lastAssembly;
  auto it = _assembly.find(M);
  if(it == _assembly.end()) {
    PetscInt first, last;
    _try(MatGetOwnershipRange(M, &first, &last));
    it = _assembly.insert(std::make_pair(M, _Assembly())).first;
    it->second.rows = _Storage(first, last);
  }
  _lastMat = M;
  _lastAssembly = &it->second;
  return it->second;
}

// When a system is generated again (nonlinear iterations, time steps) its
// matrix is created anew, so that it only holds the entries of the new
// assembly; but most of the time the new matrix has the nonzero pattern of the
// previous one. The previous matrix (an assembled sequential AIJ matrix) is
// then kept (LinAlg_RecreateMatrix), its values are set to zero, and the rows
// that the element loop adds are added directly in its array, at the
// positions of their columns in its rows: this avoids the storage, its
// preallocation and the copy to PETSc. When the new matrix is assembled, the
// previous one replaces it. As soon as a row has a column that the previous
// matrix does not have, what was added in its array goes to the storage, the
// previous matrix is destroyed, and the assembly goes on as usual. (Until
// then, the entries of the previous matrix that the new assembly no longer
// has are kept, with zero values.)
static void _openPrevious(_Assembly &A)
{
  PetscInt n;
  PetscBool done;
  _try(MatZeroEntries(A.previous));
  _try(MatGetRowIJ(A.previous, 0, PETSC_FALSE, PETSC_FALSE, &n, &A.ia, &A.ja,
                   &done));
  _try(MatSeqAIJGetArray(A.previous, &A.array));
}

static void _closePrevious(_Assembly &A)
{
  PetscInt n;
  PetscBool done;
  _try(MatRestoreRowIJ(A.previous, 0, PETSC_FALSE, PETSC_FALSE, &n, &A.ia,
                       &A.ja, &done));
  _try(MatSeqAIJRestoreArray(A.previous, &A.array));
  A.ia = A.ja = nullptr;
  A.array = nullptr;
}

// gives up the previous matrix: the nonzero values added in its array go to
// the storage
static void _leavePrevious(_Assembly &A)
{
  std::vector<PetscInt> cols;
  std::vector<PetscScalar> vals;
  for(PetscInt i = A.rows.first(); i < A.rows.last(); i++) {
    cols.clear();
    vals.clear();
    for(PetscInt k = A.ia[i]; k < A.ia[i + 1]; k++) {
      if(A.array[k] == 0.) continue;
      cols.push_back(A.ja[k]);
      vals.push_back(A.array[k]);
    }
    if(!cols.empty())
      A.rows.row(i).addSorted(cols.size(), cols.data(), vals.data());
  }
  _closePrevious(A);
  _try(MatDestroy(&A.previous));
}

// adds the row i (columns sorted) in the array of the previous matrix; returns
// false, giving up the previous matrix, if a column is not in its row
static bool _addInPrevious(_Assembly &A, PetscInt i, int n,
                           const PetscInt *cols, const PetscScalar *vals)
{
  static std::vector<PetscInt> pos;
  pos.resize(n);
  const PetscInt *p = A.ja + A.ia[i], *e = A.ja + A.ia[i + 1];
  for(int k = 0; k < n; k++) {
    while(p < e && *p < cols[k]) p++;
    if(p == e || *p != cols[k]) {
      _leavePrevious(A);
      return false;
    }
    pos[k] = p - A.ja;
  }
  for(int k = 0; k < n; k++) A.array[pos[k]] += vals[k];
  return true;
}

static void _dropAssembly(Mat M)
{
  auto it = _assembly.find(M);
  if(it != _assembly.end() && it->second.previous) {
    _closePrevious(it->second);
    _try(MatDestroy(&it->second.previous));
  }
  _assembly.erase(M);
  _lastMat = NULL;
}

_SubdomainAssembly _sub;

static _Storage &_subdomainStorage()
{
  if(_sub.transmission) {
    auto it = _sub.interfaces.find(_sub.neighbor);
    if(it == _sub.interfaces.end())
      it = _sub.interfaces
             .emplace(_sub.neighbor, _Storage(0, (PetscInt)_sub.rows.size()))
             .first;
    return it->second;
  }
  return _sub.block ? *_sub.block : _sub.local;
}

// the position of the global equation i in the subdomain (-1 if not in it)
static PetscInt _subdomainIndex(PetscInt i)
{
  auto it = std::lower_bound(_sub.rows.begin(), _sub.rows.end(), i);
  return (it == _sub.rows.end() || *it != i) ? -1 : it - _sub.rows.begin();
}

static bool _isSubdomainSource(gMatrix *M)
{
  return _sub.A && (M == _sub.A || M == _sub.Jac);
}

// adds the entry (i, j) of M to the local matrix if M is one of its sources;
// returns false if the entry must not be added to M itself
static bool _addInSubdomain(gMatrix *M, PetscInt i, PetscInt j, PetscScalar v)
{
  if(!_sub.A) return true;
  if(_isSubdomainSource(M)) {
    PetscInt li = _subdomainIndex(i), lj = _subdomainIndex(j);
    if(li >= 0 && lj >= 0) _subdomainStorage().add(li, lj, v);
  }
  return !_sub.only && !_sub.apart;
}

static void _addInMatrix(gMatrix *M, PetscInt i, PetscInt j, PetscScalar v)
{
  if(!_addInSubdomain(M, i, j, v)) return;
  if(!M->D->NonLocalEquations.empty() && Dof_IsNonLocalEquation(M->D, i))
    _getAssembly(M->M).nonLocalRows[i][j] += v;
  else
    _getAssembly(M->M).rows.add(i, j, v);
}

void _setRow(Mat M, PetscInt i, _Storage::Row &r)
{
  const std::vector<PetscInt> &cols = r.cols();
  if(cols.empty()) return;
  _try(MatSetValues(M, 1, &i, (PetscInt)cols.size(), cols.data(),
                    r.vals().data(), ADD_VALUES));
}

// Collective: sends the entries of the rows owned by other ranks (the rows of
// the storage that belong to other ranks and the non-local rows) to their
// owners, and adds the non-local rows owned by this rank to the storage. The
// non-local rows are gathered on their owner before they are added, sorted by
// column, since adding the pieces of such a row one after the other would
// shift the rest of the row for each new column.
static void _gatherRows(Mat M)
{
  MPI_Comm comm = PetscObjectComm((PetscObject)M);
  int size, rank;
  MPI_Comm_size(comm, &size);
  MPI_Comm_rank(comm, &rank);
  _Storage &S = _getAssembly(M).rows;
  auto &rows = _getAssembly(M).nonLocalRows;
  // a matrix on several ranks has the communicator of all the ranks, on which
  // Message::Exchange communicates
  if(size > 1) {
    const PetscInt *ranges;
    _try(MatGetOwnershipRanges(M, &ranges));
    // for each rank, the row and the column of each entry, and its value
    std::vector<std::vector<PetscInt> > idx(size), ridx;
    std::vector<std::vector<PetscScalar> > val(size), rval;
    for(auto it = rows.begin(); it != rows.end();) {
      int owner = _ownerOf(ranges, size, it->first);
      if(owner == rank) {
        ++it;
        continue;
      }
      for(auto &e : it->second) {
        idx[owner].push_back(it->first);
        idx[owner].push_back(e.first);
        val[owner].push_back(e.second);
      }
      it = rows.erase(it);
    }
    for(auto &row : S.others()) {
      int owner = _ownerOf(ranges, size, row.first);
      const std::vector<PetscInt> &cols = row.second.cols();
      const std::vector<PetscScalar> &vals = row.second.vals();
      for(std::size_t k = 0; k < cols.size(); k++) {
        idx[owner].push_back(row.first);
        idx[owner].push_back(cols[k]);
        val[owner].push_back(vals[k]);
      }
    }
    S.others().clear();
    Message::Exchange(idx, ridx);
    Message::Exchange(val, rval);
    for(int r = 0; r < size; r++)
      for(std::size_t k = 0; k < rval[r].size(); k++)
        rows[ridx[r][2 * k]][ridx[r][2 * k + 1]] += rval[r][k];
  }
  for(auto &row : rows)
    for(auto &e : row.second) S.add(row.first, e.first, e.second);
  std::unordered_map<PetscInt, std::map<PetscInt, PetscScalar> >().swap(rows);
}

// Preallocates a PETSc matrix that was just created for the rows of the storage
static void _preallocate(Mat M, _Storage &S)
{
  PetscMPIInt size;
  MPI_Comm_size(PetscObjectComm((PetscObject)M), &size);
  PetscInt nr, nc, cfirst, clast;
  _try(MatGetSize(M, &nr, &nc));
  _try(MatGetOwnershipRangeColumn(M, &cfirst, &clast));
  std::vector<PetscInt> dnnz(S.last() - S.first() + 1), onnz(dnnz.size());
  for(PetscInt i = S.first(); i < S.last(); i++) {
    // PETSc (I)LU does not like matrices with empty diagonals
    if(size == 1 && i < nc) S.add(i, i, 0.);
    for(PetscInt j : S.row(i).cols()) {
      if(j >= cfirst && j < clast)
        dnnz[i - S.first()]++;
      else
        onnz[i - S.first()]++;
    }
  }
  _try(MatXAIJSetPreallocation(M, 1, dnnz.data(), onnz.data(), NULL,
                               NULL));
  // the pattern of the matrix can still change, e.g. if a matrix is added to it
  _try(MatSetOption(M, MAT_NEW_NONZERO_ALLOCATION_ERR, PETSC_FALSE));
}

// The end of an assembly in the previous matrix: the rows of the storage
// (the entries that were added one by one) are added in its array too, and it
// replaces the new, empty matrix; returns false if one of them has a column
// that the previous matrix does not have, which gives it up.
static bool _assembledInPrevious(gMatrix *G)
{
  _Assembly &A = _getAssembly(G->M);
  _Storage &S = A.rows;
  for(PetscInt i = S.first(); i < S.last(); i++) {
    _Storage::Row &r = S.row(i);
    if(r.cols().empty()) continue;
    if(!_addInPrevious(A, i, (int)r.cols().size(), r.cols().data(),
                       r.vals().data()))
      return false;
    // (the row is in the array: it must not be added again if the previous
    // matrix is given up for one of the next rows)
    r.clear();
  }
  _closePrevious(A);
  Mat P = A.previous;
  Mat fresh = G->M;
  _Assembly moved = std::move(A);
  moved.previous = NULL;
  moved.isNew = false;
  moved.rows.clear();
  _assembly.erase(fresh);
  _lastMat = NULL;
  _try(MatDestroy(&fresh));
  G->M = P;
  _assembly[P] = std::move(moved);
  return true;
}

// Gives the entries added to the storage of M since the last hand-over to the
// PETSc matrix (collective).
static void _handOver(gMatrix *G)
{
  _gatherRows(G->M);
  if(_getAssembly(G->M).previous && _assembledInPrevious(G)) return;
  Mat M = G->M;
  _Assembly &A = _getAssembly(M);
  if(A.isNew) _preallocate(M, A.rows);
  A.isNew = false;
  for(PetscInt i = A.rows.first(); i < A.rows.last(); i++)
    _setRow(M, i, A.rows.row(i));
  A.rows.clear();
}

// The element loop also adds the entries of the right-hand side one at a time,
// several times for most of them. Between LinAlg_StartElementCache() and
// LinAlg_FlushElementCache(), i.e. while the terms of one element are
// assembled, they are summed here by vector and added with one call per vector
// by the flush. Outside these calls they are added directly.
static bool _elementCache = false;

// beyond this size a vector buffer is no longer searched for an existing entry
// (duplicates are summed by PETSc)
static const std::size_t _maxSearch = 128;

struct _VecBuf {
  Vec V = NULL;
  std::size_t last = 0;
  std::vector<PetscInt> rows;
  std::vector<PetscScalar> vals;
};

static std::vector<_VecBuf> _vecBufs;

static void _flushVecBufs()
{
  for(auto &b : _vecBufs) {
    if(!b.rows.empty())
      _try(VecSetValues(b.V, (PetscInt)b.rows.size(), b.rows.data(),
                        b.vals.data(), ADD_VALUES));
    b.rows.clear();
    b.vals.clear();
    b.last = 0;
  }
}

// forget the entries accumulated for vector V (if V is destroyed or zeroed)
static void _dropVecBuf(Vec V)
{
  for(std::size_t k = 0; k < _vecBufs.size(); k++) {
    if(_vecBufs[k].V == V) {
      _vecBufs.erase(_vecBufs.begin() + k);
      return;
    }
  }
}

static void _addInVector(Vec V, PetscInt i, PetscScalar v)
{
  if(_sub.only || _sub.apart) return; // (see _sub)
  if(!_elementCache) {
    _try(VecSetValues(V, 1, &i, &v, ADD_VALUES));
    return;
  }
  static std::size_t lastBuf = 0;
  if(lastBuf >= _vecBufs.size() || _vecBufs[lastBuf].V != V) {
    for(lastBuf = 0; lastBuf < _vecBufs.size(); lastBuf++)
      if(_vecBufs[lastBuf].V == V) break;
    if(lastBuf == _vecBufs.size()) {
      _vecBufs.emplace_back();
      _vecBufs.back().V = V;
    }
  }
  _VecBuf &b = _vecBufs[lastBuf];
  std::size_t n = b.rows.size(), k = b.last;
  if(k < n && b.rows[k] == i) {
    b.vals[k] += v;
    return;
  }
  if(++k < n && b.rows[k] == i) {
    b.vals[k] += v;
    b.last = k;
    return;
  }
  if(n <= _maxSearch) {
    for(k = 0; k < n; k++) {
      if(b.rows[k] == i) {
        b.vals[k] += v;
        b.last = k;
        return;
      }
    }
  }
  b.rows.push_back(i);
  b.vals.push_back(v);
  b.last = n;
}

// The element loop also reads the solution vectors one entry at a time: while
// the element cache is active the arrays of the vectors that are read stay
// open, instead of being requested and released for each entry
static std::vector<std::pair<Vec, const PetscScalar *> > _readArrays;

static const PetscScalar *_readArray(Vec V)
{
  const PetscScalar *a;
  if(_elementCache) {
    for(auto &r : _readArrays)
      if(r.first == V) return r.second;
    _try(VecGetArrayRead(V, &a));
    _readArrays.push_back(std::make_pair(V, a));
    return a;
  }
  _try(VecGetArrayRead(V, &a));
  return a;
}

static void _doneArray(Vec V, const PetscScalar *a)
{
  if(!_elementCache) _try(VecRestoreArrayRead(V, &a));
}

static void _closeReadArrays()
{
  for(auto &r : _readArrays) _try(VecRestoreArrayRead(r.first, &r.second));
  _readArrays.clear();
}

void LinAlg_StartElementCache() { _elementCache = true; }

void LinAlg_FlushElementCache()
{
  _flushVecBufs();
  _closeReadArrays();
  _elementCache = false;
}

// A distributed vector is read one entry at a time, by the number of an
// unknown, by the ranks that have this unknown among their Dofs. A rank owns a
// range of entries, stored in V; the entries of the other ranks that it reads,
// its "ghosts", are copied in the sequential vector Vseq. The ghosts of a rank
// are the unknowns of its Dofs that it does not own: all the others if it has
// all the Dofs (the first rank when it evaluates Prints alone, all the ranks
// with -all-dofs), otherwise those on the boundary of its part of the mesh.
struct gGhosts {
  PetscInt lo, hi; // range of entries owned by the rank
  bool all; // all the other entries are ghosts, in increasing order
  std::vector<PetscInt> num; // otherwise their sorted numbers
  VecScatter scatter; // copies the ghosts from V to Vseq
  // number of vectors that use it (plus one if it is the current one)
  int users;
  std::vector<PetscInt> key; // what it was built for (see _getGhosts)
};

// the ghosts of the vectors of each system, by DofData Id (a DofData can be
// copied, and a new one allocated where a freed one was)
static std::map<int, gGhosts *> _ghosts;

static void _releaseGhosts(gGhosts *g)
{
  if(--g->users) return;
  if(g->scatter) _try(VecScatterDestroy(&g->scatter));
  delete g;
}

static void _clearGhosts()
{
  for(auto &g : _ghosts) _releaseGhosts(g.second);
  _ghosts.clear();
}

// Returns the ghosts of a vector V of the system D. They are computed again
// when the Dofs of a rank have changed, by all the ranks, as they share the
// scatter.
static gGhosts *_getGhosts(struct DofData *D, Vec V)
{
  PetscInt n, lo, hi;
  _try(VecGetSize(V, &n));
  _try(VecGetOwnershipRange(V, &lo, &hi));
  List_T *dofs = D->DofList;
  if(!dofs && D->DofTree) dofs = Tree2List(D->DofTree);
  std::vector<PetscInt> key = {n, lo, hi, (PetscInt)List_Nbr(dofs)};
  auto it = _ghosts.find(D->Id);
  int same = (it != _ghosts.end() && it->second->key == key), all = same;
  MPI_Allreduce(&same, &all, 1, MPI_INT, MPI_MIN, PetscObjectComm((PetscObject)V));
  if(!all) {
    if(it != _ghosts.end()) _releaseGhosts(it->second);
    gGhosts *g = new gGhosts;
    g->lo = lo;
    g->hi = hi;
    g->scatter = NULL;
    g->users = 1;
    g->key = key;
    // a vector that is not indexed by the unknowns of the system has them all
    g->all = (D->NbrDof != n || !dofs);
    for(int i = 0; !g->all && i < List_Nbr(dofs); i++) {
      struct Dof *d = (struct Dof *)List_Pointer(dofs, i);
      if(d->Type != DOF_UNKNOWN && d->Type != DOF_UNKNOWN_INIT &&
         d->Type != DOF_FIXEDWITHASSOCIATE &&
         d->Type != DOF_FIXEDWITHASSOCIATE_SOLVE)
        continue;
      PetscInt num = d->Case.Unknown.NumDof - 1;
      if(num >= 0 && num < n && (num < lo || num >= hi)) g->num.push_back(num);
    }
    std::sort(g->num.begin(), g->num.end());
    g->num.erase(std::unique(g->num.begin(), g->num.end()), g->num.end());
    if((PetscInt)g->num.size() == n - (hi - lo)) g->all = true;
    if(g->all) g->num.clear();
    Message::Debug("Vectors of %lld entries: %lld owned and %lld from other "
                   "ranks",
                   (long long)n, (long long)(hi - lo),
                   (long long)(g->all ? n - (hi - lo) : g->num.size()));
    _ghosts[D->Id] = g;
  }
  if(dofs != D->DofList) List_Delete(dofs);
  gGhosts *g = _ghosts[D->Id];
  g->users++;
  return g;
}

static PetscInt _getNumGhosts(Vec V, const gGhosts *g)
{
  if(!g->all) return g->num.size();
  PetscInt n;
  _try(VecGetSize(V, &n));
  return n - (g->hi - g->lo);
}

// the vectors with ghosts, identified by Vseq (see _fillseq below)
static long _seqCount = 0;
static std::map<long, gVector> _seqStale; // number -> vector

void LinAlg_CreateVector(gVector *V, struct DofData *D, long long n,
                         bool sequential)
{
  V->Vseq = NULL;
  V->G = NULL;
  V->D = D;

  _checkSize(n);
  if(sequential) {
    _try(VecCreateSeq(PETSC_COMM_SELF, (PetscInt)n, &V->V));
    return;
  }

  _try(VecCreate(MyComm, &V->V));
  _try(VecSetSizes(V->V, _getLocalSize(D, (PetscInt)n), (PetscInt)n));

  // override the default options with the ones from the option
  // database (if any)
  _try(VecSetFromOptions(V->V));

  if(!_isSequential()) {
    V->G = _getGhosts(D, V->V);
    _try(VecCreateSeq(PETSC_COMM_SELF, _getNumGhosts(V->V, V->G), &V->Vseq));
    V->num = _seqCount++;
  }
}

// Copies the ghosts of a vector from the ranks that own them.
void _fillseq(gVector *V)
{
  gGhosts *g = V->G;
  if(!g) return;
  if(!g->scatter) {
    IS is;
    if(g->all) {
      PetscInt n = _getNumGhosts(V->V, g);
      std::vector<PetscInt> num(n);
      for(PetscInt i = 0; i < n; i++) num[i] = (i < g->lo) ? i : i + g->hi - g->lo;
      _try(ISCreateGeneral(PETSC_COMM_SELF, n, num.data(), PETSC_COPY_VALUES, &is));
    }
    else
      _try(ISCreateGeneral(PETSC_COMM_SELF, g->num.size(), g->num.data(),
                           PETSC_COPY_VALUES, &is));
    _try(VecScatterCreate(V->V, is, V->Vseq, NULL, &g->scatter));
    _try(ISDestroy(&is));
  }
  _try(VecScatterBegin(g->scatter, V->V, V->Vseq, INSERT_VALUES, SCATTER_FORWARD));
  _try(VecScatterEnd(g->scatter, V->V, V->Vseq, INSERT_VALUES, SCATTER_FORWARD));
  _seqStale.erase(V->num);
}

// The ghosts of a vector are copied at once after an assembly or a solve, but
// only marked as out of date after the arithmetic operations:
// LinAlg_UpdateGhosts(), called by all ranks at the start of each
// resolution operation, then copies all the stale ones. (The copy cannot be
// done when a ghost is read, as the reading functions need not be called on
// all ranks.) gVectors are copied by value, so the vectors are identified by
// their Vseq, and updated in the order of their creation, which is the same on
// all ranks.
static bool _isStaleSeq(gVector *V) { return V->G && _seqStale.count(V->num); }

static void _setStaleSeq(gVector *V, bool stale)
{
  if(!V->G) return;
  if(stale)
    _seqStale[V->num] = *V;
  else
    _seqStale.erase(V->num);
}

void _markseq(gVector *V) { _setStaleSeq(V, true); }

void LinAlg_UpdateGhosts()
{
  std::map<long, gVector> stale = _seqStale;
  for(auto &s : stale) _fillseq(&s.second);
  _seqStale.clear();
}

// Returns the entry i of a vector, owned by the rank or one of its ghosts.
PetscScalar _getValue(gVector *V, PetscInt i)
{
  Vec VV = V->V;
  const gGhosts *g = V->G;
  if(g) {
    if(i >= g->lo && i < g->hi)
      i -= g->lo;
    else {
      VV = V->Vseq;
      if(g->all) {
        if(i >= g->hi) i -= g->hi - g->lo;
      }
      else {
        auto it = std::lower_bound(g->num.begin(), g->num.end(), i);
        if(it == g->num.end() || *it != i) {
          Message::Error("The value of unknown %lld is not available on rank "
                         "%d (use -all-dofs)",
                         (long long)i + 1, Message::GetCommRank());
          return 0.;
        }
        i = it - g->num.begin();
      }
    }
  }
  const PetscScalar *a = _readArray(VV);
  PetscScalar s = a[i];
  _doneArray(VV, a);
  return s;
}

// Gets all the entries of a vector on the first rank, where it returns true.
// All the ranks have to call it for a distributed vector.
static bool _gather(gVector *V, std::vector<PetscScalar> &all)
{
  PetscInt n, nloc;
  _try(VecGetSize(V->V, &n));
  _try(VecGetLocalSize(V->V, &nloc));
  all.resize(n);
  const PetscScalar *a;
  if(!V->G) {
    _try(VecGetArrayRead(V->V, &a));
    std::copy(a, a + n, all.begin());
    _try(VecRestoreArrayRead(V->V, &a));
    return true;
  }
  if(MyComm == PETSC_COMM_SELF) {
    // the ranks work on their own (SetCommSelf): each one has all the entries
    for(PetscInt i = 0; i < n; i++) all[i] = _getValue(V, i);
    return true;
  }
  MPI_Comm comm = PetscObjectComm((PetscObject)V->V);
  PetscMPIInt np;
  MPI_Comm_size(comm, &np);
  const PetscInt *ranges;
  _try(VecGetOwnershipRanges(V->V, &ranges));
  // (MPI counts the entries with int)
  if(n > INT_MAX) {
    Message::Error("A vector of %lld entries cannot be gathered on one rank",
                   (long long)n);
    all.clear();
    return false;
  }
  std::vector<int> counts(np), displs(np);
  for(int r = 0; r < np; r++) {
    counts[r] = (int)(ranges[r + 1] - ranges[r]);
    displs[r] = (int)ranges[r];
  }
  _try(VecGetArrayRead(V->V, &a));
  MPI_Gatherv(a, (int)nloc, MPIU_SCALAR, all.data(), counts.data(),
              displs.data(), MPIU_SCALAR, 0, comm);
  _try(VecRestoreArrayRead(V->V, &a));
  if(!Message::GetCommRank()) return true;
  all.clear();
  return false;
}

void LinAlg_GetVectorOnFirstRank(gVector *V, std::vector<gScalar> &values)
{
  std::vector<PetscScalar> all;
  values.clear();
  if(!_gather(V, all)) return;
  values.resize(all.size());
  for(std::size_t i = 0; i < all.size(); i++) values[i].s = all[i];
}

void LinAlg_CreateMatrix(gMatrix *M, struct DofData *D, long long n,
                         long long m)
{
  M->D = D;

  Message::Debug("Creating matrix with MPI_CommSize=%d and MPI_IsCommWorld=%d",
                 Message::GetCommSize(), Message::GetIsCommWorld());

  // the matrix is preallocated when it is assembled for the first time, once
  // its nonzero pattern is known (see _handOver)
  _checkSize(n);
  _checkSize(m);
  bool seq = _isSequential();
  PetscInt nloc = seq ? (PetscInt)n : _getLocalSize(D, (PetscInt)n);
  PetscInt mloc = seq ? (PetscInt)m : nloc;
  _try(MatCreate(seq ? PETSC_COMM_SELF : MyComm, &M->M));
  _try(MatSetSizes(M->M, nloc, mloc, (PetscInt)n, (PetscInt)m));
  _try(MatSetType(M->M, MATAIJ));
  _try(MatSeqAIJSetPreallocation(M->M, 0, NULL));
  _try(MatMPIAIJSetPreallocation(M->M, 0, NULL, 0, NULL));
  _try(MatSetOption(M->M, MAT_NEW_NONZERO_ALLOCATION_ERR, PETSC_FALSE));

  // override the default options with the ones from the option
  // database (if any)
  _try(MatSetFromOptions(M->M));

  _getAssembly(M->M).isNew = true;
}

// Empties the matrix for a new assembly: as LinAlg_DestroyMatrix followed by
// LinAlg_CreateMatrix, but the memory of the storage is kept, and so is the
// matrix itself if the next assembly can add its rows in it (see
// _openPrevious). The nonzero pattern of the matrix is then the previous one
// as long as the new assemblies fit in it, and that of the new assembly
// otherwise: it does not grow with each assembly.
void LinAlg_RecreateMatrix(gMatrix *M, long long n, long long m)
{
  _Storage rows = std::move(_getAssembly(M->M).rows);
  rows.clear();
  // an assembled sequential AIJ matrix of the same size is kept
  Mat previous = NULL;
  PetscBool seq = PETSC_FALSE, assembled = PETSC_FALSE;
  PetscInt pn, pm;
  _try(PetscObjectTypeCompare((PetscObject)M->M, MATSEQAIJ, &seq));
  if(seq) _try(MatAssembled(M->M, &assembled));
  _try(MatGetSize(M->M, &pn, &pm));
  if(seq && assembled && pn == n && pm == m) {
    previous = M->M;
    _dropAssembly(previous);
  }
  else
    LinAlg_DestroyMatrix(M);
  LinAlg_CreateMatrix(M, M->D, n, m);
  _Assembly &A = _getAssembly(M->M);
  if(previous) {
    A.previous = previous;
    _openPrevious(A);
  }
  _Storage &S = A.rows;
  if(rows.first() == S.first() && rows.last() == S.last()) S = std::move(rows);
}

void LinAlg_DestroySolver(gSolver *Solver)
{
  for(int i = 0; i < 10; i++) {
    if(Solver->ksp[i]) {
      _try(KSPDestroy(&Solver->ksp[i]));
      Solver->ksp[i] = NULL;
    }
    if(Solver->snes[i]) {
      _try(SNESDestroy(&Solver->snes[i]));
      Solver->snes[i] = NULL;
    }
  }
  delete Solver->state;
  Solver->state = NULL;
}

void LinAlg_DestroyVector(gVector *V)
{
  _dropVecBuf(V->V);
  if(V->G) {
    _seqStale.erase(V->num);
    _releaseGhosts(V->G);
  }
  _try(VecDestroy(&V->V));
  if(V->G) _try(VecDestroy(&V->Vseq));
}

void LinAlg_DestroyMatrix(gMatrix *M)
{
  _dropAssembly(M->M);
  _try(MatDestroy(&M->M));
}

void LinAlg_CopyVector(gVector *V1, gVector *V2)
{
  _try(VecCopy(V1->V, V2->V));
  if(!V2->G) return;
  if(V1->G != V2->G || _isStaleSeq(V1))
    _setStaleSeq(V2, true);
  else {
    _try(VecCopy(V1->Vseq, V2->Vseq));
    _setStaleSeq(V2, false);
  }
}

void LinAlg_SwapVector(gVector *V1, gVector *V2)
{
  _try(VecSwap(V1->V, V2->V));
  if(V1->G && V1->G == V2->G) {
    _try(VecSwap(V1->Vseq, V2->Vseq));
    bool stale1 = _isStaleSeq(V1), stale2 = _isStaleSeq(V2);
    _setStaleSeq(V1, stale2);
    _setStaleSeq(V2, stale1);
  }
  else {
    _markseq(V1);
    _markseq(V2);
  }
}

void LinAlg_CopyMatrix(gMatrix *M1, gMatrix *M2)
{
  LinAlg_DestroyMatrix(M2);
  _try(MatDuplicate(M1->M, MAT_COPY_VALUES, &M2->M));
}

void LinAlg_ZeroScalar(gScalar *S) { S->s = 0.; }

void LinAlg_ZeroVector(gVector *V)
{
  PetscScalar zero = 0.0;

  _dropVecBuf(V->V);
  _try(VecSet(V->V, zero));
  if(V->G) {
    _try(VecSet(V->Vseq, zero));
    _setStaleSeq(V, false);
  }
}

void LinAlg_ZeroMatrix(gMatrix *M)
{
  _Assembly &A = _getAssembly(M->M);
  A.rows.clear();
  A.nonLocalRows.clear();
  if(A.previous)
    std::fill(A.array, A.array + A.ia[A.rows.last()], PetscScalar(0.));
  _try(MatZeroEntries(M->M));
}

void LinAlg_ScanScalar(FILE *file, gScalar *S)
{
#if defined(PETSC_USE_COMPLEX)
  double a, b;
  if(fscanf(file, "%lf %lf", &a, &b) != 2)
    Message::Error("Could not scan scalar");
  S->s = a + PETSC_i * b;
#else
  if(fscanf(file, "%lf", &S->s) != 1) Message::Error("Could not scan scalar");
#endif
}

void LinAlg_ScanVector(FILE *file, gVector *V)
{
  PetscInt n, lo, hi;
  _try(VecGetSize(V->V, &n));
  _try(VecGetOwnershipRange(V->V, &lo, &hi));
  for(PetscInt i = 0; i < n; i++) {
    PetscScalar tmp;
#if defined(PETSC_USE_COMPLEX)
    double a, b;
    if(fscanf(file, "%lf %lf", &a, &b) != 2)
      Message::Error("Could not read data in vector");
    tmp = a + PETSC_i * b;
#else
    double a;
    if(fscanf(file, "%lf", &a) != 1)
      Message::Error("Could not read data in vector");
    tmp = a;
#endif
    // each rank reads the whole vector and keeps the entries that it owns
    if(i >= lo && i < hi)
      _try(VecSetValues(V->V, 1, &i, &tmp, INSERT_VALUES));
  }
  LinAlg_AssembleVector(V);
}

void LinAlg_ReadVector(FILE *file, gVector *V)
{
  // each rank reads the entries that it owns
  PetscInt n, lo, hi;
  _try(VecGetSize(V->V, &n));
  _try(VecGetOwnershipRange(V->V, &lo, &hi));
  std::vector<PetscScalar> tmp(hi - lo);
  std::vector<PetscInt> num(hi - lo);
  for(PetscInt i = lo; i < hi; i++) num[i - lo] = i;
  long start = ftell(file);
  if(fseek(file, start + (long)lo * sizeof(PetscScalar), SEEK_SET) ||
     fread(tmp.data(), sizeof(PetscScalar), hi - lo, file) !=
       (std::size_t)(hi - lo) ||
     fseek(file, start + (long)n * sizeof(PetscScalar), SEEK_SET)) {
    Message::Error("Could not read vector");
    return;
  }
  _try(VecSetValues(V->V, hi - lo, num.data(), tmp.data(), INSERT_VALUES));
  LinAlg_AssembleVector(V);
}

void LinAlg_PrintScalar(FILE *file, gScalar *S)
{
#if defined(PETSC_USE_COMPLEX)
  fprintf(file, "%.16g %.16g", real(S->s), imag(S->s));
#else
  fprintf(file, "%.16g", S->s);
#endif
}

void LinAlg_PrintVector(FILE *file, gVector *V, bool matlab,
                        const char *fileName, const char *varName)
{
  if(!matlab) {
    std::vector<PetscScalar> tmp;
    if(!_gather(V, tmp) || !file) return;
    for(std::size_t i = 0; i < tmp.size(); i++) {
#if defined(PETSC_USE_COMPLEX)
      fprintf(file, "%.16g %.16g\n", real(tmp[i]), imag(tmp[i]));
#else
      fprintf(file, "%.16g\n", tmp[i]);
#endif
    }
    fflush(file);
  }
  else {
    PetscViewer fd;
    _try(PetscViewerASCIIOpen(MyComm, fileName, &fd));
    _try(PetscViewerPushFormat(fd, PETSC_VIEWER_ASCII_MATLAB));
    _try(PetscObjectSetName((PetscObject)V->V, varName));
    _try(VecView(V->V, fd));
    _try(PetscViewerDestroy(&fd));
  }
}

void LinAlg_PrintMatrix(FILE *file, gMatrix *M, bool matlab,
                        const char *fileName, const char *varName)
{
  if(!matlab) {
    // the nonzeros of the rows that the rank owns
    PetscInt lo, hi;
    _try(MatGetOwnershipRange(M->M, &lo, &hi));
    for(PetscInt i = lo; i < hi; i++) {
      PetscInt ncols;
      const PetscInt *cols;
      const PetscScalar *vals;
      _try(MatGetRow(M->M, i, &ncols, &cols, &vals));
      for(PetscInt j = 0; j < ncols; j++) {
#if defined(PETSC_USE_COMPLEX)
        fprintf(file, "[%ld, %ld] %.16g %.16g\n", (long)i, (long)cols[j],
                real(vals[j]), imag(vals[j]));
#else
        fprintf(file, "[%ld, %ld] %.16g\n", (long)i, (long)cols[j], vals[j]);
#endif
      }
      _try(MatRestoreRow(M->M, i, &ncols, &cols, &vals));
    }
  }
  else {
    // ASCII
    PetscViewer fd;
    _try(PetscViewerASCIIOpen(MyComm, fileName, &fd));
    _try(PetscViewerPushFormat(fd, PETSC_VIEWER_ASCII_MATLAB));
    _try(PetscObjectSetName((PetscObject)M->M, varName));
    _try(MatView(M->M, fd));

    // Binary
    PetscViewer fd2;
    std::string tmp(fileName);
    _try(PetscViewerBinaryOpen(MyComm, (tmp + ".bin").c_str(), FILE_MODE_WRITE,
                               &fd2));
    _try(PetscViewerPushFormat(fd2, PETSC_VIEWER_DEFAULT));
    _try(MatView(M->M, fd2));

    _try(PetscViewerDestroy(&fd));
    _try(PetscViewerDestroy(&fd2));
  }
}

bool LinAlg_PrintOwnedEntries(gVector *V, bool binary, std::string &text)
{
  PetscInt n;
  const PetscScalar *a;
  _try(VecGetLocalSize(V->V, &n));
  _try(VecGetArrayRead(V->V, &a));
  if(binary)
    text.append((const char *)a, n * sizeof(PetscScalar));
  else {
    char str[64];
    for(PetscInt i = 0; i < n; i++) {
#if defined(PETSC_USE_COMPLEX)
      snprintf(str, sizeof(str), "%.16g %.16g\n", real(a[i]), imag(a[i]));
#else
      snprintf(str, sizeof(str), "%.16g\n", a[i]);
#endif
      text += str;
    }
  }
  _try(VecRestoreArrayRead(V->V, &a));
  return V->G != NULL && MyComm != PETSC_COMM_SELF;
}

void LinAlg_WriteVector(FILE *file, gVector *V)
{
  std::vector<PetscScalar> tmp;
  if(!_gather(V, tmp) || !file) return;
  fwrite(tmp.data(), sizeof(PetscScalar), tmp.size(), file);
  fprintf(file, "\n");
}

void LinAlg_GetVectorSize(gVector *V, long long *i)
{
  PetscInt t;
  _try(VecGetSize(V->V, &t));
  *i = t;
}

void LinAlg_GetLocalVectorRange(gVector *V, long long *low, long long *high)
{
  PetscInt tlow, thigh;
  _try(VecGetOwnershipRange(V->V, &tlow, &thigh));
  *low = tlow;
  *high = thigh;
}

void LinAlg_GetLocalMatrixRange(gMatrix *M, long long *low, long long *high)
{
  PetscInt tlow, thigh;
  _try(MatGetOwnershipRange(M->M, &tlow, &thigh));
  *low = tlow;
  *high = thigh;
}

void LinAlg_GetDoubleInScalar(double *d, gScalar *S)
{
#if defined(PETSC_USE_COMPLEX)
  *d = real(S->s);
#else
  *d = S->s;
#endif
}

void LinAlg_GetComplexInScalar(double *d1, double *d2, gScalar *S)
{
#if defined(PETSC_USE_COMPLEX)
  *d1 = real(S->s);
  *d2 = imag(S->s);
#else
  Message::Error("'LinAlg_GetComplexInScalar' not available with this Solver");
#endif
}

void LinAlg_GetScalarInVector(gScalar *S, gVector *V, long long i)
{ S->s = _getValue(V, (PetscInt)i); }

void LinAlg_GetDoubleInVector(double *d, gVector *V, long long i)
{ *d = PetscRealPart(_getValue(V, (PetscInt)i)); }

void LinAlg_GetAbsDoubleInVector(double *d, gVector *V, long long i)
{ *d = fabs(PetscRealPart(_getValue(V, (PetscInt)i))); }

void LinAlg_GetComplexInVector(double *d1, double *d2, gVector *V, long long i,
                               long long j)
{
#if defined(PETSC_USE_COMPLEX)
  PetscScalar s = _getValue(V, (PetscInt)i);
  *d1 = real(s);
  *d2 = imag(s);
#else
  *d1 = _getValue(V, (PetscInt)i);
  *d2 = _getValue(V, (PetscInt)j);
#endif
}

void LinAlg_SetScalar(gScalar *S, double *d)
{
#if defined(PETSC_USE_COMPLEX)
  S->s = d[0] + (PETSC_i * d[1]);
#else
  S->s = d[0];
#endif
}

void LinAlg_SetScalarInVector(gScalar *S, gVector *V, long long i)
{
  if(!_isInLocalRange(V, i)) return;
  PetscInt ti = (PetscInt)i;
  _try(VecSetValues(V->V, 1, &ti, &S->s, INSERT_VALUES));
}

void LinAlg_SetScalarInVectorOffProcess(gScalar *S, gVector *V, long long i)
{
  PetscInt ti = (PetscInt)i;
  _try(VecSetValues(V->V, 1, &ti, &S->s, INSERT_VALUES));
}

void LinAlg_SetDoubleInVector(double d, gVector *V, long long i)
{
  if(!_isInLocalRange(V, i)) return;
  PetscScalar tmp = d;
  PetscInt ti = (PetscInt)i;
  _try(VecSetValues(V->V, 1, &ti, &tmp, INSERT_VALUES));
}

void LinAlg_SetComplexInVector(double d1, double d2, gVector *V, long long i,
                               long long j)
{
  PetscScalar tmp;
#if defined(PETSC_USE_COMPLEX)
  if(_isInLocalRange(V, i)) {
    PetscInt ti = (PetscInt)i;
    tmp = d1 + PETSC_i * d2;
    _try(VecSetValues(V->V, 1, &ti, &tmp, INSERT_VALUES));
  }
#else
  PetscInt ti = (PetscInt)i, tj = (PetscInt)j;
  if(_isInLocalRange(V, i)) {
    tmp = d1;
    _try(VecSetValues(V->V, 1, &ti, &tmp, INSERT_VALUES));
  }
  if(_isInLocalRange(V, j)) {
    tmp = d2;
    _try(VecSetValues(V->V, 1, &tj, &tmp, INSERT_VALUES));
  }
#endif
}

void LinAlg_DummyVector(gVector *V)
{
  if(V->D->DummyDof == NULL) return;

  // (each rank zeroes the entries that it owns)
  PetscInt lo, hi;
  _try(VecGetOwnershipRange(V->V, &lo, &hi));
  PetscScalar *v;
  _try(VecGetArray(V->V, &v));
  for(PetscInt i = lo; i < hi; i++)
    if(V->D->DummyDof[i]) v[i - lo] = 0.;
  _try(VecRestoreArray(V->V, &v));
  _markseq(V);
}

void LinAlg_AddScalarInVector(gScalar *S, gVector *V, long long i)
{
  if(!_addsRow(V, i)) return;

  if(V->D->DummyDof)
    if(V->D->DummyDof[i]) return;

  PetscInt ti = (PetscInt)i;
  _addInVector(V->V, ti, S->s);
}

void LinAlg_AddDoubleInVector(double d, gVector *V, long long i)
{
  if(!_addsRow(V, i)) return;

  if(V->D->DummyDof)
    if(V->D->DummyDof[i]) return;

  PetscScalar tmp = d;
  PetscInt ti = (PetscInt)i;
  _addInVector(V->V, ti, tmp);
}

void LinAlg_AddComplexInVector(double d1, double d2, gVector *V, long long i,
                               long long j)
{
  PetscScalar tmp;
  int iok = 1, jok = 1;

  if(V->D->DummyDof) {
    if(V->D->DummyDof[i]) iok = 0;
    // (j is -1 with complex scalars)
    if(j >= 0 && V->D->DummyDof[j]) jok = 0;
  }

#if defined(PETSC_USE_COMPLEX)
  if(_addsRow(V, i) && iok && jok) {
    PetscInt ti = (PetscInt)i;
    tmp = d1 + PETSC_i * d2;
    _addInVector(V->V, ti, tmp);
  }
#else
  PetscInt ti = (PetscInt)i, tj = (PetscInt)j;
  if(_addsRow(V, i) && iok) {
    tmp = d1;
    _addInVector(V->V, ti, tmp);
  }
  if(_addsRow(V, j) && jok) {
    tmp = d2;
    _addInVector(V->V, tj, tmp);
  }
#endif
}

void LinAlg_AddDoubleInMatrix(double d, gMatrix *M, long long i, long long j)
{
  if(!_addsRow(M, i)) return;

  if(M->D->DummyDof)
    if(Dof_IsDummyCoupling(M->D->DummyDof, i, j)) return;

  _addInMatrix(M, (PetscInt)i, (PetscInt)j, d);
}

void LinAlg_AddRowInMatrix(gMatrix *M, long long i, int n,
                           const long long *cols, const double *re,
                           const double *im)
{
  if(n <= 0 || !_addsRow(M, i)) return;
  static std::vector<PetscInt> c;
  static std::vector<PetscScalar> v;
  c.resize(n);
  v.resize(n);
  for(int k = 0; k < n; k++) {
    c[k] = (PetscInt)cols[k];
#if defined(PETSC_USE_COMPLEX)
    v[k] = im ? (re[k] + PETSC_i * im[k]) : PetscScalar(re[k]);
#else
    v[k] = re[k];
#endif
  }
  int *DummyDof = M->D->DummyDof;
  if(DummyDof ||
     (!M->D->NonLocalEquations.empty() && Dof_IsNonLocalEquation(M->D, i))) {
    // one entry at a time
    for(int k = 0; k < n; k++) {
      if(DummyDof && Dof_IsDummyCoupling(DummyDof, i, cols[k])) continue;
      _addInMatrix(M, (PetscInt)i, c[k], v[k]);
    }
    return;
  }
  if(_sub.A) {
    if(_isSubdomainSource(M)) {
      // (the positions of sorted columns are sorted)
      PetscInt li = _subdomainIndex((PetscInt)i);
      static std::vector<PetscInt> lc;
      static std::vector<PetscScalar> lv;
      lc.clear();
      lv.clear();
      for(int k = 0; k < n && li >= 0; k++) {
        PetscInt lj = _subdomainIndex(c[k]);
        if(lj < 0) continue;
        lc.push_back(lj);
        lv.push_back(v[k]);
      }
      if(!lc.empty())
        _subdomainStorage().row(li).addSorted(lc.size(), lc.data(), lv.data());
    }
    if(_sub.only || _sub.apart) return;
  }
  _Assembly &A = _getAssembly(M->M);
  if(A.previous && _addInPrevious(A, (PetscInt)i, n, c.data(), v.data()))
    return;
  A.rows.row((PetscInt)i).addSorted(n, c.data(), v.data());
}

// The complex value d1 + i d2 at (i, j): in real arithmetic, the 2x2 block of
// the real and imaginary parts, on the rows i and k and the columns j and l.
// The couplings of the dummy Dofs are left out (see LinAlg_AddDoubleInMatrix).
void LinAlg_AddComplexInMatrix(double d1, double d2, gMatrix *M, long long i,
                               long long j, long long k, long long l)
{
  const int *DummyDof = M->D->DummyDof;
  auto add = [&](long long r, long long c, PetscScalar v) {
    if(DummyDof && Dof_IsDummyCoupling(DummyDof, r, c)) return;
    _addInMatrix(M, (PetscInt)r, (PetscInt)c, v);
  };
#if defined(PETSC_USE_COMPLEX)
  if(_addsRow(M, i)) add(i, j, d1 + PETSC_i * d2);
#else
  bool iok = _addsRow(M, i);
  bool kok = _addsRow(M, k);
  if(d1) {
    if(iok) add(i, j, d1);
    if(kok) add(k, l, d1);
  }
  if(d2) {
    if(iok) add(i, l, -d2);
    if(kok) add(k, j, d2);
  }
#endif
}

void LinAlg_AddVectorVector(gVector *V1, gVector *V2, gVector *V3)
{
  PetscScalar tmp = 1.0;
  if(V3 == V1) {
    _try(VecAXPY(V1->V, tmp, V2->V));
    _markseq(V1);
  }
  else if(V3 == V2) {
    _try(VecAXPY(V2->V, tmp, V1->V));
    _markseq(V2);
  }
  else
    Message::Error("Wrong arguments in 'LinAlg_AddVectorVector'");
}

void LinAlg_AddVectorProdVectorDouble(gVector *V1, gVector *V2, double d,
                                      gVector *V3)
{
  PetscScalar tmp = d;
  if(V3 == V1) {
    _try(VecAXPY(V1->V, tmp, V2->V));
    _markseq(V1);
  }
  else if(V3 == V2) {
    _try(VecAYPX(V2->V, tmp, V1->V));
    _markseq(V2);
  }
  else
    Message::Error("Wrong arguments in 'LinAlg_AddVectorProdVectorDouble'");
}

void LinAlg_AddProdVectorDoubleProdVectorDouble(double alpha, gVector *V1,
                                                double beta, gVector *V2,
                                                gVector *V3)
{
  PetscScalar alpha1 = alpha, beta1 = beta;
  // V3 = alpha V1 + beta V2, also when some of the vectors are the same
  if(V1->V == V2->V) {
    if(V3->V != V1->V) _try(VecCopy(V1->V, V3->V));
    _try(VecScale(V3->V, alpha1 + beta1));
  }
  else if(V3->V == V1->V)
    _try(VecAXPBY(V3->V, beta1, alpha1, V2->V));
  else if(V3->V == V2->V)
    _try(VecAXPBY(V3->V, alpha1, beta1, V1->V));
  else {
    // (not VecAXPBYPCZ, which keeps the NaNs of V3 if alpha is 1)
    _try(VecCopy(V1->V, V3->V));
    _try(VecAXPBY(V3->V, beta1, alpha1, V2->V));
  }
  _markseq(V3);
}

// Nonzero structure of X relative to Y (collective): SAME_NONZERO_PATTERN if X
// and Y have the same nonzeros, SUBSET_NONZERO_PATTERN if those of X are a
// subset of those of Y, DIFFERENT_NONZERO_PATTERN otherwise. Telling PETSc
// that the pattern is the same or a subset keeps the nonzero structure of Y,
// and thus allows solvers to reuse their symbolic factorization of Y.
static MatStructure _getStructure(Mat X, Mat Y)
{
  if(X == Y) return SAME_NONZERO_PATTERN;
  PetscInt mx, nx, my, ny, sx, ex, sy, ey;
  _try(MatGetSize(X, &mx, &nx));
  _try(MatGetSize(Y, &my, &ny));
  _try(MatGetOwnershipRange(X, &sx, &ex));
  _try(MatGetOwnershipRange(Y, &sy, &ey));
  int same = 1, subset = 1;
  if(mx != my || nx != ny || sx != sy || ex != ey) same = subset = 0;
  for(PetscInt r = sx; r < ex && subset; r++) {
    PetscInt ncx, ncy;
    const PetscInt *cx, *cy;
    _try(MatGetRow(X, r, &ncx, &cx, NULL));
    _try(MatGetRow(Y, r, &ncy, &cy, NULL));
    if(ncx != ncy || memcmp(cx, cy, ncx * sizeof(PetscInt))) {
      same = 0;
      // columns are sorted: X's must all appear in Y's
      PetscInt k = 0;
      for(PetscInt i = 0; i < ncx && subset; i++) {
        while(k < ncy && cy[k] < cx[i]) k++;
        if(k == ncy || cy[k] != cx[i]) subset = 0;
      }
    }
    _try(MatRestoreRow(X, r, &ncx, &cx, NULL));
    _try(MatRestoreRow(Y, r, &ncy, &cy, NULL));
  }
  int loc[2] = {same, subset}, glob[2];
  MPI_Allreduce(loc, glob, 2, MPI_INT, MPI_MIN,
                PetscObjectComm((PetscObject)Y));
  return glob[0] ? SAME_NONZERO_PATTERN :
         glob[1] ? SUBSET_NONZERO_PATTERN :
                   DIFFERENT_NONZERO_PATTERN;
}

// Copies the values of X into Y, which has the same nonzero pattern. Before
// PETSc 3.25 MatCopy leaves the data that Y caches from its values as they
// are, i.e. the inverse of the diagonal of the local blocks that SOR uses:
// a solver that keeps Y (see _getOperator) then relaxes with the diagonal of
// its first matrix. Assembling Y, which is what a change of its values calls
// for, discards them.
static void _copyValues(Mat X, Mat Y)
{
  _try(MatCopy(X, Y, SAME_NONZERO_PATTERN));
  _try(MatAssemblyBegin(Y, MAT_FINAL_ASSEMBLY));
  _try(MatAssemblyEnd(Y, MAT_FINAL_ASSEMBLY));
}

// Y = a X + Y, or Y = a Y + X with aypx. If X has nonzeros that Y does not
// have, PETSc makes the sum in a new matrix and merges it in Y, which then
// takes the nonzero state of the new matrix: a solver set up with Y (the
// matrix of a regenerated system is kept, see LinAlg_RecreateMatrix) can see
// the state it had before, and reuse the symbolic factorization of the old
// pattern (e.g. the Jacobian matrix, to which A is added, after the moving
// band is meshed again). The sum is then made in a copy of Y, which replaces
// it: the solvers see a new matrix.
static void _addMatrix(gMatrix *Y, PetscScalar a, gMatrix *X, bool aypx)
{
  MatStructure s = _getStructure(X->M, Y->M);
  Mat C = Y->M;
  if(s == DIFFERENT_NONZERO_PATTERN)
    _try(MatDuplicate(Y->M, MAT_COPY_VALUES, &C));
  if(aypx)
    _try(MatAYPX(C, a, X->M, s));
  else
    _try(MatAXPY(C, a, X->M, s));
  // (the sum with a different pattern is a new matrix, without the options of
  // Y: new nonzeros must still be allowed, e.g. for a cumulative generation)
  if(s == DIFFERENT_NONZERO_PATTERN)
    _try(MatSetOption(C, MAT_NEW_NONZERO_ALLOCATION_ERR, PETSC_FALSE));
  if(C == Y->M) return;
  LinAlg_DestroyMatrix(Y);
  Y->M = C;
}

void LinAlg_AddMatrixMatrix(gMatrix *M1, gMatrix *M2, gMatrix *M3)
{
  if(M3 == M1)
    _addMatrix(M1, 1., M2, false);
  else if(M3 == M2)
    _addMatrix(M2, 1., M1, false);
  else
    Message::Error("Wrong arguments in 'LinAlg_AddMatrixMatrix'");
}

void LinAlg_AddMatrixProdMatrixDouble(gMatrix *M1, gMatrix *M2, double d,
                                      gMatrix *M3)
{
  if(M3 == M1)
    _addMatrix(M1, d, M2, false);
  else if(M3 == M2)
    _addMatrix(M2, d, M1, true);
  else
    Message::Error("Wrong arguments in 'LinAlg_AddMatrixProdMatrixDouble'");
}

void LinAlg_SubVectorVector(gVector *V1, gVector *V2, gVector *V3)
{
  PetscScalar tmp = -1.0;
  if(V3 == V1) {
    _try(VecAXPY(V1->V, tmp, V2->V)); // V1->V = V1->V - V2->V
    _markseq(V1);
  }
  else if(V3 == V2) {
    _try(VecAYPX(V2->V, tmp, V1->V)); // V2->V = V1->V - V2->V
    _markseq(V2);
  }
  else
    Message::Error("Wrong arguments in 'LinAlg_SubVectorVector'");
}

void LinAlg_ProdScalarDouble(gScalar *S1, double d, gScalar *S2)
{
  S2->s = S1->s * d;
}

void LinAlg_ProdScalarComplex(gScalar *S, double d1, double d2, double *d3,
                              double *d4)
{
#if defined(PETSC_USE_COMPLEX)
  PetscScalar tmp;
#endif

#if defined(PETSC_USE_COMPLEX)
  tmp = S->s * (d1 + PETSC_i * d2);
  *d3 = real(tmp);
  *d4 = imag(tmp);
#else
  *d3 = S->s * d1;
  *d4 = S->s * d2;
#endif
}

void LinAlg_ProdVectorDouble(gVector *V1, double d, gVector *V2)
{
  PetscScalar tmp = d;
  if(V2 == V1) {
    _try(VecScale(V1->V, tmp));
    _markseq(V1);
  }
  else
    Message::Error("Wrong arguments in 'LinAlg_ProdVectorDouble'");
}

void LinAlg_ProdMatrixVector(gMatrix *M, gVector *V1, gVector *V2)
{
  if(V2 == V1)
    Message::Error("Wrong arguments in 'LinAlg_ProdMatrixVector'");
  else {
    _try(MatMult(M->M, V1->V, V2->V));
    _markseq(V2);
  }
}

void LinAlg_ProdMatrixDouble(gMatrix *M1, double d, gMatrix *M2)
{
  PetscScalar tmp = d;
  if(M2 == M1)
    _try(MatScale(M1->M, tmp));
  else
    Message::Error("Wrong arguments in 'LinAlg_ProdMatrixDouble'");
}

void LinAlg_VectorNorm2(gVector *V1, double *norm)
{
  PetscReal tmp;
  _try(VecNorm(V1->V, NORM_2, &tmp));
  *norm = tmp;
}

void LinAlg_VectorNormInf(gVector *V1, double *norm)
{
  PetscReal tmp;
  _try(VecNorm(V1->V, NORM_INFINITY, &tmp));
  *norm = tmp;
}

void LinAlg_AssembleMatrix(gMatrix *M)
{
  _handOver(M);
  Message::Barrier();
  _try(MatAssemblyBegin(M->M, MAT_FINAL_ASSEMBLY));
  _try(MatAssemblyEnd(M->M, MAT_FINAL_ASSEMBLY));
}

void LinAlg_AssembleVector(gVector *V)
{
  _flushVecBufs();
  Message::Barrier();
  _try(VecAssemblyBegin(V->V));
  _try(VecAssemblyEnd(V->V));
  _fillseq(V);
}

PetscErrorCode _myKspMonitor(KSP ksp, PetscInt it, PetscReal rnorm, void *mctx)
{
  Message::Info("%3ld KSP Residual norm %14.12e", (long)it, rnorm);
  Current.KSPIteration = it;
  Current.KSPResidual = rnorm;
  return 0;
}

// Operator to give to an existing KSP for solving with matrix M. Systems are
// regenerated in new matrices (see ZeroMatrix in SolvingOperations.cpp), which
// makes PETSc redo the symbolic factorization (e.g. the ordering and analysis
// of MUMPS) at each Generate. If the matrix the KSP was set up with is only
// referenced by the KSP anymore (its gMatrix has been destroyed) and has the
// same nonzero pattern as M, copy the values of M into it and keep it: only the
// numerical factorization is then redone.
static Mat _getOperator(KSP ksp, Mat M)
{
  Mat Amat = NULL, Pmat = NULL;
  _try(KSPGetOperators(ksp, &Amat, &Pmat));
  if(!Pmat || Pmat == M || Amat != Pmat) return M;
  // the PC holds 2 references (Amat and Pmat): any other means the matrix is
  // still in use elsewhere. Both matrices must also be assembled to compare
  // their structures: e.g. the line search of SolveJac_AdaptRelax regenerates
  // the system without reassembling the Jacobian matrix the KSP was set up with
  PetscInt refct;
  PetscBool assembledP, assembledM;
  _try(PetscObjectGetReference((PetscObject)Pmat, &refct));
  _try(MatAssembled(Pmat, &assembledP));
  _try(MatAssembled(M, &assembledM));
  int reuse = (refct <= 2 && assembledP && assembledM) ? 1 : 0, glob;
  MPI_Allreduce(&reuse, &glob, 1, MPI_INT, MPI_MIN,
                PetscObjectComm((PetscObject)M));
  if(!glob || _getStructure(M, Pmat) != SAME_NONZERO_PATTERN) return M;
  _copyValues(M, Pmat);
  return Pmat;
}

// Creates the KSP of a solver for the matrix M, with the default options
static void _createKSP(KSP *ksp, Mat M)
{
  _try(KSPCreate(MyComm, ksp));
  _try(KSPSetOperators(*ksp, M, M));
  _try(KSPMonitorSet(*ksp, _myKspMonitor, NULL, NULL));
  PC pc;
  _try(KSPGetPC(*ksp, &pc));

  // set some default options: use direct solver (PARDISO, MUMPS, UMFPACK, or
  // native PETSc LU)
  _try(KSPSetType(*ksp, "preonly"));
  _try(PCSetType(pc, PCLU));
#if defined(PETSC_HAVE_MUMPS)
  _try(PCFactorSetMatSolverType(pc, "mumps"));
#elif defined(PETSC_HAVE_MKL_PARDISO)
  _try(PCFactorSetMatSolverType(pc, "mkl_pardiso"));
#elif defined(PETSC_HAVE_UMFPACK) || defined(PETSC_HAVE_SUITESPARSE)
  _try(PCFactorSetMatSolverType(pc, "umfpack"));
#else
  _try(PetscOptionsSetValue(NULL, "-pc_factor_nonzeros_along_diagonal",
                             "1e-12"));
  _try(PCFactorSetMatOrderingType(pc, MATORDERINGRCM));
#endif
}

// Gives the matrix M to an existing KSP, whose preconditioner is computed again
// if precond, and kept otherwise. Returns true if the matrix the KSP was set up
// with is used again (see _getOperator).
static bool _setOperators(KSP ksp, Mat M, int precond)
{
  bool reused = false;
  _try(KSPSetReusePreconditioner(ksp, precond ? PETSC_FALSE : PETSC_TRUE));
  Mat op = _getOperator(ksp, M);
  reused = (op != M);
  _try(KSPSetOperators(ksp, op, op));
  return reused;
}

#if defined(PETSC_HAVE_MUMPS)
// Warns about the error or the warning MUMPS reported in the last solve with
// the preconditioner pc, if any
static void _checkMumps(PC pc)
{
  Mat mat;
  PCFactorGetMatrix(pc, &mat);
  PetscInt ival;
  MatMumpsGetInfo(mat, 1, &ival);
  if(ival < 0) {
    std::ostringstream sstream;
    sstream << "MUMPS error " << ival;
    switch(ival) {
    case -6:
      sstream << " (matrix singular in structure)";
      break;
    case -8: case -9: case -17: case -20:
      sstream << " (work array too small: increase -mat_mumps_icntl_14)";
      break;
    case -10:
      sstream << " (matrix numerically singular or zero pivot)";
      break;
    }
    Message::Warning("%s", sstream.str().c_str());
  }
  else if(ival > 0) {
    Message::Warning("MUMPS warning %ld", (long)ival);
  }
}
#endif

// The name of the coefficient of the basis function of a type of Dof, or of its
// global quantity, and the name of its function space
static std::string _nameOfDofType(int numType, std::string &space)
{
  for(int i = 0; i < List_Nbr(Problem_S.FunctionSpace); i++) {
    struct FunctionSpace *fs =
      (struct FunctionSpace *)List_Pointer(Problem_S.FunctionSpace, i);
    space = fs->Name ? fs->Name : "";
    for(int j = 0; j < List_Nbr(fs->BasisFunction); j++) {
      struct BasisFunction *bf =
        (struct BasisFunction *)List_Pointer(fs->BasisFunction, j);
      int n = bf->SubFunction ? List_Nbr(bf->SubFunction) : 1;
      if(numType >= bf->Num && numType < bf->Num + n && bf->NameOfCoef)
        return bf->NameOfCoef;
    }
    for(int j = 0; j < List_Nbr(fs->GlobalQuantity); j++) {
      struct GlobalQuantity *gq =
        (struct GlobalQuantity *)List_Pointer(fs->GlobalQuantity, j);
      if(gq->Num == numType) return gq->Name;
    }
  }
  space = "";
  return std::to_string(numType);
}

// The names of the fields of the types of Dofs: their coefficients (or global
// quantities), followed by the name of the function space for a name that
// several spaces use (e.g. I_SpaceA and I_SpaceB), and then by a number for the
// subfunctions of a basis function (e.g. h_1 and h_2)
static std::vector<std::string> _namesOfDofTypes(const std::vector<int> &types)
{
  std::vector<std::string> names(types.size()), spaces(types.size());
  for(std::size_t i = 0; i < types.size(); i++)
    names[i] = _nameOfDofType(types[i], spaces[i]);
  auto shared = [](const std::vector<std::string> &v, std::size_t i) {
    return std::count(v.begin(), v.end(), v[i]) > 1;
  };
  std::vector<std::string> coef = names;
  for(std::size_t i = 0; i < types.size(); i++)
    if(shared(coef, i)) names[i] = coef[i] + "_" + spaces[i];
  std::vector<std::string> coefSpace = names;
  std::map<std::string, int> k;
  for(std::size_t i = 0; i < types.size(); i++)
    if(shared(coefSpace, i))
      names[i] = coefSpace[i] + "_" + std::to_string(++k[coefSpace[i]]);
  return names;
}

// The types of Dofs of the unknowns of all the ranks, in increasing order, and
// the unknowns of each type that this rank owns, i.e. their rows in the matrix
// A (all the ranks call it)
std::vector<int> _typesOfUnknowns(struct DofData *D, Mat A,
                                  std::map<int, std::vector<PetscInt> > &rows)
{
  PetscInt first, last;
  _try(MatGetOwnershipRange(A, &first, &last));
  for(int i = 0; i < List_Nbr(D->DofList); i++) {
    struct Dof *d = (struct Dof *)List_Pointer(D->DofList, i);
    if(d->Type != DOF_UNKNOWN && d->Type != DOF_UNKNOWN_INIT) continue;
    PetscInt row = d->Case.Unknown.NumDof - 1;
    if(row >= first && row < last) rows[d->NumType].push_back(row);
  }
  std::vector<int> types;
  for(auto &r : rows) types.push_back(r.first);
  PetscMPIInt size;
  MPI_Comm_size(PetscObjectComm((PetscObject)A), &size);
  if(size > 1) Message::Gather(types, true);
  std::sort(types.begin(), types.end());
  types.erase(std::unique(types.begin(), types.end()), types.end());
  return types;
}

// Whether -getdp_solver auto is set (e.g. by SetSolverOptions): an
// iterative solver chosen from the basis functions of the unknowns (see
// _autoSolver)
static bool _autoSolverOn()
{
  char s[64];
  PetscBool set = PETSC_FALSE;
  _try(PetscOptionsGetString(NULL, NULL, "-getdp_solver", s, sizeof(s), &set));
  return set && !strcmp(s, "auto");
}

// The kind of the unknowns of a type of Dofs for -getdp_solver auto: those of
// nodal basis functions (BF_Node, or BF_GradNode, e.g. the scalar potential of
// h-phi formulations) get algebraic multigrid, those of lowest order edge basis
// functions (BF_Edge) get AMS, and the others (global quantities, other basis
// functions) a direct solver
DofKind _kindOfDofType(int numType)
{
  for(int i = 0; i < List_Nbr(Problem_S.FunctionSpace); i++) {
    struct FunctionSpace *fs =
      (struct FunctionSpace *)List_Pointer(Problem_S.FunctionSpace, i);
    for(int j = 0; j < List_Nbr(fs->BasisFunction); j++) {
      struct BasisFunction *bf =
        (struct BasisFunction *)List_Pointer(fs->BasisFunction, j);
      int n = bf->SubFunction ? List_Nbr(bf->SubFunction) : 1;
      if(numType < bf->Num || numType >= bf->Num + n) continue;
      if(bf->SubFunction) return DOF_KIND_OTHER;
      // the functions of a Legendre space: those of lowest order are the
      // nodal functions (H1) or the Whitney functions (H(curl)), the others
      // are of higher order
      if(bf->Legendre) {
        if(bf->HigherOrder) return DOF_KIND_HIGH;
        int t = ((struct Group *)List_Pointer(Problem_S.Group, bf->EntityIndex))
                  ->FunctionType;
        if(t == NODESOF) return DOF_KIND_NODE;
        if(t == EDGESOF) return DOF_KIND_EDGE;
        return DOF_KIND_OTHER;
      }
      if(bf->Function == (void (*)())BF_Node ||
         bf->Function == (void (*)())BF_GradNode)
        return DOF_KIND_NODE;
      if(bf->Function == (void (*)())BF_Edge) return DOF_KIND_EDGE;
      return DOF_KIND_OTHER;
    }
  }
  return DOF_KIND_OTHER;
}

// The fields of the fieldsplit preconditioner for the types of Dofs of the
// unknowns: by default, one field per type, named by its coefficient (see
// _namesOfDofTypes); with -getdp_fieldsplit_fields name1,name2,..., only the
// types with these names have a field of their own, the unknowns of all the
// other types making a last field named "rest" (e.g. the global quantities and
// the unknowns of circuits, whose blocks alone can be singular). With
// -getdp_solver auto and no -getdp_fieldsplit_fields, the nodal and edge
// unknowns have their own fields, and the others make "rest" (see
// _kindOfDofType).
std::vector<DofField> _fieldsOfTypes(const std::vector<int> &types)
{
  std::vector<std::string> names = _namesOfDofTypes(types), kept;
  char *keep[100];
  PetscInt nkeep = 100;
  PetscBool set = PETSC_FALSE;
  _try(PetscOptionsGetStringArray(NULL, NULL, "-getdp_fieldsplit_fields", keep,
                                  &nkeep, &set));
  for(PetscInt k = 0; set && k < nkeep; k++) {
    if(std::find(names.begin(), names.end(), keep[k]) == names.end())
      Message::Warning("No unknowns '%s' for -getdp_fieldsplit_fields",
                       keep[k]);
    kept.push_back(keep[k]);
    _try(PetscFree(keep[k]));
  }
  std::vector<DofField> fields;
  // (with -getdp_solver auto, the unknowns of higher order make a field "high")
  DofField high = {"high", {}}, rest = {"rest", {}};
  for(std::size_t i = 0; i < types.size(); i++) {
    DofKind k =
      (set || !_autoSolverOn()) ? DOF_KIND_NODE : _kindOfDofType(types[i]);
    if(k == DOF_KIND_HIGH)
      high.types.push_back(types[i]);
    else if(k == DOF_KIND_OTHER ||
            (set && !std::count(kept.begin(), kept.end(), names[i])))
      rest.types.push_back(types[i]);
    else
      fields.push_back({names[i], {types[i]}});
  }
  if(high.types.size()) fields.push_back(high);
  if(rest.types.size()) fields.push_back(rest);
  return fields;
}

// With -pc_type fieldsplit, sets the fields of the preconditioner pc of the
// matrix A (see _fieldsOfTypes): e.g. -fieldsplit_phi_pc_type gamg sets the
// preconditioner of the unknowns of the coefficients phi
static void _setFields(struct DofData *D, PC pc, Mat A)
{
  PetscBool split;
  _try(PetscObjectTypeCompare((PetscObject)pc, PCFIELDSPLIT, &split));
  if(!split || _isPRESB(pc)) return;

  // all the ranks set the same fields, in the same order: those of the types of
  // Dofs of all the ranks
  std::map<int, std::vector<PetscInt> > rows;
  std::vector<int> types = _typesOfUnknowns(D, A, rows);
  if(types.empty()) return;
  std::vector<DofField> fields = _fieldsOfTypes(types);
  MPI_Comm comm = PetscObjectComm((PetscObject)A);

  // the fields are already set if pc was used before
  IS is;
  _try(PCFieldSplitGetIS(pc, fields[0].name.c_str(), &is));
  if(is) return;

  for(auto &field : fields) {
    std::vector<PetscInt> r;
    for(int type : field.types)
      r.insert(r.end(), rows[type].begin(), rows[type].end());
    std::sort(r.begin(), r.end());
    _try(ISCreateGeneral(comm, (PetscInt)r.size(), r.data(), PETSC_COPY_VALUES,
                         &is));
    _try(PCFieldSplitSetIS(pc, field.name.c_str(), is));
    PetscInt n;
    _try(ISGetSize(is, &n));
    Message::Info("Field '%s': %ld unknowns", field.name.c_str(), (long)n);
    _try(ISDestroy(&is));
  }
}

// Sets the option name to value in the database, unless it is already set by
// the user. The options that GetDP set itself (with the value they still have)
// are set again: another system may have unknowns with the same names but
// other defaults.
void _setDefaultOption(const std::string &name, const std::string &value)
{
  static std::map<std::string, std::string> defaults;
  char current[256];
  PetscBool set = PETSC_FALSE;
  _try(PetscOptionsGetString(NULL, NULL, name.c_str(), current,
                             sizeof(current), &set));
  if(set) {
    auto it = defaults.find(name);
    if(it == defaults.end() || it->second != current) return;
  }
  _try(PetscOptionsSetValue(NULL, name.c_str(), value.c_str()));
  defaults[name] = value;
}

// Reports the iterations and the convergence of the last solve with ksp, and
// returns false if the solver failed. An iterative solver that did not converge
// (in the maximum number of iterations, or because the residual grew too much)
// has not failed. Both cases give a warning.
static bool _report(KSP ksp)
{
  if(Message::GetVerbosity() > 5) {
    _try(KSPView(ksp, NULL));
  }

  PetscInt its;
  _try(KSPGetIterationNumber(ksp, &its));
  if(its > 1) Message::Info("%ld iterations", (long)its);
  Current.KSPIterations = its;

  KSPConvergedReason reason;
  _try(KSPGetConvergedReason(ksp, &reason));
  Current.KSPConvergedReason = (double)reason;

  bool failed = (reason < 0 && reason != KSP_DIVERGED_ITS &&
                 reason != KSP_DIVERGED_DTOL);
  // the reason is the same on all the ranks of the solver
  if(reason < 0 && (MyComm == PETSC_COMM_SELF || !Message::GetCommRank()))
    Message::Warning("Linear solver %s (%s after %d iterations)",
                     failed ? "failed" : "did not converge",
                     KSPConvergedReasons[reason], (int)its);
  return !failed;
}

// The options of BoomerAMG with the given prefix for -getdp_solver auto (when
// it is asked for instead of GAMG, see _setAutoFieldOptions) and for the
// solver that cleans the right-hand side for AMS (_cleanRHSWith): HMIS
// coarsening with extended+i interpolation and aggressive coarsening, whose
// setup is much cheaper than that of the default (Falgout) coarsening in 3D
void _setBoomerAMGOptions(const std::string &prefix)
{
  _setDefaultOption(prefix + "pc_hypre_boomeramg_coarsen_type", "HMIS");
  _setDefaultOption(prefix + "pc_hypre_boomeramg_interp_type", "ext+i");
  _setDefaultOption(prefix + "pc_hypre_boomeramg_P_max", "4");
  _setDefaultOption(prefix + "pc_hypre_boomeramg_agg_nl", "1");
  _setDefaultOption(prefix + "pc_hypre_boomeramg_strong_threshold", "0.5");
}

// The options of the direct solver of the field "rest" of -getdp_solver auto
// with the given prefix, n being the number of its unknowns on this rank (see
// _autoSolver)
void _setRestOptions(const std::string &prefix, PetscInt n, MPI_Comm comm)
{
  PetscInt nall = 0;
  MPI_Allreduce(&n, &nall, 1, MPIU_INT, MPI_SUM, comm);
  if(nall <= 1000) {
    _setDefaultOption(prefix + "pc_type", "bjacobi");
    _setDefaultOption(prefix + "sub_pc_type", "svd");
    return;
  }
  _setDefaultOption(prefix + "pc_type", "lu");
#if defined(PETSC_HAVE_MUMPS)
  _setDefaultOption(prefix + "pc_factor_mat_solver_type", "mumps");
  _setDefaultOption(prefix + "mat_mumps_icntl_24", "1");
#endif
}

// Whether the user asks for BoomerAMG instead of GAMG for nodal unknowns, with
// the option -<prefix>pc_type hypre (see _setAutoFieldOptions)
static bool _userAsksHypre(const std::string &prefix)
{
  char type[256];
  PetscBool set = PETSC_FALSE;
  _try(PetscOptionsGetString(NULL, NULL, (prefix + "pc_type").c_str(), type,
                             sizeof(type), &set));
  return set && !strcmp(type, "hypre");
}

// The options of a field of the fieldsplit of -getdp_solver auto, with the
// given prefix, n being the number of its unknowns on this rank: algebraic
// multigrid for the nodal unknowns of lowest order, AMS for the edge ones, a
// smoother for the unknowns of higher order (the field "high"), and a direct
// solver for the others (the field "rest", see _setRestOptions). The multigrid
// is GAMG of PETSc, which moves its coarse levels to fewer and fewer ranks.
// BoomerAMG keeps them on all the ranks, where each rank ends up with one
// unknown or none, coupled to unknowns of a hundred other ranks: on 4096 ranks
// its setup took 7 s instead of 3 s for a billion unknowns and 8 s instead of
// 2 s for 251 million (Poisson at order 2), whose solve then no longer scaled
// beyond 1024 ranks. BoomerAMG is used if the user asks for it
// (-<prefix>pc_type hypre).
void _setAutoFieldOptions(const std::string &prefix, const DofField &field,
                          PetscInt n, MPI_Comm comm)
{
  _setDefaultOption(prefix + "ksp_type", "preonly");
  DofKind k = _kindOfDofType(field.types[0]);
  for(int t : field.types)
    if(_kindOfDofType(t) != k) k = DOF_KIND_OTHER;
  if(field.types.size() > 1 && k != DOF_KIND_HIGH) k = DOF_KIND_OTHER;
  switch(k) {
  case DOF_KIND_NODE:
    if(_userAsksHypre(prefix)) {
      _setDefaultOption(prefix + "pc_hypre_type", "boomeramg");
      _setBoomerAMGOptions(prefix);
    }
    else
      _setDefaultOption(prefix + "pc_type", "gamg");
    break;
  case DOF_KIND_EDGE:
    _setDefaultOption(prefix + "pc_type", "hypre");
    _setDefaultOption(prefix + "pc_hypre_type", "ams");
    break;
  case DOF_KIND_HIGH: _setDefaultOption(prefix + "pc_type", "sor"); break;
  default: _setRestOptions(prefix, n, comm); break;
  }
}

// With -getdp_solver auto, sets up the new solver ksp of the matrix A from the
// kinds of its unknowns (see _kindOfDofType): algebraic multigrid if they are
// all nodal (GAMG, or BoomerAMG with -pc_type hypre: see _setAutoFieldOptions),
// AMS if they are all edge unknowns, and otherwise a multiplicative fieldsplit
// with multigrid and AMS on the nodal and edge fields and a direct solver on
// the rest (see _fieldsOfTypes): the pseudo-inverse (SVD) of its block if it
// has at most 1000 unknowns, MUMPS with null pivot detection otherwise, as this
// block alone can be singular (e.g. the global quantities of an electrode and
// of a circuit, only defined with the field). The pseudo-inverse is that of the
// diagonal block of each process (block Jacobi): the unknowns of the rest are
// usually on one or a few processes, and a parallel SVD (or MUMPS), which
// gathers the vector on all the processes at each iteration, is slow and hangs
// on 1024 processes and more. The Krylov solver is right-preconditioned GMRES
// (whose residual is the true residual) with a relative tolerance of 1e-8
// (see also LinearSolverTolerance in IterativeLoopAdvanced); a system without
// nodal or edge unknowns keeps the direct solver, as does a system with edge
// unknowns and several harmonics for which PRESB cannot be used. These are
// defaults: the options of the database (e.g. -ksp_rtol,
// -fieldsplit_he_pc_type) are applied after. A complex system (in real
// arithmetic) gets PRESB instead (see _autoSolverPRESB). AMS and PRESB need
// PETSc with hypre in real arithmetic: without it only the real systems
// without edge unknowns get an iterative solver (GAMG is part of PETSc, in
// real and in complex arithmetic), and the others keep the direct solver.
static void _autoSolver(struct DofData *D, KSP ksp, Mat A)
{
#if defined(PETSC_HAVE_HYPRE) && !defined(PETSC_USE_COMPLEX)
  if(D->NbrHar == 2 && _autoSolverPRESB(D, ksp, A)) return;
#else
  if(D->NbrHar > 1) {
    Message::Warning("-getdp_solver auto keeps the direct solver for a system "
                     "with several harmonics (PRESB needs PETSc with hypre in "
                     "real arithmetic)");
    return;
  }
#endif
  std::map<int, std::vector<PetscInt> > rows;
  std::vector<int> types = _typesOfUnknowns(D, A, rows);
  int nnode = 0, nedge = 0;
  for(int t : types) {
    DofKind k = _kindOfDofType(t);
    if(k == DOF_KIND_NODE) nnode++;
    if(k == DOF_KIND_EDGE) nedge++;
  }
  if(!nnode && !nedge) return;
#if !defined(PETSC_HAVE_HYPRE) || defined(PETSC_USE_COMPLEX)
  if(nedge) {
    Message::Warning("-getdp_solver auto keeps the direct solver for edge "
                     "unknowns (AMS needs PETSc with hypre in real "
                     "arithmetic)");
    return;
  }
#endif
  // AMS only has the discrete gradient of one harmonic (PRESB gives it the
  // rows of the real parts, see _setupAMS)
  if(nedge && D->NbrHar > 1) {
    Message::Warning("-getdp_solver auto keeps the direct solver for edge "
                     "unknowns with several harmonics");
    return;
  }
  PC pc;
  _try(KSPGetPC(ksp, &pc));
  _try(KSPSetType(ksp, KSPGMRES));
  _try(KSPGMRESSetRestart(ksp, 100));
  _try(KSPSetPCSide(ksp, PC_RIGHT));
  _try(KSPSetTolerances(ksp, 1e-8, PETSC_DEFAULT, PETSC_DEFAULT, 1000));
  if(types.size() == 1) {
#if defined(PETSC_HAVE_HYPRE) && !defined(PETSC_USE_COMPLEX)
    if(nedge) {
      _try(PCSetType(pc, PCHYPRE));
      _try(PCHYPRESetType(pc, "ams"));
      return;
    }
    if(_userAsksHypre("-")) {
      _try(PCSetType(pc, PCHYPRE));
      _try(PCHYPRESetType(pc, "boomeramg"));
      _setBoomerAMGOptions("-");
      return;
    }
#endif
    _try(PCSetType(pc, PCGAMG));
    return;
  }
  _try(PCSetType(pc, PCFIELDSPLIT));
  _try(PCFieldSplitSetType(pc, PC_COMPOSITE_MULTIPLICATIVE));
  std::vector<DofField> fields = _fieldsOfTypes(types);
  for(auto &field : fields) {
    PetscInt n = 0;
    for(int t : field.types) n += rows[t].size();
    _setAutoFieldOptions("-fieldsplit_" + field.name + "_", field, n,
                         PetscObjectComm((PetscObject)A));
  }
}

// Inexact Newton: in an IterativeLoopAdvanced with LinearSolverTolerance, the
// relative tolerance of the linear solves is fixed, or adaptive between a
// maximum and a minimum: the maximum for the first solve of the loop, then
// 0.9 (|b_k| / |b_k-1|)^2, safeguarded by 0.9 eta_k-1^2 if this is above 0.1
// (S. C. Eisenstat and H. F. Walker, Choosing the forcing terms in an inexact
// Newton method, SIAM J. Sci. Comput. 17, 1996, choice 2), where b is the
// right-hand side, i.e. the residual for SolveJac. The tolerance that the KSP
// had before is put back for the solves after the loop.
static void _setLinearSolverTolerance(KSP ksp, gSolver *Solver, int kspIndex,
                                      Vec b)
{
  gSolverState &st = *Solver->state;
  PetscReal rtol, abstol, dtol;
  PetscInt maxits;
  if(!Run.IterativeLoopAdvanced || !Run.NbrLinearSolverTolerance) {
    if(st.ksp[kspIndex].rtolChanged) {
      _try(KSPGetTolerances(ksp, &rtol, &abstol, &dtol, &maxits));
      _try(KSPSetTolerances(ksp, st.ksp[kspIndex].rtol, abstol, dtol, maxits));
      st.ksp[kspIndex].rtolChanged = false;
    }
    return;
  }
  if(!st.ksp[kspIndex].rtolChanged) {
    _try(KSPGetTolerances(ksp, &rtol, &abstol, &dtol, &maxits));
    st.ksp[kspIndex].rtol = rtol;
    st.ksp[kspIndex].rtolChanged = true;
  }
  double eta = Run.LinearSolverTolerance[0];
  if(Run.NbrLinearSolverTolerance == 2) {
    PetscReal norm;
    _try(VecNorm(b, NORM_2, &norm));
    if(st.loop == Run.LinearSolverToleranceLoop && norm == st.norm)
      eta = st.eta; // the same solve, done again (see _solve)
    else if(st.loop == Run.LinearSolverToleranceLoop && st.norm > 0. &&
            std::isfinite(norm) && std::isfinite(st.norm)) {
      const double gamma = 0.9, alpha = 2.;
      eta = gamma * pow(norm / st.norm, alpha);
      double safe = gamma * pow(st.eta, alpha);
      if(safe > 0.1) eta = std::max(eta, safe);
      eta = std::min(eta, Run.LinearSolverTolerance[0]);
      eta = std::max(eta, Run.LinearSolverTolerance[1]);
      if(!std::isfinite(eta)) eta = Run.LinearSolverTolerance[0];
    }
    st.loop = Run.LinearSolverToleranceLoop;
    st.norm = norm;
    st.eta = eta;
  }
  _try(KSPSetTolerances(ksp, eta, PETSC_DEFAULT, PETSC_DEFAULT,
                        PETSC_DEFAULT));
  Message::Info("Linear solver relative tolerance %g", eta);
}

// With -getdp_reuse_preconditioner <factor>, the preconditioner of a solver is
// kept for the next solves (with new matrices) as long as their convergence
// rate (the digits of the residual gained per iteration, which does not depend
// on the tolerance) is at least that of the solve that followed its setup
// divided by factor; it is set up again for the solve after one that converged
// more slowly, and at once for a solve that does not converge with it. A direct
// solver (preonly) always converges, so its factorization is kept for all the
// next solves, as with SolveAgain: this is meant for an outer iteration (a
// nonlinear loop, or a Krylov method around the factorization).

// The digits of the residual gained per iteration by the last solve of ksp
static double _convergenceRate(KSP ksp, Vec b)
{
  PetscInt its;
  PetscReal r, nb;
  _try(KSPGetIterationNumber(ksp, &its));
  _try(KSPGetResidualNorm(ksp, &r));
  _try(VecNorm(b, NORM_2, &nb));
  if(its < 1 || !(nb > 0.)) return 0.;
  double digits = (r > 0.) ? log10(nb / r) : 16.;
  return std::max(digits, 0.) / its;
}

static double _reuseFactor()
{
  PetscReal factor = 0.;
  _try(PetscOptionsGetReal(NULL, NULL, "-getdp_reuse_preconditioner", &factor,
                           NULL));
  return factor;
}

// Whether ksp is a direct solver
static bool _isDirect(KSP ksp)
{
  PC pc;
  _try(KSPGetPC(ksp, &pc));
  PetscBool preonly, lu, cholesky;
  _try(PetscObjectTypeCompare((PetscObject)ksp, KSPPREONLY, &preonly));
  _try(PetscObjectTypeCompare((PetscObject)pc, PCLU, &lu));
  _try(PetscObjectTypeCompare((PetscObject)pc, PCCHOLESKY, &cholesky));
  return preonly && (lu || cholesky);
}

// With -getdp_fallback_direct, a solve with an iterative solver that does not
// converge is done again with a direct solver (MUMPS if PETSc has it), whose
// options have the prefix getdp_fallback_ (e.g. -getdp_fallback_pc_type
// cholesky); returns false if it failed as well
static bool _solveDirect(gMatrix *A, gVector *B, gVector *X)
{
  KSP ksp;
  _try(KSPCreate(MyComm, &ksp));
  _try(KSPSetOperators(ksp, A->M, A->M));
  _try(KSPSetOptionsPrefix(ksp, "getdp_fallback_"));
  _try(KSPSetType(ksp, KSPPREONLY));
  PC pc;
  _try(KSPGetPC(ksp, &pc));
  _try(PCSetType(pc, PCLU));
#if defined(PETSC_HAVE_MUMPS)
  _try(PCFactorSetMatSolverType(pc, "mumps"));
#endif
  _try(KSPSetFromOptions(ksp));
  _try(KSPSolve(ksp, B->V, X->V));
  bool ok = _report(ksp) && Current.KSPConvergedReason >= 0;
  _try(KSPDestroy(&ksp));
  return ok;
}

// A PETSc error in a solve that means that the solver failed on this matrix,
// not that it was misused: an error of an external library (e.g. LAPACK, whose
// SVD does not converge on a block with Inf values after a Newton iteration
// that blew up, or hypre), a floating point exception, a zero pivot, or an
// iterative solver that did not converge with -ksp_error_if_not_converged
static bool _isSolverFailure(PetscErrorCode n)
{
  return n == PETSC_ERR_LIB || n == PETSC_ERR_FP ||
         n == PETSC_ERR_MAT_LU_ZRPVT || n == PETSC_ERR_MAT_CH_ZRPVT ||
         n == PETSC_ERR_NOT_CONVERGED;
}

// The error handler of KSPSolve: the failures of the solver (_isSolverFailure)
// are only recorded (their message in ctx), as GetDP reports them as a failed
// solve; the other errors are printed as usual. So is a failure in an object of
// some of the ranks of the solver only (e.g. the factorization of the matrix of
// a subdomain), which stops the run: the solve would end on these ranks while
// the others wait for them in it.
static PetscErrorCode _solveErrorHandler(MPI_Comm comm, int line,
                                         const char *func, const char *file,
                                         PetscErrorCode n, PetscErrorType p,
                                         const char *mess, void *ctx)
{
  int ranks = 1, solverRanks = 1;
  if(comm != MPI_COMM_NULL) MPI_Comm_size(comm, &ranks);
  MPI_Comm_size(MyComm, &solverRanks);
  if(!_isSolverFailure(n) || ranks < solverRanks)
    return PetscTraceBackErrorHandler(comm, line, func, file, n, p, mess,
                                      NULL);
  std::string *message = (std::string *)ctx;
  if(p == PETSC_ERROR_INITIAL && message->empty()) {
    if(mess && mess[0])
      *message = std::string(mess) + " in " + func;
    else {
      const char *text = NULL;
      PetscErrorMessage(n, &text, NULL);
      *message = std::string(text ? text : "PETSc error") + " in " + func;
    }
  }
  return n;
}

// Releases the read and write locks of a vector that a solve stopped by an
// error left (e.g. the right-hand side, locked during KSPSolve), which would
// make the next solve with it fail
static void _unlock(Vec v)
{
  PetscInt state = 0;
  _try(VecLockGet(v, &state));
  for(; state > 0; state--) _try(VecLockReadPop(v));
  if(state < 0) _try(VecLockWriteSet(v, PETSC_FALSE));
}

// Sets up the linear solver kspIndex of Solver for the matrix A (and the
// right-hand side B, for its tolerance), with a new preconditioner if precond:
// keep tells whether the preconditioner of the previous solve is nevertheless
// kept (see _reuseFactor), and reused whether the matrix the solver was set up
// with is used again (see _getOperator)
static void _setupSolver(gMatrix *A, Vec B, gSolver *Solver, int precond,
                         int kspIndex, bool &keep, bool &reused)
{
  // With -getdp_mat_spd the user states that the matrices are symmetric
  // positive definite, which GetDP cannot know: a Cholesky factorization by
  // MUMPS then does no pivoting (SYM = 1 instead of 2). The flags are set
  // before each solve, as an assembly resets them.
  PetscBool spd = PETSC_FALSE;
  _try(PetscOptionsGetBool(NULL, NULL, "-getdp_mat_spd", &spd, NULL));
  if(spd) {
    _try(MatSetOption(A->M, MAT_SYMMETRIC, PETSC_TRUE));
    _try(MatSetOption(A->M, MAT_SPD, PETSC_TRUE));
  }

  KSP &ksp = Solver->ksp[kspIndex];
  const double reuseRate = Solver->state->ksp[kspIndex].reuseRate;
  int &subdomainMatrix = Solver->state->ksp[kspIndex].subdomainMatrix;
  // whether the preconditioner of the previous solve is kept for this new
  // matrix (see _reuseFactor)
  double reuseFactor = _reuseFactor();
  keep = (reuseFactor > 0. && ksp && precond && reuseRate > 0.);
  // (not a preconditioner whose right-hand sides are cleaned with what was
  // found from its matrix, which the new one may not share, e.g. a mass term)
  if(keep && _cleansRHSForAMS(ksp)) keep = false;
  // A solver whose preconditioner cannot be set up again for a new matrix is
  // created again instead: hypre's AMS does not free the data of its previous
  // setup, and PCHPDDM gets the local matrices of the subdomains before its
  // setup
  if(ksp && precond && !keep &&
     (_usesAMS(ksp) || _subdomainMatrixChanged(subdomainMatrix, A)))
    _destroyKSP(Solver, kspIndex);
  reused = false;
  if(!ksp) {
    _createKSP(&ksp, A->M);
    if(_autoSolverOn()) _autoSolver(A->D, ksp, A->M);
  }
  else
    reused = _setOperators(ksp, A->M, keep ? 0 : precond);
  if(keep) Message::Info("Keeping the preconditioner of the previous solve");
  PC pc;
  _try(KSPGetPC(ksp, &pc));

  // override the default options with the ones from the option database (if
  // any)
  _try(KSPSetFromOptions(ksp));
  _setLinearSolverTolerance(ksp, Solver, kspIndex, B);
  _setFields(A->D, pc, A->M);
  _setMeshOverlapSubdomains(A, pc, &subdomainMatrix);
  if(_needsAMSSetup(pc))
    _setupAMS(A->D, pc, A->M);
  else
    _setupAMSOfFields(A->D, ksp, pc, A->M);
  _setupPRESB(A->D, ksp, pc, A->M);

  PetscInt n;
  _try(MatGetSize(A->M, &n, NULL));
  const char *ksptype = "";
  _try(KSPGetType(ksp, &ksptype));
  const char *pctype = "";
  _try(PCGetType(pc, &pctype));

  // (only a factorization has a solver package)
  MatSolverType stype = NULL;
  _try(PCFactorGetMatSolverType(pc, &stype));

  Message::Info("N: %ld - %s %s%s%s", long(n), ksptype, pctype,
                stype ? " " : "", stype ? stype : "");

  // (PRESB sets AMS up when it is set up, also in a field, whose solver is set
  // up with the blocks)
  if(_isPRESB(pc)) {
    _try(KSPSetUp(ksp));
    _try(KSPSetUpOnBlocks(ksp));
  }
}

static void _solve(gMatrix *A, gVector *B, gSolver *Solver, gVector *X,
                   int precond, int kspIndex)
{
  if(kspIndex < 0 || kspIndex > 9) {
    Message::Error("Linear Solver index out of range (%d)", kspIndex);
    return;
  }

  PetscInt i, j;
  _try(MatGetSize(A->M, &i, &j));
  Current.KSPSystemSize = i;
  if(!i) {
    Message::Warning("Zero-size system: skipping solve!");
    return;
  }

  if(_useSubstructured(A)) {
    _report(_solveSubstructured(A, {B->V}, {X->V}));
    _fillseq(X);
    return;
  }

  if(kspIndex != 0) Message::Info("Using solver index %d", kspIndex);

  bool keep, reused;
  _setupSolver(A, B->V, Solver, precond, kspIndex, keep, reused);
  KSP &ksp = Solver->ksp[kspIndex];
  double &reuseRate = Solver->state->ksp[kspIndex].reuseRate;
  double reuseFactor = _reuseFactor();
  PC pc;
  _try(KSPGetPC(ksp, &pc));
  _cleanRHSForAMS(pc, B);
  // a failure of the solver (see _solveErrorHandler) is reported as a failed
  // solve, as when MUMPS fails, instead of a PETSc error with its traceback on
  // every rank
  std::string failure;
  _try(PetscPushErrorHandler(_solveErrorHandler, &failure));
  PetscErrorCode ierr = KSPSolve(ksp, B->V, X->V);
  _try(PetscPopErrorHandler());
  if(ierr && failure.empty()) _try(ierr);
  bool failed = (ierr && !failure.empty());
  if(failed) {
    _unlock(B->V);
    _unlock(X->V);
  }

#if defined(PETSC_HAVE_MUMPS)
  // (only a factorization has a solver package)
  MatSolverType stype = NULL;
  _try(PCFactorGetMatSolverType(pc, &stype));
  if(!failed && stype && !strcmp(stype, "mumps")) _checkMumps(pc);
#endif

  // get the ghosts of the solution from the ranks that own them
  _fillseq(X);

  if(!failed && _isHypre(pc)) _gaugeOnTreeForAMS(pc, X);

  bool ok = false;
  if(failed) {
    Current.KSPIterations = 0;
    Current.KSPConvergedReason = (double)KSP_DIVERGED_PC_FAILED;
    // (as a PETSc error: the time step is tried again by TimeLoopAdaptive, and
    // the run stops otherwise)
    if(!Run.InTimeLoopAdaptive)
      Message::Error("Linear solver failed (%s)", failure.c_str());
    else if(MyComm == PETSC_COMM_SELF || !Message::GetCommRank())
      Message::Warning("Linear solver failed (%s)", failure.c_str());
  }
  else
    ok = _report(ksp);
  bool converged = ok && Current.KSPConvergedReason >= 0;

  if(reuseFactor > 0. && precond) {
    double rate = converged ? _convergenceRate(ksp, B->V) : 0.;
    if(!keep) // the preconditioner was set up for this solve
      reuseRate = rate;
    else if(!converged) {
      // the solve is done again with a new preconditioner
      Message::Info("Solving again with a new preconditioner");
      reuseRate = 0.;
      _destroyKSP(Solver, kspIndex);
      _solve(A, B, Solver, X, precond, kspIndex);
      return;
    }
    else if(rate * reuseFactor < reuseRate)
      reuseRate = 0.;
  }

  PetscBool fallback = PETSC_FALSE;
  _try(PetscOptionsGetBool(NULL, NULL, "-getdp_fallback_direct", &fallback,
                           NULL));
  if(!converged && fallback && !_isDirect(ksp)) {
    if(MyComm == PETSC_COMM_SELF || !Message::GetCommRank())
      Message::Warning("Solving again with a direct solver");
    if(!ok) _destroyKSP(Solver, kspIndex); // (see below)
    reuseRate = 0.;
    ok = _solveDirect(A, B, X);
    _fillseq(X);
    if(!ok && Run.InTimeLoopAdaptive)
      Message::SetLastPETScError(PETSC_ERR_NOT_CONVERGED);
    return;
  }

  if(!ok) {
    // A solver that failed is not used again: e.g. PETSc skips the numerical
    // factorizations of MUMPS as long as MUMPS reports an error, i.e. until a
    // new symbolic factorization. If the failed solve reused the matrix of a
    // previous one, and thus its symbolic factorization, which can be the
    // cause of the failure (e.g. a work array that is now too small), the
    // system is solved again from scratch.
    _destroyKSP(Solver, kspIndex);
    if(reused) {
      Message::Info("Solving again without reusing the previous "
                    "factorization");
      _solve(A, B, Solver, X, precond, kspIndex);
    }
    else if(Run.InTimeLoopAdaptive) {
      // as for a PETSc error, the iterative loop stops and the time step is
      // rejected (see Operation_TimeLoopAdaptive), instead of going on with
      // what is left of the solution: e.g. NaNs, or no change after an
      // iterative solver failed at once on a matrix with NaNs
      Message::SetLastPETScError(PETSC_ERR_NOT_CONVERGED);
    }
    return;
  }
}

void LinAlg_Solve(gMatrix *A, gVector *B, gSolver *Solver, gVector *X,
                  int solverIndex)
{
  _solve(A, B, Solver, X, 1, solverIndex);
}

void LinAlg_SolveAgain(gMatrix *A, gVector *B, gSolver *Solver, gVector *X,
                       int solverIndex)
{
  _solve(A, B, Solver, X, 0, solverIndex);
}

// The right-hand sides are the columns of a dense matrix, solved together:
// with a direct solver, or with KSPHPDDM (-ksp_type hpddm), whose products by
// the matrix, preconditioners (e.g. PCASM with a direct solver on each
// subdomain) and orthogonalizations are done on blocks of vectors (of
// -ksp_matsolve_batch_size columns, by default all). The other solvers of PETSc
// solve them one after the other.
void LinAlg_SolveMultiple(gMatrix *A, std::vector<gVector> &B, gSolver *Solver,
                          std::vector<gVector *> &X, int kspIndex)
{
  if(B.empty() || B.size() != X.size()) {
    Message::Error("Wrong number of right-hand sides (%d) or solutions (%d)",
                   (int)B.size(), (int)X.size());
    return;
  }
  if(kspIndex < 0 || kspIndex > 9) {
    Message::Error("Linear Solver index out of range (%d)", kspIndex);
    return;
  }
  PetscInt n, nloc;
  _try(MatGetSize(A->M, &n, NULL));
  _try(MatGetLocalSize(A->M, &nloc, NULL));
  Current.KSPSystemSize = n;
  if(!n) {
    Message::Warning("Zero-size system: skipping solve!");
    return;
  }
  if(_useSubstructured(A)) {
    std::vector<Vec> b, x;
    for(std::size_t i = 0; i < B.size(); i++) {
      b.push_back(B[i].V);
      x.push_back(X[i]->V);
    }
    _report(_solveSubstructured(A, b, x));
    for(gVector *v : X) _fillseq(v);
    return;
  }

  if(kspIndex != 0) Message::Info("Using solver index %d", kspIndex);

  bool keep, reused;
  _setupSolver(A, B[0].V, Solver, 1, kspIndex, keep, reused);
  KSP ksp = Solver->ksp[kspIndex];
  PC pc;
  _try(KSPGetPC(ksp, &pc));

  const PetscInt nrhs = B.size();
  Message::Info("%d right-hand sides", (int)nrhs);
  Mat MB, MX;
  _try(MatCreateDense(MyComm, nloc, PETSC_DECIDE, n, nrhs, NULL, &MB));
  _try(MatCreateDense(MyComm, nloc, PETSC_DECIDE, n, nrhs, NULL, &MX));
  for(PetscInt i = 0; i < nrhs; i++) {
    _cleanRHSForAMS(pc, &B[i]);
    Vec col;
    _try(MatDenseGetColumnVecWrite(MB, i, &col));
    _try(VecCopy(B[i].V, col));
    _try(MatDenseRestoreColumnVecWrite(MB, i, &col));
  }
  _try(MatAssemblyBegin(MB, MAT_FINAL_ASSEMBLY));
  _try(MatAssemblyEnd(MB, MAT_FINAL_ASSEMBLY));
  _try(MatAssemblyBegin(MX, MAT_FINAL_ASSEMBLY));
  _try(MatAssemblyEnd(MX, MAT_FINAL_ASSEMBLY));

  _try(KSPMatSolve(ksp, MB, MX));
#if defined(PETSC_HAVE_MUMPS)
  MatSolverType stype = NULL;
  _try(PCFactorGetMatSolverType(pc, &stype));
  if(stype && !strcmp(stype, "mumps")) _checkMumps(pc);
#endif

  for(PetscInt i = 0; i < nrhs; i++) {
    Vec col;
    _try(MatDenseGetColumnVecRead(MX, i, &col));
    _try(VecCopy(col, X[i]->V));
    _try(MatDenseRestoreColumnVecRead(MX, i, &col));
    // get the ghosts of the solution from the ranks that own them
    _fillseq(X[i]);
    if(_isHypre(pc)) _gaugeOnTreeForAMS(pc, X[i]);
  }
  _try(MatDestroy(&MB));
  _try(MatDestroy(&MX));
  if(!_report(ksp)) _destroyKSP(Solver, kspIndex);
}

void LinAlg_SetSolverOptions(const std::string &opt)
{
  _try(PetscOptionsInsertString(NULL, opt.c_str()));
}

extern void Generate_Residual(gVector *x, gVector *f);
extern void Generate_FullJacobian(gVector *x, gMatrix *Jac);

// The errors of GetDP while a callback of SNES generates the residual or the
// Jacobian: an error (when errors do not stop the run, e.g. in the library) or
// a PETSc error (a warning in TimeLoopAdaptive, see _try) stops SNES, as an
// evaluation outside the domain of the function, so that it reports that it
// did not converge instead of iterating on what is left of the system (the
// ranks agree, since the error can be on some of them only)
class _NLErrors {
private:
  int _errors, _petsc;

public:
  _NLErrors()
    : _errors(Message::GetErrorCount()), _petsc(Message::GetLastPETScError())
  {
    Message::SetLastPETScError(0);
  }
  bool failed(SNES snes)
  {
    const int petsc = Message::GetLastPETScError();
    if(!petsc) Message::SetLastPETScError(_petsc);
    int f = (petsc || Message::GetErrorCount() > _errors) ? 1 : 0, g = f;
    MPI_Allreduce(&f, &g, 1, MPI_INT, MPI_MAX,
                  PetscObjectComm((PetscObject)snes));
    return g != 0;
  }
};

static PetscErrorCode _NLFormFunction(SNES snes, Vec x, Vec f, void *mctx)
{
  gVector gx = {x, NULL, NULL, (struct DofData *)mctx};
  gVector gf = {f, NULL, NULL, (struct DofData *)mctx};
  _NLErrors errors;
  Generate_Residual(&gx, &gf);
  if(errors.failed(snes)) _try(SNESSetFunctionDomainError(snes));
  return 0;
}

// Copies the Jacobian X assembled by GetDP into the matrix Y of SNES
// (collective). The Jacobian is assembled in a new matrix at each iteration
// (Generate_Residual regenerates the system, see ZeroMatrix in
// SolvingOperations.cpp), while SNES keeps the matrix it was given when it was
// created: the Jacobian of the system at that time, which is not assembled. If
// Y has the nonzero pattern of X only the values are copied, and the solver
// keeps its symbolic factorization; otherwise Y becomes a copy of X, and the
// preconditioner is reset (PETSc does not always see the new pattern: in
// parallel the nonzero state of a matrix is that of its local parts).
static void _copyJacobian(SNES snes, Mat X, Mat Y)
{
  if(X == Y) return;
  PetscBool assembled;
  _try(MatAssembled(Y, &assembled));
  if(assembled && _getStructure(X, Y) == SAME_NONZERO_PATTERN) {
    _copyValues(X, Y);
    return;
  }
  Mat C;
  _try(MatDuplicate(X, MAT_COPY_VALUES, &C));
  _try(MatHeaderReplace(Y, &C));
  KSP ksp;
  PC pc;
  _try(SNESGetKSP(snes, &ksp));
  _try(KSPGetPC(ksp, &pc));
  _try(PCReset(pc));
}

// The Jacobian assembled by GetDP: the matrix of the system plus its JacNL
// terms. SNES is given the same matrix as the Jacobian J and as the matrix P
// the preconditioner is built from; J differs from P when PETSc has replaced
// it by a matrix-free one (-snes_mf_operator), which applies the exact
// Jacobian by finite differences of the residual and only needs to be told
// that the point has changed, by assembling it. The assembled matrix is then
// only the preconditioner: without JacNL terms, that of a fixed point
// iteration.
static PetscErrorCode _NLFormJacobian(SNES snes, Vec x, Mat J, Mat P,
                                      void *mctx)
{
  gVector gx = {x, NULL, NULL, (struct DofData *)mctx};
  gMatrix gJ;
  _NLErrors errors;
  Generate_FullJacobian(&gx, &gJ);
  if(errors.failed(snes)) {
    _try(SNESSetJacobianDomainError(snes));
    return 0;
  }
  _copyJacobian(snes, gJ.M, P);
  if(J != P) {
    _try(MatAssemblyBegin(J, MAT_FINAL_ASSEMBLY));
    _try(MatAssemblyEnd(J, MAT_FINAL_ASSEMBLY));
  }
  return 0;
}

// The Jacobian computed by PETSc by finite differences of the residual, with
// a coloring of the matrix (-snes_fd_color): the residual is evaluated once
// per color instead of once per unknown (-snes_fd). The coloring needs the
// nonzero pattern of the Jacobian, which is that of the matrix assembled by
// GetDP: it is copied in P the first time.
static PetscErrorCode _NLFormJacobianColor(SNES snes, Vec x, Mat J, Mat P,
                                           void *mctx)
{
  PetscBool assembled;
  _try(MatAssembled(P, &assembled));
  if(!assembled) {
    gVector gx = {x, NULL, NULL, (struct DofData *)mctx};
    gMatrix gJ;
    _NLErrors errors;
    Generate_FullJacobian(&gx, &gJ);
    if(errors.failed(snes)) {
      _try(SNESSetJacobianDomainError(snes));
      return 0;
    }
    _copyJacobian(snes, gJ.M, P);
  }
  return SNESComputeJacobianDefaultColor(snes, x, J, P, NULL);
}

static PetscErrorCode _mySnesMonitor(SNES snes, PetscInt it, PetscReal rnorm,
                                     void *mctx)
{
  Message::Info("%3ld SNES Residual norm %14.12e", (long)it, rnorm);
  return 0;
}

// Returns 0 if the nonlinear solver did not converge, 1 otherwise.
static int _solveNL(gMatrix *A, gVector *B, gMatrix *J, gVector *R,
                    gSolver *Solver, gVector *X, int precond, int solverIndex)
{
  if(solverIndex < 0 || solverIndex > 9) {
    Message::Error("NonLinear Solver index out of range (%d)", solverIndex);
    return 0;
  }

  PetscInt n, m;
  _try(MatGetSize(J->M, &n, &m));
  if(!n) {
    Message::Warning("Zero-size jacobian: skipping solve!");
    return 1;
  }

  Message::Info("N: %ld", (long)n);

  if(solverIndex != 0)
    Message::Info("Using nonlinear solver index %d", solverIndex);

  // Setting nonlinear solver defaults
  if(!Solver->snes[solverIndex]) {
    _try(SNESCreate(MyComm, &Solver->snes[solverIndex]));
    _try(SNESMonitorSet(Solver->snes[solverIndex], _mySnesMonitor, NULL,
                        NULL));
    _try(SNESSetTolerances(Solver->snes[solverIndex], 1.e-12, PETSC_DEFAULT,
                           PETSC_DEFAULT, PETSC_DEFAULT, PETSC_DEFAULT));

    PetscBool snes_fd = PETSC_FALSE;
    PetscBool snes_fd_color = PETSC_FALSE;
    PetscBool snes_mf = PETSC_FALSE, snes_mf_operator = PETSC_FALSE;
    PetscOptionsGetBool(NULL, NULL, "-snes_fd", &snes_fd, 0);
    PetscOptionsGetBool(NULL, NULL, "-snes_fd_color", &snes_fd_color, 0);
    PetscOptionsGetBool(NULL, NULL, "-snes_mf", &snes_mf, 0);
    PetscOptionsGetBool(NULL, NULL, "-snes_mf_operator", &snes_mf_operator,
                        0);

    // the linear systems are solved by a direct solver by default; with a
    // matrix-free Jacobian the direct solver is the preconditioner of GMRES
    // (-snes_mf_operator: alone it would never apply the Jacobian), or there
    // is no preconditioner at all (-snes_mf: no matrix is assembled)
    KSP ksp;
    _try(SNESGetKSP(Solver->snes[solverIndex], &ksp));
    PC pc;
    _try(KSPGetPC(ksp, &pc));
    _try(KSPSetType(ksp, (snes_mf || snes_mf_operator) ? "gmres" : "preonly"));
    _try(PCSetType(pc, snes_mf ? PCNONE : PCLU));
#if defined(PETSC_HAVE_MUMPS)
    if(!snes_mf) _try(PCFactorSetMatSolverType(pc, "mumps"));
#endif

    // override default options with those from database (if any)
    _try(SNESSetFromOptions(Solver->snes[solverIndex]));

    // the Jacobian is set after the options, which would otherwise replace
    // the routines below by those of PETSc (the matrix has no nonzero pattern
    // yet, which the coloring needs)
    if(snes_fd) {
      Message::Info("Jacobian computed by finite differences");
      _try(SNESSetJacobian(Solver->snes[solverIndex], J->M, J->M,
                           SNESComputeJacobianDefault, NULL));
    }
    else if(snes_fd_color) {
      Message::Info("Jacobian computed by finite differences with coloring");
      _try(SNESSetJacobian(Solver->snes[solverIndex], J->M, J->M,
                           _NLFormJacobianColor, J->D));
    }
    else {
      Message::Info(snes_mf ? "Matrix-free Jacobian" :
                    snes_mf_operator ?
                    "Matrix-free Jacobian, preconditioned by that of GetDP" :
                    "Jacobian computed by GetDP");
      _try(SNESSetJacobian(Solver->snes[solverIndex], J->M, J->M,
                           _NLFormJacobian, J->D));
    }
    _try(SNESSetFunction(Solver->snes[solverIndex], R->V, _NLFormFunction,
                         R->D)); // R(x) = A(x)*x-b
  }

  _try(SNESSolve(Solver->snes[solverIndex], NULL, X->V));

  // get the ghosts of the solution from the ranks that own them
  _fillseq(X);

  if(Message::GetVerbosity() > 5)
    _try(SNESView(Solver->snes[solverIndex], NULL));

  PetscInt its;
  _try(SNESGetIterationNumber(Solver->snes[solverIndex], &its));
  Message::Info("Number of Newton iterations %ld", (long)its);

  // SNES keeps the last iterate as the solution when it does not converge
  // (e.g. when the line search fails); the reason is the same on all the ranks
  // of the solver
  SNESConvergedReason reason;
  _try(SNESGetConvergedReason(Solver->snes[solverIndex], &reason));
  if(reason < 0 && (MyComm == PETSC_COMM_SELF || !Message::GetCommRank()))
    Message::Warning("SolveNL did not converge (%s after %d iterations)",
                     SNESConvergedReasons[reason], (int)its);
  return (reason < 0) ? 0 : 1;
}

int LinAlg_SolveNL(gMatrix *A, gVector *B, gMatrix *J, gVector *R,
                   gSolver *Solver, gVector *X, int solverIndex)
{
  return _solveNL(A, B, J, R, Solver, X, 1, solverIndex);
}

#endif
