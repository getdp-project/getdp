// GetDP - Copyright (C) 1997-2027 P. Dular and C. Geuzaine, University of Liège
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.
//
// Contributor(s):
//   Johan Gyselinck
//   Ruth Sabariego

#include <map>
#include "GetDPConfig.h"
#include "ProData.h"
#include "ProParser.h"
#include "GeoData.h"
#include "DofData.h"
#include "Cal_Quantity.h"
#include "Cal_Value.h"
#include "EigenSolve.h"
#include "SolvingOperations.h"
#include "Message.h"

#define GOLDENRATIO 1.6180339887498948482

// The operations that solve the systems.

void Operation_GetNorm(struct Resolution *Resolution_P,
                       struct Operation *Operation_P,
                       struct DofData *DofData_P0,
                       struct GeoData *GeoData_P0,
                       struct Resolution *Resolution2_P,
                       struct DofData *DofData2_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;
  struct Value Value;

  Init_OperationOnSystem(
    (Operation_P->Type == OPERATION_GETNORMSOLUTION) ? "GetNormSolution" :
    (Operation_P->Type == OPERATION_GETNORMRHS) ? "GetNormRightHandSide" :
    (Operation_P->Type == OPERATION_GETNORMRESIDUAL) ? "GetNormResidual" :
                                                       "GetNormIncrement",
    Resolution_P, Operation_P, DofData_P0, GeoData_P0, &DefineSystem_P,
    &DofData_P, Resolution2_P);
  double norm = 0.;
  if(Operation_P->Case.GetNorm.NormType == L2NORM) {
    if(Operation_P->Type == OPERATION_GETNORMSOLUTION) {
      if(DofData_P->CurrentSolution)
        LinAlg_VectorNorm2(&DofData_P->CurrentSolution->x, &norm);
      else
        Message::Error("No current solution for GetNormSolution[]");
    }
    else if(Operation_P->Type == OPERATION_GETNORMRESIDUAL)
      LinAlg_VectorNorm2(&DofData_P->res, &norm);
    else if(Operation_P->Type == OPERATION_GETNORMRHS)
      LinAlg_VectorNorm2(&DofData_P->b, &norm);
    else if(Operation_P->Type == OPERATION_GETNORMINCREMENT)
      LinAlg_VectorNorm2(&DofData_P->dx, &norm);
  }
  else if(Operation_P->Case.GetNorm.NormType == LINFNORM) {
    if(Operation_P->Type == OPERATION_GETNORMSOLUTION) {
      if(DofData_P->CurrentSolution)
        LinAlg_VectorNormInf(&DofData_P->CurrentSolution->x, &norm);
      else
        Message::Error("No current solution for GetNormSolution[]");
    }
    else if(Operation_P->Type == OPERATION_GETNORMRESIDUAL)
      LinAlg_VectorNormInf(&DofData_P->res, &norm);
    else if(Operation_P->Type == OPERATION_GETNORMRHS)
      LinAlg_VectorNormInf(&DofData_P->b, &norm);
    else if(Operation_P->Type == OPERATION_GETNORMINCREMENT)
      LinAlg_VectorNormInf(&DofData_P->dx, &norm);
  }
  else {
    Message::Error("Unsupported norm type");
  }
  Cal_ZeroValue(&Value);
  Value.Type = SCALAR;
  Value.Val[0] = norm;
  Cal_StoreInVariable(&Value, Operation_P->Case.GetNorm.VariableName);
}

void Operation_GetResidual(struct Resolution *Resolution_P,
                           struct Operation *Operation_P,
                           struct DofData *DofData_P0,
                           struct GeoData *GeoData_P0,
                           struct Resolution *Resolution2_P,
                           struct DofData *DofData2_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;
  struct Value Value;

  // Compute : res = b - A x and return ||res||_2
  Init_OperationOnSystem("GetResidual", Resolution_P, Operation_P,
                         DofData_P0, GeoData_P0, &DefineSystem_P,
                         &DofData_P, Resolution2_P);
  if(DofData_P->CurrentSolution) {
    LinAlg_ProdMatrixVector(&DofData_P->A, &DofData_P->CurrentSolution->x,
                            &DofData_P->res);
    LinAlg_SubVectorVector(&DofData_P->b, &DofData_P->res, &DofData_P->res);
    double residual;
    LinAlg_VectorNorm2(&DofData_P->res, &residual);
    Cal_ZeroValue(&Value);
    Value.Type = SCALAR;
    Value.Val[0] = residual;
    Cal_StoreInVariable(&Value, Operation_P->Case.GetNorm.VariableName);
    Operation_ReportProgress("Residual", residual);
  }
  else
    Message::Error("No current solution available");
}

