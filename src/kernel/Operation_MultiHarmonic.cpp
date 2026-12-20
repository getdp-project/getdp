// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.
//
// Contributor(s):
//   Johan Gyselinck
//   Ruth Sabariego

#include <string>
#include <string.h>
#include <math.h>
#include <vector>
#include "GetDPConfig.h"
#include "ProData.h"
#include "ProParser.h"
#include "GeoData.h"
#include "DofData.h"
#include "Treatment_Formulation.h"
#include "SolvingAnalyse.h"
#include "SolvingOperations.h"
#include "MallocUtils.h"
#include "Message.h"

#define TWO_PI 6.2831853071795865

// The operations of the multi-harmonic analysis: moving band, solutions in
// the time domain, Fourier transforms.

// The moving band of a multi-harmonic system (GenerateMHMoving and
// GenerateMHMovingSeparate): its terms couple the harmonics, through a matrix
// that is integrated over a period of NbrStep time steps. At each step, the
// operations given (e.g. to move the mesh) are performed, the coupling matrix
// of the harmonics (Run.MHMovingMatrix) is computed for the current time,
// and the terms of the moving band (the elements of its group) are assembled
// with it.

static void Alloc_MHMovingMatrix()
{
  Run.MHMovingMatrix = (double **)Malloc(Current.NbrHar * sizeof(double *));
  for(int k = 0; k < Current.NbrHar; k++)
    Run.MHMovingMatrix[k] = (double *)Malloc(Current.NbrHar * sizeof(double));
}

static void Free_MHMovingMatrix()
{
  for(int k = 0; k < Current.NbrHar; k++) Free(Run.MHMovingMatrix[k]);
  Free(Run.MHMovingMatrix);
  Run.MHMovingMatrix = NULL;
}

// The coupling of the harmonics k and l at the current time: the product of
// their cosines (or minus sines, for the imaginary parts), times the weight of
// the time step (doubled for the harmonics that are not the DC component).
// Summed over the steps of the period, the terms of the band times these
// couplings are the average over the period of the terms, which depend on the
// position of the band, times the time functions of the two harmonics: the
// projection of the band on the harmonics, exact if the number of steps is
// more than twice the highest frequency of the product (that of the harmonics
// and of the rotation) times the period. The imaginary part of the DC
// component, a dummy unknown, is kept with a unit coupling at each step.
static void Set_MHMovingMatrix(double *Val_Pulsation, int NbrStep)
{
  auto f = [&](int k) {
    return (k % 2) ? -sin(Val_Pulsation[k / 2] * Current.Time) :
                     cos(Val_Pulsation[k / 2] * Current.Time);
  };
  for(int k = 0; k < Current.NbrHar; k++) {
    const double DCfactor = Val_Pulsation[k / 2] ? 2. : 1.;
    for(int l = 0; l < Current.NbrHar; l++)
      Run.MHMovingMatrix[k][l] = DCfactor / (double)NbrStep * f(k) * f(l);
  }
  // (the imaginary part of the DC component is kept)
  for(int k = 0; k < Current.NbrHar / 2; k++)
    if(!Val_Pulsation[k]) Run.MHMovingMatrix[2 * k + 1][2 * k + 1] = 1.;
}

// The treatment of the formulations of the system (in the way given by
// Run.MHMovingAssemblyType)
static void Treatment_FormulationsOfSystem(struct DefineSystem *DefineSystem_P)
{
  for(int i = 0; i < List_Nbr(DefineSystem_P->FormulationIndex); i++) {
    int Index_Formulation;
    List_Read(DefineSystem_P->FormulationIndex, i, &Index_Formulation);
    Treatment_Formulation((struct Formulation *)List_Pointer(
      Problem_S.Formulation, Index_Formulation));
  }
}

// The time of the step iTime of the period (and the time step)
static void Set_MHMovingTime(int iTime, int NbrStep, double Period,
                             const char *Name)
{
  Current.Time = (double)iTime / (double)NbrStep * Period;
  Current.DTime = 1. / (double)NbrStep * Period;
  Current.TimeStep = iTime;
  if(Message::GetVerbosity() == 10)
    Message::Info("%s: Step %d/%d (Time = %e  DTime %e)", Name,
                  (int)(Current.TimeStep + 1), NbrStep, Current.Time,
                  Current.DTime);
}

