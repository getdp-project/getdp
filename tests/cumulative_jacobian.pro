// A nonlinear problem, -(k(u) u')' = 10 with k(u) = 1 + u^2 and u = 0 at both
// ends, solved by Newton's method with the system generated at once
// (GenerateJac) and region by region (GenerateJacGroup, then
// GenerateJacGroupCumulative): both must take the same iterations to the same
// solution (the cumulative generation counted the matrix of the first region
// twice in the Jacobian, which made Newton's method linear)

Group {
  Omega_1 = Region[1]; Omega_2 = Region[2];
  Omega = Region[{Omega_1, Omega_2}];
  Ends = Region[3];
}

Function { k[] = 1 + SquNorm[$1]; dkdu[] = 2 * $1; }

Constraint {
  { Name Dir; Case { { Region Ends; Value 0; } } }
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
    Constraint { { NameOfCoef un; EntityType NodesOf; NameOfConstraint Dir; } }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ k[{u}] * Dof{d u}, {d u} ]; In Omega; Jacobian J;
        Integration I; }
      Integral { JacNL [ dkdu[{u}] * {d u} * Dof{u}, {d u} ]; In Omega;
        Jacobian J; Integration I; }
      Integral { [ -10, {u} ]; In Omega; Jacobian J; Integration I; }
    }
  }
}

Resolution {
  { Name Newton;
    System {
      { Name A; NameOfFormulation F; }
      { Name B; NameOfFormulation F; }
    }
    Operation {
      InitSolution[A]; InitSolution[B];
      Evaluate[$n = 0];
      IterativeLoop[30, 1e-12, 1] {
        GenerateJac[A]; SolveJac[A]; Evaluate[$n = $n + 1];
      }
      Evaluate[$nA = $n];
      Evaluate[$n = 0];
      IterativeLoop[30, 1e-12, 1] {
        GenerateJacGroup[B, Omega_1]; GenerateJacGroupCumulative[B, Omega_2];
        SolveJac[B]; Evaluate[$n = $n + 1];
      }
      PostOperation[UA]; PostOperation[UB];
      Print[{$nA, $n}, Format "Iterations: %g at once, %g region by region"];
      Test[$n != $nA || Abs[$uB - $uA] > 1e-10 * Abs[$uA] || $nA > 8]{
        Error["Not the same Newton iterations region by region"]; }
    }
  }
}

PostProcessing {
  { Name UA; NameOfFormulation F; NameOfSystem A;
    Quantity { { Name u; Value { Term { [ {u} ]; In Omega; Jacobian J; } } } } }
  { Name UB; NameOfFormulation F; NameOfSystem B;
    Quantity { { Name u; Value { Term { [ {u} ]; In Omega; Jacobian J; } } } } }
}

PostOperation {
  { Name UA; NameOfPostProcessing UA;
    Operation {
      Print[ u, OnPoint{0.5, 0, 0}, Format Table, File "u.txt",
        StoreInVariable $uA ];
    }
  }
  { Name UB; NameOfPostProcessing UB;
    Operation {
      Print[ u, OnPoint{0.5, 0, 0}, Format Table, File >> "u.txt",
        StoreInVariable $uB ];
    }
  }
}