void Operation_Apply(struct Resolution *Resolution_P,
                     struct Operation *Operation_P,
                     struct DofData *DofData_P0,
                     struct GeoData *GeoData_P0,
                     struct Resolution *Resolution2_P,
                     struct DofData *DofData2_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;

  // Compute : x <- A x
  Init_OperationOnSystem("Apply", Resolution_P, Operation_P, DofData_P0,
                         GeoData_P0, &DefineSystem_P, &DofData_P,
                         Resolution2_P);
  if(DofData_P->CurrentSolution) {
    LinAlg_ProdMatrixVector(&DofData_P->A, &DofData_P->CurrentSolution->x,
                            &DofData_P->res);
    LinAlg_CopyVector(&DofData_P->res, &DofData_P->CurrentSolution->x);
  }
  else
    Message::Error("No current solution available");
}

void Operation_SetSolverOptions(struct Resolution *Resolution_P,
                                      struct Operation *Operation_P,
                                      struct DofData *DofData_P0,
                                      struct GeoData *GeoData_P0,
                                      struct Resolution *Resolution2_P,
                                      struct DofData *DofData2_P0)
{
  Message::Info("SetSolverOptions[\"%s\"]",
                Operation_P->Case.SetSolverOptions.String);
  LinAlg_SetSolverOptions(
    Operation_P->Case.SetSolverOptions.String);
}

void Operation_Solve(struct Resolution *Resolution_P,
                     struct Operation *Operation_P,
                     struct DofData *DofData_P0,
                     struct GeoData *GeoData_P0,
                     struct Resolution *Resolution2_P,
                     struct DofData *DofData2_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;

  int again = (Operation_P->Type == OPERATION_SOLVEAGAINWITHOTHER) ? 2 :
              (Operation_P->Type == OPERATION_SOLVEAGAIN)          ? 1 :
                                                                     0;

  // Solve : A x = b
  Init_OperationOnSystem((again == 2) ? "SolveAgainWithOther" :
                         (again == 1) ? "SolveAgain" :
                                        "Solve",
                         Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                         &DefineSystem_P, &DofData_P, Resolution2_P);

  if(!DofData_P->CurrentSolution) {
    Message::Error("No current solution available");
    return;
  }

  // In prevision to build 'dx' in the following (needed for
  // "IterativeLoopPro")
  LinAlg_CopyVector(&DofData_P->CurrentSolution->x, &DofData_P->dx);

  if(!again) {
    LinAlg_Solve(&DofData_P->A, &DofData_P->b, &DofData_P->Solver,
                 &DofData_P->CurrentSolution->x,
                 (Operation_P->Flag < 0) ? 0 : Operation_P->Flag);
  }
  else {
    DofData *d =
      (again == 1) ?
        DofData_P :
        DofData_P0 +
          Operation_P->Case.SolveAgainWithOther.DefineSystemIndex;
    LinAlg_SolveAgain(&d->A, &DofData_P->b, &d->Solver,
                      &DofData_P->CurrentSolution->x,
                      (Operation_P->Flag < 0) ? 0 : Operation_P->Flag);
  }

  // In order to build 'dx' (needed for "IterativeLoopPro")
  LinAlg_SubVectorVector(&DofData_P->CurrentSolution->x, &DofData_P->dx,
                         &DofData_P->dx);
}

