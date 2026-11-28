// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.
//
// Contributor(s):
//   Johan Gyselinck
//

#include "SolvingOperations.h"
#include "ProData.h"
#include "DofData.h"
#include "Cal_AssembleTerm.h"
#include "Message.h"
#include <math.h>

#define SQU(a) ((a) * (a))

extern struct CurrentData Current;

static int Warning_Dt = 0, Warning_DtStatic = 0;
static int Warning_DtDt = 0, Warning_DtDtStatic = 0, Warning_DtDtFirstOrder = 0;

/* ------------------------------------------------------------------------ */
/*  Matrices and vectors of GenerateSeparate                                */
/* ------------------------------------------------------------------------ */

// Creates the k-th matrix of GenerateSeparate (M1 to M7) and its vectors, if
// they do not exist yet. They are created the first time a term is assembled
// in them: which ones exist tells e.g. the eigensolvers the kind of problem.
void Cal_GetSeparate(struct DofData *D, int k, gMatrix **M, gVector **m,
                     List_T ***ms)
{
  gMatrix *Ms[8] = {NULL,   &D->M1, &D->M2, &D->M3,
                    &D->M4, &D->M5, &D->M6, &D->M7};
  gVector *vs[8] = {NULL,   &D->m1, &D->m2, &D->m3,
                    &D->m4, &D->m5, &D->m6, &D->m7};
  List_T **ls[8] = {NULL,    &D->m1s, &D->m2s, &D->m3s,
                    &D->m4s, &D->m5s, &D->m6s, &D->m7s};
  *M = Ms[k];
  *m = vs[k];
  *ms = ls[k];
}

void Cal_InitSeparate(int k)
{
  struct DofData *D = Current.DofData;
  if(D->Flag_Init[k]) return;
  D->Flag_Init[k] = 1;
  gMatrix *M;
  gVector *m;
  List_T **ms;
  Cal_GetSeparate(D, k, &M, &m, &ms);
  LinAlg_CreateMatrix(M, &D->Solver, D->NbrDof, D->NbrDof);
  LinAlg_CreateVector(m, &D->Solver, D->NbrDof);
  LinAlg_ZeroMatrix(M);
  LinAlg_ZeroVector(m);
  *ms = List_Create(10, 10, sizeof(gVector));
  for(int i = 0; i < List_Nbr(D->TimeFunctionIndex); i++) {
    gVector v;
    LinAlg_CreateVector(&v, &D->Solver, D->NbrDof);
    LinAlg_ZeroVector(&v);
    List_Add(*ms, &v);
  }
}

// The matrix of GenerateSeparate in which a term with the given type of time
// derivative is assembled (0 if none)
int Cal_GetSeparateIndex(int TypeTimeDerivative)
{
  switch(TypeTimeDerivative) {
  case NODT_:
  case NEVERDT_: return 1;
  case DTDOF_:
  case NLEIG6DOF_: return 2;
  case DTDTDOF_:
  case NLEIG5DOF_: return 3;
  case DTDTDTDOF_:
  case NLEIG4DOF_: return 4;
  case DTDTDTDTDOF_:
  case NLEIG3DOF_: return 5;
  case DTDTDTDTDTDOF_:
  case NLEIG2DOF_: return 6;
  case NLEIG1DOF_: return 7;
  default: return 0;
  }
}

/* ------------------------------------------------------------------------ */
/*  Jacobian matrix                                                         */
/* ------------------------------------------------------------------------ */

// The Jacobian matrix only exists once it has been generated (GenerateJac):
// the JacNL terms of a formulation are discarded as long as it does not,
// e.g. when the system is generated with Generate (they contribute to the
// Jacobian matrix only)
bool Cal_HasJacobianMatrix()
{
  static bool warned = false;
  if(Current.DofData->Flag_Init[0] >= 2) return true;
  if(!warned) {
    Message::Info(3, "Discarded JacNL term: the Jacobian matrix is not "
                     "generated (use GenerateJac)");
    warned = true;
  }
  return false;
}

/* ------------------------------------------------------------------------ */
/*  Terms assembled in a single matrix                                      */
/* ------------------------------------------------------------------------ */

