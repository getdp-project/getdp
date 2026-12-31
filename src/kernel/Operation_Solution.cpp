// GetDP - Copyright (C) 1997-2027 P. Dular and C. Geuzaine, University of Liège
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include <string>
#include <string.h>
#include <algorithm>
#include "GetDPConfig.h"
#include "ProData.h"
#include "ProParser.h"
#include "GeoData.h"
#include "DofData.h"
#include "SolvingAnalyse.h"
#include "SolvingOperations.h"
#include "MallocUtils.h"
#include "Message.h"

// The operations on the solutions of the systems: creation, initial values,
// files, corrections, and exchanges with the right-hand side and the residual.

void Free_UnusedSolutions(struct DofData *DofData_P)
{
  struct Solution *Solution_P;
  int index = -1;

  // We store 1 solution too much (to allow for an imbricated iterative loop),
  // and at least the solutions that the extrapolation of the next time step
  // needs (SetExtrapolationOrder: one more than its order)

  if(!Opt.Pos && !Run.KeepSolutions) {
    int kept;
    switch(Run.TypeTime) {
    case TIME_THETA:
      // For TimeLoopAdaptive (Trapezoidal) we need 3 past solutions for the
      // predictor
      kept = Run.InTimeLoopAdaptive ? 4 : 3;
      break;
    case TIME_GEAR:
      // 7 past solutions (for Gear_6)
      kept = 8;
      break;
    case TIME_NEWMARK: kept = 3; break;
    default:
      // FIXME: when doing a handmade loop in the pro file - we should clearly
      // introduce a parameter for this.
      kept = Run.ExtrapolationOrder + 9;
      break;
    }
    kept = std::max(kept, Run.ExtrapolationOrder + 1);
    index = List_Nbr(DofData_P->Solutions) - 1 - kept;

    if(index >= 0) {
      Solution_P = (struct Solution *)List_Pointer(DofData_P->Solutions, index);
      if(Solution_P->SolutionExist) {
        Message::Info("Freeing Solution %d", index);
        LinAlg_DestroyVector(&Solution_P->x);
        Free(Solution_P->TimeFunctionValues);
        Solution_P->SolutionExist = 0;
      }
    }
  }
}

// A new solution of a system for the current time step: its time and the
// values of the time functions are set, and its vector is created (not set)
void Init_Solution(struct Solution *Solution_P,
                   struct DofData *DofData_P)
{
  Run.PastStepsEpoch++;
  Solution_P->TimeStep = (int)Current.TimeStep;
  Dof_SetSolutionAttributes(DofData_P, Solution_P);
  Solution_P->TimeFunctionValues = Get_TimeFunctionValues(DofData_P);
  Solution_P->SolutionExist = 1;
  LinAlg_CreateVector(&Solution_P->x, DofData_P, DofData_P->NbrDof);
}

