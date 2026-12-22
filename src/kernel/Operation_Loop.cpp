// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include <cmath>
#include <functional>
#include "GetDPConfig.h"
#include "ProData.h"
#include "ProParser.h"
#include "GeoData.h"
#include "DofData.h"
#include "Cal_Quantity.h"
#include "SolvingAnalyse.h"
#include "SolvingOperations.h"
#include "OS.h"
#include "MallocUtils.h"
#include "Message.h"

// The loops and the tests on the operations, and the operations that set the
// time, the time step and the frequency.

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
    // temporary: a single frequency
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

// The time loops of the theta and the Newmark schemes: from Time0 (or from
// the time of a restart, if it is before TimeMax) to TimeMax, the operations
// are performed at each time step. Start initializes the loop once the time
// is set, and NextStep gives the next time step (Current.DTime).
static void Run_TimeLoop(struct Resolution *Resolution_P, List_T *Operation_L,
                         struct DofData *DofData_P0, struct GeoData *GeoData_P0,
                         struct Resolution *Resolution2_P,
                         struct DofData *DofData2_P0, const char *Name,
                         int TypeTime, double Time0, double TimeMax,
                         const std::function<void()> &Start,
                         const std::function<void()> &NextStep)
{
  Message::Info("TimeLoop%s ...", Name);

  const int Save_TypeTime = Run.TypeTime;
  const double Save_DTime = Current.DTime;

  Run.TypeTime = TypeTime;
  Run.PastStepsEpoch++;
  // (a tolerance relative to the interval, not to the time: e.g. from 1000 to
  // 1000.001)
  const double End = TimeMax - 1.e-6 * fabs(TimeMax - Time0);
  if(Run.Restart) {
    if(Current.Time < End) Run.Restart = false;
  }
  else
    Current.Time = Time0;
  Start();

  while(Current.Time < End) {
    if(Operation_MustStop()) break;

    NextStep();
    Current.Time += Current.DTime;
    Current.TimeStep += 1.;
    Current.SolveJacAdaptFailed = 0;

    Message::Info(3, "%s Time = %.8g s (TimeStep %d, DTime %g)", Name,
                  Current.Time, (int)Current.TimeStep, Current.DTime);
    Operation_ReportProgress("Time", Current.Time);

    // (the operations can change the time, e.g. with SetTime)
    Treatment_Operation(Resolution_P, Operation_L, DofData_P0, GeoData_P0,
                        Resolution2_P, DofData2_P0);

    if(Operation_TakeBreak()) break;
  }

  Run.TypeTime = Save_TypeTime;
  Current.DTime = Save_DTime;
}

void Operation_TimeLoopTheta(struct Resolution *Resolution_P,
                             struct Operation *Operation_P,
                             struct DofData *DofData_P0,
                             struct GeoData *GeoData_P0,
                             struct Resolution *Resolution2_P,
                             struct DofData *DofData2_P0)
{
  if(!List_Nbr(Current.DofData->Solutions)) {
    Message::Error("Not enough initial solutions for TimeLoopTheta");
    return;
  }

  auto &Loop = Operation_P->Case.TimeLoopTheta;
  auto evaluate = [](int Index) {
    struct Value Value;
    Get_ValueOfExpressionByIndex(Index, NULL, 0., 0., 0., &Value);
    return Value.Val[0];
  };

  // (NextThetaFixed is set by IterativeTimeReduction, experimental)
  auto start = [&]() {
    Run.NextThetaFixed = 0;
    Current.Theta = evaluate(Loop.ThetaIndex);
    Current.DTime = evaluate(Loop.DTimeIndex);
  };
  auto nextStep = [&]() {
    if(!Run.NextThetaFixed) Current.Theta = evaluate(Loop.ThetaIndex);
    // a constant time step is not evaluated again: it can have been changed
    // by SetDTime
    Expression *DTimeExpr = (struct Expression *)List_Pointer(
      Problem_S.Expression, Loop.DTimeIndex);
    if(!Is_ExpressionConstant(DTimeExpr) && Run.NextThetaFixed != 2)
      Current.DTime = evaluate(Loop.DTimeIndex);
    Run.NextThetaFixed = 0;
  };

  // (TimeLoopMidpoint is the theta scheme with the terms evaluated at the
  // point of the scheme, see Cal_AssembleTerm.cpp)
  const int Save_Midpoint = Run.Midpoint;
  Run.Midpoint = Loop.Midpoint;
  Run_TimeLoop(Resolution_P, Loop.Operation, DofData_P0, GeoData_P0,
               Resolution2_P, DofData2_P0,
               Loop.Midpoint ? "Midpoint" : "Theta", TIME_THETA, Loop.Time0,
               Loop.TimeMax, start, nextStep);
  Run.Midpoint = Save_Midpoint;
}

