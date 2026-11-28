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
extern int Flag_RESTART;

// The loops and the tests on the operations, and the operations that set the time, the time step and the frequency.

/*  -->  E v a l u a t e                        */
/*  ------------------------------------------  */
void Operation_Evaluate(struct Resolution *Resolution_P,
                        struct Operation *Operation_P,
                        struct DofData *DofData_P0,
                        struct GeoData *GeoData_P0,
                        struct Resolution *Resolution2_P,
                        struct DofData *DofData2_P0)
{
  struct Value Value;

  for(int i = 0; i < List_Nbr(Operation_P->Case.Evaluate.Expressions);
      i++) {
    int j;
    List_Read(Operation_P->Case.Evaluate.Expressions, i, &j);
    Get_ValueOfExpressionByIndex(j, NULL, 0., 0., 0., &Value);
  }
}

/*  -->  S e t T i m e                          */
/*  ------------------------------------------  */
void Operation_SetTime(struct Resolution *Resolution_P,
                       struct Operation *Operation_P,
                       struct DofData *DofData_P0,
                       struct GeoData *GeoData_P0,
                       struct Resolution *Resolution2_P,
                       struct DofData *DofData2_P0)
{
  struct Value Value;

  Get_ValueOfExpressionByIndex(Operation_P->Case.SetTime.ExpressionIndex,
                               NULL, 0., 0., 0., &Value);
  Current.Time = Value.Val[0];
}

/*  -->  S e t D T i m e                        */
/*  ------------------------------------------  */
void Operation_SetDTime(struct Resolution *Resolution_P,
                        struct Operation *Operation_P,
                        struct DofData *DofData_P0,
                        struct GeoData *GeoData_P0,
                        struct Resolution *Resolution2_P,
                        struct DofData *DofData2_P0)
{
  struct Value Value;

  Get_ValueOfExpressionByIndex(Operation_P->Case.SetTime.ExpressionIndex,
                               NULL, 0., 0., 0., &Value);
  Current.DTime = Value.Val[0];
}

/*  -->  S e t T i m e S t e p                  */
/*  ------------------------------------------  */
void Operation_SetTimeStep(struct Resolution *Resolution_P,
                           struct Operation *Operation_P,
                           struct DofData *DofData_P0,
                           struct GeoData *GeoData_P0,
                           struct Resolution *Resolution2_P,
                           struct DofData *DofData2_P0)
{
  struct Value Value;

  Get_ValueOfExpressionByIndex(Operation_P->Case.SetTime.ExpressionIndex,
                               NULL, 0., 0., 0., &Value);
  Current.TimeStep = Value.Val[0];
}

/*  -->  S e t F r e q u e n c y                */
/*  ------------------------------------------  */
void Operation_SetFrequency(struct Resolution *Resolution_P,
                            struct Operation *Operation_P,
                            struct DofData *DofData_P0,
                            struct GeoData *GeoData_P0,
                            struct Resolution *Resolution2_P,
                            struct DofData *DofData2_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;
  struct Value Value;

  DefineSystem_P = (struct DefineSystem *)List_Pointer(
    Resolution_P->DefineSystem, Operation_P->DefineSystemIndex);
  DofData_P = DofData_P0 + Operation_P->DefineSystemIndex;

  if(DefineSystem_P->Type == VAL_COMPLEX) {
    if(DefineSystem_P->FrequencyValue)
      List_Reset(DefineSystem_P->FrequencyValue);
    else
      DefineSystem_P->FrequencyValue = List_Create(1, 1, sizeof(double));
    /* Provisoire: une seule frequence */
    Get_ValueOfExpressionByIndex(
      Operation_P->Case.SetFrequency.ExpressionIndex, NULL, 0., 0., 0.,
      &Value);
    List_Add(DefineSystem_P->FrequencyValue, &Value.Val[0]);
    if(DofData_P->Pulsation == NULL)
      DofData_P->Pulsation = List_Create(1, 2, sizeof(double));
    List_Reset(DofData_P->Pulsation);
    Init_HarInDofData(DefineSystem_P, DofData_P);
  }
  else
    Message::Error("Invalid SetFrequency for real system '%s'",
                   DefineSystem_P->Name);
}

/*  -->  T i m e L o o p T h e t a              */
/*  ------------------------------------------  */
void Operation_TimeLoopTheta(struct Resolution *Resolution_P,
                             struct Operation *Operation_P,
                             struct DofData *DofData_P0,
                             struct GeoData *GeoData_P0,
                             struct Resolution *Resolution2_P,
                             struct DofData *DofData2_P0)
{
  int Save_TypeTime;
  double Save_DTime;
  struct Value Value;