// Solves the system for all the right-hand sides of GenerateListOfRHS at once:
// the solution of the first one is the current solution, and those of the
// others are new solutions, with the time steps that follow
void Operation_SolveListOfRHS(struct Resolution *Resolution_P,
                              struct Operation *Operation_P,
                              struct DofData *DofData_P0,
                              struct GeoData *GeoData_P0,
                              struct Resolution *Resolution2_P,
                              struct DofData *DofData2_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;
  Init_OperationOnSystem("SolveListOfRHS", Resolution_P, Operation_P,
                         DofData_P0, GeoData_P0, &DefineSystem_P, &DofData_P,
                         Resolution2_P);
  if(!DofData_P->CurrentSolution) {
    Message::Error("No current solution available");
    return;
  }
  const int nrhs = DofData_P->ListOfRHS.size();
  if(!nrhs) {
    Message::Error("No right-hand sides for SolveListOfRHS: they must be "
                   "generated by GenerateListOfRHS");
    return;
  }
  const int first = List_Nbr(DofData_P->Solutions) - 1;
  for(int i = 1; i < nrhs; i++) {
    Current.TimeStep += 1.;
    struct Solution Solution_S;
    Init_Solution(&Solution_S, DofData_P);
    LinAlg_ZeroVector(&Solution_S.x);
    List_Add(DofData_P->Solutions, &Solution_S);
  }
  // (the list may have moved its solutions when they were added)
  std::vector<gVector *> X;
  for(int i = 0; i < nrhs; i++)
    X.push_back(
      &((struct Solution *)List_Pointer(DofData_P->Solutions, first + i))->x);
  DofData_P->CurrentSolution = (struct Solution *)List_Pointer(
    DofData_P->Solutions, first + nrhs - 1);
  LinAlg_SolveMultiple(&DofData_P->A, DofData_P->ListOfRHS, &DofData_P->Solver,
                       X, (Operation_P->Flag < 0) ? 0 : Operation_P->Flag);
}

void Operation_SolveNL(struct Resolution *Resolution_P,
                       struct Operation *Operation_P,
                       struct DofData *DofData_P0,
                       struct GeoData *GeoData_P0,
                       struct Resolution *Resolution2_P,
                       struct DofData *DofData2_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;

  Init_OperationOnSystem("Using PETSc SNES: SolveNL", Resolution_P,
                         Operation_P, DofData_P0, GeoData_P0,
                         &DefineSystem_P, &DofData_P, Resolution2_P);
  Init_SystemData(DofData_P, 1);
  // the solution of the current time step, which no generation of the system
  // has created yet in a time loop (see Generate_System)
  Init_CurrentSolution(DofData_P);
  if(!DofData_P->CurrentSolution) {
    Message::Error("No current solution available");
    return;
  }
  // SNES iterates on dx, from the current solution (see Generate_Residual,
  // which also sets the current solution to each iterate): the starting point
  // is kept for the increment
  LinAlg_CopyVector(&DofData_P->CurrentSolution->x, &DofData_P->dx);
  gVector x0;
  LinAlg_CreateVector(&x0, DofData_P, DofData_P->NbrDof);
  LinAlg_CopyVector(&DofData_P->CurrentSolution->x, &x0);
  // a solver that did not converge is reported as an iterative loop that did
  // not, so that TimeLoopAdaptive rejects the time step ($NonlinearConverged
  // tells a time loop written in the .pro file)
  const int converged =
    LinAlg_SolveNL(&DofData_P->A, &DofData_P->b, &DofData_P->Jac,
                   &DofData_P->res, &DofData_P->Solver, &DofData_P->dx,
                   (Operation_P->Flag < 0) ? 0 : Operation_P->Flag);
  if(!converged) Run.IterativeLoopConverged = 0;
  Current.NonlinearConverged = converged ? 1. : 0.;
  // the solution is that of SNES, and dx the increment over the whole solve
  // (e.g. for GetNormIncrement)
  LinAlg_CopyVector(&DofData_P->dx, &DofData_P->CurrentSolution->x);
  LinAlg_SubVectorVector(&DofData_P->dx, &x0, &DofData_P->dx);
  LinAlg_DestroyVector(&x0);
  Free_UnusedSolutions(DofData_P);
}

