// GetDP - Copyright (C) 1997-2027 P. Dular and C. Geuzaine, University of Liège
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#ifndef LIN_ALG_H
#define LIN_ALG_H

#include <vector>
#include <stdio.h>
#include <map>
#include <string>
#include "GetDPConfig.h"

// GetDP accesses scalars (real or complex double precision values), vectors
// and matrices only through the routines below, which each solver interface
// defines: Sparskit (LinAlg_SPARSKIT.cpp), PETSc (LinAlg_PETSC.cpp, with
// LinAlg_PETSC_AMS.cpp and LinAlg_PETSC_DDM.cpp) or none (LinAlg.cpp).
//
// A scalar is complex (gSCALAR_SIZE == 2) only with a PETSc built with complex
// arithmetic; see DofData.h for how the real and imaginary parts of the
// unknowns are stored in either case.
//
// A matrix or a vector keeps the system it was created for (D), which gives
// its distribution over the ranks, the dummy Dofs whose entries are not added,
// and the equations whose rows are added apart.

struct DofData;

#if defined(HAVE_SPARSKIT)

#include "Sparskit.h"
#define gSCALAR_SIZE 1
#define gCOMPLEX_INCREMENT 2
typedef struct {
  double s;
} gScalar;
typedef struct {
  Matrix M;
  struct DofData *D;
} gMatrix;
typedef struct {
  int N;
  double *V;
  struct DofData *D;
} gVector;
typedef struct {
  Solver_Params Params;
} gSolver;

#elif defined(HAVE_PETSC)

#include "petsc.h"
#if(PETSC_VERSION_MAJOR < 3) ||                                                \
  ((PETSC_VERSION_MAJOR == 3) && (PETSC_VERSION_MINOR < 12))
#error "GetDP requires PETSc 3.12 or newer"
#endif
#include "petscksp.h"
#include "petscsnes.h"
#if defined(PETSC_USE_COMPLEX)
#define gSCALAR_SIZE 2
#define gCOMPLEX_INCREMENT 1
#else
#define gSCALAR_SIZE 1
#define gCOMPLEX_INCREMENT 2
#endif
typedef struct {
  PetscScalar s;
} gScalar;
typedef struct {
  Mat M;
  struct DofData *D;
} gMatrix;
// The entries of a vector that the rank owns (V) and, if the vector is
// distributed, those of the other ranks that the rank reads (its ghosts: Vseq,
// described by G)
struct gGhosts;
typedef struct {
  Vec V, Vseq;
  struct gGhosts *G;
  struct DofData *D;
  long num; // creation number, if it has ghosts (see _seqStale)
} gVector;
// The linear and nonlinear solvers of a system, by solver index, and what
// they keep from one solve to the next (see LinAlg_PETSC.cpp)
struct gSolverState;
typedef struct {
  KSP ksp[10];
  SNES snes[10];
  struct gSolverState *state;
} gSolver;
// Reports the error of a PETSc or SLEPc call, if any (ierr != 0): with an
// error, or a warning inside TimeLoopAdaptive (see LinAlg_PETSC.cpp)
void _try(int ierr);

#else

#define gSCALAR_SIZE 1
#define gCOMPLEX_INCREMENT 2
typedef struct {
  double s;
} gScalar;
typedef struct {
  double **m;
} gMatrix;
typedef struct {
  double *m;
} gVector;
typedef struct {
  int dummy;
} gSolver;

#endif

// The command line options of the solver are read from argv
void LinAlg_InitializeSolver(int *argc, char ***argv);
void LinAlg_FinalizeSolver(void);

// Each rank works on its own (Self), or all the ranks work together (World,
// the default)
void LinAlg_SetCommSelf();
void LinAlg_SetCommWorld();

// SolverDataFileName is the parameter file of Sparskit (not used with PETSc),
// and opt a string of PETSc command line options (not used with Sparskit)
void LinAlg_CreateSolver(gSolver *Solver, const char *SolverDataFileName);
void LinAlg_SetSolverOptions(const std::string &opt);
// A vector of n entries and a matrix of n rows and m columns of the system D;
// a sequential vector is not distributed over the ranks
void LinAlg_CreateVector(gVector *V, struct DofData *D, long long n,
                         bool sequential = false);
void LinAlg_CreateMatrix(gMatrix *M, struct DofData *D, long long n,
                         long long m);

void LinAlg_DestroySolver(gSolver *Solver);
void LinAlg_DestroyVector(gVector *V);
void LinAlg_DestroyMatrix(gMatrix *M);
// Empties the matrix for a new assembly: as a destruction followed by a
// creation, but what can be used again is kept
void LinAlg_RecreateMatrix(gMatrix *M, long long n, long long m);

