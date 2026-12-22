/* A linear solve that fails or does not converge is not an error: it gives a
   warning and a negative $KSPConvergedReason, and the resolution goes on (so
   that nonlinear and adaptive loops can try again). To stop the run instead,
   use -ksp_error_if_not_converged or test $KSPConvergedReason (see Solve in
   the manual).

   gmsh solver_failure.geo -1
   getdp solver_failure.pro -solve Check

   -v'' = 1 on [0, 1] with v(0) = 0: in the system A the stiffness term of the
   right half is left out, so that its matrix is singular (the direct solver
   fails); the system B is complete, v(1) = 0.5, and it is then solved again
   with an iterative solver limited to 1 iteration (it does not converge).

   With the resolution Fallback, the system B is solved by this iterative
   solver and the option -getdp_fallback_direct: v(1) = 0.5, as the system is
   solved again with a direct solver. */

Group {
  Left = Region[1];
  Part1 = Region[2];
  Part2 = Region[3];
  Domain = Region[{Part1, Part2}];
}

Constraint { { Name Zero; Case { { Region Left; Value 0; } } } }

FunctionSpace {
  { Name H1; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef vn; Function BF_Node;
        Support Domain; Entity NodesOf[All]; }
    }
    Constraint { { NameOfCoef vn; EntityType NodesOf; NameOfConstraint Zero; } }
  }
}

Jacobian { { Name J; Case { { Region All; Jacobian Lin; } } } }

Integration {
  { Name I; Case { { Type Gauss;
        Case { { GeoElement Line; NumberOfPoints 2; } } } } }
}

Formulation {
  { Name Singular; Type FemEquation;
    Quantity { { Name v; Type Local; NameOfSpace H1; } }
    Equation {
      Integral { [ Dof{d v}, {d v} ]; In Part1; Jacobian J; Integration I; }
      Integral { [ -1, {v} ]; In Domain; Jacobian J; Integration I; }
    }
  }
  { Name Complete; Type FemEquation;
    Quantity { { Name v; Type Local; NameOfSpace H1; } }
    Equation {
      Integral { [ Dof{d v}, {d v} ]; In Domain; Jacobian J; Integration I; }
      Integral { [ -1, {v} ]; In Domain; Jacobian J; Integration I; }
    }
  }
}

Resolution {
  { Name Check;
    System {
      { Name A; NameOfFormulation Singular; }
      { Name B; NameOfFormulation Complete; }
    }
    Operation {
      Generate[A]; Solve[A];
      Evaluate[$failed = $KSPConvergedReason];
      Generate[B]; Solve[B]; SaveSolution[B];
      Evaluate[$solved = $KSPConvergedReason];
      PostOperation[V];
      SetSolverOptions["-ksp_type gmres -pc_type none -ksp_max_it 1"];
      Solve[B];
      Evaluate[$notConverged = $KSPConvergedReason];
      Print[{$failed, $solved, $notConverged},
        Format "KSPConvergedReason: %g %g %g"];
      Test[$failed >= 0 || $solved < 0 || $notConverged >= 0] {
        Error["Wrong $KSPConvergedReason"];
      }
      Test[Abs[$v - 0.5] > 1e-12] { Error["v(1) is not 0.5"]; }
    }
  }
  { Name Fallback;
    System { { Name B; NameOfFormulation Complete; } }
    Operation {
      SetSolverOptions["-ksp_type gmres -pc_type none -ksp_max_it 1 -getdp_fallback_direct"];
      Generate[B]; Solve[B]; SaveSolution[B];
      PostOperation[V];
      Test[$KSPConvergedReason < 0 || Abs[$v - 0.5] > 1e-12] {
        Error["Wrong solution of the direct solver"]; }
    }
  }
}

PostProcessing {
  { Name V; NameOfFormulation Complete; NameOfSystem B;
    Quantity { { Name v; Value { Term { [ {v} ]; In Domain; Jacobian J; } } } }
  }
}

PostOperation {
  { Name V; NameOfPostProcessing V;
    Operation {
      Print[ v, OnPoint {1, 0, 0}, Format Table, File "v.txt",
        StoreInVariable $v ];
    }
  }
}
