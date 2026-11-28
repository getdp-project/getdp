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
#include <vector>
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

#define TWO_PI 6.2831853071795865

extern struct Problem Problem_S;
extern struct CurrentData Current;
extern int Flag_BIN, Flag_SPLIT;
extern char *Name_Generic, *Name_Path;

// The operations of the multi-harmonic analysis: moving band, solutions in
// the time domain, Fourier transforms.

// The moving band of a multi-harmonic system (GenerateMHMoving and
// GenerateMHMovingSeparate): its terms couple the harmonics, through a matrix
// that is integrated over a period of NbrStep time steps. At each step, the
// operations given (e.g. to move the mesh) are performed, the coupling matrix
// of the harmonics (OpState.MHMovingMatrix) is computed for the current time,
// and the terms of the moving band (the elements of its group) are assembled
// with it.

static void Alloc_MHMovingMatrix()
{
  OpState.MHMovingMatrix = (double **)Malloc(Current.NbrHar * sizeof(double *));
  for(int k = 0; k < Current.NbrHar; k++)
    OpState.MHMovingMatrix[k] =
      (double *)Malloc(Current.NbrHar * sizeof(double));
}

static void Free_MHMovingMatrix()
{
  for(int k = 0; k < Current.NbrHar; k++) Free(OpState.MHMovingMatrix[k]);
  Free(OpState.MHMovingMatrix);
  OpState.MHMovingMatrix = NULL;
}

// The coupling of the harmonics k and l at the current time: the product of
// their cosines (or minus sines, for the imaginary parts), times the weight of
// the time step (doubled for the harmonics that are not the DC component)
static void Set_MHMovingMatrix(double *Val_Pulsation, int NbrStep)
{
  auto f = [&](int k) {
    return (k % 2) ? -sin(Val_Pulsation[k / 2] * Current.Time) :
                     cos(Val_Pulsation[k / 2] * Current.Time);
  };
  for(int k = 0; k < Current.NbrHar; k++) {
    const double DCfactor = Val_Pulsation[k / 2] ? 2. : 1.;
    for(int l = 0; l < Current.NbrHar; l++)
      OpState.MHMovingMatrix[k][l] = DCfactor / (double)NbrStep * f(k) * f(l);
  }
  // (the imaginary part of the DC component is kept)
  for(int k = 0; k < Current.NbrHar / 2; k++)
    if(!Val_Pulsation[k]) OpState.MHMovingMatrix[2 * k + 1][2 * k + 1] = 1.;
}

// The treatment of the formulations of the system (in the way given by
// OpState.MHMovingAssemblyType)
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

/*  -->  G e n e r a t e M H M o v i n g        */
/*  ------------------------------------------  */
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

  OpState.GenerateGroup =
    (struct Group *)List_Pointer(Problem_S.Group, Op.GroupIndex);
  Alloc_MHMovingMatrix();

  const double Save_Time = Current.Time, Save_DTime = Current.DTime;

  OpState.MHMovingAssemblyType = 1; // in the system (A, b)
  for(int iTime = 0; iTime < Op.NbrStep; iTime++) {
    Set_MHMovingTime(iTime, Op.NbrStep, Op.Period, "GenerateMHMoving");
    Treatment_Operation(Resolution_P, Op.Operation, DofData_P0, GeoData_P0,
                        NULL, NULL);
    Set_MHMovingMatrix(Val_Pulsation, Op.NbrStep);
    Treatment_FormulationsOfSystem(DefineSystem_P);
  }

  Current.Time = Save_Time;
  Current.DTime = Save_DTime;

  Free_MHMovingMatrix();
  OpState.GenerateGroup = NULL;

  LinAlg_AssembleMatrix(&DofData_P->A);
  LinAlg_AssembleVector(&DofData_P->b);
  // (the Jacobian matrix only exists after a GenerateJac)
  if(DofData_P->Flag_Init[0] == 2) LinAlg_AssembleMatrix(&DofData_P->Jac);

  OpState.MHMovingAssemblyType = 0;
}

