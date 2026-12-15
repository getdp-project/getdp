// A post-processing without NameOfSystem, of a formulation whose function space
// is shared by two systems: it takes the system generated last, even if that
// system solves another formulation (as the sweeping preconditioner of the
// GetDDM models does: the outgoing data computed by a system of the
// preconditioner are printed with the post-processing of the formulation of
// the system of the iteration operator, which shares its function spaces).
// u = 1 in the system A of the formulation F1, u = 2 in the system B of F2.

Group { Omega = Region[1]; }

Jacobian { { Name J; Case { { Region All; Jacobian Lin; } } } }

Integration {
  { Name I; Case { { Type Gauss;
        Case { { GeoElement Line; NumberOfPoints 3; } } } } }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction { { Name sn; NameOfCoef un; Function BF_Node; Support Omega;
        Entity NodesOf[All]; } }
  }
}

Formulation {
  For f In {1:2}
    { Name F~{f}; Type FemEquation;
      Quantity { { Name u; Type Local; NameOfSpace H; } }
      Equation {
        Integral { [ Dof{u}, {u} ]; In Omega; Jacobian J; Integration I; }
        Integral { [ -f, {u} ]; In Omega; Jacobian J; Integration I; }
      }
    }
  EndFor
}

Macro Check
  PostOperation[U];
  Test[Abs[$u - $expected] > 1e-10]{
    Error["The post-processing did not take the system generated last"]; }
Return

Resolution {
  { Name Shared;
    System {
      { Name A; NameOfFormulation F_1; }
      { Name B; NameOfFormulation F_2; }
    }
    Operation {
      Generate[A]; Solve[A];
      Generate[B]; Solve[B];
      Evaluate[$expected = 2]; Call Check;
      Generate[A]; Solve[A];
      Evaluate[$expected = 1]; Call Check;
      GenerateRHS[B]; SolveAgain[B];
      Evaluate[$expected = 2]; Call Check;
    }
  }
}

PostProcessing {
  { Name U; NameOfFormulation F_1;
    Quantity { { Name u; Value { Term { [ {u} ]; In Omega; Jacobian J; } } } } }
}

PostOperation {
  { Name U; NameOfPostProcessing U;
    Operation {
      Print[ u, OnPoint{0.5, 0, 0}, Format Table, File >> "u.txt",
        StoreInVariable $u ];
    }
  }
}