// The system of the operation, current again after the operations of a step
// (e.g. to move the mesh), which can treat another system
static void Set_CurrentSystem(struct DefineSystem *DefineSystem_P,
                              struct DofData *DofData_P,
                              struct GeoData *GeoData_P0)
{
  Current.DefineSystem_P = DefineSystem_P;
  Current.DofData = DofData_P;
  Current.NbrHar = DofData_P->NbrHar;
  Current.GeoData = GeoData_P0 + DofData_P->GeoDataIndex;
  Init_DofDataInFunctionSpace(1, DofData_P);
}

// The terms of the moving band are assembled in the system (A, b)
void Operation_GenerateMHMoving(struct Resolution *Resolution_P,
                                struct Operation *Operation_P,
                                struct DofData *DofData_P0,
                                struct GeoData *GeoData_P0,
                                struct Resolution *Resolution2_P,
                                struct DofData *DofData2_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;
  auto &Op = Operation_P->Case.Generate_MH_Moving;

  Init_OperationOnSystem("GenerateMHMoving", Resolution_P, Operation_P,
                         DofData_P0, GeoData_P0, &DefineSystem_P,
                         &DofData_P, Resolution2_P);
  // the function spaces of the system point to its Dofs (as in Generate),
  // even if they are shared with other systems
  Init_DofDataInFunctionSpace(1, DofData_P);

  if(gSCALAR_SIZE == 2) {
    Message::Error(
      "FIXME: GenerateMHMoving will not work in complex arithmetic");
    return;
  }
  double *Val_Pulsation = Current.DofData->Val_Pulsation;
  if(!Val_Pulsation) {
    Message::Error(
      "GenerateMHMoving can only be used for harmonic problems");
    return;
  }
  // (the terms are added to the system, which is not zeroed)
  if(DofData_P->Flag_Init[0] < 1) {
    Message::Error("GenerateMHMoving adds the moving band to the system: it "
                   "must follow its Generate");
    return;
  }

  Run.GenerateGroup =
    (struct Group *)List_Pointer(Problem_S.Group, Op.GroupIndex);
  Alloc_MHMovingMatrix();

  const double Save_Time = Current.Time, Save_DTime = Current.DTime;
  const double Save_TimeStep = Current.TimeStep;

  Run.MHMovingAssemblyType = 1; // in the system (A, b)
  for(int iTime = 0; iTime < Op.NbrStep; iTime++) {
    Set_MHMovingTime(iTime, Op.NbrStep, Op.Period, "GenerateMHMoving");
    Treatment_Operation(Resolution_P, Op.Operation, DofData_P0, GeoData_P0,
                        NULL, NULL);
    Set_CurrentSystem(DefineSystem_P, DofData_P, GeoData_P0);
    Set_MHMovingMatrix(Val_Pulsation, Op.NbrStep);
    Treatment_FormulationsOfSystem(DefineSystem_P);
  }

  Current.Time = Save_Time;
  Current.DTime = Save_DTime;
  Current.TimeStep = Save_TimeStep;

  Free_MHMovingMatrix();
  Run.GenerateGroup = NULL;

  LinAlg_AssembleMatrix(&DofData_P->A);
  LinAlg_AssembleVector(&DofData_P->b);
  // after a GenerateJac, the Jacobian matrix got the terms too (see
  // Cal_AssembleTerm_MHMoving), and the residual b - A x is that of the whole
  // system
  if(DofData_P->Flag_Init[0] == 2) {
    LinAlg_AssembleMatrix(&DofData_P->Jac);
    LinAlg_ProdMatrixVector(&DofData_P->A, &DofData_P->CurrentSolution->x,
                            &DofData_P->res);
    LinAlg_SubVectorVector(&DofData_P->b, &DofData_P->res, &DofData_P->res);
    LinAlg_DummyVector(&DofData_P->res);
  }
  DofData_P->Flag_MHMovingInSystem = 1;

  Run.MHMovingAssemblyType = 0;
}

