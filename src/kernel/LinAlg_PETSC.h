// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#ifndef LINALG_PETSC_H
#define LINALG_PETSC_H

// What the files of the PETSc interface share: LinAlg_PETSC.cpp (vectors,
// matrices, assembly and solvers), LinAlg_PETSC_AMS.cpp (the auxiliary-space
// Maxwell solver of hypre) and LinAlg_PETSC_DDM.cpp (the local matrices of the
// subdomains, ORAS and PCHPDDM). Not for the rest of GetDP: see LinAlg.h.

#include <algorithm>
#include <map>
#include <string>
#include <vector>
#include "GetDPConfig.h"
#include "LinAlg.h"
#include "SparseRows.h"

#if defined(HAVE_PETSC)

// PCHPDDM is used with PETSc 3.25 or newer: the first version where it gives
// the function that modifies the local matrices to the PCASM of its first
// level, which the transmission conditions (ORAS) need
#if defined(PETSC_HAVE_HPDDM) && PETSC_VERSION_GE(3, 25, 0)
#define HAVE_PCHPDDM
#endif

struct DofData;
// A field of a fieldsplit preconditioner of the matrix A, or a matrix made of
// some of its rows (e.g. by PRESB): the unknowns of the type of Dof numType,
// which are the rows is of A (see _setupAMSOfFields)
struct AMSField {
  int numType;
  Mat A;
  IS is;
  // whether its rows are those of the first harmonic only (PRESB)
  bool firstHarmonic = false;
};

// ---- LinAlg_PETSC.cpp

bool _isSequential();

// the rows of a matrix while it is assembled (see LinAlg_PETSC.cpp)
typedef SparseRows<PetscScalar, PetscInt> _Storage;
void _setRow(Mat M, PetscInt i, _Storage::Row &r);

// the rank that owns row i, given the ownership ranges of the size ranks
inline int _ownerOf(const PetscInt *ranges, int size, PetscInt i)
{ return (int)(std::upper_bound(ranges, ranges + size + 1, i) - ranges - 1); }

// The local matrices of the subdomain of this rank, while they are assembled
// (see LinAlg_StartSubdomainMatrix): the matrices whose entries they get (A,
// and Jac if not NULL; A is NULL if none is assembled), whether the entries
// only go to them (the elements of the subdomain that the rank does not
// assemble), and to the transmission terms instead of the Neumann matrix, the
// global equations of the subdomain (sorted) and the rows that the rank owns
// (lo to hi), and the rows of the Neumann matrix and of the transmission
// terms, by position in them: those of the interface with each neighbor (its
// rank) for the substructured solver, all of them (-1) otherwise, neighbor
// being the current one. The terms of the blocks of the
// system (MatrixIndex) with GenerateOnly or a role (SetSolverMatrix) go to the
// local matrix of their block (block), and only to it if the block is kept
// apart from the system (apart).
struct _SubdomainAssembly {
  struct DofData *D = nullptr;
  gMatrix *A = nullptr, *Jac = nullptr;
  bool only = false, transmission = false, apart = false;
  std::vector<PetscInt> rows;
  PetscInt lo = 0, hi = 0;
  _Storage local;
  std::map<int, _Storage> interfaces;
  int neighbor = -1;
  std::map<int, _Storage> blocks;
  _Storage *block = nullptr;
};
extern _SubdomainAssembly _sub;

void _fillseq(gVector *V);
PetscErrorCode _myKspMonitor(KSP ksp, PetscInt it, PetscReal rnorm, void *mctx);
void _markseq(gVector *V);
PetscScalar _getValue(gVector *V, PetscInt i);

std::vector<int> _typesOfUnknowns(struct DofData *D, Mat A,
                                  std::map<int, std::vector<PetscInt> > &rows);
// A field of the fieldsplit preconditioner: a name and its types of Dofs
struct DofField {
  std::string name;
  std::vector<int> types;
};
std::vector<DofField> _fieldsOfTypes(const std::vector<int> &types);
void _setDefaultOption(const std::string &name, const std::string &value);
void _setBoomerAMGOptions(const std::string &prefix);
// the kind of the unknowns of a type of Dofs for -getdp_solver auto
enum DofKind { DOF_KIND_OTHER, DOF_KIND_NODE, DOF_KIND_EDGE, DOF_KIND_HIGH };
DofKind _kindOfDofType(int numType);
#if defined(PETSC_HAVE_HYPRE) && !defined(PETSC_USE_COMPLEX)
void _setAutoFieldOptions(const std::string &prefix, const DofField &field,
                          PetscInt n, MPI_Comm comm);
void _setRestOptions(const std::string &prefix, PetscInt n, MPI_Comm comm);
#endif

// ---- LinAlg_PETSC_AMS.cpp (they do nothing without hypre)

bool _isHypre(PC pc);
bool _needsAMSSetup(PC pc);
void _setupAMS(struct DofData *D, PC pc, Mat A,
               const AMSField *field = nullptr);
void _setupAMSOfFields(struct DofData *D, KSP ksp, PC pc, Mat A);
bool _usesAMS(KSP ksp);
void _gaugeOnTreeForAMS(PC pc, gVector *X);
void _cleanRHSForAMS(PC pc, gVector *B);
bool _cleansRHSForAMS(KSP ksp);
void _cleanRHSForAMSInRows(PC amsPC, Mat A, IS rows, const char *name);

// ---- LinAlg_PETSC_PRESB.cpp (they do nothing without hypre in real arithmetic)

bool _autoSolverPRESB(struct DofData *D, KSP ksp, Mat A);
bool _isPRESB(PC pc);
void _setupPRESB(struct DofData *D, KSP ksp, PC pc, Mat A);
PC _innerPCOfPRESB(PC pc);

// ---- LinAlg_PETSC_DDM.cpp

void _clearSubdomainMatrices();
bool _subdomainMatrixChanged(int generation, gMatrix *A);
void _setMeshOverlapSubdomains(gMatrix *A, PC pc, int *generation);
KSP _createSubdomainSolver(Mat M, const std::string &prefix);

// A direct solver of a subdomain (see _createSubdomainSolver) with its work
// space, for several right-hand sides at once: _setNumberOfRHS creates the
// right-hand sides F and the solutions U (dense, of p columns), if they do not
// have this number of columns yet, and _solveSubdomain solves for F
struct _SubdomainSolver {
  KSP ksp = NULL;
  Mat F = NULL, U = NULL;
};
void _setNumberOfRHS(_SubdomainSolver &s, PetscInt p);
void _solveSubdomain(_SubdomainSolver &s);
void _destroySubdomainSolver(_SubdomainSolver &s);

// The matrix of the subdomain of this rank with its transmission conditions,
// for the last generation of the system of A, on the global equations rows
// (sorted, those of the auxiliary unknowns being last, from the number of
// unknowns of the system), and the transmission terms of the interface with
// each neighbor (by position in rows); returns false if there is none
bool _getSubdomainWithInterfaces(gMatrix *A, Mat *M,
                                 std::vector<PetscInt> **rows,
                                 std::map<int, _Storage> **interfaces,
                                 int *generation);

// ---- LinAlg_PETSC_OSM.cpp

bool _useSubstructured(gMatrix *A);
KSP _solveSubstructured(gMatrix *A, const std::vector<Vec> &B,
                        const std::vector<Vec> &X);
void _clearSubstructured();

#endif

#endif
