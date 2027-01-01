// GetDP - Copyright (C) 1997-2027 P. Dular and C. Geuzaine, University of Liège
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include "ProData.h"
#include "DofData.h"
#include "SolvingAnalyse.h"
#include "SolvingOperations.h"
#include "Cal_Quantity.h"
#include "Message.h"
#include "MallocUtils.h"

#define SQU(a) ((a) * (a))

void Cal_ThetaCoefficients(double *coef)
{
  coef[0] = 1. / Current.DTime;
  coef[1] = Current.Theta;
  coef[2] = -1. / Current.DTime;
  coef[3] = 1. - Current.Theta;
}

void Cal_ThetaMatrix(int *init, double *coef, gMatrix *M1, gMatrix *M2,
                     gMatrix *A)
{
  Message::Info("Generate Theta Iteration Matrix (Theta=%g, DTime=%g)",
                Current.Theta, Current.DTime);

  LinAlg_AssembleMatrix(A);
  LinAlg_ZeroMatrix(A);

  // A = c0 * M2 + c1 * M1
  if(init[2] && coef[0]) LinAlg_AddMatrixProdMatrixDouble(A, M2, coef[0], A);
  if(init[1] && coef[1]) LinAlg_AddMatrixProdMatrixDouble(A, M1, coef[1], A);
}

// The right-hand side of the theta scheme: in b the terms of the current time
// step, and in past those of the previous one, which are only added to the
// rows with a time derivative (see Add_PastPart)
void Cal_ThetaRHS(int *init, double *coef, gMatrix *M1, gMatrix *M2,
                  gVector *m1, gVector *m2, List_T *m1s, List_T *m2s,
                  gVector *tmp, gVector *b, gVector *past,
                  bool explicitTimeFunction)
{
  struct Solution *S = Current.DofData->CurrentSolution;
  double val;

  LinAlg_ZeroVector(b);
  LinAlg_ZeroVector(past);

  // past = [-c2 * M2 - c3 * M1 ] * x(n-1)
  if(init[2] && coef[2]) {
    LinAlg_ProdMatrixVector(M2, &(S - 1)->x, tmp);
    LinAlg_AddVectorProdVectorDouble(past, tmp, -coef[2], past);
  }
  if(init[1] && coef[3]) {
    LinAlg_ProdMatrixVector(M1, &(S - 1)->x, tmp);
    LinAlg_AddVectorProdVectorDouble(past, tmp, -coef[3], past);
  }

  // b = [ c0 * m2 + c1 * m1 ] * TimeFct(n), past += [ c2 * m2 + c3 * m1 ] *
  // TimeFct(n-1), with the time functions of the constraints or that of Update
  int n =
    explicitTimeFunction ? 1 : List_Nbr(Current.DofData->TimeFunctionIndex);
  for(int i = 0; i < n; i++) {
    gVector *mm1 = m1, *mm2 = m2;
    double tf0, tf1;
    if(explicitTimeFunction) {
      tf0 = S->ExplicitTimeFunctionValue;
      tf1 = (S - 1)->ExplicitTimeFunctionValue;
    }
    else {
      if(init[1]) mm1 = (gVector *)List_Pointer(m1s, i);
      if(init[2]) mm2 = (gVector *)List_Pointer(m2s, i);
      int tfindex;
      List_Read(Current.DofData->TimeFunctionIndex, i, &tfindex);
      tf0 = S->TimeFunctionValues[tfindex];
      tf1 = (S - 1)->TimeFunctionValues[tfindex];
    }
    if(init[2] && (val = coef[0] * tf0))
      LinAlg_AddVectorProdVectorDouble(b, mm2, val, b);
    if(init[1] && (val = coef[1] * tf0))
      LinAlg_AddVectorProdVectorDouble(b, mm1, val, b);
    if(init[2] && (val = coef[2] * tf1))
      LinAlg_AddVectorProdVectorDouble(past, mm2, val, past);
    if(init[1] && (val = coef[3] * tf1))
      LinAlg_AddVectorProdVectorDouble(past, mm1, val, past);
  }
}

void Cal_NewmarkCoefficients(double *coef)
{
  coef[0] = 1. / SQU(Current.DTime);
  coef[1] = Current.Gamma / Current.DTime;
  coef[2] = Current.Beta;
  coef[3] = -2. / SQU(Current.DTime);
  coef[4] = (1. - 2. * Current.Gamma) / Current.DTime;
  coef[5] = 0.5 + Current.Gamma - 2. * Current.Beta;
  coef[6] = 1. / SQU(Current.DTime);
  coef[7] = (Current.Gamma - 1.) / Current.DTime;
  coef[8] = 0.5 - Current.Gamma + Current.Beta;
}

