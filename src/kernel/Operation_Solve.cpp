// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.
//
// Contributor(s):
//   Johan Gyselinck
//   Ruth Sabariego
//

#include <string.h>
#include <math.h>
#include <set>
#include <string>
#include "GetDPConfig.h"
#include "ProData.h"
#include "ProDefine.h"
#include "ProParser.h"
#include "GeoData.h"
#include "DofData.h"
#include "Cal_AssembleTerm.h"
#include "Cal_Quantity.h"
#include "Cal_Value.h"
#include "MovingBand2D.h"
#include "EigenSolve.h"
#include "Treatment_Formulation.h"
#include "SolvingAnalyse.h"
#include "SolvingOperations.h"
#include "MallocUtils.h"
#include "OS.h"
#include "Message.h"

#if defined(HAVE_GMSH)
#include <gmsh/GmshGlobal.h>
#include <gmsh/PView.h>
#endif

#define GOLDENRATIO 1.6180339887498948482

extern struct CurrentData Current;

// The operations that solve the systems.

/*  -->  G e t N o r m                          */
/*  ------------------------------------------  */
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

/*  -->  G e t R e s i d u a l                  */
/*  ------------------------------------------  */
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

  /*  Compute : res = b - A x and return ||res||_2 */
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
    if(Message::GetProgressMeterStep() > 0 &&
       Message::GetProgressMeterStep() < 100)
      Message::AddOnelabNumberChoice(Message::GetOnelabClientName() +
                                       "/Residual",
                                     std::vector<double>(1, residual));
  }
  else
    Message::Error("No current solution available");
}

