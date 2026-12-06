// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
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

// GetDP only uses a predefined set of access routines to scalars (double
// precision floating point real or complex values), vectors of scalars and
// matrices of scalars. These routines are redefined for each solver interface,
// currently Sparskit (LinAlg_SPARSKIT.cpp) and PETSc (LinAlg_PETSC.cpp). A
// scalar is complex (gSCALAR_SIZE == 2) only with a PETSc built with complex
// arithmetic; see DofData.h for how the real and imaginary parts of the
// unknowns are stored in either case.
//
// A matrix or a vector is created for a system (struct DofData), which it
// keeps (D): the system gives its distribution over the ranks, the dummy Dofs
// whose entries are not added, and the equations whose rows are added apart.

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
// a vector: the entries owned by the rank (V) and, if it is distributed, the
// entries of the other ranks that the rank reads (Vseq, described by G)
struct gGhosts;
typedef struct {
  Vec V, Vseq;
  struct gGhosts *G;
  struct DofData *D;
} gVector;
typedef struct {
  KSP ksp[10];
  SNES snes[10];
} gSolver;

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

void LinAlg_InitializeSolver(int *argc, char ***argv);
void LinAlg_FinalizeSolver(void);

void LinAlg_SetCommSelf();
void LinAlg_SetCommWorld();

void LinAlg_CreateSolver(gSolver *Solver, const char *SolverDataFileName);
void LinAlg_SetGlobalSolverOptions(const std::string &opt);
// a vector of n entries and a matrix of n rows and m columns of the system D;
// a sequential vector is not distributed over the ranks
void LinAlg_CreateVector(gVector *V, struct DofData *D, int n,
                         bool sequential = false);
void LinAlg_CreateMatrix(gMatrix *M, struct DofData *D, int n, int m);

void LinAlg_DestroySolver(gSolver *Solver);
void LinAlg_DestroyVector(gVector *V);
void LinAlg_DestroyMatrix(gMatrix *M);
void LinAlg_RecreateMatrix(gMatrix *M, int n, int m);

void LinAlg_CopyScalar(gScalar *S1, gScalar *S2);
void LinAlg_CopyVector(gVector *V1, gVector *V2);
void LinAlg_CopyMatrix(gMatrix *M1, gMatrix *M2);

void LinAlg_SwapVector(gVector *V1, gVector *V2);

void LinAlg_ZeroScalar(gScalar *S);
void LinAlg_ZeroVector(gVector *V);
void LinAlg_ZeroMatrix(gMatrix *M);

void LinAlg_ScanScalar(FILE *file, gScalar *S);
void LinAlg_ScanVector(FILE *file, gVector *V);
void LinAlg_ScanMatrix(FILE *file, gMatrix *M);

void LinAlg_ReadScalar(FILE *file, gScalar *S);
void LinAlg_ReadVector(FILE *file, gVector *V);
void LinAlg_ReadMatrix(FILE *file, gMatrix *M);

void LinAlg_PrintScalar(FILE *file, gScalar *S);
void LinAlg_PrintVector(FILE *file, gVector *V, bool matlab = false,
                        const char *fileName = "vector.m",
                        const char *varName = "Vec_0");
void LinAlg_PrintMatrix(FILE *file, gMatrix *M, bool matlab = false,
                        const char *fileName = "matrix.m",
                        const char *varName = "Mat_0");

void LinAlg_WriteScalar(FILE *file, gScalar *S);
void LinAlg_WriteVector(FILE *file, gVector *V);
// Appends to text the entries of the vector that this rank owns, as
// LinAlg_WriteVector (binary) or LinAlg_PrintVector do, and returns true if
// the vector is distributed over the ranks (all its entries otherwise).
bool LinAlg_PrintOwnedEntries(gVector *V, bool binary, std::string &text);
void LinAlg_WriteMatrix(FILE *file, gMatrix *M);