// The Dofs of the moving band, found by a probing assembly
// (MHMovingAssemblyType 3, which collects them in OpState.MHMovingDofTree):
// their Dofs in the system (Dof_MH_moving, for the first harmonic, the others
// following), and their numbers (NumDof_MH_moving). While the moving band is
// assembled in its own matrix, its Dofs are numbered from 1.
static void Get_MHMovingDofs(struct DefineSystem *DefineSystem_P,
                             std::vector<struct Dof *> &Dof_MH_moving,
                             std::vector<int> &NumDof_MH_moving)
{
  OpState.MHMovingDofTree = Tree_Create(sizeof(struct Dof), fcmp_Dof);
  OpState.MHMovingAssemblyType = 3;
  Treatment_FormulationsOfSystem(DefineSystem_P);

  if(Dof_UseLocalDofs())
    Message::Error("Rank-local Dofs (use -all-dofs) do not handle "
                   "multi-harmonic moving problems");
  List_T *DofList_MH_moving = Tree2List(OpState.MHMovingDofTree);
  Tree_Delete(OpState.MHMovingDofTree);
  OpState.MHMovingDofTree = NULL;

  const int NbrDof = List_Nbr(DofList_MH_moving);
  Message::Info("GenerateMHMovingSeparate: NbrDof_MHMoving = %d", NbrDof);
  Dof_MH_moving.assign(NbrDof, NULL);
  NumDof_MH_moving.assign(NbrDof, 0);

  for(int i = 0; i < NbrDof; i++) {
    struct Dof *Dof_P = (struct Dof *)List_Pointer(DofList_MH_moving, i);
    if(Dof_P->Type != DOF_UNKNOWN) {
      Message::Error("Dof_MH_moving not of type unknown !?");
      break;
    }
    NumDof_MH_moving[i] = Dof_P->Case.Unknown.NumDof;
    if(!(Dof_MH_moving[i] = (struct Dof *)List_PQuery(
           Current.DofData->DofList, Dof_P, fcmp_Dof))) {
      Message::Error("GenerateMHMovingSeparate: Dof_MH_moving[%d] not in "
                     "Current.DofData->DofList",
                     i);
      break;
    }
    for(int k = 0; k < Current.NbrHar; k++)
      (Dof_MH_moving[i] + k)->Case.Unknown.NumDof = i * Current.NbrHar + k + 1;
  }
  List_Delete(DofList_MH_moving);
}

// The matrix of the moving band (A_MH_moving), with the Dofs of the moving
// band numbered from 1, renumbered as in the system: the Dofs get their
// numbers back, and the matrix is copied, without its negligible entries and
// without the couplings of the dummy Dofs (the harmonics not in the spectrum
// of a quantity, see DofsFrequencySpectrum)
static void Renumber_MHMovingMatrix(struct DofData *DofData_P, int *DummyDof,
                                    std::vector<struct Dof *> &Dof_MH_moving,
                                    std::vector<int> &NumDof_MH_moving)
{
  const int NbrDof = (int)Dof_MH_moving.size(), NbrHar = Current.NbrHar;
  for(int i = 0; i < NbrDof; i++)
    for(int k = 0; k < NbrHar; k++)
      (Dof_MH_moving[i] + k)->Case.Unknown.NumDof = NumDof_MH_moving[i] + k;

  gMatrix A;
  LinAlg_CreateMatrix(&A, &DofData_P->Solver, DofData_P->NbrDof,
                      DofData_P->NbrDof);
  LinAlg_ZeroMatrix(&A);

  for(int i = 0; i < NbrDof; i++) {
    for(int k = 0; k < NbrHar; k++) {
      const int row_old = NbrHar * i + k;
      const int row_new = NumDof_MH_moving[i] + k - 1;
      for(int j = 0; j < NbrDof; j++) {
        for(int l = 0; l < NbrHar; l++) {
          const int col_old = NbrHar * j + l;
          const int col_new = NumDof_MH_moving[j] + l - 1;
          double d, aii, ajj;
          LinAlg_GetDoubleInMatrix(&d, &DofData_P->A_MH_moving, col_old,
                                   row_old);
          LinAlg_GetDoubleInMatrix(&aii, &DofData_P->A_MH_moving, row_old,
                                   row_old);
          LinAlg_GetDoubleInMatrix(&ajj, &DofData_P->A_MH_moving, col_old,
                                   col_old);
          if(d * d <= 1e-12 * aii * ajj) continue;
          if(DummyDof && !(DummyDof[row_new] == 0 && DummyDof[col_new] == 0) &&
             row_new != col_new)
            continue;
          LinAlg_AddDoubleInMatrix(d, &A, col_new, row_new);
        }
      }
    }
  }

  LinAlg_DestroyMatrix(&DofData_P->A_MH_moving);
  DofData_P->A_MH_moving = A;
  LinAlg_AssembleMatrix(&DofData_P->A_MH_moving);
}