// The line search of SolveJac in an IterativeLoopAdvanced with LineSearch: the
// iterate x_k = x_k-1 + dx_k-1 of the previous iteration is accepted if its
// residual r_k = b(x_k) - A(x_k) x_k, which the generation of the system has
// just computed for this iteration, is smaller than that of x_k-1 (by a
// fraction 1e-4 of the factor, Armijo's condition); otherwise the increment is
// halved, x_k = x_k-1 + dx_k-1 / 2, the system is generated again, and so on,
// down to the smallest factor of LineSearch. The full Newton step thus costs
// nothing more than without line search: only the iterations whose residual
// does not decrease generate the system again. If even the smallest factor
// does not decrease the residual, the iterate goes back to x_k-1 (the one with
// the smallest residual) and the loop stops, as not converged (a Newton
// direction that does not decrease the residual is not worth following, and
// TimeLoopAdaptive then rejects the time step).
struct LineSearchState {
  gVector x, dx; // the previous iterate and its increment
  long long n = -1; // the size of the vectors (-1: not created)
  double norm = 0.; // the norm of the residual at x
  double factor = 1.; // the factor of dx of the current iterate
  int loop = 0, iteration = 0; // the loop and the iteration of x
};
static std::map<struct DofData *, LineSearchState> lineSearchStates;

void Clear_LineSearch()
{
  for(auto &s : lineSearchStates) {
    if(s.second.n < 0) continue;
    LinAlg_DestroyVector(&s.second.x);
    LinAlg_DestroyVector(&s.second.dx);
  }
  lineSearchStates.clear();
}

// Before the solve: the line search on the increment of the previous iteration
// (see above); returns the norm of the residual of the current iterate, and
// sets failed if the residual did not decrease (the iterate is then x_k-1)
static double LineSearch_Before(struct DefineSystem *DefineSystem_P,
                                struct DofData *DofData_P,
                                struct DofData *DofData_P0, bool &failed)
{
  failed = false;
  LineSearchState &s = lineSearchStates[DofData_P];
  double norm;
  LinAlg_VectorNorm2(&DofData_P->res, &norm);
  const bool previous = (s.n == DofData_P->NbrDof &&
                         s.loop == Run.LineSearchLoop &&
                         s.iteration == (int)Current.Iteration - 1);
  // (a NaN norm does not decrease either)
  if(!previous || norm <= (1. - 1e-4 * s.factor) * s.norm) return norm;
  gVector *x = &DofData_P->CurrentSolution->x;
  while(s.factor / 2. >= Run.LineSearch * (1. - 1e-12)) {
    s.factor /= 2.;
    LinAlg_CopyVector(&s.x, x);
    LinAlg_AddVectorProdVectorDouble(x, &s.dx, s.factor, x);
    // the system and its Jacobian at the new iterate (see Operation_Generate)
    ReGenerate_System(DefineSystem_P, DofData_P, DofData_P0, 1);
    LinAlg_AddMatrixMatrix(&DofData_P->A, &DofData_P->Jac, &DofData_P->Jac);
    DofData_P->Flag_JacWithA = 1;
    LinAlg_ProdMatrixVector(&DofData_P->A, x, &DofData_P->res);
    LinAlg_SubVectorVector(&DofData_P->b, &DofData_P->res, &DofData_P->res);
    LinAlg_DummyVector(&DofData_P->res);
    LinAlg_VectorNorm2(&DofData_P->res, &norm);
    Message::Info("Line search: factor %g of the Newton increment, residual "
                  "%g (%g before the increment)", s.factor, norm, s.norm);
    if(norm <= (1. - 1e-4 * s.factor) * s.norm) return norm;
  }
  Message::Info("Line search: no decrease of the residual down to the factor "
                "%g: back to the previous iterate", s.factor);
  LinAlg_CopyVector(&s.x, x);
  failed = true;
  return s.norm;
}

// After the solve: the new iterate x + dx, from which the line search of the
// next iteration starts
static void LineSearch_After(struct DofData *DofData_P, double norm)
{
  LineSearchState &s = lineSearchStates[DofData_P];
  if(s.n != DofData_P->NbrDof) {
    if(s.n >= 0) {
      LinAlg_DestroyVector(&s.x);
      LinAlg_DestroyVector(&s.dx);
    }
    LinAlg_CreateVector(&s.x, DofData_P, DofData_P->NbrDof);
    LinAlg_CreateVector(&s.dx, DofData_P, DofData_P->NbrDof);
    s.n = DofData_P->NbrDof;
  }
  LinAlg_CopyVector(&DofData_P->CurrentSolution->x, &s.x);
  LinAlg_CopyVector(&DofData_P->dx, &s.dx);
  s.norm = norm;
  s.factor = 1.;
  s.loop = Run.LineSearchLoop;
  s.iteration = (int)Current.Iteration;
}

