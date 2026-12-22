/* The steps of TimeLoopRungeKutta and TimeLoopAdaptive, and Break in an
   IterativeLoop, on u' = 1 with u(0) = 0, i.e. u = t (which the schemes solve
   exactly), on the mesh of time_schemes.geo:

   getdp time_loop_controls.pro -msh time_schemes.msh -solve RungeKutta
   getdp time_loop_controls.pro -msh time_schemes.msh -pos Saved
   getdp time_loop_controls.pro -msh time_schemes.msh -solve RungeKutta
     -setnumber TEnd 0.5 -name stage1
   getdp time_loop_controls.pro -msh time_schemes.msh -solve RungeKutta
     -restart -res stage1.res
   getdp time_loop_controls.pro -msh time_schemes.msh -pos Saved
     -setnumber Stage 2
   getdp time_loop_controls.pro -msh time_schemes.msh -solve Adaptive
     -setnumber Check 1 (to 4)
   getdp time_loop_controls.pro -msh time_schemes.msh -solve Adaptive
     -setnumber Check 5 -name stage1
   getdp time_loop_controls.pro -msh time_schemes.msh -solve Adaptive
     -setnumber Check 5 -setnumber TEnd 1.02 -restart -name stage1
     -res stage1.res
   getdp time_loop_controls.pro -msh time_schemes.msh -solve BreakLoop

   RungeKutta: 20 steps of the method of Euler from 0 to TEnd = 1, then
   SaveSolutions: the 21 solutions are saved (only the last ones were kept
   in memory) and Saved prints u = t at the 21 times. With -restart from the
   solutions up to t = 0.5 the loop goes on from there (it started again at
   t = 0, from u = 0.5, and ended with u = 1.5 at time step 30), and
   SaveSolutions writes the same 21 solutions.

   Adaptive: the time steps of TimeLoopAdaptive (the error estimate is zero
   but at the first step, where it is dt / 3). The number of time steps, the
   number of breakpoints hit (the end time is one), the last time and the sum
   of the times of the steps are checked and written in a file:
   1: from 0 to 2 with the breakpoints 0.55 and 1.05, an initial time step of
      2/3 and a maximum of 1. The first time step is limited by the first
      breakpoint (it was not: 0.55 was skipped): the times are 0.55, 1.05, 2,
      i.e. 3 steps, 3 breakpoints, sum 3.6.
   2: from 0 to 2 with a minimum, maximum and initial time step of 0.1:
      20 time steps of 0.1 (there were 19, the last one of 0.2), sum 21.
   3: from 0 to 1 with a time step between 0.15 and 0.3: the times are 0.3,
      0.6, 0.8, 1 (the third step was of 0.4, above the maximum, to end
      at 1), sum 2.7.
   4: from 0 to 1 with a tolerance of 1e-7 and a minimum time step of 1e-6:
      the estimate of the first step, dt / 3, cannot meet the tolerance: the
      step is accepted at the minimum time step (the run stopped with "Time
      step too small"), and the time steps then double up to the maximum,
      0.5: 21 time steps.
   5: from 0 to 1 with a maximum time step of 0.5 (0.1, 0.3, 0.7, 1), then
      -restart up to TEnd = 1.02: the first time step of the restart, the
      last one of the first run (0.3), is limited by the end time (the run
      ended at 1.3).

   BreakLoop: a Break in an IterativeLoop at an iteration that also converges
   (the second one, the problem being linear) only stops that loop: the 10
   time steps of the enclosing TimeLoopTheta are done (it stopped after the
   first one).

   Each resolution stops with an error if its result is wrong. */

DefineConstant[ TEnd = 1, Stage = 0, Check = 1 ];

Group {
  Omega = Region[{1, 2}];
}

Constraint {
  { Name Init; Case { { Region Omega; Type Init; Value 0; } } }
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Lin; } } }
}

Integration {
  { Name Int;
    Case { { Type Gauss; Case { { GeoElement Line; NumberOfPoints 2; } } } }
  }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name s; NameOfCoef u; Function BF_Node; Support Omega;
        Entity NodesOf[All]; }
    }
    Constraint {
      { NameOfCoef u; EntityType NodesOf; NameOfConstraint Init; }
    }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { DtDof[ Dof{u}, {u} ]; In Omega; Jacobian Vol; Integration Int; }
      Integral { [ 0 * Dof{u}, {u} ]; In Omega; Jacobian Vol; Integration Int; }
      Integral { [ -1, {u} ]; In Omega; Jacobian Vol; Integration Int; }
    }
  }
}

// the parameters of the checks of Adaptive: end time, initial, minimum and
// maximum time steps, tolerance, and the expected number of time steps and
// of breakpoints hit (-1: not checked) and sum of the times of the steps
If(Check == 1)
  tEnd = 2; dtInit = 2 / 3; dtMin = 1e-6; dtMax = 1; tol = 1;
  nbSteps = 3; nbHits = 3; sumTimes = 3.6;