void Operation_SelectCorrection(struct Resolution *Resolution_P,
                                struct Operation *Operation_P,
                                struct DofData *DofData_P0,
                                struct GeoData *GeoData_P0,
                                struct Resolution *Resolution2_P,
                                struct DofData *DofData2_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;

  Init_OperationOnSystem("SelectCorrection", Resolution_P, Operation_P,
                         DofData_P0, GeoData_P0, &DefineSystem_P,
                         &DofData_P, Resolution2_P);
  if(!Operation_P->Case.SelectCorrection.Iteration) {
    // Full solution to be considered again
    Message::Info("  Full solution to be considered again");
    if(DofData_P->CorrectionSolutions.Flag) {
      DofData_P->CorrectionSolutions.Flag = 0;
      DofData_P->Solutions =
        DofData_P->CorrectionSolutions.Save_FullSolutions;
      DofData_P->CurrentSolution =
        DofData_P->CorrectionSolutions.Save_CurrentFullSolution;
    }
    else {
      Message::Error(
        "SelectCorrection: DofData #%d already selected as a full solution",
        DofData_P->Num);
    }
  }
  else {
    // Last correction to be considered
    if(!DofData_P->CorrectionSolutions.Flag) {
      DofData_P->CorrectionSolutions.Flag = 1;
      DofData_P->CorrectionSolutions.Save_FullSolutions =
        DofData_P->Solutions;
      DofData_P->CorrectionSolutions.Save_CurrentFullSolution =
        DofData_P->CurrentSolution;

      // last correction solutions
      int i;
      if((i = List_Nbr(DofData_P->CorrectionSolutions.AllSolutions) - 1) >=
         0) {
        List_Read(DofData_P->CorrectionSolutions.AllSolutions, i,
                  &DofData_P->Solutions);
      }
      else {
        DofData_P->CorrectionSolutions.AllSolutions =
          List_Create(10, 10, sizeof(List_T *));
        DofData_P->Solutions = List_Create(20, 20, sizeof(struct Solution));
        List_Add(DofData_P->CorrectionSolutions.AllSolutions,
                 &DofData_P->Solutions);
      }

      // last time step correction
      if((i = List_Nbr(DofData_P->Solutions) - 1) >= 0) {
        DofData_P->CurrentSolution =
          (struct Solution *)List_Pointer(DofData_P->Solutions, i);
      }
      else {
        DofData_P->CurrentSolution = NULL;
        // CurrentSolution will be defined later
      }
    }
    else {
      Message::Error(
        "SelectCorrection: DofData #%d already selected as a correction",
        DofData_P->Num);
    }
  }
}

void Operation_AddCorrection(struct Resolution *Resolution_P,
                             struct Operation *Operation_P,
                             struct DofData *DofData_P0,
                             struct GeoData *GeoData_P0,
                             struct Resolution *Resolution2_P,
                             struct DofData *DofData2_P0)
{
  double MeanError = 0.;
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;
  struct Solution Solution_S;

  Init_OperationOnSystem("AddCorrection", Resolution_P, Operation_P,
                         DofData_P0, GeoData_P0, &DefineSystem_P,
                         &DofData_P, Resolution2_P);

  if(DofData_P->CorrectionSolutions.Flag) {
    if(DofData_P->CorrectionSolutions.Save_CurrentFullSolution->TimeStep !=
       DofData_P->CurrentSolution->TimeStep) {
      Init_Solution(&Solution_S, DofData_P);
      LinAlg_ZeroVector(&Solution_S.x);

      List_Add(DofData_P->CorrectionSolutions.Save_FullSolutions,
               &Solution_S);
      DofData_P->CorrectionSolutions.Save_CurrentFullSolution =
        (struct Solution *)List_Pointer(
          DofData_P->CorrectionSolutions.Save_FullSolutions,
          List_Nbr(DofData_P->CorrectionSolutions.Save_FullSolutions) - 1);
    }

    Cal_SolutionError(
      &DofData_P->CurrentSolution->x,
      &DofData_P->CorrectionSolutions.Save_CurrentFullSolution->x, &MeanError);
    Message::Info("Mean error: %.3e  (after %d iteration%s)", MeanError,
                  (int)Current.Iteration,
                  ((int)Current.Iteration == 1) ? "" : "s");
    Operation_ReportProgress("Residual", MeanError);

    Current.RelativeDifference +=
      MeanError * Operation_P->Case.AddCorrection.Alpha;

    LinAlg_AddVectorVector(
      &DofData_P->CorrectionSolutions.Save_CurrentFullSolution->x,
      &DofData_P->CurrentSolution->x,
      &DofData_P->CorrectionSolutions.Save_CurrentFullSolution->x);
  }
  else {
    Message::Error(
      "AddCorrection: DofData #%d is not selected as a correction",
      DofData_P->Num);
  }
}