void Operation_SolveJac(struct Resolution *Resolution_P,
                        struct Operation *Operation_P,
                        struct DofData *DofData_P0,
                        struct GeoData *GeoData_P0,
                        struct Resolution *Resolution2_P,
                        struct DofData *DofData2_P0)
{
  double MeanError = 0.;
  double RelFactor_Modified;
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;

  // SolveJac : J(xn) dx = b(xn) - A(xn) xn ;  x = xn + dx

  int again = (Operation_P->Type == OPERATION_SOLVEJACAGAIN) ? 1 : 0;

  Init_OperationOnSystem(again ? "SolveJacAgain" : "SolveJac", Resolution_P,
                         Operation_P, DofData_P0, GeoData_P0,
                         &DefineSystem_P, &DofData_P, Resolution2_P);

  if(DofData_P->Flag_Init[0] < 2) {
    Message::Error(
      "Jacobian system not initialized (missing GenerateJac?)");
    return;
  }

  if(!DofData_P->CurrentSolution) {
    Message::Error("No current solution available");
    return;
  }

  const bool lineSearch = (!again && Run.IterativeLoopAdvanced &&
                          Run.LineSearch > 0.);
  double resNorm = 0.;
  if(lineSearch) {
    bool failed;
    resNorm = LineSearch_Before(DefineSystem_P, DofData_P, DofData_P0, failed);
    if(failed) { // (the loop stops, see Operation_IterativeLoopAdvanced)
      Run.LineSearchFailed = 1;
      return;
    }
  }

  if(!again)
    LinAlg_Solve(&DofData_P->Jac, &DofData_P->res, &DofData_P->Solver,
                 &DofData_P->dx);
  else
    LinAlg_SolveAgain(&DofData_P->Jac, &DofData_P->res, &DofData_P->Solver,
                      &DofData_P->dx);

  if(!Run.IterativeLoopAdvanced) {
    Cal_SolutionError(&DofData_P->dx, &DofData_P->CurrentSolution->x,
                      &MeanError);
    Current.Residual = MeanError;

    if(MeanError != MeanError) {
      Message::Warning("No valid solution found (NaN or Inf)!");
    }
    else {
      Message::Info("%3d Nonlinear Residual norm %14.12e",
                    (int)Current.Iteration, MeanError);
      Operation_ReportProgress("Residual", MeanError);
    }
  }

  Current.RelativeDifference += MeanError;
  // NB: Current.RelativeDifference is what is used for classical
  // IterativeLoop stopping criterion, and is reset to 0 at the beginning of
  // every iteration; if only one SolveJac is done:
  // Current.RelativeDifference = MeanError = Current.Residual

  Current.RelaxFac = Current.RelaxationFactor;
  if(!Run.IterativeLoopFlag) {
    LinAlg_ProdVectorDouble(&DofData_P->dx, Current.RelaxationFactor,
                            &DofData_P->dx);
  }
  else { // (experimental, see Run.IterativeLoopFlag)
    if(Current.Iteration == 1. ||
       MeanError < Current.RelativeDifferenceOld) {
      LinAlg_ProdVectorDouble(&DofData_P->dx, Current.RelaxationFactor,
                              &DofData_P->dx);
    }
    else {
      RelFactor_Modified = Current.RelaxationFactor /
                           (MeanError / Current.RelativeDifferenceOld);
      Message::Info("RelFactor modified = %g", RelFactor_Modified);
      Current.RelaxFac = RelFactor_Modified;
      LinAlg_ProdVectorDouble(&DofData_P->dx, RelFactor_Modified,
                              &DofData_P->dx);
      Cal_SolutionError(&DofData_P->dx, &DofData_P->CurrentSolution->x,
                        &MeanError);
      Message::Info("Mean error: %.3e", MeanError);
    }
  }

  if(lineSearch) LineSearch_After(DofData_P, resNorm);

  LinAlg_AddVectorVector(&DofData_P->CurrentSolution->x, &DofData_P->dx,
                         &DofData_P->CurrentSolution->x);
}