// In the most common cases all that the assembly function of a term
// (Cal_AssembleTerm_NoDt, _DtDof, _DtDtDof or _JacNL, for the types of time
// derivative NODT_, DTDOF_, DTDTDOF_ and JACNL_) does with a value is to
// assemble it, times a factor, in one matrix (with Dof_AssembleInMat): in a
// static or a harmonic analysis (with a single frequency and complex
// scalars), with separate matrices, or for the Jacobian matrix. Returns that
// matrix, with its vectors, and the (complex) factor in these cases, so that
// elementary matrices can be assembled as a whole (see
// Dof_AssembleElementaryMatrix), and false otherwise.
bool Cal_GetAssembleTermMatrix(int TypeTimeDerivative, gMatrix **Mat,
                               gVector **Vec, List_T **Vecs, double Factor[2])
{
  int type = (TypeTimeDerivative == NODT_)    ? 1 :
             (TypeTimeDerivative == DTDOF_)   ? 2 :
             (TypeTimeDerivative == DTDTDOF_) ? 3 :
             (TypeTimeDerivative == JACNL_)   ? 4 :
                                                0;
  if(!type) return false;
  if(Current.NbrHar != 1 && !(Current.NbrHar == 2 && gSCALAR_SIZE == 2))
    return false;
  struct DofData *D = Current.DofData;
  Factor[0] = 1.;
  Factor[1] = 0.;
  *Vecs = NULL;
  if(type == 4) {
    // the Jacobian matrix, without right-hand side
    if(Current.TypeAssembly == ASSEMBLY_SEPARATE) return false;
    if(Current.NbrHar == 1 && Current.TypeTime == TIME_NEWMARK) return false;
    *Mat = &D->Jac;
    *Vec = NULL;
    return true;
  }
  if(Current.TypeAssembly == ASSEMBLY_SEPARATE) {
    Cal_InitSeparate(type);
    gMatrix *M[4] = {NULL, &D->M1, &D->M2, &D->M3};
    gVector *m[4] = {NULL, &D->m1, &D->m2, &D->m3};
    List_T *ms[4] = {NULL, D->m1s, D->m2s, D->m3s};
    *Mat = M[type];
    *Vec = m[type];
    *Vecs = ms[type];
    return true;
  }
  *Mat = &D->A;
  *Vec = &D->b;
  if(Current.NbrHar == 1)
    return type == 1 &&
           (Current.TypeTime == TIME_STATIC || Current.TypeTime == TIME_GEAR);
  if(type == 2) {
    Factor[0] = 0.;
    Factor[1] = D->Val_Pulsation[0];
  }
  else if(type == 3)
    Factor[0] = -SQU(D->Val_Pulsation[0]);
  return true;
}

// Adds an entry of an elementary matrix to the matrix M<n> of the separate
// assembly (and what it brings to the right-hand side, for the fixed Dofs, to
// the vectors m<n> and m<n>s). Val holds the real and imaginary parts for
// each harmonic; the Dofs of the successive harmonics follow each other in
// the list of Dofs: one Dof per harmonic with complex scalars (gSCALAR_SIZE
// == 2), two (real and imaginary parts) with real scalars.
static void Cal_AssembleInSeparate(int n, struct Dof *Equ, struct Dof *Dof,
                                   double Val[])
{
  Cal_InitSeparate(n);
  gMatrix *M;
  gVector *m;
  List_T **ms;
  Cal_GetSeparate(Current.DofData, n, &M, &m, &ms);
  for(int k = 0; k < Current.NbrHar; k += 2) {
    int incr = (gSCALAR_SIZE == 2) ? k / 2 : k;
    Dof_AssembleInMat(Equ + incr, Dof + incr, Current.NbrHar, &Val[k], M, m,
                      *ms);
  }
}