/*  -->  A p p l y                              */
/*  ------------------------------------------  */
void Operation_Apply(struct Resolution *Resolution_P,
                     struct Operation *Operation_P,
                     struct DofData *DofData_P0,
                     struct GeoData *GeoData_P0,
                     struct Resolution *Resolution2_P,
                     struct DofData *DofData2_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;

  /*  Compute : x <- A x  */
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

/*  -->  S e t S o l v e r O p t i o n s        */
/*  ------------------------------------------  */
void Operation_SetGlobalSolverOptions(struct Resolution *Resolution_P,
                                      struct Operation *Operation_P,
                                      struct DofData *DofData_P0,
                                      struct GeoData *GeoData_P0,
                                      struct Resolution *Resolution2_P,
                                      struct DofData *DofData2_P0)
{
  Message::Info("SetGlobalSolverOptions[\"%s\"]",
                Operation_P->Case.SetGlobalSolverOptions.String);
  LinAlg_SetGlobalSolverOptions(
    Operation_P->Case.SetGlobalSolverOptions.String);
}

/*  -->  S o l v e                              */
/*  ------------------------------------------  */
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

  /*  Solve : A x = b  */
  Init_OperationOnSystem((again == 2) ? "SolveAgainWithOther" :
                         (again == 1) ? "SolveAgain" :
                                        "Solve",
                         Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                         &DefineSystem_P, &DofData_P, Resolution2_P);

  if(!DofData_P->CurrentSolution) {
    Message::Error("No current solution available");
    return;
  }

  if(DofData_P->Flag_Only) {
    // FIXME: this should move to a separate operation, so that solve
    // does just solve...
    if(DofData_P->Flag_InitOnly[0]) {
      LinAlg_AddMatrixMatrix(&DofData_P->A, &DofData_P->A1, &DofData_P->A);
      LinAlg_AddVectorVector(&DofData_P->b, &DofData_P->b1, &DofData_P->b);
    }

    if(DofData_P->Flag_InitOnly[1]) {
      LinAlg_AddMatrixMatrix(&DofData_P->A, &DofData_P->A2, &DofData_P->A);
      LinAlg_AddVectorVector(&DofData_P->b, &DofData_P->b2, &DofData_P->b);
    }
    if(DofData_P->Flag_InitOnly[2]) {
      LinAlg_AddMatrixMatrix(&DofData_P->A, &DofData_P->A3, &DofData_P->A);
      LinAlg_AddVectorVector(&DofData_P->b, &DofData_P->b3, &DofData_P->b);
    }

    LinAlg_AssembleMatrix(&DofData_P->A);
    LinAlg_AssembleVector(&DofData_P->b);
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

/*  -->  S o l v e N L                          */
/*  ------------------------------------------  */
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
  if(!DofData_P->CurrentSolution) {
    Message::Error("No current solution available");
    return;
  }
  // SNES iterates on dx, from the current solution (see Generate_Residual)
  LinAlg_CopyVector(&DofData_P->CurrentSolution->x, &DofData_P->dx);
  LinAlg_SolveNL(&DofData_P->A, &DofData_P->b, &DofData_P->Jac,
                 &DofData_P->res, &DofData_P->Solver, &DofData_P->dx,
                 (Operation_P->Flag < 0) ? 0 : Operation_P->Flag);
  LinAlg_CopyVector(&DofData_P->dx, &DofData_P->CurrentSolution->x);
}

/*  -->  S o l v e J a c                        */
/*  ------------------------------------------  */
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

  /*  SolveJac : J(xn) dx = b(xn) - A(xn) xn ;  x = xn + dx  */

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

  if(DofData_P->Flag_Only) {
    // FIXME: this should move to a separate operation, so that solve
    // does just solve...
    if(DofData_P->Flag_InitOnly[0]) {
      LinAlg_AddMatrixMatrix(&DofData_P->A, &DofData_P->A1, &DofData_P->A);
      LinAlg_AddVectorVector(&DofData_P->b, &DofData_P->b1, &DofData_P->b);
    }

    if(DofData_P->Flag_InitOnly[1]) {
      LinAlg_AddMatrixMatrix(&DofData_P->A, &DofData_P->A2, &DofData_P->A);
      LinAlg_AddVectorVector(&DofData_P->b, &DofData_P->b2, &DofData_P->b);
    }
    if(DofData_P->Flag_InitOnly[2]) {
      LinAlg_AddMatrixMatrix(&DofData_P->A, &DofData_P->A3, &DofData_P->A);
      LinAlg_AddVectorVector(&DofData_P->b, &DofData_P->b3, &DofData_P->b);
    }
    LinAlg_AssembleMatrix(&DofData_P->A);
    LinAlg_AssembleVector(&DofData_P->b);

    // for normal (without Flag_Only) assemblies, the full Jacobian is
    // computed at the end of GenerateJac, as it should be.
    LinAlg_AddMatrixMatrix(&DofData_P->A, &DofData_P->Jac, &DofData_P->Jac);
    LinAlg_ProdMatrixVector(&DofData_P->A, &DofData_P->CurrentSolution->x,
                            &DofData_P->res);
    LinAlg_SubVectorVector(&DofData_P->b, &DofData_P->res, &DofData_P->res);
    LinAlg_DummyVector(&DofData_P->res);
  }

  if(!again)
    LinAlg_Solve(&DofData_P->Jac, &DofData_P->res, &DofData_P->Solver,
                 &DofData_P->dx);
  else
    LinAlg_SolveAgain(&DofData_P->Jac, &DofData_P->res, &DofData_P->Solver,
                      &DofData_P->dx);

  if(!OpState.IterativeLoopAdvanced) {
    Cal_SolutionError(&DofData_P->dx, &DofData_P->CurrentSolution->x, 0,
                      &MeanError);
    Current.Residual = MeanError;

    if(MeanError != MeanError) {
      Message::Warning("No valid solution found (NaN or Inf)!");
    }
    else {
      Message::Info("%3ld Nonlinear Residual norm %14.12e",
                    (int)Current.Iteration, MeanError);
      if(Message::GetProgressMeterStep() > 0 &&
         Message::GetProgressMeterStep() < 100)
        Message::AddOnelabNumberChoice(Message::GetOnelabClientName() +
                                         "/Residual",
                                       std::vector<double>(1, MeanError));
    }
  }

  Current.RelativeDifference += MeanError;
  // NB: Current.RelativeDifference is what is used for classical
  // IterativeLoop stopping criterion, and is reset to 0 at the beginning of
  // every iteration; if only one SolveJac is done:
  // Current.RelativeDifference = MeanError = Current.Residual

  if(!OpState.IterativeLoopFlag) {
    LinAlg_ProdVectorDouble(&DofData_P->dx, Current.RelaxationFactor,
                            &DofData_P->dx);
  }
  else { // (experimental, see OpState.IterativeLoopFlag)
    if(Current.Iteration == 1. ||
       MeanError < Current.RelativeDifferenceOld) {
      LinAlg_ProdVectorDouble(&DofData_P->dx, Current.RelaxationFactor,
                              &DofData_P->dx);
    }
    else {
      RelFactor_Modified = Current.RelaxationFactor /
                           (MeanError / Current.RelativeDifferenceOld);
      Message::Info("RelFactor modified = %g", RelFactor_Modified);
      LinAlg_ProdVectorDouble(&DofData_P->dx, RelFactor_Modified,
                              &DofData_P->dx);
      Cal_SolutionError(&DofData_P->dx, &DofData_P->CurrentSolution->x, 0,
                        &MeanError);
      // LinAlg_VectorNorm2(&DofData_P->dx, &MeanError);
      Message::Info("Mean error: %.3e", MeanError);
    }
  }

  LinAlg_AddVectorVector(&DofData_P->CurrentSolution->x, &DofData_P->dx,
                         &DofData_P->CurrentSolution->x);
}