void Operation_InitCorrection(struct Resolution *Resolution_P,
                              struct Operation *Operation_P,
                              struct DofData *DofData_P0,
                              struct GeoData *GeoData_P0,
                              struct Resolution *Resolution2_P,
                              struct DofData *DofData2_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;
  struct Solution Solution_S;

  Init_OperationOnSystem("InitCorrection", Resolution_P, Operation_P,
                         DofData_P0, GeoData_P0, &DefineSystem_P,
                         &DofData_P, Resolution2_P);

  if(DofData_P->CorrectionSolutions.Flag) {
    Init_Solution(&Solution_S, DofData_P);

    // The last full solution, if any, initializes the current correction
    if(List_Nbr(DofData_P->CorrectionSolutions.Save_FullSolutions)) {
      LinAlg_CopyVector(
        &((struct Solution *)List_Pointer(
            DofData_P->CorrectionSolutions.Save_FullSolutions,
            List_Nbr(DofData_P->CorrectionSolutions.Save_FullSolutions) -
              1))
           ->x,
        &Solution_S.x);
    }
    else {
      LinAlg_ZeroVector(&Solution_S.x);
    }

    List_Add(DofData_P->Solutions, &Solution_S);
    DofData_P->CurrentSolution = (struct Solution *)List_Pointer(
      DofData_P->Solutions, List_Nbr(DofData_P->Solutions) - 1);
  }
  else {
    Message::Error(
      "InitCorrection: DofData #%d is not selected as a correction",
      DofData_P->Num);
  }
}

void Operation_MultiplySolution(struct Resolution *Resolution_P,
                                struct Operation *Operation_P,
                                struct DofData *DofData_P0,
                                struct GeoData *GeoData_P0,
                                struct Resolution *Resolution2_P,
                                struct DofData *DofData2_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;

  Init_OperationOnSystem("MultiplySolution", Resolution_P, Operation_P,
                         DofData_P0, GeoData_P0, &DefineSystem_P,
                         &DofData_P, Resolution2_P);

  LinAlg_ProdVectorDouble(&DofData_P->CurrentSolution->x,
                          Operation_P->Case.MultiplySolution.Alpha,
                          &DofData_P->CurrentSolution->x);
}

void Operation_AddOppositeFullSolution(struct Resolution *Resolution_P,
                                       struct Operation *Operation_P,
                                       struct DofData *DofData_P0,
                                       struct GeoData *GeoData_P0,
                                       struct Resolution *Resolution2_P,
                                       struct DofData *DofData2_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;

  Init_OperationOnSystem("AddOppositeFullSolution", Resolution_P,
                         Operation_P, DofData_P0, GeoData_P0,
                         &DefineSystem_P, &DofData_P, Resolution2_P);
  LinAlg_AddVectorProdVectorDouble(
    &DofData_P->CurrentSolution->x,
    &DofData_P->CorrectionSolutions.Save_CurrentFullSolution->x, -1.,
    &DofData_P->CurrentSolution->x);
}

void Operation_SetRHSAsSolution(struct Resolution *Resolution_P,
                                struct Operation *Operation_P,
                                struct DofData *DofData_P0,
                                struct GeoData *GeoData_P0,
                                struct Resolution *Resolution2_P,
                                struct DofData *DofData2_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;

  // Compute : x <- b
  Init_OperationOnSystem("SetRHSAsSolution", Resolution_P, Operation_P,
                         DofData_P0, GeoData_P0, &DefineSystem_P,
                         &DofData_P, Resolution2_P);
  if(DofData_P->CurrentSolution)
    LinAlg_CopyVector(&DofData_P->b, &DofData_P->CurrentSolution->x);
  else
    Message::Error("No current solution available");
}

void Operation_SetSolutionAsRHS(struct Resolution *Resolution_P,
                                struct Operation *Operation_P,
                                struct DofData *DofData_P0,
                                struct GeoData *GeoData_P0,
                                struct Resolution *Resolution2_P,
                                struct DofData *DofData2_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;

  // Compute : b <- x
  Init_OperationOnSystem("SetSolutionAsRHS", Resolution_P, Operation_P,
                         DofData_P0, GeoData_P0, &DefineSystem_P,
                         &DofData_P, Resolution2_P);
  if(DofData_P->CurrentSolution)
    LinAlg_CopyVector(&DofData_P->CurrentSolution->x, &DofData_P->b);
  else
    Message::Error("No current solution available");
}