AssembleTerm_Pointer Cal_GetAssembleTermFunction(int TypeTimeDerivative)
{
  switch(TypeTimeDerivative) {
  case NODT_: return Cal_AssembleTerm_NoDt;
  case DT_: return Cal_AssembleTerm_Dt;
  case DTDOF_: return Cal_AssembleTerm_DtDof;
  case DTDT_: return Cal_AssembleTerm_DtDt;
  case DTDTDOF_: return Cal_AssembleTerm_DtDtDof;
  case DTDTDTDOF_: return Cal_AssembleTerm_DtDtDtDof;
  case DTDTDTDTDOF_: return Cal_AssembleTerm_DtDtDtDtDof;
  case DTDTDTDTDTDOF_: return Cal_AssembleTerm_DtDtDtDtDtDof;
  case JACNL_: return Cal_AssembleTerm_JacNL;
  case DTDOFJACNL_: return Cal_AssembleTerm_DtDofJacNL;
  case NEVERDT_: return Cal_AssembleTerm_NeverDt;
  case DTNL_: return Cal_AssembleTerm_DtNL;
  case NLEIG1DOF_: return Cal_AssembleTerm_NLEig1Dof;
  case NLEIG2DOF_: return Cal_AssembleTerm_NLEig2Dof;
  case NLEIG3DOF_: return Cal_AssembleTerm_NLEig3Dof;
  case NLEIG4DOF_: return Cal_AssembleTerm_NLEig4Dof;
  case NLEIG5DOF_: return Cal_AssembleTerm_NLEig5Dof;
  case NLEIG6DOF_: return Cal_AssembleTerm_NLEig6Dof;
  default: return NULL;
  }
}

/* ------------------------------------------------------------------------ */
/*  No Time Derivative                                                      */
/* ------------------------------------------------------------------------ */

void Cal_AssembleTerm_NoDt(struct Dof *Equ, struct Dof *Dof, double Val[])
{
  int k;
  double tmp[2];

  if(Current.TypeAssembly == ASSEMBLY_SEPARATE) {
    Cal_AssembleInSeparate(1, Equ, Dof, Val);
  }
  else {
    if(Current.NbrHar == 1) {
      switch(Current.TypeTime) {
      case TIME_STATIC:
        Dof_AssembleInMat(Equ, Dof, Current.NbrHar, &Val[0],
                          &Current.DofData->A, &Current.DofData->b);
        break;
      case TIME_THETA:
        tmp[0] = Val[0] * Current.Theta;
        Dof_AssembleInMat(Equ, Dof, Current.NbrHar, tmp, &Current.DofData->A,
                          &Current.DofData->b);
        tmp[0] = Val[0] * (Current.Theta - 1.);
        Dof_AssembleInVec(
          Equ, Dof, Current.NbrHar, tmp, Current.DofData->CurrentSolution - 1,
          &(Current.DofData->CurrentSolution - 1)->x, &Current.DofData->b);
        break;
      case TIME_NEWMARK:
        tmp[0] = Val[0] * Current.Beta;
        Dof_AssembleInMat(Equ, Dof, Current.NbrHar, tmp, &Current.DofData->A,
                          &Current.DofData->b);
        tmp[0] = Val[0] * (2 * Current.Beta - Current.Gamma - 0.5);
        Dof_AssembleInVec(
          Equ, Dof, Current.NbrHar, tmp, Current.DofData->CurrentSolution - 1,
          &(Current.DofData->CurrentSolution - 1)->x, &Current.DofData->b);
        tmp[0] = Val[0] * (Current.Gamma - Current.Beta - 0.5);
        Dof_AssembleInVec(
          Equ, Dof, Current.NbrHar, tmp, Current.DofData->CurrentSolution - 2,
          &(Current.DofData->CurrentSolution - 2)->x, &Current.DofData->b);
        break;
      case TIME_GEAR:
        Dof_AssembleInMat(Equ, Dof, Current.NbrHar, Val, &Current.DofData->A,
                          &Current.DofData->b);
        break;
      }
    }
    else {
      for(k = 0; k < Current.NbrHar; k += 2) {
        int incr = (gSCALAR_SIZE == 2) ? k / 2 : k;
        Dof_AssembleInMat(Equ + incr, Dof + incr, Current.NbrHar, &Val[k],
                          &Current.DofData->A, &Current.DofData->b);
      }
    }
  }
}

/* ------------------------------------------------------------------------ */
/*  First order Time Derivative                                             */
/* ------------------------------------------------------------------------ */