// Copies the first argument in the second one
void LinAlg_CopyVector(gVector *V1, gVector *V2);
void LinAlg_CopyMatrix(gMatrix *M1, gMatrix *M2);

void LinAlg_SwapVector(gVector *V1, gVector *V2);

void LinAlg_ZeroScalar(gScalar *S);
void LinAlg_ZeroVector(gVector *V);
void LinAlg_ZeroMatrix(gMatrix *M);

// Input and output, in text (Scan, Print) or in binary (Read, Write). With
// matlab, Print writes the variable varName in the Matlab file fileName
// instead.
void LinAlg_ScanScalar(FILE *file, gScalar *S);
void LinAlg_ScanVector(FILE *file, gVector *V);

void LinAlg_ReadVector(FILE *file, gVector *V);

void LinAlg_PrintScalar(FILE *file, gScalar *S);
void LinAlg_PrintVector(FILE *file, gVector *V, bool matlab = false,
                        const char *fileName = "vector.m",
                        const char *varName = "Vec_0");
void LinAlg_PrintMatrix(FILE *file, gMatrix *M, bool matlab = false,
                        const char *fileName = "matrix.m",
                        const char *varName = "Mat_0");

void LinAlg_WriteVector(FILE *file, gVector *V);
// Appends to text the entries of the vector that the rank owns, as
// LinAlg_WriteVector (binary) or LinAlg_PrintVector do. Returns true if the
// vector is distributed over the ranks; the text has all its entries
// otherwise.
bool LinAlg_PrintOwnedEntries(gVector *V, bool binary, std::string &text);

void LinAlg_GetVectorSize(gVector *V, long long *i);
// The entries of the vector and the rows of the matrix that the rank owns: low
// to high - 1
void LinAlg_GetLocalVectorRange(gVector *V, long long *low, long long *high);
void LinAlg_GetLocalMatrixRange(gMatrix *M, long long *low, long long *high);

// In a vector, a complex value d1 + i d2 is the entry i with complex scalars,
// and two entries otherwise: its real part (i) and its imaginary part (j).
//
// A rank gets the entries that it owns and its ghosts.
void LinAlg_GetDoubleInScalar(double *d, gScalar *S);
void LinAlg_GetComplexInScalar(double *d1, double *d2, gScalar *S);
void LinAlg_GetScalarInVector(gScalar *S, gVector *V, long long i);
void LinAlg_GetDoubleInVector(double *d, gVector *V, long long i);
void LinAlg_GetAbsDoubleInVector(double *d, gVector *V, long long i);
void LinAlg_GetComplexInVector(double *d1, double *d2, gVector *V, long long i,
                               long long j);

// A rank only sets the entries that it owns (the others are ignored), except
// with OffProcess
void LinAlg_SetScalar(gScalar *S, double *d);
void LinAlg_SetScalarInVector(gScalar *S, gVector *V, long long i);
void LinAlg_SetScalarInVectorOffProcess(gScalar *S, gVector *V, long long i);
void LinAlg_SetDoubleInVector(double d, gVector *V, long long i);
void LinAlg_SetComplexInVector(double d1, double d2, gVector *V, long long i,
                               long long j);

void LinAlg_AddScalarInVector(gScalar *S, gVector *V, long long i);
void LinAlg_AddDoubleInVector(double d, gVector *V, long long i);
void LinAlg_AddComplexInVector(double d1, double d2, gVector *V, long long i,
                               long long j);
void LinAlg_AddDoubleInMatrix(double d, gMatrix *M, long long i, long long j);
// Adds n entries to row i, given in the order of their columns (the same
// column can be given several times); im is NULL for real values, and can only
// be given with complex scalars
void LinAlg_AddRowInMatrix(gMatrix *M, long long i, int n,
                           const long long *cols, const double *re,
                           const double *im);
// Adds d1 + i d2 to the entry (i, j) with complex scalars, and otherwise d1 to
// the entries (i, j) and (k, l), -d2 to (i, l) and d2 to (k, j)
void LinAlg_AddComplexInMatrix(double d1, double d2, gMatrix *M, long long i,
                               long long j, long long k, long long l);

// Sums, differences and products. The result is the last argument:
// - V3 = V1 + V2, V3 = V1 + d V2 and V3 = V1 - V2 (and the same sums of
//   matrices), where V3 is V1 or V2;
// - V3 = alpha V1 + beta V2;
// - S2 = d S1, and d3 + i d4 = (d1 + i d2) S;
// - V2 = d V1 and M2 = d M1, in place (V2 is V1, M2 is M1);
// - V2 = M V1, where V2 is not V1.
void LinAlg_AddVectorVector(gVector *V1, gVector *V2, gVector *V3);
void LinAlg_AddVectorProdVectorDouble(gVector *V1, gVector *V2, double d,
                                      gVector *V3);