void Operation_SetIncrementAsSolution(struct Resolution *Resolution_P,
                                      struct Operation *Operation_P,
                                      struct DofData *DofData_P0,
                                      struct GeoData *GeoData_P0,
                                      struct Resolution *Resolution2_P,
                                      struct DofData *DofData2_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;

  // Compute : x <- dx
  Init_OperationOnSystem("SetIncrementAsSolution", Resolution_P,
                         Operation_P, DofData_P0, GeoData_P0,
                         &DefineSystem_P, &DofData_P, Resolution2_P);
  if(DofData_P->CurrentSolution)
    LinAlg_CopyVector(&DofData_P->dx, &DofData_P->CurrentSolution->x);
  else
    Message::Error("No current solution available");
}

void Operation_SwapSolutionAndRHS(struct Resolution *Resolution_P,
                                  struct Operation *Operation_P,
                                  struct DofData *DofData_P0,
                                  struct GeoData *GeoData_P0,
                                  struct Resolution *Resolution2_P,
                                  struct DofData *DofData2_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;

  Init_OperationOnSystem("SwapSolutionAndRHS", Resolution_P, Operation_P,
                         DofData_P0, GeoData_P0, &DefineSystem_P,
                         &DofData_P, Resolution2_P);
  if(DofData_P->CurrentSolution)
    LinAlg_SwapVector(&DofData_P->CurrentSolution->x, &DofData_P->b);
  else
    Message::Error("No current solution available");
}

void Operation_SwapSolutionAndResidual(struct Resolution *Resolution_P,
                                       struct Operation *Operation_P,
                                       struct DofData *DofData_P0,
                                       struct GeoData *GeoData_P0,
                                       struct Resolution *Resolution2_P,
                                       struct DofData *DofData2_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;

  Init_OperationOnSystem("SwapSolutionAndResidual", Resolution_P,
                         Operation_P, DofData_P0, GeoData_P0,
                         &DefineSystem_P, &DofData_P, Resolution2_P);
  if(DofData_P->CurrentSolution)
    LinAlg_SwapVector(&DofData_P->CurrentSolution->x, &DofData_P->res);
  else
    Message::Error("No current solution available");
}

void Operation_CopyDofs(struct Resolution *Resolution_P,
                        struct Operation *Operation_P,
                        struct DofData *DofData_P0,
                        struct GeoData *GeoData_P0,
                        struct Resolution *Resolution2_P,
                        struct DofData *DofData2_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;
  struct Dof *Dof_P;

  Init_OperationOnSystem("CopyDegreesOfFreedom", Resolution_P, Operation_P,
                         DofData_P0, GeoData_P0, &DefineSystem_P,
                         &DofData_P, Resolution2_P);
  if(!Operation_P->Case.Copy.useList || !Operation_P->Case.Copy.to) {
    Message::Error("Degrees of freedom can only be copied to a list");
  }
  else if(Dof_UseLocalDofs()) {
    Message::Error("Rank-local Dofs (use -all-dofs) do not handle CopyDegreesOfFreedom");
  }
  else {
    std::vector<double> v;
    for(int i = 0; i < List_Nbr(DofData_P->DofList); i++) {
      Dof_P = (struct Dof *)List_Pointer(DofData_P->DofList, i);
      v.push_back(Dof_P->NumType);
      v.push_back(Dof_P->Entity);
      v.push_back(Dof_P->Harmonic);
      v.push_back(Dof_P->Type);
      switch(Dof_P->Type) {
      case DOF_UNKNOWN: v.push_back(Dof_P->Case.Unknown.NumDof); break;
      case DOF_FIXEDWITHASSOCIATE:
      case DOF_FIXEDWITHASSOCIATE_SOLVE:
        v.push_back(Dof_P->Case.FixedAssociate.NumDof);
        break;
      case DOF_FIXED:
      case DOF_FIXED_SOLVE: v.push_back(0); break;
      case DOF_UNKNOWN_INIT: v.push_back(Dof_P->Case.Unknown.NumDof); break;
      case DOF_LINK:
      case DOF_LINKCPLX: v.push_back(Dof_P->Case.Link.EntityRef); break;
      }
    }
    GetDPNumbers[Operation_P->Case.Copy.to] = v;
  }
}

