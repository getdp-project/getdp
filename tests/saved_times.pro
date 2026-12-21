/* The times of the solutions that are saved and printed, on the mesh of
   time_schemes.geo:

   getdp saved_times.pro -msh time_schemes.msh -solve RungeKutta
   getdp saved_times.pro -msh time_schemes.msh -solve Split -split -bin
   getdp saved_times.pro -msh time_schemes.msh -pos Saved
   getdp saved_times.pro -msh time_schemes.msh -solve Steps -pos Resampled

   RungeKutta: u' = 1 with u(0) = 0, i.e. u = t, with TimeLoopRungeKutta and
   the methods of Euler (c = 0) and of Ralston (c = 0, 2/3), whose last stage is
   not at the end of the time step: the solutions had the time of this stage.

   Split: with -split, SaveSolution writes each time step in a file of its
   own, and SaveSolutions all of them in the .res file, which had no header
   after SaveSolution and could not be read with -bin; Saved reads this file.

   Resampled: ResampleTime from 0 to 0.3 every 0.1, of u at the times 0, 0.05,
   ..., 0.3, gives 4 times (the last one, 0.3, was lost: 0.3 / 0.1 < 3).

   RungeKutta stops with an error if u is not the time of the last solution, or
   if this time is wrong; the times and the values of all the solutions are in
   the text files. */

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

Macro CheckLastTime
  Test[Fabs[#1] > 1e-9 || Fabs[#2 - 0.5] > 1e-9] {
    Print[{#1, #2}, Format "u - t = %g at t = %g (last time 0.5)"];
    Error["Wrong time of a solution"];
  }
Return

Resolution {
  { Name RungeKutta;
    System {
      { Name A; NameOfFormulation F; }
      { Name B; NameOfFormulation F; }
    }
    Operation {
      InitSolution[A]; SaveSolution[A];
      TimeLoopRungeKutta[A, 0, 0.5, 0.1, {0}, {1}, {0}];
      PostOperation[Euler];
      Call CheckLastTime;
      SetTime[0]; SetTimeStep[0];
      InitSolution[B];
      TimeLoopRungeKutta[B, 0, 0.5, 0.1, {0, 0, 2/3, 0}, {1/4, 3/4}, {0, 2/3}];
      PostOperation[Ralston];
      Call CheckLastTime;
    }
  }
  { Name Split;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      InitSolution[A]; SaveSolution[A];
      TimeLoopTheta[0, 0.1, 0.05, 1] {
        Generate[A]; Solve[A]; SaveSolution[A];
      }
      SaveSolutions[A];
    }
  }
  { Name Steps;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      InitSolution[A]; SaveSolution[A];
      TimeLoopTheta[0, 0.3, 0.05, 1] {
        Generate[A]; Solve[A]; SaveSolution[A];
      }
    }
  }
}

PostProcessing {
  { Name PA; NameOfFormulation F; NameOfSystem A;
    Quantity {
      { Name u; Value { Term { [ {u} ]; In Omega; Jacobian Vol; } } }
      { Name e; Value { Term { [ {u} - $Time ]; In Omega; Jacobian Vol; } } }
      { Name t; Value { Term { [ $Time ]; In Omega; Jacobian Vol; } } }
    }
  }
  { Name PB; NameOfFormulation F; NameOfSystem B;
    Quantity {
      { Name u; Value { Term { [ {u} ]; In Omega; Jacobian Vol; } } }
      { Name e; Value { Term { [ {u} - $Time ]; In Omega; Jacobian Vol; } } }
      { Name t; Value { Term { [ $Time ]; In Omega; Jacobian Vol; } } }
    }
  }
}

PostOperation {
  { Name Euler; NameOfPostProcessing PA;
    Operation {
      Print[ u, OnPoint {0.1, 0, 0}, Format TimeTable, File "euler.txt" ];
      Print[ e, OnPoint {0.1, 0, 0}, Format Table, File "", LastTimeStepOnly,
        StoreInRegister 1 ];
      Print[ t, OnPoint {0.1, 0, 0}, Format Table, File "", LastTimeStepOnly,
        StoreInRegister 2 ];
    }
  }
  { Name Ralston; NameOfPostProcessing PB;
    Operation {
      Print[ u, OnPoint {0.1, 0, 0}, Format TimeTable, File "ralston.txt" ];
      Print[ e, OnPoint {0.1, 0, 0}, Format Table, File "", LastTimeStepOnly,
        StoreInRegister 1 ];
      Print[ t, OnPoint {0.1, 0, 0}, Format Table, File "", LastTimeStepOnly,
        StoreInRegister 2 ];
    }
  }
  { Name Saved; NameOfPostProcessing PA;
    Operation {
      Print[ u, OnPoint {0.1, 0, 0}, Format TimeTable, File "saved.txt" ];
    }
  }
  { Name Resampled; NameOfPostProcessing PA; ResampleTime[0, 0.3, 0.1];
    Operation {
      Print[ u, OnPoint {0.1, 0, 0}, Format TimeTable, File "resampled.txt" ];
    }
  }
}