  if(!List_Nbr(Current.DofData->Solutions)) {
    Message::Error("Not enough initial solutions for TimeLoopTheta");
    return;
  }

  Message::Info("TimeLoopTheta ...");

  Save_TypeTime = Current.TypeTime;
  Save_DTime = Current.DTime;
  OpState.NextThetaFixed = 0; /* (experimental) */

  Current.TypeTime = TIME_THETA;
  if(Flag_RESTART) {
    if(Current.Time < Operation_P->Case.TimeLoopTheta.TimeMax * 0.999999)
      Flag_RESTART = 0;
  }
  else
    Current.Time = Operation_P->Case.TimeLoopTheta.Time0;

  Get_ValueOfExpressionByIndex(Operation_P->Case.TimeLoopTheta.ThetaIndex,
                               NULL, 0., 0., 0., &Value);
  Current.Theta = Value.Val[0];
  Get_ValueOfExpressionByIndex(Operation_P->Case.TimeLoopTheta.DTimeIndex,
                               NULL, 0., 0., 0., &Value);
  Current.DTime = Value.Val[0];

  while(Current.Time < Operation_P->Case.TimeLoopTheta.TimeMax * 0.999999) {
    if(Message::GetOnelabAction() == "stop" || Message::GetErrorCount())
      break;

    if(!OpState.NextThetaFixed) { // (experimental)
      Get_ValueOfExpressionByIndex(
        Operation_P->Case.TimeLoopTheta.ThetaIndex, NULL, 0., 0., 0.,
        &Value);
      Current.Theta = Value.Val[0];
    }

    Expression *DTimeExpr = (struct Expression *)List_Pointer(
      Problem_S.Expression, Operation_P->Case.TimeLoopTheta.DTimeIndex);
    // don't reevaluate if constant (it could have been changed via SetDTime
    // in a previous operation)
    if(!Is_ExpressionConstant(DTimeExpr) &&
       OpState.NextThetaFixed != 2) { // (experimental)
      Get_ValueOfExpression(DTimeExpr, NULL, 0., 0., 0., &Value);
      Current.DTime = Value.Val[0];
    }
    OpState.NextThetaFixed = 0;

    Current.Time += Current.DTime;
    Current.TimeStep += 1.;
    Current.SolveJacAdaptFailed = 0;

    Message::Info(3, "Theta Time = %.8g s (TimeStep %d, DTime %g)",
                  Current.Time, (int)Current.TimeStep, Current.DTime);

    if(Message::GetProgressMeterStep() > 0 &&
       Message::GetProgressMeterStep() < 100)
      Message::AddOnelabNumberChoice(Message::GetOnelabClientName() +
                                       "/Time",
                                     std::vector<double>(1, Current.Time));

    // Save_Time = Current.Time ; // removed: prevents using SetTime in the
    // operation
    Treatment_Operation(Resolution_P,
                        Operation_P->Case.TimeLoopTheta.Operation,
                        DofData_P0, GeoData_P0, NULL, NULL);
    // Current.Time = Save_Time ; // removed: prevents using SetTime in the
    // operation

    if(OpState.Break) {
      OpState.Break = 0;
      break;
    }
  }

  Current.TypeTime = Save_TypeTime;
  Current.DTime = Save_DTime;
}

/*  -->  T i m e L o o p N e w m a r k          */
/*  ------------------------------------------  */
void Operation_TimeLoopNewmark(struct Resolution *Resolution_P,
                               struct Operation *Operation_P,
                               struct DofData *DofData_P0,
                               struct GeoData *GeoData_P0,
                               struct Resolution *Resolution2_P,
                               struct DofData *DofData2_P0)
{
  int Save_TypeTime;
  double Save_DTime;
  struct Value Value;

  if(List_Nbr(Current.DofData->Solutions) < 2) {
    Message::Error("Not enough initial solutions for TimeLoopNewmark");
    return;
  }

  Message::Info("TimeLoopNewmark ...");

  Save_TypeTime = Current.TypeTime;
  Save_DTime = Current.DTime;

  Current.Beta = Operation_P->Case.TimeLoopNewmark.Beta;
  Current.Gamma = Operation_P->Case.TimeLoopNewmark.Gamma;
  Current.TypeTime = TIME_NEWMARK;
  if(Flag_RESTART) {
    if(Current.Time < Operation_P->Case.TimeLoopNewmark.TimeMax * 0.999999)
      Flag_RESTART = 0;
  }
  else
    Current.Time = Operation_P->Case.TimeLoopNewmark.Time0;

