// The solutions read with -restart, for a Dirichlet constraint with a time
// function:
//
//   getdp restart_time_function.pro -solve Run
//   getdp restart_time_function.pro -solve Check -restart
//   getdp restart_time_function.pro -solve Continue -restart
//
// dv/dt - v'' = x on [0, 1] with v(0) = 0 and v(1) = t, v = 0 at t = 0: v = x t,
// which the theta scheme and the elements of order 1 give exactly. Run makes 4
// time steps of 0.25 and saves them. Check reads them and prints v at x = 1 (a
// fixed Dof, whose value is that of the time function at the time of the
// solution) and at x = 0.5; Continue reads them and makes the time loop up to
// t = 2, without InitSolution (with theta = 0.5, the time step after the
// restart uses the fixed Dofs of the last solution read). Both crashed: the
// solutions read for a restart had no values of the time functions.

Group { Left = Region[1]; Right = Region[2]; Omega = Region[3]; }

Constraint {
  { Name Dir; Case {
      { Region Left; Value 0; }
      { Region Right; Value 1; TimeFunction $Time; }
    }
  }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef vn; Function BF_Node; Support Omega;
        Entity NodesOf[All]; }
    }
    Constraint { { NameOfCoef vn; EntityType NodesOf; NameOfConstraint Dir; } }
  }
}

Jacobian { { Name J; Case { { Region All; Jacobian Vol; } } } }

Integration {
  { Name I; Case { { Type Gauss;
        Case { { GeoElement Line; NumberOfPoints 2; } } } } }
}

Formulation {
  { Name L; Type FemEquation;
    Quantity { { Name v; Type Local; NameOfSpace H; } }
    Equation {
      Integral { Dt[ Dof{v}, {v} ]; In Omega; Jacobian J; Integration I; }
      Integral { [ Dof{d v}, {d v} ]; In Omega; Jacobian J; Integration I; }
      Integral { [ -X[], {v} ]; In Omega; Jacobian J; Integration I; }
    }
  }
}

Resolution {
  { Name Run;
    System { { Name A; NameOfFormulation L; } }
    Operation {
      InitSolution[A];
      TimeLoopTheta[0, 1, 0.25, 0.5] { Generate[A]; Solve[A]; SaveSolution[A]; }
    }
  }
  { Name Check;
    System { { Name A; NameOfFormulation L; } }
    Operation {
      PostOperation[Values];
      Test[Abs[$v1 - 1] > 1e-10] {
        Error["v(1) at t = 1 is not 1 (see v.txt)"]; }
      Test[Abs[$v2 - 0.25] > 1e-10] {
        Error["v(0.5) at t = 0.5 is not 0.25 (see v.txt)"]; }
    }
  }
  { Name Continue;
    System { { Name A; NameOfFormulation L; } }
    Operation {
      TimeLoopTheta[0, 2, 0.25, 0.5] { Generate[A]; Solve[A]; SaveSolution[A]; }
      PostOperation[Last];
      Test[Abs[$v3 - 1] > 1e-10] {
        Error["v(0.5) at t = 2 is not 1 (see w.txt)"]; }
    }
  }
}

PostProcessing {
  { Name L; NameOfFormulation L;
    Quantity { { Name v; Value { Term { [ {v} ]; In Omega; Jacobian J; } } } }
  }
}

PostOperation {
  { Name Values; NameOfPostProcessing L;
    Operation {
      Print[ v, OnPoint {1, 0, 0}, LastTimeStepOnly, Format TimeTable,
        File "v.txt", StoreInVariable $v1 ];
      Print[ v, OnPoint {0.5, 0, 0}, TimeValue 0.5, Format TimeTable,
        File > "v.txt", StoreInVariable $v2 ];
    }
  }
  { Name Last; NameOfPostProcessing L;
    Operation {
      Print[ v, OnPoint {0.5, 0, 0}, LastTimeStepOnly, Format TimeTable,
        File "w.txt", StoreInVariable $v3 ];
    }
  }
}