void Cal_AssembleTerm_DtDof(struct Dof *Equ, struct Dof *Dof, double Val[])
{
  int k;
  double tmp[2];

  if(Current.TypeAssembly == ASSEMBLY_SEPARATE) {
    Cal_AssembleInSeparate(2, Equ, Dof, Val);
  }
  else {
    if(Current.NbrHar == 1) {
      switch(Current.TypeTime) {
      case TIME_STATIC:
        if(!Warning_DtStatic) {
          Message::Info(3, "Discarded DtDof term in static analysis");
          Warning_DtStatic = 1;
        }
        break;
      case TIME_THETA:
        tmp[0] = Val[0] / Current.DTime;
        Dof_AssembleInMat(Equ, Dof, Current.NbrHar, tmp, &Current.DofData->A,
                          &Current.DofData->b);
        Dof_AssembleInVec(
          Equ, Dof, Current.NbrHar, tmp, Current.DofData->CurrentSolution - 1,
          &(Current.DofData->CurrentSolution - 1)->x, &Current.DofData->b);
        break;
      case TIME_NEWMARK:
        tmp[0] = Val[0] * Current.Gamma / Current.DTime;
        Dof_AssembleInMat(Equ, Dof, Current.NbrHar, tmp, &Current.DofData->A,
                          &Current.DofData->b);
        tmp[0] = Val[0] * (2. * Current.Gamma - 1.) / Current.DTime;
        Dof_AssembleInVec(
          Equ, Dof, Current.NbrHar, tmp, Current.DofData->CurrentSolution - 1,
          &(Current.DofData->CurrentSolution - 1)->x, &Current.DofData->b);
        tmp[0] = Val[0] * (1. - Current.Gamma) / Current.DTime;
        Dof_AssembleInVec(
          Equ, Dof, Current.NbrHar, tmp, Current.DofData->CurrentSolution - 2,
          &(Current.DofData->CurrentSolution - 2)->x, &Current.DofData->b);
        break;
      case TIME_GEAR:
        tmp[0] = Val[0] / (Current.bCorrCoeff * Current.DTime);
        Dof_AssembleInMat(Equ, Dof, Current.NbrHar, tmp, &Current.DofData->A,
                          &Current.DofData->b);
        for(int i = 0; i < Current.CorrOrder; i++) {
          tmp[0] = Val[0] * Current.aCorrCoeff[i] /
                   (Current.bCorrCoeff * Current.DTime);
          Dof_AssembleInVec(Equ, Dof, Current.NbrHar, tmp,
                            Current.DofData->CurrentSolution - 1 - i,
                            &(Current.DofData->CurrentSolution - 1 - i)->x,
                            &Current.DofData->b);
        }
        break;
      }
    }
    else {
      for(k = 0; k < Current.NbrHar; k += 2) {
        // printf("====hola idiota=== k %d pul %g \n", k,
        // Current.DofData->Val_Pulsation[k/2]);
        tmp[0] = -Val[k + 1] * Current.DofData->Val_Pulsation[k / 2];
        tmp[1] = Val[k] * Current.DofData->Val_Pulsation[k / 2];
        int incr = (gSCALAR_SIZE == 2) ? k / 2 : k;
        Dof_AssembleInMat(Equ + incr, Dof + incr, Current.NbrHar, tmp,
                          &Current.DofData->A, &Current.DofData->b);
      }
    }
  }
}

void Cal_AssembleTerm_Dt(struct Dof *Equ, struct Dof *Dof, double Val[])
{
  if(!Warning_Dt) {
    Message::Warning("Dt not implemented, using DtDof instead");
    Warning_Dt = 1;
  }
  Cal_AssembleTerm_DtDof(Equ, Dof, Val);
}

/* En preparation ... */
void Cal_AssembleTerm_DtNL(struct Dof *Equ, struct Dof *Dof, double Val[])
{
  double tmp[2];

  if(Current.TypeAssembly == ASSEMBLY_SEPARATE) {
    Message::Error("DtNL not implemented for separate assembly");
  }
  else {
    if(Current.NbrHar == 1) {
      switch(Current.TypeTime) {
      case TIME_STATIC:
        if(!Warning_DtStatic) {
          Message::Info(3, "Discarded DtDof term in static analysis");
          Warning_DtStatic = 1;
        }
        break;
      case TIME_THETA:
        tmp[0] = Val[0] / Current.DTime;
        Dof_AssembleInMat(Equ, Dof, Current.NbrHar, tmp, &Current.DofData->A,
                          &Current.DofData->b);
        Dof_AssembleInVec(
          Equ, Dof, Current.NbrHar, tmp, Current.DofData->CurrentSolution - 1,
          &(Current.DofData->CurrentSolution - 1)->x, &Current.DofData->b);
        break;
      case TIME_NEWMARK:
        Message::Error(
          "DtNL not implemented for separate assembly with Newmark scheme");
        return;
      case TIME_GEAR:
        Message::Error("DtNL not implemented for Gear's method");
        return;
      }
    }
    else {
      Message::Error(
        "DtNL not implemented for separate assembly in harmonic analysis");
    }
  }
}