void Cal_NewmarkMatrix(int *init, double *coef, gMatrix *M1, gMatrix *M2,
                       gMatrix *M3, gMatrix *A)
{
  Message::Info(
    "Generate Newmark Iteration Matrix (Beta=%g, Gamma=%g, DTime=%g)",
    Current.Beta, Current.Gamma, Current.DTime);

  LinAlg_AssembleMatrix(A);
  LinAlg_ZeroMatrix(A);

  // A = c0 * M3 + c1 * M2 + c2 * M1
  if(init[3] && coef[0]) LinAlg_AddMatrixProdMatrixDouble(A, M3, coef[0], A);
  if(init[2] && coef[1]) LinAlg_AddMatrixProdMatrixDouble(A, M2, coef[1], A);
  if(init[1] && coef[2]) LinAlg_AddMatrixProdMatrixDouble(A, M1, coef[2], A);
}

// The right-hand side of the Newmark scheme: in b the terms of the current
// time step, and in past those of the two previous ones (see Cal_ThetaRHS)
void Cal_NewmarkRHS(int *init, double *coef, gMatrix *M1, gMatrix *M2,
                    gMatrix *M3, gVector *m1, gVector *m2, gVector *m3,
                    List_T *m1s, List_T *m2s, List_T *m3s, gVector *tmp,
                    gVector *b, gVector *past, bool explicitTimeFunction)
{
  struct Solution *S = Current.DofData->CurrentSolution;
  gMatrix *M[3] = {M3, M2, M1};
  const int in[3] = {init[3], init[2], init[1]};
  double val;

  LinAlg_ZeroVector(b);
  LinAlg_ZeroVector(past);

  // past = [-c3 * M3 - c4 * M2 - c5 * M1] * x(n-1)
  //      + [-c6 * M3 - c7 * M2 - c8 * M1] * x(n-2)
  for(int k = 1; k <= 2; k++)
    for(int l = 0; l < 3; l++) {
      if(!in[l] || !coef[3 * k + l]) continue;
      LinAlg_ProdMatrixVector(M[l], &(S - k)->x, tmp);
      LinAlg_AddVectorProdVectorDouble(past, tmp, -coef[3 * k + l], past);
    }

  // b = [ c0 * m3 + c1 * m2 + c2 * m1 ] * TimeFct(n), past += [ c3 * m3 + c4 *
  // m2 + c5 * m1 ] * TimeFct(n-1) + [ c6 * m3 + c7 * m2 + c8 * m1 ] *
  // TimeFct(n-2)
  int n =
    explicitTimeFunction ? 1 : List_Nbr(Current.DofData->TimeFunctionIndex);
  for(int i = 0; i < n; i++) {
    gVector *mm[3] = {m3, m2, m1};
    double tf[3];
    int tfindex = 0;
    if(!explicitTimeFunction) {
      if(init[3]) mm[0] = (gVector *)List_Pointer(m3s, i);
      if(init[2]) mm[1] = (gVector *)List_Pointer(m2s, i);
      if(init[1]) mm[2] = (gVector *)List_Pointer(m1s, i);
      List_Read(Current.DofData->TimeFunctionIndex, i, &tfindex);
    }
    for(int k = 0; k <= 2; k++)
      tf[k] = explicitTimeFunction ? (S - k)->ExplicitTimeFunctionValue :
                                     (S - k)->TimeFunctionValues[tfindex];
    for(int k = 0; k <= 2; k++)
      for(int l = 0; l < 3; l++) {
        if(!in[l] || !(val = coef[3 * k + l] * tf[k])) continue;
        gVector *v = k ? past : b;
        LinAlg_AddVectorProdVectorDouble(v, mm[l], val, v);
      }
  }
}

// Adds the terms of the past time steps (past) to the right-hand side b, in
// the rows of the equations with a time derivative: those with an entry in M2
// or M3 (if they exist). The others are algebraic: they hold at the current
// time step, as with Generate (see Assemble_PastSteps). (A row is tested by
// its product with a vector of positive entries that are unrelated to one
// another, which is only zero for a row without entry: the test works for
// any type of matrix.)
static void Add_PastPart(int *init, gMatrix *M2, gMatrix *M3, gVector *past,
                         gVector *b)
{
  struct DofData *D = Current.DofData;
  gVector v, r2, r3;
  LinAlg_CreateVector(&v, D, D->NbrDof);
  LinAlg_CreateVector(&r2, D, D->NbrDof);
  LinAlg_CreateVector(&r3, D, D->NbrDof);
  LinAlg_ZeroVector(&r2);
  LinAlg_ZeroVector(&r3);
  long long low, high;
  LinAlg_GetLocalVectorRange(&v, &low, &high);
  for(long long i = low; i < high; i++) {
    double f = i * 0.6180339887498949;
    LinAlg_SetDoubleInVector(1. + f - (long)f, &v, i);
  }
  LinAlg_AssembleVector(&v);
  if(init[2]) LinAlg_ProdMatrixVector(M2, &v, &r2);
  if(init[3]) LinAlg_ProdMatrixVector(M3, &v, &r3);
  LinAlg_StartElementCache();
  for(long long i = low; i < high; i++) {
    double d2, d3, d;
    LinAlg_GetDoubleInVector(&d2, &r2, i);
    LinAlg_GetDoubleInVector(&d3, &r3, i);
    if(!d2 && !d3) continue;
    LinAlg_GetDoubleInVector(&d, past, i);
    if(d) LinAlg_AddDoubleInVector(d, b, i);
  }
  LinAlg_FlushElementCache();
  LinAlg_DestroyVector(&v);
  LinAlg_DestroyVector(&r2);
  LinAlg_DestroyVector(&r3);
}