// The terms of the moving band are assembled in a matrix and a right-hand side
// of their own (A_MH_moving and b_MH_moving, of the size of the system, with
// its numbering and its distribution among the ranks, the couplings of the
// dummy Dofs being left out as in A), which are added to the system by each of
// its generations (Add_MHMoving)
void Operation_GenerateMHMovingSeparate(struct Resolution *Resolution_P,
                                        struct Operation *Operation_P,
                                        struct DofData *DofData_P0,
                                        struct GeoData *GeoData_P0,
                                        struct Resolution *Resolution2_P,
                                        struct DofData *DofData2_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;
  auto &Op = Operation_P->Case.Generate_MH_Moving_S;

  Init_OperationOnSystem("GenerateMHMovingSeparate", Resolution_P,
                         Operation_P, DofData_P0, GeoData_P0,
                         &DefineSystem_P, &DofData_P, Resolution2_P);
  // the function spaces of the system point to its Dofs (as in Generate),
  // even if they are shared with other systems
  Init_DofDataInFunctionSpace(1, DofData_P);

  if(gSCALAR_SIZE == 2) {
    Message::Error("FIXME: GenerateMHMovingSeparate will not work in "
                   "complex arithmetic");
    return;
  }
  double *Val_Pulsation = Current.DofData->Val_Pulsation;
  if(!Val_Pulsation) {
    Message::Error(
      "GenerateMHMovingSeparate can only be used for harmonic problems");
    return;
  }

  if(DofData_P->Flag_MHMoving) {
    LinAlg_DestroyMatrix(&DofData_P->A_MH_moving);
    LinAlg_DestroyVector(&DofData_P->b_MH_moving);
  }
  LinAlg_CreateMatrix(&DofData_P->A_MH_moving, DofData_P, DofData_P->NbrDof,
                      DofData_P->NbrDof);
  LinAlg_CreateVector(&DofData_P->b_MH_moving, DofData_P, DofData_P->NbrDof);
  LinAlg_ZeroMatrix(&DofData_P->A_MH_moving);
  LinAlg_ZeroVector(&DofData_P->b_MH_moving);
  DofData_P->Flag_MHMoving = 1;
  DofData_P->MHMovingGroup =
    (struct Group *)List_Pointer(Problem_S.Group, Op.GroupIndex);
  // (the Dirichlet values of the right-hand side are those of the current
  // solution, at the time of the operation)
  Init_CurrentSolution(DofData_P);

  Run.GenerateGroup =
    (struct Group *)List_Pointer(Problem_S.Group, Op.GroupIndex);
  Alloc_MHMovingMatrix();

  const double Save_Time = Current.Time, Save_DTime = Current.DTime;
  const double Save_TimeStep = Current.TimeStep;

  Run.MHMovingAssemblyType = 2; // in A_MH_moving and b_MH_moving
  for(int iTime = 0; iTime < Op.NbrStep; iTime++) {
    Set_MHMovingTime(iTime, Op.NbrStep, Op.Period, "GenerateMHMovingSeparate");
    Treatment_Operation(Resolution_P, Op.Operation, DofData_P0, GeoData_P0,
                        NULL, NULL);
    Set_CurrentSystem(DefineSystem_P, DofData_P, GeoData_P0);
    Set_MHMovingMatrix(Val_Pulsation, Op.NbrStep);
    Treatment_FormulationsOfSystem(DefineSystem_P);
  }

  LinAlg_AssembleMatrix(&DofData_P->A_MH_moving);
  LinAlg_AssembleVector(&DofData_P->b_MH_moving);

  Free_MHMovingMatrix();
  Run.GenerateGroup = NULL;

  Current.Time = Save_Time;
  Current.DTime = Save_DTime;
  Current.TimeStep = Save_TimeStep;

  Run.MHMovingAssemblyType = 0;
}

void Operation_SaveSolutionExtendedMH(struct Resolution *Resolution_P,
                                      struct Operation *Operation_P,
                                      struct DofData *DofData_P0,
                                      struct GeoData *GeoData_P0,
                                      struct Resolution *Resolution2_P,
                                      struct DofData *DofData2_P0)
{
  char FileName_exMH[GETDP_MAX_PATH];
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P = Current.DofData;

  // deprecated in 4.0.0 (to remove): a solution with fewer frequencies than the
  // system is completed with zeros when it is read (Dof_ReadFileRES)
  Message::Warning("SaveSolutionExtendedMH is deprecated: a solution with fewer "
                   "frequencies than the system is completed with zeros when "
                   "it is read");

