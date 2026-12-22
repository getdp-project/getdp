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

static MessageOnce Warning_DtStatic;
static MessageOnce Warning_DtDt, Warning_DtDtStatic, Warning_DtDtFirstOrder;

// Matrices and vectors of GenerateSeparate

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
  LinAlg_CreateMatrix(M, D, D->NbrDof, D->NbrDof);
  LinAlg_CreateVector(m, D, D->NbrDof);
  LinAlg_ZeroMatrix(M);
  LinAlg_ZeroVector(m);
  *ms = List_Create(10, 10, sizeof(gVector));
  for(int i = 0; i < List_Nbr(D->TimeFunctionIndex); i++) {
    gVector v;
    LinAlg_CreateVector(&v, D, D->NbrDof);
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
  case DT_: // assembled as DtDof in separate matrices
  case DTDOF_:
  case NLEIG6DOF_: return 2;
  case DTDT_: // assembled as DtDtDof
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

// Jacobian matrix

// The Jacobian matrix only exists once it has been generated (GenerateJac):
// the JacNL terms of a formulation are discarded as long as it does not,
// e.g. when the system is generated with Generate (they contribute to the
// Jacobian matrix only)
bool Cal_HasJacobianMatrix()
{
  static MessageOnce warned;
  // (when the system is generated again for its residual only, by
  // SolveJacAdaptRelax, the Jacobian matrix does not change: the JacNL terms
  // are skipped)
  if(Run.OnlyRHS) return false;
  if(Current.DofData->Flag_Init[0] >= 2) return true;
  if(warned.first())
    Message::Info(3, "Discarded JacNL term: the Jacobian matrix is not "
                     "generated (use GenerateJac)");
  return false;
}

// Terms assembled in a single matrix

// In the most common cases all that the assembly function of a term
// (Cal_AssembleTerm_NoDt, _DtDof, _DtDtDof or _JacNL, for the types of time
// derivative NODT_, DTDOF_, DTDTDOF_ and JACNL_) does with a value is to
// assemble it, times a factor, in one matrix (with Dof_AssembleInMat): in a
// static or a harmonic analysis (with a single frequency and complex
// scalars), with separate matrices, or for the Jacobian matrix. Returns that
// matrix, with its vectors, and the (complex) factor in these cases, so that
// elementary matrices can be assembled as a whole (see
// Dof_AssembleElementaryMatrix), and false otherwise. With RowWeights, the
// rows are also to be multiplied by the weight of the current time step of
// their equation (see Cal_CurrentStepWeight).
bool Cal_GetAssembleTermMatrix(int TypeTimeDerivative, gMatrix **Mat,
                               gVector **Vec, List_T **Vecs, double Factor[2],
                               bool *RowWeights)
{
  *RowWeights = false;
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
    // the Jacobian matrix, without right-hand side, with the weight of the
    // current time step of each row (see Cal_AssembleTerm_JacNL)
    if(Run.TypeAssembly == ASSEMBLY_SEPARATE) return false;
    if(Current.NbrHar == 1 &&
       (Run.TypeTime == TIME_THETA || Run.TypeTime == TIME_NEWMARK))
      *RowWeights = true;
    *Mat = &D->Jac;
    *Vec = NULL;
    return true;
  }
  if(Run.TypeAssembly == ASSEMBLY_SEPARATE) {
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
           (Run.TypeTime == TIME_STATIC || Run.TypeTime == TIME_GEAR);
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

// Theta and Newmark schemes
//
// The theta scheme solves M dx/dt + F(x, t) = 0, with the terms with a first
// order time derivative (DtDof) in M dx/dt and the others (NoDt) in F, as
//
//   M (x_n - x_n-1) / dt + theta F(x_n, t_n) + (1 - theta) F(x_n-1, t_n-1) = 0
//
// and the Newmark scheme M d2x/dt2 + C dx/dt + F(x, t) = 0 (DtDtDof, DtDof and
// NoDt terms) with the weights beta, 1/2 + gamma - 2 beta and 1/2 - gamma +
// beta of F at t_n, t_n-1 and t_n-2. The terms of F are assembled at the
// current time step with the weight theta (or beta), and their values at the
// past time steps are assembled apart (see Assemble_PastSteps), by evaluating
// them with the solution and the time of these steps. This is what makes the
// scheme of second order (Crank-Nicolson for theta = 1/2) when F is nonlinear
// or depends on time (e.g. through a source), the past values of F being
// otherwise those of the current time step.
//
// The coefficient of a DtDof term is that of the current time step: the term
// is M(x_n, t_n) (x_n - x_n-1) / dt. The time derivative of a term as a whole,
// coefficient included, is a Dt term: (f(x_n, t_n) - f(x_n-1, t_n-1)) / dt in
// the theta scheme, with f(x_n-1, t_n-1) assembled with the past time steps
// as well (see Cal_AssembleTerm_Dt).
//
// The equations without time derivative are algebraic (e.g. in the regions
// without conductivity of an eddy current problem, or the equations of a
// circuit without inductance or capacitance): F(x_n, t_n) = 0 at each time
// step, the past values of F are not added to them (with them, an error in
// F(x_n-1, t_n-1) = 0, e.g. of the initial solution, would never be damped
// by the Crank-Nicolson scheme), and their terms are taken with a weight of 1
// (also the NeverDt ones, see Cal_CurrentStepWeight). The rows of the
// equations with a time derivative are marked by their terms before those of
// a time step are assembled (Cal_MarkDtRow).
//
// With TimeLoopMidpoint (Run.Midpoint) the theta scheme is the generalised
// midpoint rule instead,
//
//   M (x_n - x_n-1) / dt + F(theta x_n + (1 - theta) x_n-1, t_n-1 + theta dt)
//     = 0
//
// with M evaluated at the same point: the terms are assembled in a single
// pass, the quantities and the time of their coefficients being those of the
// point of the scheme (see MidpointRule), so that a term K(x) x of F is
// K (theta x_n + (1 - theta) x_n-1). All the equations, algebraic ones
// included, hold at that point; only the Dt terms have past time steps.

// Whether the row of the equation Equ has a time derivative (see
// Cal_MarkDtRow)
static bool Cal_IsDtRow(struct Dof *Equ)
{
  switch(Equ->Type) {
  case DOF_UNKNOWN:
  case DOF_FIXEDWITHASSOCIATE: {
    double marked;
    LinAlg_GetDoubleInVector(&marked, &Current.DofData->DtRows,
                             Equ->Case.Unknown.NumDof - 1);
    return marked != 0.;
  }
  case DOF_LINK:
  case DOF_LINKCPLX: return Cal_IsDtRow(Equ->Case.Link.Dof);
  default: return true;
  }
}

// The weight of the terms without time derivative at the current time step,
// in the row of the equation Equ: theta (beta in the Newmark scheme) in the
// rows with a time derivative, and 1 in the others, which are algebraic: they
// hold at the current time step, whether their terms are NeverDt terms or not.
// (With the midpoint rule, theta is that of the point of the scheme, in all
// the rows.)
double Cal_CurrentStepWeight(struct Dof *Equ)
{
  if(Current.NbrHar != 1) return 1.;
  double w;
  switch(Run.TypeTime) {
  case TIME_THETA: w = Current.Theta; break;
  case TIME_NEWMARK: w = Current.Beta; break;
  default: return 1.;
  }
  if(w == 1. || Run.Midpoint || Current.DofData->Flag_PastSteps != 2) return w;
  return Cal_IsDtRow(Equ) ? w : 1.;
}

// Marks the row of an equation as having a time derivative, in the vector
// that the system keeps for it (if it has past time steps, see
// Assemble_PastSteps). A row is only marked for a nonzero value of the term:
// a term that is zero there (e.g. DtDof[sigma[] * Dof{a}, {a}] with sigma = 0
// in the air) leaves the equation algebraic. (The term itself is assembled
// whatever its value, which keeps the sparsity pattern of the matrix from one
// generation to the next.)
static void Cal_MarkDtRow(struct Dof *Equ)
{
  struct DofData *D = Current.DofData;
  if(!D->Flag_PastSteps) return;
  switch(Equ->Type) {
  case DOF_UNKNOWN:
  case DOF_FIXEDWITHASSOCIATE:
    LinAlg_AddDoubleInVector(1., &D->DtRows, Equ->Case.Unknown.NumDof - 1);
    break;
  case DOF_LINK:
  case DOF_LINKCPLX: Cal_MarkDtRow(Equ->Case.Link.Dof); break;
  default: break;
  }
}

// In the pass that marks the rows of the equations with a time derivative
// (Run.MarkDtRows, before the terms of a time step are assembled, see
// Assemble_PastSteps), a term with a time derivative only marks the row of
// its equation, if the scheme uses its derivative and if its value is not
// zero. Returns whether the pass is that one.
static bool Cal_MarkPass(struct Dof *Equ, double Val[], bool derivative)
{
  if(!Run.MarkDtRows) return false;
  if(derivative && Val[0]) Cal_MarkDtRow(Equ);
  return true;
}

// A term without time derivative at a past time step (Run.PastStep), whose
// solution is the current one while the past time steps are assembled: its
// value times this solution, with the weight of the time step, is added to
// the vector of the past time steps
static void Cal_AssembleTerm_PastStep(struct Dof *Equ, struct Dof *Dof,
                                      double Val[])
{
  struct DofData *D = Current.DofData;
  double tmp[2] = {Val[0] * Run.PastStepWeight, 0.};
  Dof_AssembleInVec(Equ, Dof, 1, tmp, D->CurrentSolution,
                    &D->CurrentSolution->x, &D->PastSteps);
}

// The parts of a term of a time scheme (a real one, NbrHar == 1): its value
// times the factor w in the matrix (with the fixed Dofs in the right-hand
// side), and times the solution "back" time steps before in the right-hand
// side. The terms of the blocks of GenerateOnly, whose right-hand side is kept
// from one generation to the next, leave out the solutions of the past time
// steps: these are assembled alone at each time step, in the vector of the
// past time steps (see Run.BlockPastSolutions and Assemble_PastSteps).
static void Cal_AssembleCurrent(struct Dof *Equ, struct Dof *Dof, double w)
{
  if(Run.BlockPastSolutions == 2) return;
  double tmp[2] = {w, 0.};
  Dof_AssembleInMat(Equ, Dof, 1, tmp, &Current.DofData->A, &Current.DofData->b);
}

static void Cal_AssemblePast(struct Dof *Equ, struct Dof *Dof, double w,
                             int back)
{
  if(Run.BlockPastSolutions == 1) return;
  struct DofData *D = Current.DofData;
  struct Solution *S = D->CurrentSolution - back;
  double tmp[2] = {w, 0.};
  Dof_AssembleInVec(Equ, Dof, 1, tmp, S, &S->x,
                    (Run.BlockPastSolutions == 2) ? &D->PastSteps : &D->b);
}

// The terms of the harmonic systems (Current.NbrHar > 1): Val holds the
// coefficient of each harmonic (the real and imaginary parts of each
// frequency, see struct Value), and the term couples the unknowns of the same
// frequency only. In real arithmetic, the unknowns of the harmonic k of an
// entity are Equ + k and Dof + k (a 2x2 block of real values for each
// frequency, see Dof_AssembleInMat); in complex arithmetic, those of the
// frequency k / 2 are Equ + k / 2 and Dof + k / 2. A time derivative is a
// product by j w (DtDof) or by -w^2 (DtDtDof), w being the pulsation of the
// frequency, which is consistent with the values in time, the sum of Re[X
// exp(j w t)] (see MH_Get_InitData, HarmonicToTime).

// No Time Derivative

void Cal_AssembleTerm_NoDt(struct Dof *Equ, struct Dof *Dof, double Val[])
{
  int k;

  if(Run.PastStep) {
    Cal_AssembleTerm_PastStep(Equ, Dof, Val);
    return;
  }

  if(Run.TypeAssembly == ASSEMBLY_SEPARATE) {
    Cal_AssembleInSeparate(1, Equ, Dof, Val);
  }
  else {
    if(Current.NbrHar == 1) {
      switch(Run.TypeTime) {
      case TIME_STATIC:
        Dof_AssembleInMat(Equ, Dof, Current.NbrHar, &Val[0],
                          &Current.DofData->A, &Current.DofData->b);
        break;
      case TIME_THETA:
      case TIME_NEWMARK:
        // (the past time steps are assembled apart, see Assemble_PastSteps)
        Cal_AssembleCurrent(Equ, Dof, Val[0] * Cal_CurrentStepWeight(Equ));
        // (the midpoint rule: the Dof at the point of the scheme)
        if(Run.TypeTime == TIME_THETA && Run.AtMidpoint)
          Cal_AssemblePast(Equ, Dof, Val[0] * (Current.Theta - 1.), 1);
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

// First order Time Derivative

void Cal_AssembleTerm_DtDof(struct Dof *Equ, struct Dof *Dof, double Val[])
{
  int k;
  double tmp[2];

  if(Cal_MarkPass(Equ, Val, true)) return;

  if(Run.TypeAssembly == ASSEMBLY_SEPARATE) {
    Cal_AssembleInSeparate(2, Equ, Dof, Val);
  }
  else {
    if(Current.NbrHar == 1) {
      switch(Run.TypeTime) {
      case TIME_STATIC:
        if(Warning_DtStatic.first())
          Message::Info(3, "Discarded DtDof term in static analysis");
        break;
      case TIME_THETA:
        Cal_AssembleCurrent(Equ, Dof, Val[0] / Current.DTime);
        Cal_AssemblePast(Equ, Dof, Val[0] / Current.DTime, 1);
        break;
      case TIME_NEWMARK:
        Cal_AssembleCurrent(Equ, Dof, Val[0] * Current.Gamma / Current.DTime);
        Cal_AssemblePast(Equ, Dof,
                         Val[0] * (2. * Current.Gamma - 1.) / Current.DTime, 1);
        Cal_AssemblePast(Equ, Dof,
                         Val[0] * (1. - Current.Gamma) / Current.DTime, 2);
        break;
      case TIME_GEAR:
        Cal_AssembleCurrent(Equ, Dof,
                            Val[0] / (Run.bCorrCoeff * Current.DTime));
        for(int i = 0; i < Run.CorrOrder; i++)
          Cal_AssemblePast(Equ, Dof,
                           Val[0] * Run.aCorrCoeff[i] /
                             (Run.bCorrCoeff * Current.DTime),
                           1 + i);
        break;
      }
    }
    else {
      for(k = 0; k < Current.NbrHar; k += 2) {
        tmp[0] = -Val[k + 1] * Current.DofData->Val_Pulsation[k / 2];
        tmp[1] = Val[k] * Current.DofData->Val_Pulsation[k / 2];
        int incr = (gSCALAR_SIZE == 2) ? k / 2 : k;
        Dof_AssembleInMat(Equ + incr, Dof + incr, Current.NbrHar, tmp,
                          &Current.DofData->A, &Current.DofData->b);
      }
    }
  }
}

// Time derivative of the whole term
//
// In the theta, Newmark and Gear schemes the term is evaluated at the current
// and at the past time steps (with the vector of the past time steps, see
// Assemble_PastSteps), with the weights of the first order time derivative of
// the scheme (those of the DtDof terms). In the other cases a Dt term is a
// DtDof term, which is the same for a coefficient that does not change (in a
// harmonic analysis or with separate matrices).
void Cal_AssembleTerm_Dt(struct Dof *Equ, struct Dof *Dof, double Val[])
{
  struct DofData *D = Current.DofData;
  if(Cal_MarkPass(Equ, Val, true)) return;
  if(Run.PastStep) {
    double tmp[2] = {Val[0] * Run.PastStepDtWeight, 0.};
    Dof_AssembleInVec(Equ, Dof, 1, tmp, D->CurrentSolution,
                      &D->CurrentSolution->x, &D->PastSteps);
    return;
  }
  if(Run.TypeAssembly != ASSEMBLY_SEPARATE && Current.NbrHar == 1 &&
     (Run.TypeTime == TIME_THETA || Run.TypeTime == TIME_NEWMARK ||
      Run.TypeTime == TIME_GEAR)) {
    double w = Val[0] / Current.DTime;
    if(Run.TypeTime == TIME_NEWMARK) w *= Current.Gamma;
    if(Run.TypeTime == TIME_GEAR) w /= Run.bCorrCoeff;
    Cal_AssembleCurrent(Equ, Dof, w);
    return;
  }
  Cal_AssembleTerm_DtDof(Equ, Dof, Val);
}

// Work in progress
void Cal_AssembleTerm_DtNL(struct Dof *Equ, struct Dof *Dof, double Val[])
{
  if(Cal_MarkPass(Equ, Val, Run.TypeTime == TIME_THETA)) return;
  if(Run.TypeAssembly == ASSEMBLY_SEPARATE) {
    Message::Error("DtNL not implemented for separate assembly");
  }
  else {
    if(Current.NbrHar == 1) {
      switch(Run.TypeTime) {
      case TIME_STATIC:
        if(Warning_DtStatic.first())
          Message::Info(3, "Discarded DtDof term in static analysis");
        break;
      case TIME_THETA:
        Cal_AssembleCurrent(Equ, Dof, Val[0] / Current.DTime);
        Cal_AssemblePast(Equ, Dof, Val[0] / Current.DTime, 1);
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

// Second order Time Derivative

void Cal_AssembleTerm_DtDtDof(struct Dof *Equ, struct Dof *Dof, double Val[])
{
  int k;
  double tmp[2];

  if(Cal_MarkPass(Equ, Val, Run.TypeTime == TIME_NEWMARK)) return;

  if(Run.TypeAssembly == ASSEMBLY_SEPARATE) {
    Cal_AssembleInSeparate(3, Equ, Dof, Val);
  }
  else {
    if(Current.NbrHar == 1) {
      switch(Run.TypeTime) {
      case TIME_STATIC:
        if(Warning_DtDtStatic.first())
          Message::Info(3, "Discarded DtDtDof term in static analysis");
        break;
      case TIME_THETA:
        if(Warning_DtDtFirstOrder.first())
          Message::Info(3, "Discarded DtDtDof term in Theta time scheme");
        break;
      case TIME_GEAR:
        Message::Error("DtDtDof not implemented for Gear's method");
        return;
      case TIME_NEWMARK:
        Cal_AssembleCurrent(Equ, Dof, Val[0] / SQU(Current.DTime));
        Cal_AssemblePast(Equ, Dof, 2 * Val[0] / SQU(Current.DTime), 1);
        Cal_AssemblePast(Equ, Dof, -Val[0] / SQU(Current.DTime), 2);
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
  if(Warning_DtDt.first())
    Message::Warning("DtDt not implemented, using DtDtDof instead");
  Cal_AssembleTerm_DtDtDof(Equ, Dof, Val);
}

// higher order Time Derivative for Polynomial EVP

void Cal_AssembleTerm_DtDtDtDof(struct Dof *Equ, struct Dof *Dof, double Val[])
{
  if(Run.TypeAssembly == ASSEMBLY_SEPARATE)
    Cal_AssembleInSeparate(4, Equ, Dof, Val);
  else
    Message::Error("DtDtDtDof only available with GenerateSeparate");
}

void Cal_AssembleTerm_DtDtDtDtDof(struct Dof *Equ, struct Dof *Dof,
                                  double Val[])
{
  if(Run.TypeAssembly == ASSEMBLY_SEPARATE)
    Cal_AssembleInSeparate(5, Equ, Dof, Val);
  else
    Message::Error("DtDtDtDtDof only available with GenerateSeparate");
}

void Cal_AssembleTerm_DtDtDtDtDtDof(struct Dof *Equ, struct Dof *Dof,
                                    double Val[])
{
  if(Run.TypeAssembly == ASSEMBLY_SEPARATE)
    Cal_AssembleInSeparate(6, Equ, Dof, Val);
  else
    Message::Error("DtDtDtDtDtDof only available with GenerateSeparate");
}

void Cal_AssembleTerm_NLEig1Dof(struct Dof *Equ, struct Dof *Dof, double Val[])
{
  if(Run.TypeAssembly == ASSEMBLY_SEPARATE)
    Cal_AssembleInSeparate(7, Equ, Dof, Val);
  else
    Message::Error("NLEig1Dof only available with GenerateSeparate");
}

void Cal_AssembleTerm_NLEig2Dof(struct Dof *Equ, struct Dof *Dof, double Val[])
{
  if(Run.TypeAssembly == ASSEMBLY_SEPARATE)
    Cal_AssembleInSeparate(6, Equ, Dof, Val);
  else
    Message::Error("NLEig2Dof only available with GenerateSeparate");
}

void Cal_AssembleTerm_NLEig3Dof(struct Dof *Equ, struct Dof *Dof, double Val[])
{
  if(Run.TypeAssembly == ASSEMBLY_SEPARATE)
    Cal_AssembleInSeparate(5, Equ, Dof, Val);
  else
    Message::Error("NLEig3Dof only available with GenerateSeparate");
}

void Cal_AssembleTerm_NLEig4Dof(struct Dof *Equ, struct Dof *Dof, double Val[])
{
  if(Run.TypeAssembly == ASSEMBLY_SEPARATE)
    Cal_AssembleInSeparate(4, Equ, Dof, Val);
  else
    Message::Error("NLEig4Dof only available with GenerateSeparate");
}

void Cal_AssembleTerm_NLEig5Dof(struct Dof *Equ, struct Dof *Dof, double Val[])
{
  if(Run.TypeAssembly == ASSEMBLY_SEPARATE)
    Cal_AssembleInSeparate(3, Equ, Dof, Val);
  else
    Message::Error("NLEig5Dof only available with GenerateSeparate");
}

void Cal_AssembleTerm_NLEig6Dof(struct Dof *Equ, struct Dof *Dof, double Val[])
{
  if(Run.TypeAssembly == ASSEMBLY_SEPARATE)
    Cal_AssembleInSeparate(2, Equ, Dof, Val);
  else
    Message::Error("NLEig6Dof only available with GenerateSeparate");
}

// Jacobian NonLinear

void Cal_AssembleTerm_JacNL(struct Dof *Equ, struct Dof *Dof, double Val[])
{
  int k;

  if(!Cal_HasJacobianMatrix()) return;

  if(Run.TypeAssembly == ASSEMBLY_SEPARATE) {
    Message::Error("JacNL not implemented for separate assembly");
  }
  else {
    if(Current.NbrHar == 1) {
      switch(Run.TypeTime) {
      case TIME_STATIC:
      case TIME_GEAR:
        Dof_AssembleInMat(Equ, Dof, Current.NbrHar, &Val[0],
                          &Current.DofData->Jac, NULL);
        break;
      case TIME_THETA:
      case TIME_NEWMARK: {
        // (the derivative of a term without time derivative, with its weight
        // at the current time step)
        double tmp[2] = {Val[0] * Cal_CurrentStepWeight(Equ), 0.};
        Dof_AssembleInMat(Equ, Dof, Current.NbrHar, tmp, &Current.DofData->Jac,
                          NULL);
      } break;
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

  if(Cal_MarkPass(Equ, Val,
                  Run.TypeTime == TIME_THETA || Run.TypeTime == TIME_NEWMARK))
    return;
  if(!Cal_HasJacobianMatrix()) return;

  if(Run.TypeAssembly == ASSEMBLY_SEPARATE)
    Message::Error("DtDofJacNL not implemented for separate assembly");
  else {
    if(Current.NbrHar == 1) {
      switch(Run.TypeTime) {
      case TIME_STATIC:
        if(Warning_DtStatic.first())
          Message::Info(3, "Discarded DtDofJacNL term in static analysis");
        break;
      case TIME_THETA:
        // (as the DtDof terms, see Cal_AssembleTerm_DtDof)
        tmp[0] = Val[0] / Current.DTime;
        Dof_AssembleInMat(Equ, Dof, Current.NbrHar, tmp, &Current.DofData->Jac,
                          NULL);
        break;
      case TIME_NEWMARK:
        tmp[0] = Val[0] * Current.Gamma / Current.DTime;
        Dof_AssembleInMat(Equ, Dof, Current.NbrHar, tmp, &Current.DofData->Jac,
                          NULL);
        break;
      case TIME_GEAR:
        tmp[0] = Val[0] / (Run.bCorrCoeff * Current.DTime);
        Dof_AssembleInMat(Equ, Dof, Current.NbrHar, tmp, &Current.DofData->Jac,
                          NULL);
        break;
      }
    }
    else
      Message::Error("DtDofJacNL not implemented for harmonic analysis");
  }
}

// Never Time Derivative (temporary)

void Cal_AssembleTerm_NeverDt(struct Dof *Equ, struct Dof *Dof, double Val[])
{
  int k;

  if(Run.TypeAssembly == ASSEMBLY_SEPARATE) {
    Cal_AssembleInSeparate(1, Equ, Dof, Val);
  }
  else {
    if(Current.NbrHar == 1) {
      switch(Run.TypeTime) {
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

// Multi-Harmonic with movement

void Cal_AssembleTerm_MHMoving(struct Dof *Equ, struct Dof *Dof, double Val[])
{
  // Run.MHMovingAssemblyType = 1 => in the system (A, b)
  // Run.MHMovingAssemblyType = 2 => in the matrix and the right-hand side of
  //   the moving band (A_MH_moving, b_MH_moving)
  // (in real arithmetic only: in complex arithmetic, the unknowns of a
  // frequency would be assembled at once, see Cal_AssembleTerm_NoDt)

  // (only the value of the term, Val[0], is used: the terms of the moving
  // band are real, without time derivative; Equ + k and Dof + l are the
  // unknowns of the harmonics k and l in real arithmetic)
  struct DofData *D = Current.DofData;
  // (after a GenerateJac, the Jacobian matrix A + JacNL gets them too)
  const bool jac = (Run.MHMovingAssemblyType == 1 && D->Flag_Init[0] == 2);
  for(int k = 0; k < Current.NbrHar; k++)
    for(int l = 0; l < Current.NbrHar; l++) {
      double tmp = Val[0] * Run.MHMovingMatrix[k][l];
      if(Run.MHMovingAssemblyType == 1) {
        Dof_AssembleInMat(Equ + k, Dof + l, 1, &tmp, &D->A, &D->b);
        if(jac) Dof_AssembleInMat(Equ + k, Dof + l, 1, &tmp, &D->Jac, NULL);
      }
      else
        Dof_AssembleInMat(Equ + k, Dof + l, 1, &tmp, &D->A_MH_moving,
                          &D->b_MH_moving);
    }
}