void Operation_CreateSolution(struct Resolution *Resolution_P,
                              struct Operation *Operation_P,
                              struct DofData *DofData_P0,
                              struct GeoData *GeoData_P0,
                              struct Resolution *Resolution2_P,
                              struct DofData *DofData2_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;
  struct Solution Solution_S;

  Init_OperationOnSystem("CreateSolution", Resolution_P, Operation_P,
                         DofData_P0, GeoData_P0, &DefineSystem_P,
                         &DofData_P, Resolution2_P);

  if(!DofData_P->Solutions)
    DofData_P->Solutions = List_Create(20, 20, sizeof(struct Solution));

  Init_Solution(&Solution_S, DofData_P);
  LinAlg_ZeroVector(&Solution_S.x);
  {
    int ts = Operation_P->Case.CreateSolution.CopyFromTimeStep;
    if(ts >= 0) { // FIXME: maybe better to search for the actual
                  // timestep instead of assuming we provide an index
      struct Solution *From_P =
        (ts < List_Nbr(DofData_P->Solutions)) ?
          (struct Solution *)List_Pointer(DofData_P->Solutions, ts) :
          NULL;
      if(!From_P) { Message::Error("Solution at step %d does not exist", ts); }
      else if(!From_P->SolutionExist) {
        // (the old solutions of a time loop are freed)
        Message::Error("Solution at step %d is no longer in memory", ts);
      }
      else {
        LinAlg_CopyVector(&From_P->x, &Solution_S.x);
      }
    }
  }
  LinAlg_AssembleVector(&Solution_S.x);
  List_Add(DofData_P->Solutions, &Solution_S);
  DofData_P->CurrentSolution = (struct Solution *)List_Pointer(
    DofData_P->Solutions, List_Nbr(DofData_P->Solutions) - 1);
}