/*  -->  S o l v e J a c _ A d a p t R e l a x  */
/*  ------------------------------------------  */
void Operation_SolveJacAdaptRelax(struct Resolution *Resolution_P,
                                  struct Operation *Operation_P,
                                  struct DofData *DofData_P0,
                                  struct GeoData *GeoData_P0,
                                  struct Resolution *Resolution2_P,
                                  struct DofData *DofData2_P0)
{
  double MeanError = 0.;
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;
  int N;
  gVector x_Save;
  int NbrSteps_relax;
  double Norm;
  double Frelax;
  double Frelax_Opt;
  double Error_Prev;
  double Frelax_Prev = 0.;
  double Fratio;
  int istep;

  /*  get increment dx by solving : J(xn) dx = b(xn) - A(xn) xn */
  Fratio = GOLDENRATIO;
  // Fratio   = 2;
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

  LinAlg_Solve(&DofData_P->Jac, &DofData_P->res, &DofData_P->Solver,
               &DofData_P->dx);

  /* save CurrentSolution */
  LinAlg_CreateVector(&x_Save, &DofData_P->Solver, DofData_P->NbrDof);
  LinAlg_CopyVector(&DofData_P->CurrentSolution->x, &x_Save);

  OpState.OnlyRHS = 1;
  /* MHBilinear-terms do not contribute to the RHS and residual, and are
   * thus disregarded */

  /* init dummy values */
  Error_Prev = 1e99;
  Frelax_Opt = 1.;

  if(!(NbrSteps_relax =
         List_Nbr(Operation_P->Case.SolveJac_AdaptRelax.Factor_L))) {
    Message::Error("No factors provided for Adaptive Relaxation");
    return;
  }

  /* CheckAll Meaning:
      0 : try first relaxation factors (from the list) and stops when the
          residual goes up
      1 : try every relaxation factors (from the list) and keep the optimal
     one 2 : find the maximum relaxation factor that decreases the residual:
          - start with the relaxation factor from the previous time step or
            from the previous iteration
          - the relaxation factor is multiplied by a ratio as long as the
            residual decreases
          - the relaxation factor is decreased by a ratio until a decreasing
            residual is found */

  if(Operation_P->Case.SolveJac_AdaptRelax.CheckAll == 2) {
    Frelax = 1;
    if(Current.Iteration > 1) { Error_Prev = Current.Residual; }
    Frelax_Opt = Frelax;
    Frelax_Prev = Frelax;
  }