  if(Current.NbrHar == 1) {
    Message::Warning(
      "ExtendSolutionMH can only be used with multi-harmonics");
    return;
  }
  else if(!List_Nbr(DofData_P->Solutions)) {
    Message::Warning("No solution available for ExtendSolutionMH");
    return;
  }
  else if(List_Nbr(DofData_P->Solutions) > 1) {
    Message::Warning(
      "Only last solution will be extended multi-harmonically and saved");
  }

  Init_OperationOnSystem("SaveSolutionExtendedMH", Resolution_P,
                         Operation_P, DofData_P0, GeoData_P0,
                         &DefineSystem_P, &DofData_P, Resolution2_P);
  strcpy(FileName_exMH, Opt.Name.c_str());
  strcat(FileName_exMH, Operation_P->Case.SaveSolutionExtendedMH.ResFile);
  strcat(FileName_exMH, ".res");
  Dof_WriteFileRES0(FileName_exMH, Opt.Binary);
  Dof_WriteFileRES_ExtendMH(
    FileName_exMH, DofData_P, Opt.Binary,
    Current.NbrHar + 2 * Operation_P->Case.SaveSolutionExtendedMH.NbrFreq);

  Message::Direct("          > '%s'  (%d to %d frequencies)", FileName_exMH,
                  Current.NbrHar / 2,
                  Current.NbrHar / 2 +
                    Operation_P->Case.SaveSolutionExtendedMH.NbrFreq);

  DofData_P->CurrentSolution = (struct Solution *)List_Pointer(
    DofData_P->Solutions, List_Nbr(DofData_P->Solutions) - 1);
}

void Operation_SaveSolutionMHToTime(struct Resolution *Resolution_P,
                                    struct Operation *Operation_P,
                                    struct DofData *DofData_P0,
                                    struct GeoData *GeoData_P0,
                                    struct Resolution *Resolution2_P,
                                    struct DofData *DofData2_P0)
{
  char FileName_exMH[GETDP_MAX_PATH];
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P = Current.DofData;

  // deprecated in 4.0.0 (to remove): a multi-harmonic solution read for a
  // system without frequencies gives its value at the time of the solution
  // (Dof_ReadFileRES), and HarmonicToTime gives it in time in post-processing
  Message::Warning("SaveSolutionMHtoTime is deprecated: a multi-harmonic "
                   "solution read for a system without frequencies gives its "
                   "value in time; use HarmonicToTime in post-processing");

  if(Current.NbrHar == 1) {
    Message::Warning(
      "SaveSolutionMHtoTime can only to be used with multi-harmonics");
    return;
  }
  else if(!List_Nbr(DofData_P->Solutions)) {
    Message::Warning("No solution available for SaveSolutionMHtoTime");
    return;
  }
  else if(List_Nbr(DofData_P->Solutions) > 1) {
    Message::Warning(
      "Only last mult-harmonic solution will be saved for time X");
  }

  Init_OperationOnSystem("SaveSolutionMHtoTime", Resolution_P, Operation_P,
                         DofData_P0, GeoData_P0, &DefineSystem_P,
                         &DofData_P, Resolution2_P);
  strcpy(FileName_exMH, Opt.Name.c_str());
  strcat(FileName_exMH, Operation_P->Case.SaveSolutionMHtoTime.ResFile);
  strcat(FileName_exMH, ".res");
  Dof_WriteFileRES0(FileName_exMH, Opt.Binary);
  Dof_WriteFileRES_MHtoTime(FileName_exMH, DofData_P, Opt.Binary,
                            Operation_P->Case.SaveSolutionMHtoTime.Time);

  Message::Direct("      > '%s'  (%d times)", FileName_exMH,
                  List_Nbr(Operation_P->Case.SaveSolutionMHtoTime.Time));

  DofData_P->CurrentSolution = (struct Solution *)List_Pointer(
    DofData_P->Solutions, List_Nbr(DofData_P->Solutions) - 1);
}

// FourierTransform

