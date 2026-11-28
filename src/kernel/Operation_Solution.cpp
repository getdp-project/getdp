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

extern struct Problem Problem_S;
extern struct CurrentData Current;
extern int Flag_POS;
extern int Flag_RESTART;
extern int Flag_BIN, Flag_SPLIT;
extern char *Name_Generic, *Name_Path;
extern char *Name_MshFile, *Name_ResFile[NBR_MAX_RES];

// The operations on the solutions of the systems: creation, initial values, files, corrections, and exchanges with the right-hand side and the residual.

/* ------------------------------------------------------------------------ */
/*  F r e e _ U n u s e d S o l u t i o n s                                 */
/* ------------------------------------------------------------------------ */

void Free_UnusedSolutions(struct DofData *DofData_P)
{
  struct Solution *Solution_P;
  int index = -1;

  // We store 1 solution too much (to allow for an imbricated iterative loop)

  if(!Flag_POS) {
    switch(Current.TypeTime) {
    case TIME_THETA:
      index = List_Nbr(DofData_P->Solutions) - 4;
      // For TimeLoopAdaptive (Trapezoidal) we need 3 past solutions for the
      // predictor
      index = Message::GetOperatingInTimeLoopAdaptive() ? index - 1 : index;
      break;
    case TIME_GEAR:
      // With -9 we store 7 past solutions (for Gear_6)
      index = List_Nbr(DofData_P->Solutions) - 9;
      break;
    case TIME_NEWMARK: index = List_Nbr(DofData_P->Solutions) - 4; break;
    default:
      // FIXME: when doing a handmade loop in the pro file - we (@julien.dular
      // :-) should clearly introduce a parameter for this.
      index = List_Nbr(DofData_P->Solutions) - (OpState.ExtrapolationOrder + 10);
      break;
    }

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
  Solution_P->TimeStep = (int)Current.TimeStep;
  Solution_P->Time = Current.Time;
  Solution_P->TimeImag = Current.TimeImag;
  Solution_P->TimeFunctionValues = Get_TimeFunctionValues(DofData_P);
  Solution_P->SolutionExist = 1;
  LinAlg_CreateVector(&Solution_P->x, &DofData_P->Solver, DofData_P->NbrDof);
}

/*  -->  S e l e c t C o r r e c t i o n        */
/*  ------------------------------------------  */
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
    /* Full solution to be considered again */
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
    /* Last correction to be considered */
    if(!DofData_P->CorrectionSolutions.Flag) {
      DofData_P->CorrectionSolutions.Flag = 1;
      DofData_P->CorrectionSolutions.Save_FullSolutions =
        DofData_P->Solutions;
      DofData_P->CorrectionSolutions.Save_CurrentFullSolution =
        DofData_P->CurrentSolution;

      /* last correction solutions */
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

      /* last time step correction */
      if((i = List_Nbr(DofData_P->Solutions) - 1) >= 0) {
        DofData_P->CurrentSolution =
          (struct Solution *)List_Pointer(DofData_P->Solutions, i);
      }
      else {
        DofData_P->CurrentSolution = NULL;
        /* CurrentSolution will be defined later */
      }
    }
    else {
      Message::Error(
        "SelectCorrection: DofData #%d already selected as a correction",
        DofData_P->Num);
    }
  }
}

/*  -->  A d d C o r r e c t i o n              */
/*  ------------------------------------------  */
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
      &DofData_P->CorrectionSolutions.Save_CurrentFullSolution->x, 0,
      &MeanError);
    Message::Info("Mean error: %.3e  (after %d iteration%s)", MeanError,
                  (int)Current.Iteration,
                  ((int)Current.Iteration == 1) ? "" : "s");
    if(Message::GetProgressMeterStep() > 0 &&
       Message::GetProgressMeterStep() < 100)
      Message::AddOnelabNumberChoice(Message::GetOnelabClientName() +
                                       "/Residual",
                                     std::vector<double>(1, MeanError));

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

/*  -->  I n i t C o r r e c t i o n            */
/*  ------------------------------------------  */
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

    /* The last full solution, if any, initializes the current correction */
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

/*  -->  M u l t i p l y S o l u t i o n        */
/*  ------------------------------------------  */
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

/*  -->  A d d O p p o s i t e F u l l S o l u t i o n  */
/*  --------------------------------------------------  */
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

