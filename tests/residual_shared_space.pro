// The residuals of a nonlinear system computed by the solvers when another
// system of the same formulation (with the same function space) has been
// generated after it (#230): they were computed with the solution of the other
// system, and Newton's method did not converge.
//
// -((1 + v'^2) v')' = 10 x on [0, 1] with v(0) = 0 and v(1) = 1, solved with
// Newton's method in the system A; the system B has the same formulation, is
// generated after A at each iteration, and is never solved:
//
//   AdaptRelax:     SolveJac_AdaptRelax (the residual of each relaxation
//                   factor; it stalled at 1.91),
//   LoopN:          SolveJac in IterativeLoopAdvanced with RecalcResidual (the
//                   residual of the stopping criterion),
//   SNES:           SolveNL (the residual of PETSc SNES).
//
// The residual of A is checked after the loop, with the system generated
// again (Generate[A]; GetResidual[A, $r]).

Group { Omega = Region[1]; Left = Region[2]; Right = Region[3]; }

Function {
  k[] = 1 + SquNorm[$1];
  dk[] = 2 * SquDyadicProduct[$1];
  f[] = 10 * X[];
}

Constraint {
  { Name D; Case { { Region Left; Value 0; } { Region Right; Value 1; } } }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef vn; Function BF_Node; Support Omega;
        Entity NodesOf[All]; }
    }
    Constraint { { NameOfCoef vn; EntityType NodesOf; NameOfConstraint D; } }
  }
}

Jacobian { { Name J; Case { { Region All; Jacobian Vol; } } } }

Integration {
  { Name I; Case { { Type Gauss;
        Case { { GeoElement Line; NumberOfPoints 2; } } } } }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name v; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ k[{d v}] * Dof{d v}, {d v} ];
        In Omega; Jacobian J; Integration I; }
      Integral { JacNL[ dk[{d v}] * Dof{d v}, {d v} ];
        In Omega; Jacobian J; Integration I; }
      Integral { [ -f[], {v} ]; In Omega; Jacobian J; Integration I; }
    }
  }
}

// the residual of A, with the system generated again
Macro Check
  Generate[A];
  GetResidual[A, $r];
  Print[{$r}, Format "residual of A: %.2e"];
  Test[$r > 1e-10] { Error["Newton's method did not converge"]; }
Return

Resolution {
  { Name AdaptRelax;
    System {
      { Name A; NameOfFormulation F; }
      { Name B; NameOfFormulation F; }
    }
    Operation {
      InitSolution[A]; InitSolution[B];
      For i In {1:12}
        GenerateJac[A]; GenerateJac[B];
        SolveJac_AdaptRelax[A, {1, 0.5, 0.25, 0.1}, 1];
      EndFor
      Test[$Residual > 1e-10] {
        Error["Wrong residual of SolveJac_AdaptRelax"]; }
      Call Check;
      PostOperation[AdaptRelax];
    }
  }
  { Name LoopN;
    System {
      { Name A; NameOfFormulation F; }
      { Name B; NameOfFormulation F; }
    }
    Operation {
      InitSolution[A]; InitSolution[B];
      IterativeLoopAdvanced[20, 1,
        System { { A, 1e-10, 1e-12, RecalcResidual MeanL2Norm } }] {
        GenerateJac[A]; GenerateJac[B]; SolveJac[A];
      }
      Test[$NonlinearConverged != 1] {
        Error["IterativeLoopAdvanced did not converge"]; }
      Call Check;
      PostOperation[LoopN];
    }
  }
  { Name SNES;
    System {
      { Name A; NameOfFormulation F; }
      { Name B; NameOfFormulation F; }
    }
    Operation {
      InitSolution[A]; InitSolution[B];
      GenerateJac[A]; GenerateJac[B];
      SolveNL[A];
      Call Check;
      PostOperation[SNES];
    }
  }
}

PostProcessing {
  { Name V; NameOfFormulation F; NameOfSystem A;
    Quantity { { Name v; Value { Term { [ {v} ]; In Omega; Jacobian J; } } } }
  }
}

PostOperation {
  { Name AdaptRelax; NameOfPostProcessing V;
    Operation {
      Print[ v, OnPoint {0.5, 0, 0}, Format Table, File "adapt_relax.txt" ];
    }
  }
  { Name LoopN; NameOfPostProcessing V;
    Operation {
      Print[ v, OnPoint {0.5, 0, 0}, Format Table, File "loop_n.txt" ];
    }
  }
  { Name SNES; NameOfPostProcessing V;
    Operation {
      Print[ v, OnPoint {0.5, 0, 0}, Format Table, File "snes.txt" ];
    }
  }
}