  while(Current.Time <
        Operation_P->Case.TimeLoopNewmark.TimeMax * 0.999999) {
    if(Message::GetOnelabAction() == "stop" || Message::GetErrorCount())
      break;

    Get_ValueOfExpressionByIndex(
      Operation_P->Case.TimeLoopNewmark.DTimeIndex, NULL, 0., 0., 0.,
      &Value);
    Current.DTime = Value.Val[0];
    Current.Time += Current.DTime;
    Current.TimeStep += 1.;
    Current.SolveJacAdaptFailed = 0;

    Message::Info(3, "Newmark Time = %.8g s (TimeStep %d)", Current.Time,
                  (int)Current.TimeStep);
    if(Message::GetProgressMeterStep() > 0 &&
       Message::GetProgressMeterStep() < 100)
      Message::AddOnelabNumberChoice(Message::GetOnelabClientName() +
                                       "/Time",
                                     std::vector<double>(1, Current.Time));

    Treatment_Operation(Resolution_P,
                        Operation_P->Case.TimeLoopNewmark.Operation,
                        DofData_P0, GeoData_P0, NULL, NULL);

    if(OpState.Break) {
      OpState.Break = 0;
      break;
    }
  }

  Current.TypeTime = Save_TypeTime;
  Current.DTime = Save_DTime;
}

/*  -->  I t e r a t i v e L o o p              */
/*  ------------------------------------------  */
void Operation_IterativeLoop(struct Resolution *Resolution_P,
                             struct Operation *Operation_P,
                             struct DofData *DofData_P0,
                             struct GeoData *GeoData_P0,
                             struct Resolution *Resolution2_P,
                             struct DofData *DofData2_P0)
{
  int Num_Iteration;
  double Save_Iteration;
  struct Value Value;

  Message::Info("IterativeLoop ...");

  Save_Iteration = Current.Iteration;
  // (the flag of this loop is only seen by its own operations)
  const int Save_IterativeLoopFlag = OpState.IterativeLoopFlag;

  for(Num_Iteration = 1;
      Num_Iteration <= Operation_P->Case.IterativeLoop.NbrMaxIteration;
      Num_Iteration++) {
    if(Message::GetOnelabAction() == "stop" || Message::GetErrorCount())
      break;

    Current.Iteration = (double)Num_Iteration;
    Current.RelativeDifference = 0.;

    Get_ValueOfExpressionByIndex(
      Operation_P->Case.IterativeLoop.RelaxationFactorIndex, NULL, 0., 0.,
      0., &Value);
    if(Current.RelaxationFactor != Value.Val[0] || Num_Iteration == 1) {
      Current.RelaxationFactor = Value.Val[0];
      Message::Info("Nonlinear Iteration Relaxation %g",
                    Current.RelaxationFactor);
    }

    OpState.IterativeLoopFlag =
      Operation_P->Case.IterativeLoop.Flag; /* (experimental) */

    // NB: SolveJac OR SolveJacAdapt are called here
    //  Resolution2_P and DofData2_P0 added as arguments for allowing
    //  TransferSolution of a nonlinear resolution
    Treatment_Operation(Resolution_P,
                        Operation_P->Case.IterativeLoop.Operation,
                        DofData_P0, GeoData_P0, Resolution2_P, DofData2_P0);

    if(Current.RelaxFac == 0) {
      // SolveJacAdapt has not been called
      // ==> Copy the default RelaxationFactor in RelaxFac
      Current.RelaxFac = Current.RelaxationFactor;
    }

    // NB: Current.RelativeDifference is what is used for classical
    // IterativeLoop stop criterion NB: In SolveJac:
    // (Current.RelativeDifference+=Current.Residual) NB: In SolveJacAdapt:
    // (Current.RelativeDifference=Current.Residual)
    if((Current.RelativeDifference <=
        Operation_P->Case.IterativeLoop.Criterion) ||
       (Current.RelativeDifference !=
        Current.RelativeDifference)) // NaN or Inf
      break;

    if(OpState.Break) {
      OpState.Break = 0;
      break;
    }

    Current.RelativeDifferenceOld =
      Current.RelativeDifference;
  }