/*  -->  S e t R H S A s S o l u t i o n      */
/*  ----------------------------------------  */
void Operation_SetRHSAsSolution(struct Resolution *Resolution_P,
                                struct Operation *Operation_P,
                                struct DofData *DofData_P0,
                                struct GeoData *GeoData_P0,
                                struct Resolution *Resolution2_P,
                                struct DofData *DofData2_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;

  /*  Compute : x <- b  */
  Init_OperationOnSystem("SetRHSAsSolution", Resolution_P, Operation_P,
                         DofData_P0, GeoData_P0, &DefineSystem_P,
                         &DofData_P, Resolution2_P);
  if(DofData_P->CurrentSolution)
    LinAlg_CopyVector(&DofData_P->b, &DofData_P->CurrentSolution->x);
  else
    Message::Error("No current solution available");
}

/*  -->  S e t S o l u t i o n A s R H S      */
/*  ----------------------------------------  */
void Operation_SetSolutionAsRHS(struct Resolution *Resolution_P,
                                struct Operation *Operation_P,
                                struct DofData *DofData_P0,
                                struct GeoData *GeoData_P0,
                                struct Resolution *Resolution2_P,
                                struct DofData *DofData2_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;

  /*  Compute : b <- x  */
  Init_OperationOnSystem("SetSolutionAsRHS", Resolution_P, Operation_P,
                         DofData_P0, GeoData_P0, &DefineSystem_P,
                         &DofData_P, Resolution2_P);
  if(DofData_P->CurrentSolution)
    LinAlg_CopyVector(&DofData_P->CurrentSolution->x, &DofData_P->b);
  else
    Message::Error("No current solution available");
}

/*  -->  S e t I n c r e m e n t A s S o l u t i o n      */
/*  ----------------------------------------------------  */
void Operation_SetIncrementAsSolution(struct Resolution *Resolution_P,
                                      struct Operation *Operation_P,
                                      struct DofData *DofData_P0,
                                      struct GeoData *GeoData_P0,
                                      struct Resolution *Resolution2_P,
                                      struct DofData *DofData2_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;

  /*  Compute : x <- dx  */
  Init_OperationOnSystem("SetIncrementAsSolution", Resolution_P,
                         Operation_P, DofData_P0, GeoData_P0,
                         &DefineSystem_P, &DofData_P, Resolution2_P);
  if(DofData_P->CurrentSolution)
    LinAlg_CopyVector(&DofData_P->dx, &DofData_P->CurrentSolution->x);
  else
    Message::Error("No current solution available");
}

/*  -->  S w a p S o l u t i o n              */
/*  ----------------------------------------  */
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

/*  -->  C o p y D o f s                      */
/*  ----------------------------------------  */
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

/*  -->  C r e a t e S o l u t i o n            */
/*  ------------------------------------------  */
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
    if(ts >= 0) { // FIXME Inno: maybe better to search for the actual
                  // timestep instead of assuming we provide an index
      if(ts < List_Nbr(DofData_P->Solutions)) {
        LinAlg_CopyVector(
          &((struct Solution *)List_Pointer(DofData_P->Solutions, ts))->x,
          &Solution_S.x);
      }
      else {
        Message::Error("Solution at step %d does not exist", ts);
      }
    }
  }
  LinAlg_AssembleVector(&Solution_S.x);
  List_Add(DofData_P->Solutions, &Solution_S);
  DofData_P->CurrentSolution = (struct Solution *)List_Pointer(
    DofData_P->Solutions, List_Nbr(DofData_P->Solutions) - 1);
}

