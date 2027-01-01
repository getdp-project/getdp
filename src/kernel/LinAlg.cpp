// GetDP - Copyright (C) 1997-2027 P. Dular and C. Geuzaine, University of Liège
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include "GetDPConfig.h"
#include "LinAlg.h"
#include "Message.h"

// default dummy solver interface

#if !defined(HAVE_PETSC) && !defined(HAVE_SPARSKIT)

#define err Message::Error("No solver is compiled in this version of GetDP")

void LinAlg_InitializeSolver(int *argc, char ***argv) {}
void LinAlg_FinalizeSolver() {}
void LinAlg_SetCommSelf() {}
void LinAlg_SetCommWorld() {}
void LinAlg_CreateSolver(gSolver *Solver, const char *SolverDataFileName)
{
  err;
}
void LinAlg_SetSolverOptions(const std::string &opt) { err; }
void LinAlg_CreateVector(gVector *V, struct DofData *D, long long n,
                         bool sequential)
{ err; }
void LinAlg_CreateMatrix(gMatrix *M, struct DofData *D, long long n,
                         long long m)
{ err; }
void LinAlg_RecreateMatrix(gMatrix *M, long long n, long long m) { err; }
void LinAlg_StartElementCache() {}
bool LinAlg_StartSubdomainMatrix(struct DofData *D, gMatrix *A, gMatrix *Jac,
                                 bool transmission)
{ return false; }
void LinAlg_EndSubdomainMatrix() {}
bool LinAlg_AssemblesSubdomainMatrix() { return false; }
void LinAlg_SubdomainMatrixOnly(bool only) {}
void LinAlg_SubdomainTransmissionTerms(bool transmission, int neighbor) {}
void LinAlg_SubdomainBlock(int k, bool apart) {}
void LinAlg_FlushElementCache() {}
void LinAlg_DestroySolver(gSolver *Solver) { err; }
void LinAlg_DestroyVector(gVector *V) { err; }
void LinAlg_DestroyMatrix(gMatrix *M) { err; }
void LinAlg_CopyVector(gVector *V1, gVector *V2) { err; }
void LinAlg_SwapVector(gVector *V1, gVector *V2) { err; }
void LinAlg_CopyMatrix(gMatrix *M1, gMatrix *M2) { err; }
void LinAlg_ZeroScalar(gScalar *S) { err; }
void LinAlg_ZeroVector(gVector *V) { err; }
void LinAlg_ZeroMatrix(gMatrix *M) { err; }
void LinAlg_ScanScalar(FILE *file, gScalar *S) { err; }
void LinAlg_ScanVector(FILE *file, gVector *V) { err; }
void LinAlg_ReadVector(FILE *file, gVector *V) { err; }
void LinAlg_PrintScalar(FILE *file, gScalar *S) { err; }
void LinAlg_PrintVector(FILE *file, gVector *V, bool matlab,
                        const char *fileName, const char *varName)
{
  err;
}
void LinAlg_PrintMatrix(FILE *file, gMatrix *M, bool matlab,
                        const char *fileName, const char *varName)
{
  err;
}
void LinAlg_WriteVector(FILE *file, gVector *V) { err; }
bool LinAlg_PrintOwnedEntries(gVector *V, bool binary, std::string &text)
{
  err;
  return false;
}
void LinAlg_GetVectorSize(gVector *V, long long *i) { err; }
void LinAlg_GetLocalVectorRange(gVector *V, long long *low, long long *high)
{ err; }
void LinAlg_GetLocalMatrixRange(gMatrix *M, long long *low, long long *high)
{ err; }
void LinAlg_GetDoubleInScalar(double *d, gScalar *S) { err; }
void LinAlg_GetComplexInScalar(double *d1, double *d2, gScalar *S) { err; }
void LinAlg_GetScalarInVector(gScalar *S, gVector *V, long long i) { err; }
void LinAlg_GetDoubleInVector(double *d, gVector *V, long long i) { err; }
void LinAlg_GetAbsDoubleInVector(double *d, gVector *V, long long i) { err; }
void LinAlg_GetComplexInVector(double *d1, double *d2, gVector *V, long long i,
                               long long j)
{
  err;
}
void LinAlg_SetScalar(gScalar *S, double *d) { err; }
void LinAlg_SetScalarInVector(gScalar *S, gVector *V, long long i) { err; }
void LinAlg_SetScalarInVectorOffProcess(gScalar *S, gVector *V, long long i)
{ err; }
void LinAlg_SetDoubleInVector(double d, gVector *V, long long i) { err; }
void LinAlg_SetComplexInVector(double d1, double d2, gVector *V, long long i,
                               long long j)
{
  err;
}
void LinAlg_DummyVector(gVector *V) { err; }
void LinAlg_AddScalarInVector(gScalar *S, gVector *V, long long i) { err; }
void LinAlg_AddDoubleInVector(double d, gVector *V, long long i) { err; }
void LinAlg_AddComplexInVector(double d1, double d2, gVector *V, long long i,
                               long long j)
{
  err;
}
void LinAlg_AddDoubleInMatrix(double d, gMatrix *M, long long i, long long j)
{ err; }
void LinAlg_AddRowInMatrix(gMatrix *M, long long i, int n,
                           const long long *cols, const double *re,
                           const double *im)
{
  err;
}
void LinAlg_AddComplexInMatrix(double d1, double d2, gMatrix *M, long long i,
                               long long j, long long k, long long l)
{
  err;
}
void LinAlg_AddVectorVector(gVector *V1, gVector *V2, gVector *V3) { err; }
void LinAlg_AddVectorProdVectorDouble(gVector *V1, gVector *V2, double d,
                                      gVector *V3)
{
  err;
}
void LinAlg_AddProdVectorDoubleProdVectorDouble(double alpha, gVector *V1,
                                                double beta, gVector *V2,
                                                gVector *V3)
{
  err;
}
void LinAlg_AddMatrixMatrix(gMatrix *M1, gMatrix *M2, gMatrix *M3) { err; }
void LinAlg_AddMatrixProdMatrixDouble(gMatrix *M1, gMatrix *M2, double d,
                                      gMatrix *M3)
{
  err;
}
void LinAlg_SubVectorVector(gVector *V1, gVector *V2, gVector *V3) { err; }
void LinAlg_ProdScalarDouble(gScalar *S1, double d, gScalar *S2) { err; }
void LinAlg_ProdScalarComplex(gScalar *S, double d1, double d2, double *d3,
                              double *d4)
{
  err;
}
void LinAlg_ProdVectorDouble(gVector *V1, double d, gVector *V2) { err; }
void LinAlg_ProdMatrixVector(gMatrix *M, gVector *V1, gVector *V2) { err; }
void LinAlg_ProdMatrixDouble(gMatrix *M1, double d, gMatrix *M2) { err; }
void LinAlg_VectorNorm2(gVector *V1, double *norm) { err; }
void LinAlg_VectorNormInf(gVector *V1, double *norm) { err; }
void LinAlg_AssembleMatrix(gMatrix *M) { err; }
void LinAlg_AssembleVector(gVector *V) { err; }
void LinAlg_UpdateGhosts() {}
void LinAlg_GetVectorOnFirstRank(gVector *V, std::vector<gScalar> &values) { err; }
void LinAlg_Solve(gMatrix *A, gVector *B, gSolver *Solver, gVector *X,
                  int solverIndex)
{
  err;
}
void LinAlg_SolveAgain(gMatrix *A, gVector *B, gSolver *Solver, gVector *X,
                       int solverIndex)
{
  err;
}
void LinAlg_SolveMultiple(gMatrix *A, std::vector<gVector> &B, gSolver *Solver,
                          std::vector<gVector *> &X, int solverIndex)
{
  err;
}
int LinAlg_SolveNL(gMatrix *A, gVector *B, gMatrix *J, gVector *R,
                   gSolver *Solver, gVector *X, int solverIndex)
{
  err;
  return 0;
}

#endif