void LinAlg_AddProdVectorDoubleProdVectorDouble(double alpha, gVector *V1,
                                                double beta, gVector *V2,
                                                gVector *V3);
void LinAlg_AddMatrixMatrix(gMatrix *M1, gMatrix *M2, gMatrix *M3);
void LinAlg_AddMatrixProdMatrixDouble(gMatrix *M1, gMatrix *M2, double d,
                                      gMatrix *M3);

void LinAlg_SubVectorVector(gVector *V1, gVector *V2, gVector *V3);

void LinAlg_ProdScalarDouble(gScalar *S1, double d, gScalar *S2);
void LinAlg_ProdScalarComplex(gScalar *S, double d1, double d2, double *d3,
                              double *d4);
void LinAlg_ProdVectorDouble(gVector *V1, double d, gVector *V2);
void LinAlg_ProdMatrixVector(gMatrix *M, gVector *V1, gVector *V2);
void LinAlg_ProdMatrixDouble(gMatrix *M1, double d, gMatrix *M2);
// Sets the entries of the dummy Dofs to zero
void LinAlg_DummyVector(gVector *V);

void LinAlg_VectorNorm2(gVector *V1, double *norm);
void LinAlg_VectorNormInf(gVector *V1, double *norm);

// Called by all the ranks once the entries are set or added
void LinAlg_AssembleMatrix(gMatrix *M);
void LinAlg_AssembleVector(gVector *V);
// Updates the ghosts of the vectors that changed (called by all the ranks)
void LinAlg_UpdateGhosts();
// All the entries of a vector, on the first rank (called by all the ranks)
void LinAlg_GetVectorOnFirstRank(gVector *V, std::vector<gScalar> &values);
// Called before and after the terms of an element are assembled: the entries
// added to the vectors in between can be summed, and added by the flush
void LinAlg_StartElementCache();
void LinAlg_FlushElementCache();

// The local matrix of the subdomain of the rank (its part of the mesh and the
// overlap), for the domain decomposition preconditioners: with natural
// (Neumann) conditions on its boundary for the GenEO coarse space of PCHPDDM,
// or with the transmission conditions of the formulation for the optimized
// restricted additive Schwarz method (ORAS). See LinAlg_PETSC_DDM.cpp.
//
// Between Start and End, the entries that a generation adds to the matrix A of
// the system D (and to its Jacobian matrix Jac, if not NULL) are also added to
// the local matrix. Start returns false if no local matrix is needed; A is
// NULL for a generation that does not build the whole matrix, and transmission
// tells if the formulation has transmission conditions.
bool LinAlg_StartSubdomainMatrix(struct DofData *D, gMatrix *A, gMatrix *Jac,
                                 bool transmission);
void LinAlg_EndSubdomainMatrix();
// Whether a local matrix is being assembled
bool LinAlg_AssemblesSubdomainMatrix();
// The entries added while only is set go to the local matrix alone: those of
// the elements of the subdomain that the rank does not assemble, and of the
// terms on its boundary
void LinAlg_SubdomainMatrixOnly(bool only);
// The entries added while transmission is set are those of the transmission
// conditions: those of the interface with the rank neighbor for the
// substructured solver, neighbor being -1 otherwise
void LinAlg_SubdomainTransmissionTerms(bool transmission, int neighbor);
// The entries added next are those of the block k > 0 of the system
// (MatrixIndex): they go to the local matrix of the block, and only to it if
// the block is kept apart from the system (SetSolverMatrix); k = 0 for the
// other terms
void LinAlg_SubdomainBlock(int k, bool apart);

// Solves A X = B with the linear solver solverIndex (0 to 9) of the solver;
// SolveAgain keeps the preconditioner (e.g. the factorization) of the previous
// solve
void LinAlg_Solve(gMatrix *A, gVector *B, gSolver *Solver, gVector *X,
                  int solverIndex = 0);
void LinAlg_SolveAgain(gMatrix *A, gVector *B, gSolver *Solver, gVector *X,
                       int solverIndex = 0);
// Solves A X[i] = B[i] for several right-hand sides at once
void LinAlg_SolveMultiple(gMatrix *A, std::vector<gVector> &B, gSolver *Solver,
                          std::vector<gVector *> &X, int solverIndex = 0);

// Solves the nonlinear system of residual R = A(X) X - B and Jacobian matrix
// Jac with the nonlinear solver solverIndex (0 to 9) of the solver (PETSc
// only); returns 0 if the solver did not converge, 1 otherwise
int LinAlg_SolveNL(gMatrix *A, gVector *B, gMatrix *Jac, gVector *R,
                   gSolver *Solver, gVector *X, int solverIndex = 0);

#endif