/* ------------------------------------------------------------------------ */
/*  Second order Time Derivative                                            */
/* ------------------------------------------------------------------------ */

void Cal_AssembleTerm_DtDtDof(struct Dof *Equ, struct Dof *Dof, double Val[])
{
  int k;
  double tmp[2];

  if(Current.TypeAssembly == ASSEMBLY_SEPARATE) {
    Cal_AssembleInSeparate(3, Equ, Dof, Val);
  }
  else {
    if(Current.NbrHar == 1) {
      switch(Current.TypeTime) {
      case TIME_STATIC:
        if(!Warning_DtDtStatic) {
          Message::Info(3, "Discarded DtDtDof term in static analysis");
          Warning_DtDtStatic = 1;
        }
        break;
      case TIME_THETA:
        if(!Warning_DtDtFirstOrder) {
          Message::Info(3, "Discarded DtDtDof term in Theta time scheme");
          Warning_DtDtFirstOrder = 1;
        }
        break;
      case TIME_GEAR:
        Message::Error("DtDtDof not implemented for Gear's method");
        return;
      case TIME_NEWMARK:
        tmp[0] = Val[0] / SQU(Current.DTime);
        Dof_AssembleInMat(Equ, Dof, Current.NbrHar, tmp, &Current.DofData->A,
                          &Current.DofData->b);
        tmp[0] = 2 * Val[0] / SQU(Current.DTime);
        Dof_AssembleInVec(
          Equ, Dof, Current.NbrHar, tmp, Current.DofData->CurrentSolution - 1,
          &(Current.DofData->CurrentSolution - 1)->x, &Current.DofData->b);
        tmp[0] = -Val[0] / SQU(Current.DTime);
        Dof_AssembleInVec(
          Equ, Dof, Current.NbrHar, tmp, Current.DofData->CurrentSolution - 2,
          &(Current.DofData->CurrentSolution - 2)->x, &Current.DofData->b);
        break;
      }
    }
    else {
      for(k = 0; k < Current.NbrHar; k += 2) {
        tmp[0] = -Val[k] * SQU(Current.DofData->Val_Pulsation[k / 2]);
        tmp[1] = -Val[k + 1] * SQU(Current.DofData->Val_Pulsation[k / 2]);
        int incr = (gSCALAR_SIZE == 2) ? k / 2 : k;
        Dof_AssembleInMat(Equ + incr, Dof + incr, Current.NbrHar, tmp,
                          &Current.DofData->A, &Current.DofData->b);
      }
    }
  }
}

void Cal_AssembleTerm_DtDt(struct Dof *Equ, struct Dof *Dof, double Val[])
{
  if(!Warning_DtDt) {
    Message::Warning("DtDt not implemented, using DtDtDof instead");
    Warning_DtDt = 1;
  }
  Cal_AssembleTerm_DtDtDof(Equ, Dof, Val);
}

/* ------------------------------------------------- */
/*  higher order Time Derivative for Polynomial EVP  */
/* ------------------------------------------------- */
void Cal_AssembleTerm_DtDtDtDof(struct Dof *Equ, struct Dof *Dof, double Val[])
{
  if(Current.TypeAssembly == ASSEMBLY_SEPARATE)
    Cal_AssembleInSeparate(4, Equ, Dof, Val);
  else
    Message::Error("DtDtDtDof only available with GenerateSeparate");
}

void Cal_AssembleTerm_DtDtDtDtDof(struct Dof *Equ, struct Dof *Dof,
                                  double Val[])
{
  if(Current.TypeAssembly == ASSEMBLY_SEPARATE)
    Cal_AssembleInSeparate(5, Equ, Dof, Val);
  else
    Message::Error("DtDtDtDtDof only available with GenerateSeparate");
}

void Cal_AssembleTerm_DtDtDtDtDtDof(struct Dof *Equ, struct Dof *Dof,
                                    double Val[])
{
  if(Current.TypeAssembly == ASSEMBLY_SEPARATE)
    Cal_AssembleInSeparate(6, Equ, Dof, Val);
  else
    Message::Error("DtDtDtDtDtDof only available with GenerateSeparate");
}