// SolveJac_AdaptRelax

// The norm of the residual b(x) - A(x) x, divided by the number of Dofs
static double Residual_Norm(struct DofData *DofData_P)
{
  double Norm;
  long long N;
  LinAlg_VectorNorm2(&DofData_P->res, &Norm);
  LinAlg_GetVectorSize(&DofData_P->res, &N);
  return Norm / (double)N;
}

// The norm of the residual at the trial solution x = x_Save + Frelax dx, which
// becomes the current one
static double Residual_AtTrialSolution(struct DefineSystem *DefineSystem_P,
                                       struct DofData *DofData_P,
                                       struct DofData *DofData_P0,
                                       gVector *x_Save, double Frelax)
{
  gVector *x = &DofData_P->CurrentSolution->x;
  LinAlg_CopyVector(x_Save, x);
  LinAlg_AddVectorProdVectorDouble(x, &DofData_P->dx, Frelax, x);

  // (the Jacobian matrix does not change)
  ReGenerate_System(DefineSystem_P, DofData_P, DofData_P0);
  LinAlg_ProdMatrixVector(&DofData_P->A, x, &DofData_P->res);
  LinAlg_SubVectorVector(&DofData_P->b, &DofData_P->res, &DofData_P->res);
  return Residual_Norm(DofData_P);
}

// The Newton step with an adaptive relaxation: the increment dx is given by
// J(xn) dx = b(xn) - A(xn) xn, and the new solution is xn + Frelax dx, with the
// relaxation factor Frelax that gives the smallest residual among those that
// are tried, according to CheckAll:
//   0: the factors of the list, until the residual increases
//   1: all the factors of the list
//   2: the largest factor that decreases the residual (from the one of the
//      previous iteration), starting from 1: the factor is multiplied by a
//      ratio as long as the residual decreases, or divided by the ratio until
//      it decreases (the list then only gives the number of tries)
void Operation_SolveJacAdaptRelax(struct Resolution *Resolution_P,
                                  struct Operation *Operation_P,
                                  struct DofData *DofData_P0,
                                  struct GeoData *GeoData_P0,
                                  struct Resolution *Resolution2_P,
                                  struct DofData *DofData2_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;
  auto &Op = Operation_P->Case.SolveJac_AdaptRelax;
  const double Fratio = GOLDENRATIO;

  Init_OperationOnSystem("SolveJacAdaptRelax", Resolution_P, Operation_P,
                         DofData_P0, GeoData_P0, &DefineSystem_P,
                         &DofData_P, Resolution2_P);

  if(DofData_P->Flag_Init[0] < 2) {
    Message::Error(
      "Jacobian system not initialized (missing GenerateJac?)");
    return;
  }
  if(!DofData_P->CurrentSolution) {
    Message::Error("No current solution available");
    return;
  }
  const int NbrSteps_relax = List_Nbr(Op.Factor_L);
  if(!NbrSteps_relax) {
    Message::Error("No factors provided for Adaptive Relaxation");
    return;
  }

  // the residual before the step (computed by GenerateJac)
  const double Error_Start = Residual_Norm(DofData_P);
  bool decreased = false;

  LinAlg_Solve(&DofData_P->Jac, &DofData_P->res, &DofData_P->Solver,
               &DofData_P->dx);

  gVector x_Save;
  LinAlg_CreateVector(&x_Save, DofData_P, DofData_P->NbrDof);
  LinAlg_CopyVector(&DofData_P->CurrentSolution->x, &x_Save);

  // (the JacNL terms, which only go in the Jacobian matrix, are skipped)
  Run.OnlyRHS = 1;

  double Error_Prev = 1e99, Frelax = 1., Frelax_Opt = 1., Frelax_Prev = 0.;
  if(Op.CheckAll == 2) {
    if(Current.Iteration > 1) Error_Prev = Current.Residual;
    Frelax_Prev = Frelax;
  }

  for(int istep = 0; istep < NbrSteps_relax; istep++) {
    if(Operation_MustStop()) break;

    if(Op.CheckAll < 2) List_Read(Op.Factor_L, istep, &Frelax);

    const double Norm = Residual_AtTrialSolution(DefineSystem_P, DofData_P,
                                                 DofData_P0, &x_Save, Frelax);
    Current.Residual = Norm;
    Current.NbrTestedFac = istep + 1;
    if(Norm < Error_Start) decreased = true;

    if(Norm < Error_Prev) {
      // the residual has decreased: the factor is the best one so far
      Error_Prev = Norm;
      Frelax_Opt = Frelax;
      if(Op.CheckAll == 2) {
        // after a decrease of the factor: done
        if(Frelax < Frelax_Prev && istep > 0) break;
        // otherwise the factor is increased
        Frelax_Prev = Frelax;
        Frelax = Frelax * Fratio;
      }
    }
    else if(Op.CheckAll == 2) {
      // after an increase of the factor: done
      if(Frelax > Frelax_Prev && istep > 0) break;
      // otherwise the factor is decreased
      Frelax_Prev = Frelax;
      Frelax = Frelax / Fratio;
    }
    else if(Op.CheckAll == 0 && istep > 0) {
      break;
    }
  }

  if(!decreased) {
    Message::Warning("SolveJacAdapt: LineSearch failed at TimeStep %g iter %g",
                     Current.TimeStep, Current.Iteration);
    Current.SolveJacAdaptFailed = 1;
  }

  // the new solution, with the best factor
  LinAlg_CopyVector(&x_Save, &DofData_P->CurrentSolution->x);
  LinAlg_AddVectorProdVectorDouble(&DofData_P->CurrentSolution->x,
                                   &DofData_P->dx, Frelax_Opt,
                                   &DofData_P->CurrentSolution->x);

  const double MeanError = Error_Prev;
  Current.RelaxFac = Frelax_Opt;
  // (the residual is the stop criterion of IterativeLoop)
  Current.Residual = MeanError;
  Current.RelativeDifference = MeanError;
  Message::Info(
    "%3d Nonlinear Residual norm %14.12e (optimal relaxation factor = %f)",
    (int)Current.Iteration, MeanError, Frelax_Opt);
  Operation_ReportProgress("Residual", MeanError);

  Run.OnlyRHS = 0;
  LinAlg_DestroyVector(&x_Save);
}