/*  -->  I n i t S o l u t i o n                */
/*  ------------------------------------------  */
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

  if(Flag_RESTART) {
    if(!DofData_P->Solutions) {
      Message::Error("No solution to restart the computation");
      return;
    }

    for(int i = 0; i < DofData_P->NbrAnyDof; i++) {
      Dof_P = (struct Dof *)List_Pointer(DofData_P->DofList, i);
      if(Dof_P->Type == DOF_UNKNOWN_INIT) Dof_P->Type = DOF_UNKNOWN;
    }

    for(int i = 0; i < List_Nbr(DofData_P->Solutions); i++) {
      Solution_P = (struct Solution *)List_Pointer(DofData_P->Solutions, i);
      Free(Solution_P->TimeFunctionValues);
      Solution_P->TimeFunctionValues = Get_TimeFunctionValues(DofData_P);
      /* The last solution is the current one */
      if(i == List_Nbr(DofData_P->Solutions) - 1)
        DofData_P->CurrentSolution = Solution_P;
    }
    OpState.ResHeaderStep = (int)Current.TimeStep;
  }
  else {
    if(!DofData_P->Solutions)
      DofData_P->Solutions = List_Create(20, 20, sizeof(struct Solution));

    Init_Solution(&Solution_S, DofData_P);

    /* The last solution, if any, initializes the current one.  Otherwise a
       null solution is used.  a revoir qd les conditions initiales
       multiples seront mieux traitees
     */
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

    for(int i = 0; i < DofData_P->NbrAnyDof; i++) {
      Dof_P = (struct Dof *)List_Pointer(DofData_P->DofList, i);
      if(Dof_P->Type == DOF_UNKNOWN_INIT) { /* Init values loaded */
        if(Operation_P->Type == OPERATION_INITSOLUTION) {
          Dof_P->Type = DOF_UNKNOWN;
          LinAlg_SetScalarInVector(&Dof_P->Val, &Solution_S.x,
                                   Dof_P->Case.Unknown.NumDof - 1);
        }
        else {
          LinAlg_SetScalarInVector(&Dof_P->Val2, &Solution_S.x,
                                   Dof_P->Case.Unknown.NumDof - 1);
        }
      }
    }
    LinAlg_AssembleVector(&Solution_S.x);
    List_Add(DofData_P->Solutions, &Solution_S);

    DofData_P->CurrentSolution = (struct Solution *)List_Pointer(
      DofData_P->Solutions, List_Nbr(DofData_P->Solutions) - 1);
  }
}

/*  -->  S a v e S o l u t i o n                */
/*  ------------------------------------------  */
void Operation_SaveSolution(struct Resolution *Resolution_P,
                            struct Operation *Operation_P,
                            struct DofData *DofData_P0,
                            struct GeoData *GeoData_P0,
                            struct Resolution *Resolution2_P,
                            struct DofData *DofData2_P0)
{
  char ResName[256];
  char ResNum[256];
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;

  Init_OperationOnSystem("SaveSolution", Resolution_P, Operation_P,
                         DofData_P0, GeoData_P0, &DefineSystem_P,
                         &DofData_P, Resolution2_P);
  strcpy(ResName, Name_Generic);
  if(!Flag_SPLIT) {
    strcat(ResName, ".res");
    if(OpState.ResHeaderStep < 0) {
      Dof_WriteFileRES0(ResName, Flag_BIN);
      OpState.ResHeaderStep = 1;
    }
  }
  else {
    strcat(ResName, "-");
    sprintf(ResNum, "%d.res", (int)Current.TimeStep);
    for(int i = 0; i < 5 + 4 - (int)strlen(ResNum); i++)
      strcat(ResName, "0");
    strcat(ResName, ResNum);
    if(OpState.ResHeaderStep != (int)Current.TimeStep) {
      Dof_WriteFileRES0(ResName, Flag_BIN);
      OpState.ResHeaderStep = (int)Current.TimeStep;
    }
  }
  Dof_WriteFileRES(ResName, DofData_P, Flag_BIN, Current.Time,
                   Current.TimeImag, (int)Current.TimeStep);
}

/*  -->  S a v e S o l u t i o n W i t h E n t i t y N u m  */
/*  ------------------------------------------------  */
void
Operation_SaveSolutionWithEntityNum(struct Resolution *Resolution_P,
                                    struct Operation *Operation_P,
                                    struct DofData *DofData_P0,
                                    struct GeoData *GeoData_P0,
                                    struct Resolution *Resolution2_P,
                                    struct DofData *DofData2_P0)
{
  char ResName[256];
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;