// nleigchange
void Cal_AssembleTerm_NLEig1Dof(struct Dof *Equ, struct Dof *Dof, double Val[])
{
  if(Current.TypeAssembly == ASSEMBLY_SEPARATE)
    Cal_AssembleInSeparate(7, Equ, Dof, Val);
  else
    Message::Error("NLEig1Dof only available with GenerateSeparate");
}

void Cal_AssembleTerm_NLEig2Dof(struct Dof *Equ, struct Dof *Dof, double Val[])
{
  if(Current.TypeAssembly == ASSEMBLY_SEPARATE)
    Cal_AssembleInSeparate(6, Equ, Dof, Val);
  else
    Message::Error("NLEig2Dof only available with GenerateSeparate");
}

void Cal_AssembleTerm_NLEig3Dof(struct Dof *Equ, struct Dof *Dof, double Val[])
{
  if(Current.TypeAssembly == ASSEMBLY_SEPARATE)
    Cal_AssembleInSeparate(5, Equ, Dof, Val);
  else
    Message::Error("NLEig3Dof only available with GenerateSeparate");
}

void Cal_AssembleTerm_NLEig4Dof(struct Dof *Equ, struct Dof *Dof, double Val[])
{
  if(Current.TypeAssembly == ASSEMBLY_SEPARATE)
    Cal_AssembleInSeparate(4, Equ, Dof, Val);
  else
    Message::Error("NLEig4Dof only available with GenerateSeparate");
}

void Cal_AssembleTerm_NLEig5Dof(struct Dof *Equ, struct Dof *Dof, double Val[])
{
  if(Current.TypeAssembly == ASSEMBLY_SEPARATE)
    Cal_AssembleInSeparate(3, Equ, Dof, Val);
  else
    Message::Error("NLEig5Dof only available with GenerateSeparate");
}

void Cal_AssembleTerm_NLEig6Dof(struct Dof *Equ, struct Dof *Dof, double Val[])
{
  if(Current.TypeAssembly == ASSEMBLY_SEPARATE)
    Cal_AssembleInSeparate(2, Equ, Dof, Val);
  else
    Message::Error("NLEig6Dof only available with GenerateSeparate");
}

/* ------------------------------------------------------------------------ */
/*  Jacobian NonLinear                                                      */
/* ------------------------------------------------------------------------ */

void Cal_AssembleTerm_JacNL(struct Dof *Equ, struct Dof *Dof, double Val[])
{
  int k;

  if(!Cal_HasJacobianMatrix()) return;

  if(Current.TypeAssembly == ASSEMBLY_SEPARATE) {
    Message::Error("JacNL not implemented for separate assembly");
  }
  else {
    if(Current.NbrHar == 1) {
      switch(Current.TypeTime) {
      case TIME_STATIC:
      case TIME_THETA:
      case TIME_GEAR:
        Dof_AssembleInMat(Equ, Dof, Current.NbrHar, &Val[0],
                          &Current.DofData->Jac, NULL);
        break;
      case TIME_NEWMARK:
        Message::Error("JacNL not implemented for Newmark's method");
        return;
      }
    }
    else {
      for(k = 0; k < Current.NbrHar; k += 2) {
        int incr = (gSCALAR_SIZE == 2) ? k / 2 : k;
        Dof_AssembleInMat(Equ + incr, Dof + incr, Current.NbrHar, &Val[k],
                          &Current.DofData->Jac, NULL);
      }
    }
  }
}

void Cal_AssembleTerm_DtDofJacNL(struct Dof *Equ, struct Dof *Dof, double Val[])
{
  double tmp[2];

  if(!Cal_HasJacobianMatrix()) return;

  if(Current.TypeAssembly == ASSEMBLY_SEPARATE)
    Message::Error("DtDofJacNL not implemented for separate assembly");
  else {
    if(Current.NbrHar == 1) {
      switch(Current.TypeTime) {
      case TIME_STATIC:
        if(!Warning_DtStatic) {
          Message::Info(3, "Discarded DtDofJacNL term in static analysis");
          Warning_DtStatic = 1;
        }
        break;
      case TIME_THETA:
        if(fabs(Current.Theta - 1.0) > 1e-3) {
          Message::Error(
            "Theta method not implemented for nonlinear problems when "
            "Theta != 1.0");
          return;
        }
        tmp[0] = Val[0] / Current.DTime;
        Dof_AssembleInMat(Equ, Dof, Current.NbrHar, tmp, &Current.DofData->Jac,
                          NULL);
        break;
      case TIME_NEWMARK:
        Message::Error("DtDofJacNL not implemented for Newmark scheme");
        return;
      case TIME_GEAR:
        tmp[0] = Val[0] / (Current.bCorrCoeff * Current.DTime);
        Dof_AssembleInMat(Equ, Dof, Current.NbrHar, tmp, &Current.DofData->Jac,
                          NULL);
        break;
      }
    }
    else
      Message::Error("DtDofJacNL not implemented for harmonic analysis");
  }
}

