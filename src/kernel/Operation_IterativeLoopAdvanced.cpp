// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.
//
// Contributor(s):
//   Michael Asam

#include "ProData.h"
#include "DofData.h"
#include "SolvingOperations.h"
#include "Message.h"
#include "Cal_Quantity.h"

double CalcMaxErrorRatio(Resolution *Resolution_P, DofData *DofData_P0,
                         List_T *ILsystems_L, List_T *LEPostOp_L,
                         List_T *xPrevious_L, List_T *PostOpSolutionPrevious_L)
{
  DofData *DofData_P = NULL;
  DefineSystem *DefineSystem_P;
  IterativeLoopSystem ILsystem;
  LoopErrorPostOperation ILPostOp;
  PostOpSolutions *PostOpSolutions_P;
  Solution *Solution_P;
  gVector *xPrevious_P, *xCurrent_P; // new and last solution vector
  gVector xError; // Local Truncation Error vector
  int NbrSolutions, PostOpSolLength;
  double ErrorRatio, MaxErrorRatio;

  MaxErrorRatio = 0.;

  // Loop through all given systems
  for(int i = 0; i < List_Nbr(ILsystems_L); i++) {
    List_Read(ILsystems_L, i, &ILsystem);
    DofData_P = DofData_P0 + ILsystem.SystemIndex;
    DefineSystem_P = (DefineSystem *)List_Pointer(Resolution_P->DefineSystem,
                                                  ILsystem.SystemIndex);
    xPrevious_P = (gVector *)List_Pointer(xPrevious_L, i);
    xCurrent_P = &DofData_P->CurrentSolution->x;

    // LinAlg_CreateVector derives the local (partition) layout from
    // Current.DofData, so it must point to the system owning the vector (which
    // is generated again with its own number of harmonics)
    Current.DofData = DofData_P;
    Current.NbrHar = DofData_P->NbrHar;
    LinAlg_CreateVector(&xError, DofData_P, DofData_P->NbrDof);

    switch(ILsystem.NormOf) {
    case SOLUTION:
      // Vector of errors: xError = xCurrent - xPrevious
      LinAlg_CopyVector(xCurrent_P, &xError);
      LinAlg_SubVectorVector(&xError, xPrevious_P, &xError);
      Cal_SolutionErrorRatio(&xError, xCurrent_P, ILsystem.SystemILreltol,
                             ILsystem.SystemILabstol, ILsystem.NormType,
                             &ErrorRatio);
      break;

    case RECALCRESIDUAL:
      // Calculating the actual residual: xError = b(xn)-A(xn)*xn
      // Works also for "Solve" but its computational expensive
      ReGenerate_System(DefineSystem_P, DofData_P, DofData_P0, 1);
      LinAlg_ProdMatrixVector(&DofData_P->A, &DofData_P->CurrentSolution->x,
                              &xError);
      LinAlg_SubVectorVector(&DofData_P->b, &xError, &xError);
      Cal_SolutionErrorRatio(&xError, &DofData_P->b, ILsystem.SystemILreltol,
                             ILsystem.SystemILabstol, ILsystem.NormType,
                             &ErrorRatio);
      break;

    case RESIDUAL:
      // Or alternatively look at the old residual (from e.g. SolveJac)
      // -> More efficient but causes one extra iteration
      Cal_SolutionErrorRatio(&DofData_P->res, &DofData_P->b,
                             ILsystem.SystemILreltol, ILsystem.SystemILabstol,
                             ILsystem.NormType, &ErrorRatio);
      break;

    default: Message::Error("Unknown object for error norm"); break;
    }

    LinAlg_DestroyVector(&xError);

    if(ErrorRatio != ErrorRatio) { // If ErrorRatio = NaN
      MaxErrorRatio = ErrorRatio;
      break;
    }
    else if(ErrorRatio > MaxErrorRatio)
      MaxErrorRatio = ErrorRatio;

    if(Message::GetVerbosity() > 5) {
      Message::Info(
        "IterativeLoopAdvanced: %s of %s error ratio from system %s:  %.3g",
        ILsystem.NormTypeString, ILsystem.NormOfString, DefineSystem_P->Name,
        ErrorRatio);
    }
  }

  // Loop through all specified PostOperations
  for(int i = 0; i < List_Nbr(LEPostOp_L); i++) {
    List_Read(LEPostOp_L, i, &ILPostOp);

    PostOpSolutions_P =
      (struct PostOpSolutions *)List_Pointer(Run.PostOpData_L, i);
    NbrSolutions = List_Nbr(PostOpSolutions_P->Solutions_L);
    Solution_P = (struct Solution *)List_Pointer(PostOpSolutions_P->Solutions_L,
                                                 NbrSolutions - 1);
    xPrevious_P = (gVector *)List_Pointer(PostOpSolutionPrevious_L, i);
    xCurrent_P = &Solution_P->x;

    LinAlg_GetVectorSize(xCurrent_P, &PostOpSolLength);
    LinAlg_CreateVector(&xError, DofData_P0, PostOpSolLength,
                        true); // sequential!

    // Vector of errors: xError = xCurrent - xPrevious
    LinAlg_CopyVector(xCurrent_P, &xError);
    LinAlg_SubVectorVector(&xError, xPrevious_P, &xError);
    Cal_SolutionErrorRatio(&xError, xCurrent_P, ILPostOp.PostOperationReltol,
                           ILPostOp.PostOperationAbstol, ILPostOp.NormType,
                           &ErrorRatio);

    LinAlg_DestroyVector(&xError);

    if(ErrorRatio != ErrorRatio) { // If ErrorRatio = NaN
      MaxErrorRatio = ErrorRatio;
      break;
    }
    else if(ErrorRatio > MaxErrorRatio)
      MaxErrorRatio = ErrorRatio;

    if(Message::GetVerbosity() > 5) {
      Message::Info(
        "IterativeLoopAdvanced: %s error ratio from PostOperation %s:  %.3g",
        ILPostOp.NormTypeString, ILPostOp.PostOperationName, ErrorRatio);
    }
  }
  Current.ResidualN = MaxErrorRatio;
  return MaxErrorRatio;
}