/*  -->  G e n e r a t e M H M o v i n g S e p a r a t e   */
/*  -----------------------------------------------------  */
// The terms of the moving band are assembled in a matrix of their own
// (A_MH_moving), which is added to the system at each generation
// (AddMHMoving)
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

  OpState.GenerateGroup =
    (struct Group *)List_Pointer(Problem_S.Group, Op.GroupIndex);
  Alloc_MHMovingMatrix();

  // (the dummy Dofs are ignored during the assembly)
  int *DummyDof = DofData_P->DummyDof;
  DofData_P->DummyDof = NULL;

  const double Save_Time = Current.Time, Save_DTime = Current.DTime;

  std::vector<struct Dof *> Dof_MH_moving;
  std::vector<int> NumDof_MH_moving;
  for(int iTime = 0; iTime < Op.NbrStep; iTime++) {
    Set_MHMovingTime(iTime, Op.NbrStep, Op.Period, "GenerateMHMovingSeparate");

    if(!iTime) {
      Get_MHMovingDofs(DefineSystem_P, Dof_MH_moving, NumDof_MH_moving);
      const int n = (int)Dof_MH_moving.size() * Current.NbrHar;
      LinAlg_CreateMatrix(&DofData_P->A_MH_moving, &DofData_P->Solver, n, n);
      LinAlg_ZeroMatrix(&DofData_P->A_MH_moving);
    }

    Treatment_Operation(Resolution_P, Op.Operation, DofData_P0, GeoData_P0,
                        NULL, NULL);
    Set_MHMovingMatrix(Val_Pulsation, Op.NbrStep);

    OpState.MHMovingAssemblyType = 2; // in A_MH_moving
    Treatment_FormulationsOfSystem(DefineSystem_P);
  }

  LinAlg_AssembleMatrix(&DofData_P->A_MH_moving);

  Free_MHMovingMatrix();
  OpState.GenerateGroup = NULL;

  Renumber_MHMovingMatrix(DofData_P, DummyDof, Dof_MH_moving,
                          NumDof_MH_moving);

  Current.Time = Save_Time;
  Current.DTime = Save_DTime;
  // (the steps were those of the integration over a period)
  Current.TimeStep = 0;

  DofData_P->DummyDof = DummyDof;

  OpState.MHMovingAssemblyType = 0;
  OpState.AddMHMoving = 1;
  Message::Info("GenerateMHMovingSeparate, contrib. precalculated & "
                "assembled: AddMHMoving = %d",
                OpState.AddMHMoving);
}

/*  -->  S a v e S o l u t i o n E x t e n d e d M H             */
/*  -----------------------------------------------------------  */
void Operation_SaveSolutionExtendedMH(struct Resolution *Resolution_P,
                                      struct Operation *Operation_P,
                                      struct DofData *DofData_P0,
                                      struct GeoData *GeoData_P0,
                                      struct Resolution *Resolution2_P,
                                      struct DofData *DofData2_P0)
{
  char FileName_exMH[256];
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P = Current.DofData;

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
  strcpy(FileName_exMH, Name_Generic);
  strcat(FileName_exMH, Operation_P->Case.SaveSolutionExtendedMH.ResFile);
  strcat(FileName_exMH, ".res");
  Dof_WriteFileRES0(FileName_exMH, Flag_BIN);
  Dof_WriteFileRES_ExtendMH(
    FileName_exMH, DofData_P, Flag_BIN,
    Current.NbrHar + 2 * Operation_P->Case.SaveSolutionExtendedMH.NbrFreq);

  Message::Direct("          > '%s'  (%d to %d frequencies)", FileName_exMH,
                  Current.NbrHar / 2,
                  Current.NbrHar / 2 +
                    Operation_P->Case.SaveSolutionExtendedMH.NbrFreq);

  DofData_P->CurrentSolution = (struct Solution *)List_Pointer(
    DofData_P->Solutions, List_Nbr(DofData_P->Solutions) - 1);
}

/*  -->  S a v e S o l u t i o n M H T o T i m e                 */
/*  -----------------------------------------------------------  */
void Operation_SaveSolutionMHToTime(struct Resolution *Resolution_P,
                                    struct Operation *Operation_P,
                                    struct DofData *DofData_P0,
                                    struct GeoData *GeoData_P0,
                                    struct Resolution *Resolution2_P,
                                    struct DofData *DofData2_P0)
{
  char FileName_exMH[256];
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P = Current.DofData;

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
  strcpy(FileName_exMH, Name_Generic);
  strcat(FileName_exMH, Operation_P->Case.SaveSolutionMHtoTime.ResFile);
  strcat(FileName_exMH, ".res");
  Dof_WriteFileRES0(FileName_exMH, Flag_BIN);
  Dof_WriteFileRES_MHtoTime(FileName_exMH, DofData_P, Flag_BIN,
                            Operation_P->Case.SaveSolutionMHtoTime.Time);

  Message::Direct("      > '%s'  (time = %e)", FileName_exMH,
                  Operation_P->Case.SaveSolutionMHtoTime.Time);

  DofData_P->CurrentSolution = (struct Solution *)List_Pointer(
    DofData_P->Solutions, List_Nbr(DofData_P->Solutions) - 1);
}

/*  -->  F o u r i e r T r a n s f o r m        */
/*  ------------------------------------------  */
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
    LinAlg_CreateVector(&Solution_S.x, &DofData2_P->Solver,
                        DofData2_P->NbrDof);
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
      Solution_S.TimeImag = 0.;
      Solution_S.TimeFunctionValues = NULL;
      Solution_S.SolutionExist = 1;
      LinAlg_CreateVector(&Solution_S.x, &DofData2_P->Solver,
                          DofData2_P->NbrDof);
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