  Init_OperationOnSystem("SaveSolutionWithEntityNum", Resolution_P,
                         Operation_P, DofData_P0, GeoData_P0,
                         &DefineSystem_P, &DofData_P, Resolution2_P);
  strcpy(ResName, Name_Generic);
  // strcat(ResName, ".txt") ;
  {
    int num = Operation_P->Case.SaveSolutionWithEntityNum.GroupIndex;
    Group *g = 0;
    if(num >= 0) g = (Group *)List_Pointer(Problem_S.Group, num);
    bool saveFixed = Operation_P->Case.SaveSolutionWithEntityNum.SaveFixed;
    Dof_WriteFileRES_WithEntityNum(ResName, DofData_P, GeoData_P0, g,
                                   saveFixed);
  }
}

/*  -->  S a v e S o l u t i o n s              */
/*  ------------------------------------------  */
void Operation_SaveSolutions(struct Resolution *Resolution_P,
                             struct Operation *Operation_P,
                             struct DofData *DofData_P0,
                             struct GeoData *GeoData_P0,
                             struct Resolution *Resolution2_P,
                             struct DofData *DofData2_P0)
{
  char ResName[256];
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;

  Init_OperationOnSystem("SaveSolutions", Resolution_P, Operation_P,
                         DofData_P0, GeoData_P0, &DefineSystem_P,
                         &DofData_P, Resolution2_P);
  strcpy(ResName, Name_Generic);
  strcat(ResName, ".res");
  if(OpState.ResHeaderStep < 0) {
    Dof_WriteFileRES0(ResName, Flag_BIN);
    OpState.ResHeaderStep = 1;
  }
  for(int i = 0; i < List_Nbr(DofData_P->Solutions); i++) {
    DofData_P->CurrentSolution =
      (struct Solution *)List_Pointer(DofData_P->Solutions, i);
    if(!DofData_P->CurrentSolution->SolutionExist)
      Message::Warning("Solution #%d doesn't exist anymore: skipping", i);
    else
      Dof_WriteFileRES(ResName, DofData_P, Flag_BIN,
                       DofData_P->CurrentSolution->Time,
                       DofData_P->CurrentSolution->TimeImag, i);
  }
}

/*  -->  R e a d S o l u t i o n                */
/*  ------------------------------------------  */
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
  int i = 0;
  while(Name_ResFile[i]) {
    Message::Info("Loading Processing data '%s'", Name_ResFile[i]);
    Dof_OpenFile(DOF_TMP, Name_ResFile[i], "rb");
    Dof_ReadFileRES(NULL, DofData_P, DofData_P->Num, &Current.Time,
                    &Current.TimeImag, &Current.TimeStep);
    Dof_CloseFile(DOF_TMP);
    i++;
  }
  if(!List_Nbr(DofData_P->Solutions)) {
    Message::Error("No valid data found for ReadSolution[%s]",
                   DefineSystem_P->Name);
    return;
  }

  DofData_P->CurrentSolution = (struct Solution *)List_Pointer(
    DofData_P->Solutions, List_Nbr(DofData_P->Solutions) - 1);
  Free(DofData_P->CurrentSolution->TimeFunctionValues);
  DofData_P->CurrentSolution->TimeFunctionValues =
    Get_TimeFunctionValues(DofData_P);
}

/*  -->  T r a n s f e r S o l u t i o n        */
/*  ------------------------------------------  */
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

  if(Resolution2_P) { /* pre-resolution */
    DofData2_P = DofData2_P0 + DefineSystem_P->DestinationSystemIndex;
    Dof_TransferDof(DofData_P, &DofData2_P);
  }
  else {
    /* transfers the last solution of a DofData to another one of the same
       resolution, based on the same function space (what Dof_TransferDof
       should do in general remains to be settled) */
    DofData2_P = DofData_P0 + DefineSystem_P->DestinationSystemIndex;

    // with rank-local Dofs a rank only knows the number of unknowns
    if(Dof_UseLocalDofs() ? (DofData_P->NbrDof != DofData2_P->NbrDof) :
                            (DofData_P->NbrAnyDof != DofData2_P->NbrAnyDof)) {
      Message::Error("Dimensions do not match for TransferSolution");
      return;
    }

    Init_Solution(&Solution_S, DofData2_P);
    LinAlg_ZeroVector(&Solution_S.x);

    if(List_Nbr(DofData_P->Solutions)) {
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
    DofData_P->CurrentSolution = (struct Solution *)List_Pointer(
      DofData_P->Solutions, List_Nbr(DofData_P->Solutions) - 1);
  }
  else {
    DofData_P->CurrentSolution = 0;
  }
}