void Operation_IterativeLoopAdvanced
  (Resolution *Resolution_P, Operation *Operation_P, DofData *DofData_P0,
   GeoData *GeoData_P0, Resolution *Resolution2_P, DofData *DofData2_P0)
{
  int NbrMaxIteration, RelaxationFactorIndex;
  int Num_Iteration, NbrPostOps, SavePostOpDataIndex, NbrSolutions;
  double Save_Iteration, MaxErrorRatio = 0.;
  List_T *ILsystems_L, *LEPostOp_L, *xPrevious_L;
  List_T *LEPostOpNames_L, *PostOpSolutionPrevious_L;
  List_T *SavePostOpData_L;
  gVector *xPrevious_P, *PostOpResultPrevious_P;
  Value Value;
  DofData *DofData_P = NULL;
  IterativeLoopSystem ILsystem;
  PostOpSolutions *PostOpSolutions_P;
  Solution *Solution_P;

  NbrMaxIteration = Operation_P->Case.IterativeLoop.NbrMaxIteration;
  RelaxationFactorIndex = Operation_P->Case.IterativeLoop.RelaxationFactorIndex;
  ILsystems_L = Operation_P->Case.IterativeLoop.IterativeLoopSystems_L;
  LEPostOp_L = Operation_P->Case.IterativeLoop.IterativeLoopPOs_L;

  if(ILsystems_L == NULL)
    ILsystems_L = List_Create(1, 1, sizeof(TimeLoopAdaptiveSystem));
  if(LEPostOp_L == NULL)
    LEPostOp_L = List_Create(1, 1, sizeof(LoopErrorPostOperation));

  xPrevious_L = List_Create(4, 4, sizeof(gVector));
  PostOpSolutionPrevious_L = List_Create(4, 4, sizeof(gVector));

  // Just some checks and initialization

  // Check if initial solutions for all specified systems are available
  for(int i = 0; i < List_Nbr(ILsystems_L); i++) {
    List_Read(ILsystems_L, i, &ILsystem);
    DefineSystem *sys = (DefineSystem *)List_Pointer(Resolution_P->DefineSystem,
                                                     ILsystem.SystemIndex);
    DofData_P = DofData_P0 + ILsystem.SystemIndex;

    if(!List_Nbr(DofData_P->Solutions))
      Message::Error("No initial solution for system %s", sys->Name);

    gVector xPrevious_S;
    // LinAlg_CreateVector derives the local (partition) layout from
    // Current.DofData, so it must point to the system owning the vector
    Current.DofData = DofData_P;
    LinAlg_CreateVector(&xPrevious_S, DofData_P, DofData_P->NbrDof);
    List_Add(xPrevious_L, &xPrevious_S);
  }

  // Initializing stuff for PostOperations
  SavePostOpData_L = Run.PostOpData_L;
  Run.PostOpData_L = NULL;
  SavePostOpDataIndex = Run.PostOpDataIndex;
  Run.PostOpDataIndex = -1;
  NbrPostOps = List_Nbr(LEPostOp_L);
  LEPostOpNames_L = List_Create(NbrPostOps, 1, sizeof(char *));
  InitLEPostOperation(Resolution_P, DofData_P0, GeoData_P0, LEPostOp_L,
                      LEPostOpNames_L, PostOpSolutionPrevious_L);

  // the tolerance of the iterative linear solvers of the iterations (see
  // LinAlg_Solve), restored at the end for an enclosing loop
  int saveNbrTol = Run.NbrLinearSolverTolerance;
  double saveTol[2] = {Run.LinearSolverTolerance[0],
                       Run.LinearSolverTolerance[1]};
  int saveLoop = Run.LinearSolverToleranceLoop;
  if(Operation_P->Case.IterativeLoop.NbrLinearSolverTolerance) {
    Run.NbrLinearSolverTolerance =
      Operation_P->Case.IterativeLoop.NbrLinearSolverTolerance;
    for(int i = 0; i < 2; i++)
      Run.LinearSolverTolerance[i] =
        Operation_P->Case.IterativeLoop.LinearSolverTolerance[i];
    static int loops = 0;
    Run.LinearSolverToleranceLoop = ++loops;
  }
  // the line search of SolveJac (see Operation_SolveJac), restored at the end
  // for an enclosing loop
  double saveLineSearch = Run.LineSearch;
  int saveLineSearchLoop = Run.LineSearchLoop;
  // (the flag of an enclosing IterativeLoopAdvanced, put back after this one)
  const int saveIterativeLoopAdvanced = Run.IterativeLoopAdvanced;
  Run.LineSearch = Operation_P->Case.IterativeLoop.LineSearch;
  if(Run.LineSearch > 0.) {
    static int loops = 0;
    Run.LineSearchLoop = ++loops;
  }
  Run.LineSearchFailed = 0;

  // Iterative loop
  Save_Iteration = Current.Iteration;
  Current.SolveJacAdaptFailed = 0;
  // (only an error ratio below 1 is a convergence: not a line search that
  // fails, a PETSc error, a NaN, a Break or the maximum number of iterations)
  bool converged = false;

  for(Num_Iteration = 1; Num_Iteration <= NbrMaxIteration; Num_Iteration++) {
    Run.IterativeLoopAdvanced = 1;

    if(Operation_MustStop()) break;

    Current.Iteration = (double)Num_Iteration;
    Get_ValueOfExpressionByIndex(RelaxationFactorIndex, NULL, 0., 0., 0.,
                                 &Value);
    Current.RelaxationFactor = Value.Val[0];

    // Store the current solutions in xPrevious_L
    for(int i = 0; i < List_Nbr(ILsystems_L); i++) {
      List_Read(ILsystems_L, i, &ILsystem);
      DofData_P = DofData_P0 + ILsystem.SystemIndex;
      xPrevious_P = (gVector *)List_Pointer(xPrevious_L, i);
      LinAlg_CopyVector(&DofData_P->CurrentSolution->x, xPrevious_P);
    }

    // Store the current PostOperation results in PostOpSolutionPrevious_L
    if(NbrPostOps != List_Nbr(Run.PostOpData_L))
      Message::Error("Run.PostOpData_L list is not up to date");
    for(int i = 0; i < NbrPostOps; i++) {
      PostOpSolutions_P =
        (struct PostOpSolutions *)List_Pointer(Run.PostOpData_L, i);
      NbrSolutions = List_Nbr(PostOpSolutions_P->Solutions_L);
      if(!NbrSolutions)
        Message::Error("No initial result for PostOperation %s",
                       PostOpSolutions_P->PostOperation_P->Name);
      Solution_P = (struct Solution *)List_Pointer(
        PostOpSolutions_P->Solutions_L, NbrSolutions - 1);
      PostOpResultPrevious_P =
        (gVector *)List_Pointer(PostOpSolutionPrevious_L, i);
      LinAlg_CopyVector(&Solution_P->x, PostOpResultPrevious_P);
    }

    Message::Info("IterativeLoopAdvanced: Non linear iteration %d (Relaxation = %g)",
                  (int)Current.Iteration, Current.RelaxationFactor);

    // NB: SolveJac OR SolveJacAdapt are called here
    Treatment_Operation(Resolution_P, Operation_P->Case.IterativeLoop.Operation,
                        DofData_P0, GeoData_P0, Resolution2_P, DofData2_P0);

    if(Current.RelaxFac == 0)
      // neither SolveJac nor SolveJacAdapt has been called
      // ==> Copy the default RelaxationFactor in RelaxFac
      Current.RelaxFac = Current.RelaxationFactor;

    if(Operation_TakeBreak()) {
      Message::Info("Flag Break detected. Aborting IterativeLoop");
      break;
    }
    else if(Run.LineSearchFailed) {
      Run.IterativeLoopConverged = 0;
      Message::Warning("IterativeLoopAdvanced did NOT converge (no decrease "
                       "of the residual at iteration %d)",
                       (int)Current.Iteration);
      break;
    }
    else if(Message::GetLastPETScError()) {
      Message::Warning("No valid solution found (PETSc-Error: %d)! "
                       "Aborting IterativeLoopAdvanced",
                       Message::GetLastPETScError());
      break;
    }
    else if(NbrPostOps) // Execute the PostOperations if necessary
      Operation_PostOperation(Resolution_P, DofData_P0, GeoData_P0,
                              LEPostOpNames_L);

    // Check if converged
    MaxErrorRatio =
      CalcMaxErrorRatio(Resolution_P, DofData_P0, ILsystems_L, LEPostOp_L,
                        xPrevious_L, PostOpSolutionPrevious_L);
    if(MaxErrorRatio !=
       MaxErrorRatio) { // If ErrorRatio = NaN => There was no valid solution!
      Run.IterativeLoopConverged = 0;
      break;
    }

    Message::Info(
      "IterativeLoopAdvanced: Largest error ratio: %.3g  (after %d iteration%s)",
      MaxErrorRatio, (int)Current.Iteration,
      ((int)Current.Iteration == 1) ? "" : "s");
    Operation_ReportProgress("IterativeLoop/ILmaxErrorRatio", MaxErrorRatio);

    // NB: MaxErrorRatio is what is used for IterativeLoopAdvanced stop
    // criterion
    if(MaxErrorRatio < 1.) {
      converged = true;
      Message::Info(3,
                    "IterativeLoopAdvanced converged (%d iterations, error ratio %g)",
                    (int)Current.Iteration, MaxErrorRatio);
      break;
    }
  }

  if(Num_Iteration > NbrMaxIteration) {
    Num_Iteration = NbrMaxIteration;
    Run.IterativeLoopConverged = 0;
    Message::Warning(
      "IterativeLoopAdvanced did NOT converge (%d iterations, error ratio %g)",
      (int)Current.Iteration, MaxErrorRatio);
  }
  Current.Iteration = Save_Iteration;
  Current.NonlinearConverged = converged ? 1. : 0.;
  Run.IterativeLoopAdvanced = saveIterativeLoopAdvanced;
  Run.NbrLinearSolverTolerance = saveNbrTol;
  Run.LinearSolverTolerance[0] = saveTol[0];
  Run.LinearSolverTolerance[1] = saveTol[1];
  Run.LinearSolverToleranceLoop = saveLoop;
  Run.LineSearch = saveLineSearch;
  Run.LineSearchLoop = saveLineSearchLoop;
  Run.LineSearchFailed = 0;

  // Finally destroy vectors and delete Lists

  for(int i = 0; i < List_Nbr(ILsystems_L); i++)
    LinAlg_DestroyVector((gVector *)List_Pointer(xPrevious_L, i));
  List_Delete(xPrevious_L);

  ClearLEPostOperation(Resolution_P, DofData_P0, GeoData_P0, LEPostOp_L,
                       LEPostOpNames_L, PostOpSolutionPrevious_L, false);
  // (the empty lists created above)
  if(!Operation_P->Case.IterativeLoop.IterativeLoopSystems_L)
    List_Delete(ILsystems_L);
  if(!Operation_P->Case.IterativeLoop.IterativeLoopPOs_L)
    List_Delete(LEPostOp_L);

  Run.PostOpData_L = SavePostOpData_L;
  Run.PostOpDataIndex = SavePostOpDataIndex;
}