ElseIf(Check == 2)
  tEnd = 2; dtInit = 0.1; dtMin = 0.1; dtMax = 0.1; tol = 1e10;
  nbSteps = 20; nbHits = 1; sumTimes = 21;
ElseIf(Check == 3)
  tEnd = 1; dtInit = 0.3; dtMin = 0.15; dtMax = 0.3; tol = 1e10;
  nbSteps = 4; nbHits = 1; sumTimes = 2.7;
ElseIf(Check == 4)
  tEnd = 1; dtInit = 0.1; dtMin = 1e-6; dtMax = 0.5; tol = 1e-7;
  nbSteps = 21; nbHits = 1; sumTimes = -1;
Else
  tEnd = TEnd; dtInit = 0.1; dtMin = 1e-6; dtMax = 0.5; tol = 1;
  nbSteps = -1; nbHits = 1; sumTimes = -1;
EndIf

Macro AdaptiveStep
  SaveSolution[A];
  Evaluate[ $steps = $steps + 1, $sum = $sum + $Time ];
  Test[$Breakpoint >= 0] { Evaluate[ $hits = $hits + 1 ]; }
  Test[$DTime > dtMax * (1 + 1e-9)] {
    Print[{$DTime, $Time, dtMax}, Format
      "Time step %g at time %g above the maximum %g"];
    Error["Time step of TimeLoopAdaptive above its maximum"];
  }
Return

Resolution {
  { Name RungeKutta;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      InitSolution[A];
      TimeLoopRungeKutta[A, 0, TEnd, 0.05, {0}, {1}, {0}];
      SaveSolutions[A];
      PostOperation[Last];
      Test[Fabs[#1] > 1e-9 || Fabs[$Time - TEnd] > 1e-9 ||
           $TimeStep != Round[TEnd / 0.05]] {
        Print[{#1, $Time, $TimeStep, TEnd, Round[TEnd / 0.05]}, Format
          "u - t = %g at t = %g, time step %g (expected: 0 at %g, %g)"];
        Error["Wrong end of TimeLoopRungeKutta"];
      }
    }
  }
  { Name Adaptive;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      Evaluate[ $steps = 0, $hits = 0, $sum = 0 ];
      InitSolution[A];
      If(Check == 1)
        TimeLoopAdaptive[0, tEnd, dtInit, dtMin, dtMax, "Trapezoidal",
          {0.55, 1.05}, System { { A, tol, tol, LinfNorm } } ] {
          Generate[A]; Solve[A];
        }{
          Call AdaptiveStep;
        }
      Else
        TimeLoopAdaptive[0, tEnd, dtInit, dtMin, dtMax, "Trapezoidal",
          {}, System { { A, tol, tol, LinfNorm } } ] {
          Generate[A]; Solve[A];
        }{
          Call AdaptiveStep;
        }
      EndIf
      PostOperation[Last];
      Print[{$steps, $hits, $Time, $sum}, Format "%g %g %.10g %.10g",
        File Sprintf("time_loop_controls_%g_%g.txt", Check, tEnd)];
      Test[Fabs[#1] > 1e-9 || Fabs[$Time - tEnd] > 1e-9 || $hits != nbHits ||
           (nbSteps >= 0 && $steps != nbSteps) ||
           (sumTimes >= 0 && Fabs[$sum - sumTimes] > 1e-9)] {
        Print[{#1, $Time, $steps, $hits, $sum, tEnd, nbSteps, nbHits, sumTimes},
          Format "u - t = %g at t = %g, %g steps, %g breakpoints, sum of times %g (expected: 0 at %g, %g, %g, %g)"];
        Error["Wrong time steps of TimeLoopAdaptive"];
      }
    }
  }
  { Name BreakLoop;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      InitSolution[A];
      TimeLoopTheta[0, 1, 0.1, 1] {
        IterativeLoop[10, 1e-8, 1] {
          GenerateJac[A]; SolveJac[A];
          Test[$Iteration == 2] { Break[]; }
        }
      }
      Test[$TimeStep != 10] {
        Print[{$TimeStep, $Time}, Format
          "The time loop ended at time step %g, time %g (expected: 10, 1)"];
        Error["Break in IterativeLoop stopped the time loop"];
      }
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name u; Value { Term { [ {u} ]; In Omega; Jacobian Vol; } } }
      { Name e; Value { Term { [ {u} - $Time ]; In Omega; Jacobian Vol; } } }
    }
  }
}

PostOperation {
  { Name Last; NameOfPostProcessing P;
    Operation {
      Print[ e, OnPoint {0.1, 0, 0}, Format Table, File "", LastTimeStepOnly,
        StoreInRegister 1 ];
    }
  }
  { Name Saved; NameOfPostProcessing P;
    Operation {
      Print[ u, OnPoint {0.1, 0, 0}, Format TimeTable,
        File Sprintf("time_loop_controls_saved_%g.txt", Stage) ];
    }
  }
}