  for(istep = 0; istep < NbrSteps_relax; istep++) {
    if(Message::GetOnelabAction() == "stop" || Message::GetErrorCount())
      break;

    /* set Frelax : */
    if(Operation_P->Case.SolveJac_AdaptRelax.CheckAll < 2)
      List_Read(Operation_P->Case.SolveJac_AdaptRelax.Factor_L, istep,
                &Frelax);

    /* new trial solution = x + Frelax * dx */
    LinAlg_CopyVector(&x_Save, &DofData_P->CurrentSolution->x);
    LinAlg_AddVectorProdVectorDouble(&DofData_P->CurrentSolution->x,
                                     &DofData_P->dx, Frelax,
                                     &DofData_P->CurrentSolution->x);

    /* calculate residual with trial solution */
    ReGenerate_System(DefineSystem_P, DofData_P, DofData_P0);
    if(OpState.AddMHMoving) { // Contribution of the moving band
                           // (precalculated)
      // Jac does not change (Flag_Jac = 0, default argument of
      // ReGenerate_System)
      LinAlg_AddMatrixMatrix(&DofData_P->A, &DofData_P->A_MH_moving,
                             &DofData_P->A);
    }
    LinAlg_ProdMatrixVector(&DofData_P->A, &DofData_P->CurrentSolution->x,
                            &DofData_P->res);
    LinAlg_SubVectorVector(&DofData_P->b, &DofData_P->res, &DofData_P->res);

    /* check whether norm of residual is smaller than previous ones */
    LinAlg_VectorNorm2(&DofData_P->res, &Norm);
    LinAlg_GetVectorSize(&DofData_P->res, &N);
    Norm /= (double)N;

    Current.Residual = Norm;
    Current.NbrTestedFac = istep + 1;

    if(Norm < Error_Prev) {
      // if the residual has decreased save the current relaxation factor as
      // optimal
      Error_Prev = Norm;
      Frelax_Opt = Frelax;
      if(Operation_P->Case.SolveJac_AdaptRelax.CheckAll == 2) {
        if(Frelax < Frelax_Prev && istep > 0) {
          // if the factor has been decreased ...  and a decreasing residual
          // has been found => break
          break;
        }
        // if the factor has been increased ...  => increase the factor (as
        // long as the residual decreases)
        Frelax_Prev = Frelax;
        Frelax = Frelax * Fratio;
      }
    }
    else if(Operation_P->Case.SolveJac_AdaptRelax.CheckAll == 2) {
      if(Frelax > Frelax_Prev && istep > 0) {
        // if the factor has been increased ...  but the residual has
        // increased => break
        break;
      }
      // if the factor has been decreased ...  => decrease the factor (until
      // a decreasing residual is found)
      Frelax_Prev = Frelax;
      Frelax = Frelax / Fratio;
    }
    else if(Operation_P->Case.SolveJac_AdaptRelax.CheckAll == 0 &&
            istep > 0) {
      // if the residual has increased ...  => break
      break;
    }
    if(istep == NbrSteps_relax - 1 &&
       Operation_P->Case.SolveJac_AdaptRelax.CheckAll != 1) {
      Message::Warning(
        "SolveJacAdapt: LineSearch failed at TimeStep %g iter %g",
        Current.TimeStep, Current.Iteration);
      Current.SolveJacAdaptFailed = 1;
    }
  }
  // Message::Info(" => optimal relaxation factor = %f", Frelax_Opt) ;

  /*  solution = x + Frelax_Opt * dx */
  LinAlg_CopyVector(&x_Save, &DofData_P->CurrentSolution->x);
  LinAlg_AddVectorProdVectorDouble(&DofData_P->CurrentSolution->x,
                                   &DofData_P->dx, Frelax_Opt,
                                   &DofData_P->CurrentSolution->x);

  MeanError = Error_Prev;

  Current.RelaxFac = Frelax_Opt;

  // Residual computed here with SolveJacAdapt (useful to test stop
  // criterion
  //  in classical IterativeLoop then)
  Current.Residual = MeanError;
  Message::Info(
    "%3ld Nonlinear Residual norm %14.12e (optimal relaxation factor = %f)",
    (int)Current.Iteration, MeanError, Frelax_Opt);
  if(Message::GetProgressMeterStep() > 0 &&
     Message::GetProgressMeterStep() < 100)
    Message::AddOnelabNumberChoice(Message::GetOnelabClientName() +
                                     "/Residual",
                                   std::vector<double>(1, MeanError));

  // NB: Current.RelativeDifference is what is used for classical
  // IterativeLoop stop criterion here: Current.RelativeDifference =
  // MeanError = Current.Residual;
  Current.RelativeDifference = MeanError;
  OpState.OnlyRHS = 0;
  LinAlg_DestroyVector(&x_Save);
}

/*  -->  EigenSolve                             */
/*  ------------------------------------------  */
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

/*  -->  EigenSolveJac                             */
/*  ------------------------------------------  */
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
  /* Insert intelligent convergence test here :-) */
  Current.RelativeDifference = 1.0;
}