// The backward differentiation formula of order Order (1 to 6), with the
// solutions of the past time steps, whose number gives the order at the first
// time steps, and the time steps of these solutions (see Cal_BDFCoefficients):
// the time steps can change (SetDTime, a time step expression), and a time step
// can be computed again (SetTime, SetTimeStep, RemoveLastSolution).
void Operation_TimeLoopBDF(struct Resolution *Resolution_P,
                           struct Operation *Operation_P,
                           struct DofData *DofData_P0,
                           struct GeoData *GeoData_P0,
                           struct Resolution *Resolution2_P,
                           struct DofData *DofData2_P0)
{
  if(!List_Nbr(Current.DofData->Solutions)) {
    Message::Error("Not enough initial solutions for TimeLoopBDF");
    return;
  }

  auto &Loop = Operation_P->Case.TimeLoopBDF;
  auto evaluate = [](int Index) {
    struct Value Value;
    Get_ValueOfExpressionByIndex(Index, NULL, 0., 0., 0., &Value);
    return Value.Val[0];
  };
  auto start = [&]() { Current.DTime = evaluate(Loop.DTimeIndex); };
  auto nextStep = [&]() {
    // (a constant time step is not evaluated again: see TimeLoopTheta)
    Expression *DTimeExpr =
      (struct Expression *)List_Pointer(Problem_S.Expression, Loop.DTimeIndex);
    if(!Is_ExpressionConstant(DTimeExpr))
      Current.DTime = evaluate(Loop.DTimeIndex);
  };

  const int Save_BDF = Run.BDF;
  Run.BDF = Loop.Order;
  Run_TimeLoop(Resolution_P, Loop.Operation, DofData_P0, GeoData_P0,
               Resolution2_P, DofData2_P0, "BDF", TIME_GEAR, Loop.Time0,
               Loop.TimeMax, start, nextStep);
  Run.BDF = Save_BDF;
}

void Operation_TimeLoopNewmark(struct Resolution *Resolution_P,
                               struct Operation *Operation_P,
                               struct DofData *DofData_P0,
                               struct GeoData *GeoData_P0,
                               struct Resolution *Resolution2_P,
                               struct DofData *DofData2_P0)
{
  if(List_Nbr(Current.DofData->Solutions) < 2) {
    Message::Error("Not enough initial solutions for TimeLoopNewmark");
    return;
  }

  auto &Loop = Operation_P->Case.TimeLoopNewmark;

  auto start = [&]() {
    Current.Beta = Loop.Beta;
    Current.Gamma = Loop.Gamma;
  };
  auto nextStep = [&]() {
    struct Value Value;
    Get_ValueOfExpressionByIndex(Loop.DTimeIndex, NULL, 0., 0., 0., &Value);
    Current.DTime = Value.Val[0];
  };