void Operation_InitSolution(struct Resolution *Resolution_P,
                            struct Operation *Operation_P,
                            struct DofData *DofData_P0,
                            struct GeoData *GeoData_P0,
                            struct Resolution *Resolution2_P,
                            struct DofData *DofData2_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;
  struct Solution *Solution_P;
  struct Solution Solution_S;
  struct Dof *Dof_P;

  Init_OperationOnSystem("InitSolution", Resolution_P, Operation_P,
                         DofData_P0, GeoData_P0, &DefineSystem_P,
                         &DofData_P, Resolution2_P);

  if(Run.Restart) {
    if(!DofData_P->Solutions) {
      Message::Error("No solution to restart the computation");
      return;
    }

    Dof_FixInitialDofs(DofData_P);

    // The solutions read before the last one with its time step are
    // superseded by it (e.g. a multi-harmonic computation restarted from a file
    // that holds the solutions of the computations with fewer harmonics, all
    // of time step 0): the time step of the restart has one solution, the
    // last one, which the generation of the system then finds
    int last = List_Nbr(DofData_P->Solutions) - 1;
    int lastTimeStep = (last < 0) ? 0 :
      ((struct Solution *)List_Pointer(DofData_P->Solutions, last))->TimeStep;
    for(int i = last - 1; i >= 0; i--) {
      Solution_P = (struct Solution *)List_Pointer(DofData_P->Solutions, i);
      if(Solution_P->TimeStep == lastTimeStep) {
        LinAlg_DestroyVector(&Solution_P->x);
        Free(Solution_P->TimeFunctionValues);
        List_PSuppress(DofData_P->Solutions, i);
      }
    }

    // (the values of the time functions at the time of each solution, which
    // the schemes that look several time steps back use)
    const double Save_Time = Current.Time, Save_TimeStep = Current.TimeStep;
    for(int i = 0; i < List_Nbr(DofData_P->Solutions); i++) {
      Solution_P = (struct Solution *)List_Pointer(DofData_P->Solutions, i);
      Current.Time = Solution_P->Time;
      Current.TimeStep = Solution_P->TimeStep;
      Free(Solution_P->TimeFunctionValues);
      Solution_P->TimeFunctionValues = Get_TimeFunctionValues(DofData_P);
      Current.Time = Save_Time;
      Current.TimeStep = Save_TimeStep;
      // The last solution is the current one
      if(i == List_Nbr(DofData_P->Solutions) - 1)
        DofData_P->CurrentSolution = Solution_P;
    }
    Run.ResHeaderStep = (int)Current.TimeStep;
  }
  else {
    if(!DofData_P->Solutions)
      DofData_P->Solutions = List_Create(20, 20, sizeof(struct Solution));

    Init_Solution(&Solution_S, DofData_P);

    // The last solution, if any, initializes the current one.  Otherwise a
    // null solution is used.  To be revised when multiple initial conditions
    // are better handled
    if(List_Nbr(DofData_P->Solutions)) {
      LinAlg_CopyVector(
        &((struct Solution *)List_Pointer(
            DofData_P->Solutions, List_Nbr(DofData_P->Solutions) - 1))
           ->x,
        &Solution_S.x);
    }
    else {
      LinAlg_ZeroVector(&Solution_S.x);
    }

    // Init values loaded (at each InitSolution, not only at the first one)
    Dof_FixInitialDofs(DofData_P);
    for(int i : DofData_P->InitialDofs) {
      Dof_P = (struct Dof *)List_Pointer(DofData_P->DofList, i);
      LinAlg_SetScalarInVector(
        (Operation_P->Type == OPERATION_INITSOLUTION) ? &Dof_P->Val :
                                                        &Dof_P->Val2,
        &Solution_S.x, Dof_P->Case.Unknown.NumDof - 1);
    }
    LinAlg_AssembleVector(&Solution_S.x);
    List_Add(DofData_P->Solutions, &Solution_S);

    DofData_P->CurrentSolution = (struct Solution *)List_Pointer(
      DofData_P->Solutions, List_Nbr(DofData_P->Solutions) - 1);
  }
}

void Operation_SaveSolution(struct Resolution *Resolution_P,
                            struct Operation *Operation_P,
                            struct DofData *DofData_P0,
                            struct GeoData *GeoData_P0,
                            struct Resolution *Resolution2_P,
                            struct DofData *DofData2_P0)
{
  char ResName[GETDP_MAX_PATH];
  char ResNum[256];
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;

  Init_OperationOnSystem("SaveSolution", Resolution_P, Operation_P,
                         DofData_P0, GeoData_P0, &DefineSystem_P,
                         &DofData_P, Resolution2_P);
  // (the solution stays in memory, for the post-processing of the same run)
  if(Opt.NoPreRes) return;
  strcpy(ResName, Opt.Name.c_str());
  if(!Opt.Split) {
    strcat(ResName, ".res");
    if(Run.ResHeaderStep < 0) {
      Dof_WriteFileRES0(ResName, Opt.Binary);
      Run.ResHeaderStep = 1;
    }
  }
  else {
    strcat(ResName, "-");
    sprintf(ResNum, "%d.res", (int)Current.TimeStep);
    for(int i = 0; i < 5 + 4 - (int)strlen(ResNum); i++)
      strcat(ResName, "0");
    strcat(ResName, ResNum);
    if(Run.ResHeaderStep != (int)Current.TimeStep) {
      Dof_WriteFileRES0(ResName, Opt.Binary);
      Run.ResHeaderStep = (int)Current.TimeStep;
    }
  }
  Dof_WriteFileRES(ResName, DofData_P, Opt.Binary, Current.Time,
                   (int)Current.TimeStep);
}