void LinAlg_GetVectorSize(gVector *V, int *i);
void LinAlg_GetLocalVectorRange(gVector *V, int *low, int *high);
void LinAlg_GetMatrixSize(gMatrix *M, int *i, int *j);
void LinAlg_GetLocalMatrixRange(gMatrix *M, int *low, int *high);
void LinAlg_GetDoubleInScalar(double *d, gScalar *S);
void LinAlg_GetComplexInScalar(double *d1, double *d2, gScalar *S);
void LinAlg_GetScalarInVector(gScalar *S, gVector *V, int i);
void LinAlg_GetDoubleInVector(double *d, gVector *V, int i);
void LinAlg_GetAbsDoubleInVector(double *d, gVector *V, int i);
void LinAlg_GetComplexInVector(double *d1, double *d2, gVector *V, int i,
                               int j);
void LinAlg_GetScalarInMatrix(gScalar *S, gMatrix *M, int i, int j);
void LinAlg_GetDoubleInMatrix(double *d, gMatrix *M, int i, int j);
void LinAlg_GetComplexInMatrix(double *d1, double *d2, gMatrix *M, int i, int j,
                               int k, int l);
void LinAlg_GetColumnInMatrix(gMatrix *M, int col, gVector *V1);

void LinAlg_SetScalar(gScalar *S, double *d);
void LinAlg_SetVector(gVector *V, double *v);
void LinAlg_SetScalarInVector(gScalar *S, gVector *V, int i);
void LinAlg_SetScalarInVectorOffProcess(gScalar *S, gVector *V, int i);
void LinAlg_SetDoubleInVector(double d, gVector *V, int i);
void LinAlg_SetComplexInVector(double d1, double d2, gVector *V, int i, int j);

void LinAlg_AddScalarScalar(gScalar *S1, gScalar *S2, gScalar *S3);
void LinAlg_AddScalarInVector(gScalar *S, gVector *V, int i);
void LinAlg_AddDoubleInVector(double d, gVector *V, int i);
void LinAlg_AddComplexInVector(double d1, double d2, gVector *V, int i, int j);
void LinAlg_AddScalarInMatrix(gScalar *S, gMatrix *M, int i, int j);
void LinAlg_AddDoubleInMatrix(double d, gMatrix *M, int i, int j);
// adds n entries to row i, given in the order of their columns (the same
// column can be given several times); im is NULL for real values, and can only
// be given with complex scalars (gSCALAR_SIZE == 2)
void LinAlg_AddRowInMatrix(gMatrix *M, int i, int n, const int *cols,
                           const double *re, const double *im);
void LinAlg_AddComplexInMatrix(double d1, double d2, gMatrix *M, int i, int j,
                               int k, int l);
void LinAlg_AddVectorVector(gVector *V1, gVector *V2, gVector *V3);
void LinAlg_AddVectorProdVectorDouble(gVector *V1, gVector *V2, double d,
                                      gVector *V3);
void LinAlg_AddProdVectorDoubleProdVectorDouble(double alpha, gVector *V1,
                                                double beta, gVector *V2,
                                                gVector *V3);
void LinAlg_AddMatrixMatrix(gMatrix *M1, gMatrix *M2, gMatrix *M3);
void LinAlg_AddMatrixProdMatrixDouble(gMatrix *M1, gMatrix *M2, double d,
                                      gMatrix *M3);

void LinAlg_SubScalarScalar(gScalar *S1, gScalar *S2, gScalar *S3);
void LinAlg_SubVectorVector(gVector *V1, gVector *V2, gVector *V3);
void LinAlg_SubMatrixMatrix(gMatrix *M1, gMatrix *M2, gMatrix *M3);

void LinAlg_ProdScalarScalar(gScalar *S1, gScalar *S2, gScalar *S3);
void LinAlg_ProdScalarDouble(gScalar *S1, double d, gScalar *S2);
void LinAlg_ProdScalarComplex(gScalar *S, double d1, double d2, double *d3,
                              double *d4);
