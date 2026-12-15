/* Solutions added and removed between two solves (#226), on the mesh of
   create_solution.geo:

   getdp create_solution.pro -msh create_solution.msh -solve Check
     -setnumber Variant 0|1|2|3

   v'' = 0 on [0, 1], with v(0) = 0 and v(1) = 0.5, is solved, the list of the
   solutions of the system is changed, and the problem is solved again: with a
   new solution of the current time step (Variant 0: CreateSolution, 1:
   CreateSolution twice: the last one is taken), after the removal of the only
   solution (2: RemoveLastSolution), and in a time loop (3: RemoveLastSolution
   and CreateSolution; a new solution of the time step without the removal
   would stop with an error, as the time scheme would take the other one for
   that of the previous time step). The solution is checked at x = 0.5. */

DefineConstant[ Variant = 0 ];

Group { Omega = Region[1]; Left = Region[2]; Right = Region[3]; }

Constraint {
  { Name D; Case { { Region Left; Value 0; } { Region Right; Value 0.5; } } }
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
  { Name I; Case { { Type Gauss; Case { { GeoElement Line; NumberOfPoints 2; } } } } }
}

Formulation {
  { Name L; Type FemEquation;
    Quantity { { Name v; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{d v}, {d v} ]; In Omega; Jacobian J; Integration I; }
      // (a time derivative, for the time loop)
      Integral { DtDof[ 1e-3 * Dof{v}, {v} ]; In Omega; Jacobian J;
        Integration I; }
    }
  }
}

PostProcessing {
  { Name L; NameOfFormulation L;
    Quantity { { Name v; Value { Local { [ {v} ]; In Omega; Jacobian J; } } } }
  }
}

PostOperation {
  { Name V; NameOfPostProcessing L;
    Operation {
      Print[ v, OnPoint {0.5, 0, 0}, Format Table, File "v.txt",
        LastTimeStepOnly, StoreInVariable $value ];
    }
  }
}

Resolution {
  { Name Check;
    System { { Name A; NameOfFormulation L; } }
    Operation {
      If(Variant < 3)
        Generate[A]; Solve[A];
        If(Variant == 0)
          CreateSolution[A];
        ElseIf(Variant == 1)
          CreateSolution[A]; CreateSolution[A];
        Else
          RemoveLastSolution[A];
        EndIf
        Generate[A]; Solve[A]; SaveSolution[A];
      Else
        InitSolution[A];
        TimeLoopTheta[0, 0.3, 0.1, 1] {
          Generate[A]; Solve[A];
          RemoveLastSolution[A]; CreateSolution[A];
          Generate[A]; Solve[A]; SaveSolution[A];
        }
      EndIf
      PostOperation[V];
      Test[Fabs[$value - 0.25] > 1e-3] {
        Error["v(0.5) is not 0.25 (see v.txt)"]; }
    }
  }
}