void
Operation_SaveSolutionWithEntityNum(struct Resolution *Resolution_P,
                                    struct Operation *Operation_P,
                                    struct DofData *DofData_P0,
                                    struct GeoData *GeoData_P0,
                                    struct Resolution *Resolution2_P,
                                    struct DofData *DofData2_P0)
{
  char ResName[GETDP_MAX_PATH];
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;

  Init_OperationOnSystem("SaveSolutionWithEntityNum", Resolution_P,
                         Operation_P, DofData_P0, GeoData_P0,
                         &DefineSystem_P, &DofData_P, Resolution2_P);
  strcpy(ResName, Opt.Name.c_str());
  {
    int num = Operation_P->Case.SaveSolutionWithEntityNum.GroupIndex;
    Group *g = 0;
    if(num >= 0) g = (Group *)List_Pointer(Problem_S.Group, num);
    bool saveFixed = Operation_P->Case.SaveSolutionWithEntityNum.SaveFixed;
    Dof_WriteFileRES_WithEntityNum(ResName, DofData_P, GeoData_P0, g,
                                   saveFixed);
  }
}

void Operation_SaveSolutions(struct Resolution *Resolution_P,
                             struct Operation *Operation_P,
                             struct DofData *DofData_P0,
                             struct GeoData *GeoData_P0,
                             struct Resolution *Resolution2_P,
                             struct DofData *DofData2_P0)
{
  char ResName[GETDP_MAX_PATH];
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;

  Init_OperationOnSystem("SaveSolutions", Resolution_P, Operation_P,
                         DofData_P0, GeoData_P0, &DefineSystem_P,
                         &DofData_P, Resolution2_P);
  // (the solutions stay in memory, for the post-processing of the same run)
  if(Opt.NoPreRes) return;
  strcpy(ResName, Opt.Name.c_str());
  strcat(ResName, ".res");
  // (with -split, SaveSolution writes other files, with their own headers)
  if(Opt.Split ? !Run.ResHeaderAll : Run.ResHeaderStep < 0) {
    Dof_WriteFileRES0(ResName, Opt.Binary);
    if(Opt.Split)
      Run.ResHeaderAll = true;
    else
      Run.ResHeaderStep = 1;
  }
  for(int i = 0; i < List_Nbr(DofData_P->Solutions); i++) {
    DofData_P->CurrentSolution =
      (struct Solution *)List_Pointer(DofData_P->Solutions, i);
    if(!DofData_P->CurrentSolution->SolutionExist)
      Message::Warning("Solution #%d doesn't exist anymore: skipping", i);
    else
      Dof_WriteFileRES(ResName, DofData_P, Opt.Binary,
                       DofData_P->CurrentSolution->Time, i);
  }
}

void Operation_ReadSolution(struct Resolution *Resolution_P,
                            struct Operation *Operation_P,
                            struct DofData *DofData_P0,
                            struct GeoData *GeoData_P0,
                            struct Resolution *Resolution2_P,
                            struct DofData *DofData2_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;

  Init_OperationOnSystem("ReadSolution", Resolution_P, Operation_P,
                         DofData_P0, GeoData_P0, &DefineSystem_P,
                         &DofData_P, Resolution2_P);
  for(const std::string &name : Opt.ResFiles) {
    Message::Info("Loading Processing data '%s'", name.c_str());
    Dof_OpenFile(DOF_TMP, name.c_str(), "rb");
    Dof_ReadFileRES(NULL, DofData_P, DofData_P->Num, &Current.Time,
                    &Current.TimeStep);
    Dof_CloseFile(DOF_TMP);
  }
  if(!List_Nbr(DofData_P->Solutions)) {
    Message::Error("No valid data found for ReadSolution[%s]",
                   DefineSystem_P->Name);
    return;
  }

  // the values of the time functions of all the solutions, each at its own
  // time (the schemes that use several past solutions need them); the last
  // solution read is the current one, and its time the current time
  for(int i = 0; i < List_Nbr(DofData_P->Solutions); i++) {
    struct Solution *Solution_P =
      (struct Solution *)List_Pointer(DofData_P->Solutions, i);
    Current.Time = Solution_P->Time;
    Current.TimeStep = Solution_P->TimeStep;
    Free(Solution_P->TimeFunctionValues);
    Solution_P->TimeFunctionValues = Get_TimeFunctionValues(DofData_P);
    DofData_P->CurrentSolution = Solution_P;
  }
}

