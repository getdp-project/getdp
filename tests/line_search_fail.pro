// The line search of IterativeLoopAdvanced (LineSearch) when no factor
// decreases the residual: Newton's method on u^2 + 1 = 0, which has no root,
// from u = 0.1 goes to -4.95, whose residual (25.5) none of the factors 1/2 to
// 1/16 of this increment brings below that of 0.1 (1.01); the loop then stops
// at the second iteration, as not converged, with u back at 0.1; it is
// reported as not converged by $NonlinearConverged, like IterativeLoop
// (resolution Classic) and SolveNL (resolution SNES) on the same problem
// (which print nothing: where they stop depends on the rounding errors)

Group { Omega = Region[1]; }

Function { u0 = 0.1; }

Constraint {
  { Name Init; Case { { Region Omega; Type Init; Value u0; } } }
}

Jacobian { { Name J; Case { { Region All; Jacobian Lin; } } } }

Integration {
  { Name I; Case { { Type Gauss;
        Case { { GeoElement Line; NumberOfPoints 3; } } } } }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction { { Name sn; NameOfCoef un; Function BF_Node; Support Omega;
        Entity NodesOf[All]; } }
    Constraint { { NameOfCoef un; EntityType NodesOf; NameOfConstraint Init; } }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ SquNorm[{u}] + 1, {u} ]; In Omega; Jacobian J;
        Integration I; }
      Integral { JacNL [ 2 * {u} * Dof{u}, {u} ]; In Omega; Jacobian J;
        Integration I; }
    }
  }
}

Macro NotConverged
  Test[$NonlinearConverged == 0]{ }{
    Error["The loop is reported as converged"]; }
Return

Resolution {
  { Name Newton;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      InitSolution[A];
      IterativeLoopAdvanced[20, 1,
        System { { A, 1e-10, 1e-12, Residual MeanL2Norm } },
        LineSearch { 1/16 } ] {
        GenerateJac[A]; SolveJac[A];
      }
      SaveSolution[A];
      PostOperation[U];
      // (also an error if u is NaN)
      Test[Abs[$u - 0.1] < 1e-12]{ }{
        Error["The loop did not stop at the initial iterate"]; }
      Call NotConverged;
    }
  }
  { Name Classic;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      InitSolution[A];
      IterativeLoop[20, 1e-10, 1] { GenerateJac[A]; SolveJac[A]; }
      Call NotConverged;
    }
  }
  { Name SNES;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      InitSolution[A];
      SolveNL[A];
      Call NotConverged;
    }
  }
}

PostProcessing {
  { Name U; NameOfFormulation F;
    Quantity { { Name u; Value { Term { [ {u} ]; In Omega; Jacobian J; } } } } }
}

PostOperation {
  { Name U; NameOfPostProcessing U;
    Operation {
      Print[ u, OnPoint{0.5, 0, 0}, Format Table, File "u.txt",
        StoreInVariable $u ];
    }
  }
}
