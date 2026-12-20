/* The potential of a dipole, v = x / (x^2 + y^2), outside a circle, in a box
   with a rectangular shell transformation to infinity (VolRectShell), on the
   mesh of rectangular_shell.geo:

   getdp rectangular_shell.pro -msh rectangular_shell.msh -solve R

   The relative L2 error in the box must be of the order of the discretization
   error (0.15% on this mesh): with the transposed matrix of the
   transformation, it was 2% and did not decrease with the mesh. The parts of
   the shell along x and along y have the axes 1 and 2. */

Group {
  Box = Region[1];
  ShellX = Region[2];
  ShellY = Region[3];
  Circle = Region[10];
  Infinity = Region[11];
  Domain = Region[{Box, ShellX, ShellY}];
}

Function {
  v[] = X[] / (X[]^2 + Y[]^2);
}

Constraint {
  { Name V; Case { { Region Circle; Value v[]; } { Region Infinity; Value 0; } } }
}

Jacobian {
  { Name J;
    Case {
      { Region ShellX; Jacobian VolRectShell{1, 2, 1, 0, 0, 0}; }
      { Region ShellY; Jacobian VolRectShell{1, 2, 2, 0, 0, 0}; }
      { Region All; Jacobian Vol; }
    }
  }
}

Integration {
  { Name I; Case { { Type Gauss;
        Case { { GeoElement Triangle; NumberOfPoints 12; } } } } }
}

FunctionSpace {
  { Name V; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef vn; Function BF_Node;
        Support Region[{Domain, Circle, Infinity}]; Entity NodesOf[All]; }
    }
    Constraint { { NameOfCoef vn; EntityType NodesOf; NameOfConstraint V; } }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name v; Type Local; NameOfSpace V; } }
    Equation {
      Integral { [ Dof{d v}, {d v} ]; In Domain; Jacobian J; Integration I; }
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name error; Value { Integral { [ ({v} - v[])^2 ];
            In Box; Jacobian J; Integration I; } } }
      { Name norm; Value { Integral { [ v[]^2 ];
            In Box; Jacobian J; Integration I; } } }
    }
  }
}

PostOperation {
  { Name P; NameOfPostProcessing P;
    Operation {
      Print[ error[Box], OnGlobal, Format Table, StoreInVariable $e,
        File "error.txt" ];
      Print[ norm[Box], OnGlobal, Format Table, StoreInVariable $n,
        File "norm.txt" ];
      Print[ {Sqrt[$e / $n]}, Format "Relative L2 error in the box: %g" ];
    }
  }
}

Resolution {
  { Name R;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A]; PostOperation[P];
      Test[Sqrt[$e / $n] > 3e-3] {
        Error["Wrong solution with the rectangular shell transformation"];
      }
    }
  }
}