void Operation_TransferSolution(struct Resolution *Resolution_P,
                                struct Operation *Operation_P,
                                struct DofData *DofData_P0,
                                struct GeoData *GeoData_P0,
                                struct Resolution *Resolution2_P,
                                struct DofData *DofData2_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;
  struct DofData *DofData2_P;
  struct Solution *Solution_P;
  struct Solution Solution_S;

  Init_OperationOnSystem("TransferSolution", Resolution_P, Operation_P,
                         DofData_P0, GeoData_P0, &DefineSystem_P,
                         &DofData_P, Resolution2_P);

  if(Resolution2_P) { // pre-resolution
    DofData2_P = DofData2_P0 + DefineSystem_P->DestinationSystemIndex;
    Dof_TransferDof(DofData_P, &DofData2_P);
  }
  else {
    // transfers the last solution of a DofData to another one of the same
    // resolution, based on the same function space (what Dof_TransferDof
    // should do in general remains to be settled)
    DofData2_P = DofData_P0 + DefineSystem_P->DestinationSystemIndex;

    // with rank-local Dofs a rank only knows the number of unknowns
    if(Dof_UseLocalDofs() ? (DofData_P->NbrDof != DofData2_P->NbrDof) :
                            (DofData_P->NbrAnyDof != DofData2_P->NbrAnyDof)) {
      Message::Error("Dimensions do not match for TransferSolution");
      return;
    }

    if(List_Nbr(DofData_P->Solutions)) {
      Init_Solution(&Solution_S, DofData2_P);
      LinAlg_ZeroVector(&Solution_S.x);
      Solution_P = (struct Solution *)List_Pointer(
        DofData_P->Solutions, List_Nbr(DofData_P->Solutions) - 1);
      Dof_TransferSolution(DofData_P, &Solution_P->x, DofData2_P,
                           &Solution_S.x);

      if(!DofData2_P->Solutions)
        DofData2_P->Solutions =
          List_Create(20, 20, sizeof(struct Solution));

      List_Add(DofData2_P->Solutions, &Solution_S);
      DofData2_P->CurrentSolution = (struct Solution *)List_Pointer(
        DofData2_P->Solutions, List_Nbr(DofData2_P->Solutions) - 1);
    }
  }
}

void Operation_RemoveLastSolution(struct Resolution *Resolution_P,
                                  struct Operation *Operation_P,
                                  struct DofData *DofData_P0,
                                  struct GeoData *GeoData_P0,
                                  struct Resolution *Resolution2_P,
                                  struct DofData *DofData2_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;
  struct Solution *Solution_P;

  Init_OperationOnSystem("RemoveLastSolution", Resolution_P, Operation_P,
                         DofData_P0, GeoData_P0, &DefineSystem_P,
                         &DofData_P, Resolution2_P);
  if(List_Nbr(DofData_P->Solutions)) {
    Solution_P = (struct Solution *)List_Pointer(
      DofData_P->Solutions, List_Nbr(DofData_P->Solutions) - 1);
    if(Solution_P->SolutionExist) {
      Message::Info("Freeing Solution %d", Solution_P->TimeStep);
      LinAlg_DestroyVector(&Solution_P->x);
      Free(Solution_P->TimeFunctionValues);
      Solution_P->SolutionExist = 0;
    }
    List_Pop(DofData_P->Solutions);
  }
  // (none if the only solution was removed)
  DofData_P->CurrentSolution =
    List_Nbr(DofData_P->Solutions) ?
      (struct Solution *)List_Pointer(DofData_P->Solutions,
                                      List_Nbr(DofData_P->Solutions) - 1) :
      NULL;
}