  Run_TimeLoop(Resolution_P, Loop.Operation, DofData_P0, GeoData_P0,
               Resolution2_P, DofData2_P0, "Newmark", TIME_NEWMARK,
               Loop.Time0, Loop.TimeMax, start, nextStep);
}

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
  Current.SolveJacAdaptFailed = 0;
  // (the flag of this loop is only seen by its own operations)
  const int Save_IterativeLoopFlag = Run.IterativeLoopFlag;
  // (its operations are not those of an enclosing IterativeLoopAdvanced: e.g.
  // SolveJac computes the residual of this loop)
  const int Save_IterativeLoopAdvanced = Run.IterativeLoopAdvanced;

  for(Num_Iteration = 1;
      Num_Iteration <= Operation_P->Case.IterativeLoop.NbrMaxIteration;
      Num_Iteration++) {
    if(Operation_MustStop())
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

    Run.IterativeLoopFlag =
      Operation_P->Case.IterativeLoop.Flag; // (experimental)
    Run.IterativeLoopAdvanced = 0;

    // NB: SolveJac OR SolveJacAdapt are called here
    //  Resolution2_P and DofData2_P0 added as arguments for allowing
    //  TransferSolution of a nonlinear resolution
    Treatment_Operation(Resolution_P,
                        Operation_P->Case.IterativeLoop.Operation,
                        DofData_P0, GeoData_P0, Resolution2_P, DofData2_P0);

    if(Current.RelaxFac == 0) {
      // neither SolveJac nor SolveJacAdapt has been called
      // ==> Copy the default RelaxationFactor in RelaxFac
      Current.RelaxFac = Current.RelaxationFactor;
    }

    // NB: Current.RelativeDifference is what is used for classical
    // IterativeLoop stop criterion NB: In SolveJac:
    // (Current.RelativeDifference+=Current.Residual) NB: In SolveJacAdapt:
    // (Current.RelativeDifference=Current.Residual)
    // (a Break is taken by this loop also when the iteration converges, or
    // it would stop the enclosing loop)
    const bool Break = Operation_TakeBreak();
    if((Current.RelativeDifference <=
        Operation_P->Case.IterativeLoop.Criterion) ||
       (Current.RelativeDifference !=
        Current.RelativeDifference)) // NaN or Inf
      break;

    if(Break) break;

    Current.RelativeDifferenceOld =
      Current.RelativeDifference;
  }

  if((Num_Iteration > Operation_P->Case.IterativeLoop.NbrMaxIteration) ||
     (Current.RelativeDifference !=
      Current.RelativeDifference)) // NaN or Inf
  {
    Run.IterativeLoopConverged = 0;
    Current.NonlinearConverged = 0.;
    // Either it has reached the max num of iterations (the loop counter is
    // then one more) or a NaN at a given iteration
    if(Num_Iteration > Operation_P->Case.IterativeLoop.NbrMaxIteration)
      Num_Iteration = Operation_P->Case.IterativeLoop.NbrMaxIteration;
    Message::Warning(
      "IterativeLoop did NOT converge (%d iterations, residual %g)",
      Num_Iteration, Current.RelativeDifference);
  }
  else {
    Current.NonlinearConverged = 1.;
    Message::Info(3,
                  "IterativeLoop converged (%d iteration%s, residual %g)",
                  Num_Iteration, Num_Iteration > 1 ? "s" : "",
                  Current.RelativeDifference);
  }
  Run.IterativeLoopFlag = Save_IterativeLoopFlag;
  Run.IterativeLoopAdvanced = Save_IterativeLoopAdvanced;
  Current.Iteration = Save_Iteration;
}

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
                        DofData_P0, GeoData_P0, Resolution2_P, DofData2_P0);
  }
  else {
    if(Operation_P->Case.Test.Operation_False)
      Treatment_Operation(Resolution_P,
                          Operation_P->Case.Test.Operation_False,
                          DofData_P0, GeoData_P0, Resolution2_P, DofData2_P0);
  }
}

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
    if(Operation_MustStop())
      break;

    Get_ValueOfExpressionByIndex(Operation_P->Case.While.ExpressionIndex,
                                 NULL, 0., 0., 0., &Value);
    if(!Value.Val[0]) break;
    Treatment_Operation(Resolution_P, Operation_P->Case.While.Operation,
                        DofData_P0, GeoData_P0, Resolution2_P, DofData2_P0);
    if(Operation_TakeBreak()) break;
  }
}