void Operation_FourierTransform2(struct Resolution *Resolution_P,
                                 struct Operation *Operation_P,
                                 struct DofData *DofData_P0,
                                 struct GeoData *GeoData_P0,
                                 struct Resolution *Resolution2_P,
                                 struct DofData *DofData2_P0)
{
  double d;
  double d1;
  double *Scales;
  int Nbr_Sol;
  struct DofData *DofData_P;
  struct DofData *DofData2_P;
  struct Solution *Solution_P;
  struct Solution Solution_S;
  int NbrHar1;
  int NbrHar2;
  int NbrDof1;
  int NbrDof2;
  double dd;
  int NumDof;

  Message::Info("FourierTransform");

  if(gSCALAR_SIZE == 2) {
    Message::Error(
      "FIXME: FourierTransform2 will not work in complex arithmetic");
    return;
  }

  DofData_P =
    DofData_P0 + Operation_P->Case.FourierTransform2.DefineSystemIndex[0];
  DofData2_P =
    DofData_P0 + Operation_P->Case.FourierTransform2.DefineSystemIndex[1];

  if(Dof_UseLocalDofs()) {
    Message::Error("Rank-local Dofs (use -all-dofs) do not handle FourierTransform");
    return;
  }
  NbrHar1 = DofData_P->NbrHar;
  NbrDof1 = List_Nbr(DofData_P->DofList);
  NbrHar2 = DofData2_P->NbrHar;
  NbrDof2 = List_Nbr(DofData2_P->DofList);

  if(NbrHar1 != 1 || NbrHar2 < 2 || NbrDof2 != (NbrDof1 * NbrHar2)) {
    Message::Error("Uncompatible System definitions for FourierTransform"
                   " (NbrHar = %d|%d   NbrDof = %d|%d)",
                   NbrHar1, NbrHar2, NbrDof1, NbrDof2);
    return;
  }
  if(!DofData2_P->Solutions) {
    DofData2_P->Solutions = List_Create(1, 1, sizeof(struct Solution));
    Operation_P->Case.FourierTransform2.Scales =
      (double *)Malloc(NbrHar2 * sizeof(double));
  }

  Nbr_Sol = List_Nbr(DofData2_P->Solutions);
  Scales = Operation_P->Case.FourierTransform2.Scales;

  if((Operation_P->Case.FourierTransform2.Period_sofar + Current.DTime >
      Operation_P->Case.FourierTransform2.Period) &&
     Nbr_Sol) {
    Message::Info("Normalizing and finalizing Fourier Analysis"
                  " (solution  %d) (Period: %e out of %e)",
                  Nbr_Sol, Operation_P->Case.FourierTransform2.Period_sofar,
                  Operation_P->Case.FourierTransform2.Period);
    for(int i = 0; i < NbrHar2; i++)
      Message::Info("Har  %d : Scales %e ", i, Scales[i]);

    Solution_P =
      (struct Solution *)List_Pointer(DofData2_P->Solutions, Nbr_Sol - 1);

    for(int j = 0; j < DofData2_P->NbrDof; j += NbrHar2) {
      NumDof = ((struct Dof *)List_Pointer(DofData2_P->DofList, j))
                 ->Case.Unknown.NumDof -
               1;
      for(int k = 0; k < NbrHar2; k++) {
        LinAlg_GetDoubleInVector(&d1, &Solution_P->x, NumDof + k);
        if(Scales[k]) d1 /= Scales[k];
        LinAlg_SetDoubleInVector(d1, &Solution_P->x, NumDof + k);
      }
    }
    LinAlg_AssembleVector(&Solution_P->x);

    Operation_P->Case.FourierTransform2.Period_sofar = 0;
    return;
  }

  if(Operation_P->Case.FourierTransform2.Period_sofar == 0) {
    Message::Info("Starting new Fourier Analysis : solution %d ", Nbr_Sol);
    Solution_S.TimeStep = Nbr_Sol;
    Solution_S.Time = Nbr_Sol;
    Solution_S.TimeFunctionValues = NULL;
    Solution_S.SolutionExist = 1;
    LinAlg_CreateVector(&Solution_S.x, DofData2_P, DofData2_P->NbrDof);
    LinAlg_ZeroVector(&Solution_S.x);
    List_Add(DofData2_P->Solutions, &Solution_S);
    Nbr_Sol++;
    for(int k = 0; k < NbrHar2; k++) Scales[k] = 0;
  }

  DofData2_P->CurrentSolution = Solution_P =
    (struct Solution *)List_Pointer(DofData2_P->Solutions, Nbr_Sol - 1);