void Operation_EigenSolve(struct Resolution *Resolution_P,
                          struct Operation *Operation_P,
                          struct DofData *DofData_P0,
                          struct GeoData *GeoData_P0,
                          struct Resolution *Resolution2_P,
                          struct DofData *DofData2_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;

  Init_OperationOnSystem("EigenSolve", Resolution_P, Operation_P,
                         DofData_P0, GeoData_P0, &DefineSystem_P,
                         &DofData_P, Resolution2_P);
  DofData2_P0 =
    DofData_P0 + Operation_P->Case.EigenSolve.DefineOtherSystemIndex;
  EigenSolve(DofData_P, Operation_P->Case.EigenSolve.NumEigenvalues,
             Operation_P->Case.EigenSolve.Shift_r,
             Operation_P->Case.EigenSolve.Shift_i,
             Operation_P->Case.EigenSolve.FilterExpressionIndex,
             Operation_P->Case.EigenSolve.RationalCoefsNum,
             Operation_P->Case.EigenSolve.RationalCoefsDen,
             Operation_P->Case.EigenSolve.ApplyResolventRealFreqs,
             DofData2_P0);
}

void Operation_EigenSolveJac(struct Resolution *Resolution_P,
                             struct Operation *Operation_P,
                             struct DofData *DofData_P0,
                             struct GeoData *GeoData_P0,
                             struct Resolution *Resolution2_P,
                             struct DofData *DofData2_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;

  Init_OperationOnSystem("EigenSolveJac", Resolution_P, Operation_P,
                         DofData_P0, GeoData_P0, &DefineSystem_P,
                         &DofData_P, Resolution2_P);
  EigenSolve(DofData_P, Operation_P->Case.EigenSolve.NumEigenvalues,
             Operation_P->Case.EigenSolve.Shift_r,
             Operation_P->Case.EigenSolve.Shift_i,
             Operation_P->Case.EigenSolve.FilterExpressionIndex, NULL, NULL,
             NULL, NULL);
  // Insert intelligent convergence test here :-)
  Current.RelativeDifference = 1.0;
}