void Operation_SetExtrapolationOrder(struct Resolution *Resolution_P,
                                     struct Operation *Operation_P,
                                     struct DofData *DofData_P0,
                                     struct GeoData *GeoData_P0,
                                     struct Resolution *Resolution2_P,
                                     struct DofData *DofData2_P0)
{
  Message::Info("SetExtrapolationOrder [%d]...",
                Operation_P->Case.SetExtrapolationOrder.order);
  Run.ExtrapolationOrder = Operation_P->Case.SetExtrapolationOrder.order;
  if(Run.ExtrapolationOrder < 0) Run.ExtrapolationOrder = 0;
}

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
  const double TimeMax = Operation_P->Case.TimeLoopRungeKutta.TimeMax;
  const double End =
    TimeMax -
    1.e-7 * fabs(TimeMax - Operation_P->Case.TimeLoopRungeKutta.Time0);
  // (as the other time loops, from the time of a restart if it is before
  // TimeMax; SaveSolutions then saves all the solutions, those read at the
  // restart included: the file is written anew, not appended to)
  if(Run.Restart) {
    if(Current.Time < End) {
      Run.Restart = false;
      Run.ResHeaderStep = -1;
    }
  }
  else
    Current.Time = Operation_P->Case.TimeLoopRungeKutta.Time0;

  gVector xn, rhs;
  LinAlg_CreateVector(&xn, DofData_P, Current.DofData->NbrDof);
  LinAlg_CreateVector(&rhs, DofData_P, Current.DofData->NbrDof);
  std::vector<gVector> ki(numStepRK);
  for(int i = 0; i < numStepRK; i++)
    LinAlg_CreateVector(&ki[i], DofData_P, Current.DofData->NbrDof);

  // The Dofs fixed by a constraint with a time function, u_c(t) = v tf(t): the
  // separate assembly is done with tf = 1, the vectors m1s and m2s holding
  // what each time function brings to the right-hand sides m1 and m2 (-K_c v
  // and -M_c v). The scheme solves M x' = m1(t) - K x + m2s tf'(t), which is
  // written M y' = m1(t) - K x with y = x - g tf(t) and M g = m2s, so that
  // the time functions need not be differentiated: the stages are those of y,
  // and x = y + g tf(t) at the time of each stage and at the end of the step
  // (g is computed once per time step, at its first stage).
  const int numTF = List_Nbr(DofData_P->TimeFunctionIndex);
  std::vector<gVector> g(numTF);
  std::vector<bool> hasG(numTF, false);
  for(int l = 1; l < numTF; l++)
    LinAlg_CreateVector(&g[l], DofData_P, Current.DofData->NbrDof);
  auto timeFunctions = [&]() {
    double *all = Get_TimeFunctionValues(DofData_P);
    std::vector<double> tf(numTF);
    for(int l = 0; l < numTF; l++)
      tf[l] = all[*(int *)List_Pointer(DofData_P->TimeFunctionIndex, l)];
    Free(all);
    return tf;
  };

  // all the solutions are kept, for SaveSolutions after the loop
  const bool Save_KeepSolutions = Run.KeepSolutions;
  Run.KeepSolutions = true;

  while(Current.Time < End) {
    if(Operation_MustStop())
      break;

    double tn = Current.Time;
    LinAlg_CopyVector(&DofData_P->CurrentSolution->x, &xn);
    Get_ValueOfExpressionByIndex(
      Operation_P->Case.TimeLoopRungeKutta.DTimeIndex, NULL, 0., 0., 0.,
      &Value);
    Current.DTime = Value.Val[0];
    Current.TimeStep += 1.;
    const std::vector<double> tfn = timeFunctions();
    // adds g (tf(t) - tf(tn)) to the current solution
    auto addFixed = [&](const std::vector<double> &tf) {
      for(int l = 1; l < numTF; l++)
        if(hasG[l] && tf[l] != tfn[l])
          LinAlg_AddVectorProdVectorDouble(&DofData_P->CurrentSolution->x,
                                           &g[l], tf[l] - tfn[l],
                                           &DofData_P->CurrentSolution->x);
    };
    for(int i = 0; i < numStepRK; i++) {
      double ci;
      List_Read(Operation_P->Case.TimeLoopRungeKutta.ButcherC, i, &ci);
      Current.Time = tn + ci * Current.DTime;
      const std::vector<double> tf = timeFunctions();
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
      if(i) addFixed(tf);
      Run.TypeAssembly = ASSEMBLY_SEPARATE;
      Init_SystemData(DofData_P, Flag_Jac);
      Generate_System(DefineSystem_P, DofData_P, DofData_P0, Flag_Jac, 1);
      LinAlg_ProdMatrixVector(&DofData_P->M1,
                              &DofData_P->CurrentSolution->x, &rhs);
      LinAlg_ProdVectorDouble(&rhs, -1., &rhs);
      // (the right-hand side of the terms without time derivative: the
      // sources, with GenerateSeparate, and the fixed Dofs, with the values
      // of their time functions)
      if(DofData_P->Flag_Init[1]) {
        LinAlg_AddVectorProdVectorDouble(&rhs, &DofData_P->m1, 1., &rhs);
        for(int l = 1; l < numTF; l++)
          if(tf[l] != 1.)
            LinAlg_AddVectorProdVectorDouble(
              &rhs, (gVector *)List_Pointer(DofData_P->m1s, l), tf[l] - 1.,
              &rhs);
      }
      LinAlg_ProdVectorDouble(&rhs, Current.DTime, &rhs);
      if(!i && DofData_P->Flag_Init[2]) {
        for(int l = 1; l < numTF; l++) {
          gVector *m2s = (gVector *)List_Pointer(DofData_P->m2s, l);
          double norm;
          LinAlg_VectorNorm2(m2s, &norm);
          hasG[l] = (norm != 0.);
          if(hasG[l])
            LinAlg_Solve(&DofData_P->M2, m2s, &DofData_P->Solver, &g[l]);
        }
      }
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
    addFixed(timeFunctions());
    // (the solution had the time of the last stage, and time functions equal
    // to 1)
    Dof_SetSolutionAttributes(DofData_P, DofData_P->CurrentSolution);
    Free(DofData_P->CurrentSolution->TimeFunctionValues);
    DofData_P->CurrentSolution->TimeFunctionValues =
      Get_TimeFunctionValues(DofData_P);

    if(Operation_TakeBreak()) break;
  }

  Run.KeepSolutions = Save_KeepSolutions;

  LinAlg_DestroyVector(&xn);
  LinAlg_DestroyVector(&rhs);
  for(int i = 0; i < numStepRK; i++) LinAlg_DestroyVector(&ki[i]);
  for(int l = 1; l < numTF; l++) LinAlg_DestroyVector(&g[l]);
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