// The value of the expression of Update[A, expr] for a past solution, at its
// time (e.g. after a restart, the two past solutions of Newmark are at two
// times; at the start, at the same one)
static void Set_PastExplicitTimeFunctionValue(struct Solution *Solution_P,
                                              int TimeFunctionIndex)
{
  struct Value Value;
  const double Time = Current.Time;
  Current.Time = Solution_P->Time;
  Get_ValueOfExpressionByIndex(TimeFunctionIndex, NULL, 0., 0., 0., &Value);
  Current.Time = Time;
  Solution_P->ExplicitTimeFunctionValue = Value.Val[0];
}

void Operation_Update(struct DefineSystem *DefineSystem_P,
                      struct DofData *DofData_P, struct DofData *DofData_P0,
                      int TimeFunctionIndex)
{
  int i, i_TimeStep;
  struct Solution *Solution_P, Solution_S;
  struct Value Value;

  // (work vectors of the size of the system that is updated: several systems
  // of different sizes can be)
  gVector TmpVect, PastVect;
  LinAlg_CreateVector(&TmpVect, DofData_P, DofData_P->NbrDof);
  LinAlg_CreateVector(&PastVect, DofData_P, DofData_P->NbrDof);
  static double coef[9];
  static double Save_Num, Save_DTime, Save_Theta, Save_Beta, Save_Gamma;

  if(!DofData_P->Solutions)
    Message::Error("No initialized solution available for update");

  i_TimeStep = (int)Current.TimeStep;
  if(!(Solution_P = Dof_GetSolutionOfTimeStep(DofData_P, i_TimeStep))) {
    Solution_S.TimeStep = (int)Current.TimeStep;
    Dof_SetSolutionAttributes(DofData_P, &Solution_S);
    Solution_S.TimeFunctionValues = Get_TimeFunctionValues(DofData_P);

    if(TimeFunctionIndex >= 0) {
      Get_ValueOfExpressionByIndex(TimeFunctionIndex, NULL, 0., 0., 0., &Value);
      Solution_S.ExplicitTimeFunctionValue = Value.Val[0];
    }

    Solution_S.SolutionExist = 1;
    LinAlg_CreateVector(&Solution_S.x, DofData_P, DofData_P->NbrDof);
    LinAlg_ZeroVector(&Solution_S.x);
    List_Add(DofData_P->Solutions, &Solution_S);
    DofData_P->CurrentSolution = (struct Solution *)List_Pointer(
      DofData_P->Solutions, List_Nbr(DofData_P->Solutions) - 1);
  }
  else if(Solution_P != DofData_P->CurrentSolution) {
    Message::Error("Incompatible time");
  }
  else {
    // the solution of the time step exists (e.g. created by the predictor of
    // TimeLoopAdaptive, or a time step computed again): its time, its time
    // functions and the value of the expression are those of this time
    Dof_SetSolutionAttributes(DofData_P, Solution_P);
    Free(Solution_P->TimeFunctionValues);
    Solution_P->TimeFunctionValues = Get_TimeFunctionValues(DofData_P);
    if(TimeFunctionIndex >= 0) {
      Get_ValueOfExpressionByIndex(TimeFunctionIndex, NULL, 0., 0., 0., &Value);
      Solution_P->ExplicitTimeFunctionValue = Value.Val[0];
    }
  }

  switch(Run.TypeTime) {
  case TIME_THETA:

    if(!DofData_P->Flag_Init[1] && !DofData_P->Flag_Init[2])
      Message::Error("No system available for Update");

    if(!DofData_P->UpdateInitialized) {
      DofData_P->UpdateInitialized = 1;

      // temporary hack: to be revised when multiple initial conditions are
      // better handled
      Current.Time -= Current.DTime;
      Current.TimeStep -= 1.;
      if(TimeFunctionIndex >= 0)
        Set_PastExplicitTimeFunctionValue(DofData_P->CurrentSolution - 1,
                                          TimeFunctionIndex);
      Current.Time += Current.DTime;
      Current.TimeStep += 1.;

      Save_Num = DofData_P->Num;
      Save_DTime = Current.DTime;
      Save_Theta = Current.Theta;

      Cal_ThetaCoefficients(coef);
      Cal_ThetaMatrix(DofData_P->Flag_Init, coef, &DofData_P->M1,
                      &DofData_P->M2, &DofData_P->A);
      LinAlg_AssembleMatrix(&DofData_P->A);
    }

    if(Save_Num != DofData_P->Num || Current.DTime != Save_DTime ||
       Current.Theta != Save_Theta) {
      Save_Num = DofData_P->Num;
      Save_DTime = Current.DTime;
      Save_Theta = Current.Theta;
      Cal_ThetaCoefficients(coef);
      Cal_ThetaMatrix(DofData_P->Flag_Init, coef, &DofData_P->M1,
                      &DofData_P->M2, &DofData_P->A);
      LinAlg_AssembleMatrix(&DofData_P->A);
    }

    Cal_ThetaRHS(DofData_P->Flag_Init, coef, &DofData_P->M1, &DofData_P->M2,
                 &DofData_P->m1, &DofData_P->m2, DofData_P->m1s, DofData_P->m2s,
                 &TmpVect, &DofData_P->b, &PastVect, (TimeFunctionIndex >= 0));
    LinAlg_AssembleVector(&DofData_P->b);
    LinAlg_AssembleVector(&PastVect);
    Add_PastPart(DofData_P->Flag_Init, &DofData_P->M2, &DofData_P->M3,
                 &PastVect, &DofData_P->b);
    LinAlg_AssembleVector(&DofData_P->b);
    break;

  case TIME_NEWMARK:

    if(!DofData_P->Flag_Init[1] && !DofData_P->Flag_Init[2] &&
       !DofData_P->Flag_Init[3])
      Message::Error("No system available for Update");

    if(!DofData_P->UpdateInitialized) {
      DofData_P->UpdateInitialized = 1;

      // temporary hack: to be revised when multiple initial conditions are
      // better handled
      Current.Time -= Current.DTime;
      Current.TimeStep -= 1.;
      if(TimeFunctionIndex >= 0) {
        Set_PastExplicitTimeFunctionValue(DofData_P->CurrentSolution - 1,
                                          TimeFunctionIndex);
        Set_PastExplicitTimeFunctionValue(DofData_P->CurrentSolution - 2,
                                          TimeFunctionIndex);
      }
      Current.Time += Current.DTime;
      Current.TimeStep += 1.;

      Save_Num = DofData_P->Num;
      Save_DTime = Current.DTime;
      Save_Beta = Current.Beta;
      Save_Gamma = Current.Gamma;
      Cal_NewmarkCoefficients(coef);
      Cal_NewmarkMatrix(DofData_P->Flag_Init, coef, &DofData_P->M1,
                        &DofData_P->M2, &DofData_P->M3, &DofData_P->A);
      LinAlg_AssembleMatrix(&DofData_P->A);
    }

    if(Save_Num != DofData_P->Num || Current.DTime != Save_DTime ||
       Current.Beta != Save_Beta || Current.Gamma != Save_Gamma) {
      Save_Num = DofData_P->Num;
      Save_DTime = Current.DTime;
      Save_Beta = Current.Beta;
      Save_Gamma = Current.Gamma;
      Cal_NewmarkCoefficients(coef);
      Cal_NewmarkMatrix(DofData_P->Flag_Init, coef, &DofData_P->M1,
                        &DofData_P->M2, &DofData_P->M3, &DofData_P->A);
      LinAlg_AssembleMatrix(&DofData_P->A);
    }

    Cal_NewmarkRHS(DofData_P->Flag_Init, coef, &DofData_P->M1, &DofData_P->M2,
                   &DofData_P->M3, &DofData_P->m1, &DofData_P->m2,
                   &DofData_P->m3, DofData_P->m1s, DofData_P->m2s,
                   DofData_P->m3s, &TmpVect, &DofData_P->b, &PastVect,
                   (TimeFunctionIndex >= 0));
    LinAlg_AssembleVector(&DofData_P->b);
    LinAlg_AssembleVector(&PastVect);
    Add_PastPart(DofData_P->Flag_Init, &DofData_P->M2, &DofData_P->M3,
                 &PastVect, &DofData_P->b);
    LinAlg_AssembleVector(&DofData_P->b);
    break;

  default: Message::Error("Wrong type of analysis for update");
  }

  LinAlg_DestroyVector(&TmpVect);
  LinAlg_DestroyVector(&PastVect);

  long long size;
  LinAlg_GetVectorSize(&DofData_P->b, &size);
  if(!size) Message::Info("Generated system is of dimension zero");

  Free_UnusedSolutions(DofData_P);
}