  if((Num_Iteration > Operation_P->Case.IterativeLoop.NbrMaxIteration) ||
     (Current.RelativeDifference !=
      Current.RelativeDifference)) // NaN or Inf
  {
    // Num_Iteration = Operation_P->Case.IterativeLoop.NbrMaxIteration ;
    OpState.IterativeLoopConverged = 0;
    // Message::Info(3, "IterativeLoop did NOT converge (%d iterations,
    // residual %g)",
    Message::Warning(
      "IterativeLoop did NOT converge (%d iterations, residual %g)",
      Num_Iteration, Current.RelativeDifference);
    // Either it has reached the max num of iterations or a NaN at a given
    // iteration
    Num_Iteration = Operation_P->Case.IterativeLoop.NbrMaxIteration;
  }
  else {
    Message::Info(3,
                  "IterativeLoop converged (%d iteration%s, residual %g)",
                  Num_Iteration, Num_Iteration > 1 ? "s" : "",
                  Current.RelativeDifference);
  }
  OpState.IterativeLoopFlag = Save_IterativeLoopFlag;
  Current.Iteration = Save_Iteration;
}

/*  -->  T e s t                                */
/*  ------------------------------------------  */
void Operation_Test(struct Resolution *Resolution_P,
                    struct Operation *Operation_P,
                    struct DofData *DofData_P0,
                    struct GeoData *GeoData_P0,
                    struct Resolution *Resolution2_P,
                    struct DofData *DofData2_P0)
{
  struct Value Value;

  Message::Info("Test");
  Get_ValueOfExpressionByIndex(Operation_P->Case.Test.ExpressionIndex, NULL,
                               0., 0., 0., &Value);
  if(Value.Val[0]) {
    Treatment_Operation(Resolution_P, Operation_P->Case.Test.Operation_True,
                        DofData_P0, GeoData_P0, NULL, NULL);
  }
  else {
    if(Operation_P->Case.Test.Operation_False)
      Treatment_Operation(Resolution_P,
                          Operation_P->Case.Test.Operation_False,
                          DofData_P0, GeoData_P0, NULL, NULL);
  }
}

/*  -->  W h i l e                              */
/*  ------------------------------------------  */
void Operation_While(struct Resolution *Resolution_P,
                     struct Operation *Operation_P,
                     struct DofData *DofData_P0,
                     struct GeoData *GeoData_P0,
                     struct Resolution *Resolution2_P,
                     struct DofData *DofData2_P0)
{
  struct Value Value;

  Message::Info("While...");
  while(1) {
    if(Message::GetOnelabAction() == "stop" || Message::GetErrorCount())
      break;

    Get_ValueOfExpressionByIndex(Operation_P->Case.While.ExpressionIndex,
                                 NULL, 0., 0., 0., &Value);
    if(!Value.Val[0]) break;
    Treatment_Operation(Resolution_P, Operation_P->Case.While.Operation,
                        DofData_P0, GeoData_P0, NULL, NULL);
    if(OpState.Break) {
      OpState.Break = 0;
      break;
    }
  }
}

/*  -->  S e t E x t r a p o l a t i o n O r d e r */
/*  ---------------------------------------------  */
void Operation_SetExtrapolationOrder(struct Resolution *Resolution_P,
                                     struct Operation *Operation_P,
                                     struct DofData *DofData_P0,
                                     struct GeoData *GeoData_P0,
                                     struct Resolution *Resolution2_P,
                                     struct DofData *DofData2_P0)
{
  Message::Info("SetExtrapolationOrder [%d]...",
                Operation_P->Case.SetExtrapolationOrder.order);
  OpState.ExtrapolationOrder = Operation_P->Case.SetExtrapolationOrder.order;
  if(OpState.ExtrapolationOrder < 0) OpState.ExtrapolationOrder = 0;
}

/*  -->  T i m e L o o p R u n g e K u t t a  */
/*  ----------------------------------------- */
void Operation_TimeLoopRungeKutta(struct Resolution *Resolution_P,
                                  struct Operation *Operation_P,
                                  struct DofData *DofData_P0,
                                  struct GeoData *GeoData_P0,
                                  struct Resolution *Resolution2_P,
                                  struct DofData *DofData2_P0)
{
  int Flag_Jac = 0;
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;
  struct Value Value;