  for(int k = 0; k < NbrHar2; k += 2) {
    d = DofData2_P->Val_Pulsation[k / 2] * Current.Time;
    Scales[k] += cos(d) * cos(d) * Current.DTime;
    Scales[k + 1] += sin(d) * sin(d) * Current.DTime;
  }

  for(int j = 0; j < NbrDof1; j++) {
    Dof_GetRealDofValue(
      DofData_P, (struct Dof *)List_Pointer(DofData_P->DofList, j), &dd);
    NumDof = ((struct Dof *)List_Pointer(DofData2_P->DofList, j * NbrHar2))
               ->Case.Unknown.NumDof -
             1;

    if(((struct Dof *)List_Pointer(DofData2_P->DofList, j * NbrHar2))
         ->Type != DOF_UNKNOWN)
      Message::Info("Dof not unknown %d", j);

    for(int k = 0; k < NbrHar2; k += 2) {
      d = DofData2_P->Val_Pulsation[k / 2] * Current.Time;
      LinAlg_AddDoubleInVector(dd * cos(d) * Current.DTime, &Solution_P->x,
                               NumDof + k);
      LinAlg_AddDoubleInVector(-dd * sin(d) * Current.DTime, &Solution_P->x,
                               NumDof + k + 1);
    }
  }

  Operation_P->Case.FourierTransform2.Period_sofar += Current.DTime;
}

void Operation_FourierTransform(struct Resolution *Resolution_P,
                                struct Operation *Operation_P,
                                struct DofData *DofData_P0,
                                struct GeoData *GeoData_P0,
                                struct Resolution *Resolution2_P,
                                struct DofData *DofData2_P0)
{
  double d;
  double d2;
  struct DofData *DofData_P;
  struct DofData *DofData2_P;
  struct Solution *Solution_P;
  struct Solution Solution_S;

  Message::Info("FourierTransform");

  DofData_P =
    DofData_P0 + Operation_P->Case.FourierTransform.DefineSystemIndex[0];
  DofData2_P =
    DofData_P0 + Operation_P->Case.FourierTransform.DefineSystemIndex[1];

  if(!DofData2_P->Solutions) {
    int k = List_Nbr(Operation_P->Case.FourierTransform.Frequency);

    if(DofData2_P->NbrDof != gCOMPLEX_INCREMENT * DofData_P->NbrDof) {
      Message::Error(
        "Uncompatible System definitions for FourierTransform");
      return;
    }
    DofData2_P->Solutions = List_Create(k, 1, sizeof(struct Solution));

    for(int i = 0; i < k; i++) {
      List_Read(Operation_P->Case.FourierTransform.Frequency, i, &d);
      Solution_S.TimeStep = i;
      Solution_S.Time = TWO_PI * d;
      Solution_S.TimeFunctionValues = NULL;
      Solution_S.SolutionExist = 1;
      LinAlg_CreateVector(&Solution_S.x, DofData2_P, DofData2_P->NbrDof);
      LinAlg_ZeroVector(&Solution_S.x);
      List_Add(DofData2_P->Solutions, &Solution_S);
    }
    DofData2_P->CurrentSolution =
      (struct Solution *)List_Pointer(DofData2_P->Solutions, k / 2);
  }

  // each rank reads the entries of the time-domain solution that it owns (all
  // of them if the vector is not distributed), the values that it adds to
  // the rows of other ranks being sent to them by the assembly
  int low, high;
  LinAlg_GetLocalVectorRange(&DofData_P->CurrentSolution->x, &low, &high);
  for(int i = 0; i < List_Nbr(DofData2_P->Solutions); i++) {
    Solution_P = (struct Solution *)List_Pointer(DofData2_P->Solutions, i);
    d = Solution_P->Time * Current.Time;
    for(int j = low; j < high; j++) {
      const int k = j * gCOMPLEX_INCREMENT;
      LinAlg_GetDoubleInVector(&d2, &DofData_P->CurrentSolution->x, j);
      LinAlg_AddComplexInVector(d2 * cos(d) * Current.DTime,
                                -d2 * sin(d) * Current.DTime,
                                &Solution_P->x, k, k + 1);
    }
    LinAlg_AssembleVector(&Solution_P->x);
  }
}