/* ------------------------------------------------------------------------ */
/*  Never Time Derivative  (provisoire mais tres important ... Patrick)     */
/* ------------------------------------------------------------------------ */

void Cal_AssembleTerm_NeverDt(struct Dof *Equ, struct Dof *Dof, double Val[])
{
  int k;

  if(Current.TypeAssembly == ASSEMBLY_SEPARATE) {
    Cal_AssembleInSeparate(1, Equ, Dof, Val);
  }
  else {
    if(Current.NbrHar == 1) {
      switch(Current.TypeTime) {
      case TIME_STATIC:
      case TIME_THETA:
      case TIME_NEWMARK:
      case TIME_GEAR:
        Dof_AssembleInMat(Equ, Dof, Current.NbrHar, &Val[0],
                          &Current.DofData->A, &Current.DofData->b);
        break;
      }
    }
    else {
      for(k = 0; k < Current.NbrHar; k += 2) {
        int incr = (gSCALAR_SIZE == 2) ? k / 2 : k;
        Dof_AssembleInMat(Equ + incr, Dof + incr, Current.NbrHar, &Val[k],
                          &Current.DofData->A, &Current.DofData->b);
      }
    }
  }
}

/* ------------------------------------------------------------------------ */
/*  Multi-Harmonic with movement                                            */
/* ------------------------------------------------------------------------ */

void Cal_AssembleTerm_MHMoving(struct Dof *Equ, struct Dof *Dof, double Val[])
{
  // OpState.MHMovingAssemblyType = 1 => Use current system A,b
  // OpState.MHMovingAssemblyType = 2 => Use dedicated system A_MH_Moving, b_MH_Moving
  // OpState.MHMovingAssemblyType = 3 => Look for unknowns and constraints in Moving
  // Group

  // FIXME: this cannot work in complex arithmetic: AssembleInMat will
  // need to assemble both real and imaginary parts at once -- See
  // Cal_AssembleTerm for an example

  if(OpState.MHMovingAssemblyType == 1) {
    for(int k = 0; k < Current.NbrHar; k++)
      for(int l = 0; l < Current.NbrHar; l++) {
        double tmp = Val[0] * OpState.MHMovingMatrix[k][l];
        // if (k==l)
        Dof_AssembleInMat(Equ + k, Dof + l, 1, &tmp, &Current.DofData->A,
                          &Current.DofData->b);
      }
  }

  if(OpState.MHMovingAssemblyType == 2) {
    for(int k = 0; k < Current.NbrHar; k++)
      for(int l = 0; l < Current.NbrHar; l++) {
        double tmp = Val[0] * OpState.MHMovingMatrix[k][l];
        // if (k==l)
        Dof_AssembleInMat(Equ + k, Dof + l, 1, &tmp,
                          &Current.DofData->A_MH_moving, NULL);
        // &Current.DofData->A_MH_moving, &Current.DofData->b_MH_moving) ;
      }
  }

  if(OpState.MHMovingAssemblyType == 3) {
    if(Dof->Type == DOF_UNKNOWN && !Tree_PQuery(OpState.MHMovingDofTree, Dof))
      Tree_Add(OpState.MHMovingDofTree, Dof);
    else if(Dof->Type == DOF_LINK &&
            !Tree_PQuery(OpState.MHMovingDofTree, Dof->Case.Link.Dof))
      Tree_Add(OpState.MHMovingDofTree, Dof->Case.Link.Dof);

    if(Equ->Type == DOF_UNKNOWN && !Tree_PQuery(OpState.MHMovingDofTree, Equ))
      Tree_Add(OpState.MHMovingDofTree, Equ);
    else if(Equ->Type == DOF_LINK &&
            !Tree_PQuery(OpState.MHMovingDofTree, Equ->Case.Link.Dof))
      Tree_Add(OpState.MHMovingDofTree, Equ->Case.Link.Dof);
  }
}