void LinAlg_ProdVectorScalar(gVector *V1, gScalar *S, gVector *V2);
void LinAlg_ProdVectorDouble(gVector *V1, double d, gVector *V2);
void LinAlg_ProdVectorComplex(gVector *V1, double d1, double d2, gVector *V2);
void LinAlg_ProdVectorVector(gVector *V1, gVector *V2, double *d);
void LinAlg_ProdMatrixVector(gMatrix *M, gVector *V1, gVector *V2);
void LinAlg_ProdMatrixScalar(gMatrix *M1, gScalar *S, gMatrix *M2);
void LinAlg_ProdMatrixDouble(gMatrix *M1, double d, gMatrix *M2);
void LinAlg_ProdMatrixComplex(gMatrix *M1, double d1, double d2, gMatrix *M2);
void LinAlg_DummyVector(gVector *V);

void LinAlg_DivScalarScalar(gScalar *S1, gScalar *S2, gScalar *S3);
void LinAlg_DivScalarDouble(gScalar *S1, double d, gScalar *S2);

void LinAlg_VectorNorm2(gVector *V1, double *norm);
void LinAlg_VectorNormInf(gVector *V1, double *norm);

void LinAlg_AssembleMatrix(gMatrix *M);
void LinAlg_AssembleVector(gVector *V);
// update the entries of the other ranks that the ranks read (their ghosts)
void LinAlg_UpdateGhosts();
// all the entries of a vector, on the first rank (called by all the ranks)
void LinAlg_GetVectorOnFirstRank(gVector *V, std::vector<gScalar> &values);
void LinAlg_StartElementCache();
void LinAlg_FlushElementCache();

// The local matrix of the subdomain of this rank, with the overlap of the mesh
// partitions: its matrix with natural (Neumann) conditions on its boundary,
// for the GenEO coarse space of PCHPDDM, or with the transmission conditions
// of the formulation on it (terms on OverlapBoundary groups, transmission
// set), for the optimized restricted additive Schwarz method (ORAS, PCASM).
// The entries that a generation adds to the matrix A of the system D (and to
// its Jacobian matrix Jac, if not NULL, the system then solved being A + Jac)
// between LinAlg_StartSubdomainMatrix and LinAlg_EndSubdomainMatrix are also
// added to it, and so are, only to it, those of the elements of the subdomain
// that the rank does not assemble and of the terms on its boundary (between
// LinAlg_SubdomainMatrixOnly(true) and (false)). LinAlg_StartSubdomainMatrix
// returns false if the matrix is not needed; LinAlg_AssemblesSubdomainMatrix
// tells if one is being assembled.
bool LinAlg_StartSubdomainMatrix(struct DofData *D, gMatrix *A, gMatrix *Jac,
                                 bool transmission);
void LinAlg_EndSubdomainMatrix();
bool LinAlg_AssemblesSubdomainMatrix();
void LinAlg_SubdomainMatrixOnly(bool only);
// (the terms of the transmission conditions, between
// LinAlg_SubdomainTransmissionTerms(true) and (false))
void LinAlg_SubdomainTransmissionTerms(bool transmission);
// (the terms of the block k > 0 of the system (MatrixIndex), which go to the
// local matrix of the block, and only to it if the block is kept apart from
// the system (SetSolverMatrix); k = 0 for the other terms)
void LinAlg_SubdomainBlock(int k, bool apart);

void LinAlg_Solve(gMatrix *A, gVector *B, gSolver *Solver, gVector *X,
                  int solverIndex = 0);
void LinAlg_SolveAgain(gMatrix *A, gVector *B, gSolver *Solver, gVector *X,
                       int solverIndex = 0);

void LinAlg_SolveNL(gMatrix *A, gVector *B, gMatrix *Jac, gVector *R,
                    gSolver *Solver, gVector *X, int solverIndex = 0);

#endif