  Init_OperationOnSystem("TimeLoopRungeKutta", Resolution_P, Operation_P,
                         DofData_P0, GeoData_P0, &DefineSystem_P,
                         &DofData_P, Resolution2_P);
  int numStepRK = List_Nbr(Operation_P->Case.TimeLoopRungeKutta.ButcherC);
  if(numStepRK != List_Nbr(Operation_P->Case.TimeLoopRungeKutta.ButcherB) ||
     numStepRK * numStepRK !=
       List_Nbr(Operation_P->Case.TimeLoopRungeKutta.ButcherA)) {
    Message::Error("Incompatible sizes of Butcher Tableaux");
    return;
  }
  Current.Time = Operation_P->Case.TimeLoopRungeKutta.Time0;
  gVector xn, rhs;
  LinAlg_CreateVector(&xn, &DofData_P->Solver, Current.DofData->NbrDof);
  LinAlg_CreateVector(&rhs, &DofData_P->Solver, Current.DofData->NbrDof);
  std::vector<gVector> ki(numStepRK);
  for(int i = 0; i < numStepRK; i++)
    LinAlg_CreateVector(&ki[i], &DofData_P->Solver,
                        Current.DofData->NbrDof);

  while(Current.Time <
        Operation_P->Case.TimeLoopRungeKutta.TimeMax * 0.9999999) {
    if(Message::GetOnelabAction() == "stop" || Message::GetErrorCount())
      break;

    double tn = Current.Time;
    LinAlg_CopyVector(&DofData_P->CurrentSolution->x, &xn);
    Get_ValueOfExpressionByIndex(
      Operation_P->Case.TimeLoopRungeKutta.DTimeIndex, NULL, 0., 0., 0.,
      &Value);
    Current.DTime = Value.Val[0];
    Current.TimeStep += 1.;
    for(int i = 0; i < numStepRK; i++) {
      double ci;
      List_Read(Operation_P->Case.TimeLoopRungeKutta.ButcherC, i, &ci);
      Current.Time = tn + ci * Current.DTime;
      LinAlg_CopyVector(&xn, &DofData_P->CurrentSolution->x);
      // FIXME: warning, this assumes an explicit RK scheme!
      for(int j = 0; j < i; j++) {
        double aij;
        List_Read(Operation_P->Case.TimeLoopRungeKutta.ButcherA,
                  i * numStepRK + j, &aij);
        LinAlg_AddVectorProdVectorDouble(&DofData_P->CurrentSolution->x,
                                         &ki[j], aij,
                                         &DofData_P->CurrentSolution->x);
      }
      Current.TypeAssembly = ASSEMBLY_SEPARATE;
      Init_SystemData(DofData_P, Flag_Jac);
      Generate_System(DefineSystem_P, DofData_P, DofData_P0, Flag_Jac, 1);
      LinAlg_ProdMatrixVector(&DofData_P->M1,
                              &DofData_P->CurrentSolution->x, &rhs);
      LinAlg_ProdVectorDouble(&rhs, -1., &rhs);
      LinAlg_AddVectorProdVectorDouble(&rhs, &DofData_P->b, 1., &rhs);
      LinAlg_ProdVectorDouble(&rhs, Current.DTime, &rhs);
      LinAlg_Solve(&DofData_P->M2, &rhs, &DofData_P->Solver, &ki[i]);
    }
    // restore previous time step
    LinAlg_CopyVector(
      &xn, &((struct Solution *)List_Pointer(
               DofData_P->Solutions, List_Nbr(DofData_P->Solutions) - 2))
              ->x);
    LinAlg_CopyVector(&xn, &DofData_P->CurrentSolution->x);
    for(int i = 0; i < numStepRK; i++) {
      double bi;
      List_Read(Operation_P->Case.TimeLoopRungeKutta.ButcherB, i, &bi);
      LinAlg_AddVectorProdVectorDouble(&DofData_P->CurrentSolution->x,
                                       &ki[i], bi,
                                       &DofData_P->CurrentSolution->x);
    }

    Current.Time = tn + Current.DTime;

    if(OpState.Break) {
      OpState.Break = 0;
      break;
    }
  }
}

void Operation_Sleep(struct Resolution *Resolution_P,
                     struct Operation *Operation_P,
                     struct DofData *DofData_P0,
                     struct GeoData *GeoData_P0,
                     struct Resolution *Resolution2_P,
                     struct DofData *DofData2_P0)
{
  struct Value Value;

  Get_ValueOfExpressionByIndex(Operation_P->Case.Sleep.ExpressionIndex,
                               NULL, 0., 0., 0., &Value);
  Message::Info("Sleeping for %g seconds", Value.Val[0]);
  SleepSeconds(Value.Val[0]);
}
