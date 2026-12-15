/* An Assign constraint whose value depends on the coordinates, on the edges of
   the side y = 0 of the unit square of assign_edges.geo (n = 8): the value
   1 + X[] is evaluated at the midpoint of each edge (it was evaluated where the
   last node constraint left the coordinates). With WithNodes = 1 the nodes of
   the side are also constrained, in an H1 space of the same formulation.

   getdp assign_edges.pro -msh assign_edges.msh -solve Fix -pos Check

   For an edge of length h along x, h {a}.x on the edge is its coefficient,
   which is printed at the midpoints with the value 1 + x there: the two must
   be equal, up to the sign of the orientation of the edge. */

DefineConstant[ WithNodes = 0 ];

Group {
  Domain = Region[1];
  Bottom = Region[2];
}

Function {
  f[] = 1 + X[];
  h = 1/8;
}

Constraint {
  { Name Fixed; Case { { Region Bottom; Value f[]; } } }
}

FunctionSpace {
  { Name H1_v; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef vn; Function BF_Node; Support Domain;
        Entity NodesOf[All]; }
    }
    Constraint {
      { NameOfCoef vn; EntityType NodesOf; NameOfConstraint Fixed; }
    }
  }
  { Name Hcurl_a; Type Form1;
    BasisFunction {
      { Name se; NameOfCoef ae; Function BF_Edge; Support Domain;
        Entity EdgesOf[All]; }
    }
    Constraint {
      { NameOfCoef ae; EntityType EdgesOf; NameOfConstraint Fixed; }
    }
  }
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Vol; } } }
}

Integration {
  { Name Int; Case { { Type Gauss; Case {
    { GeoElement Triangle; NumberOfPoints 3; } } } } }
}

// a mass matrix: the fixed coefficients keep their value (the free ones,
// which the mass matrix couples to them, are not checked)
Formulation {
  { Name Fix; Type FemEquation;
    Quantity {
      If(WithNodes)
        { Name v; Type Local; NameOfSpace H1_v; }
      EndIf
      { Name a; Type Local; NameOfSpace Hcurl_a; }
    }
    Equation {
      If(WithNodes)
        Integral { [ Dof{v}, {v} ]; In Domain; Jacobian Vol; Integration Int; }
      EndIf
      Integral { [ Dof{a}, {a} ]; In Domain; Jacobian Vol; Integration Int; }
    }
  }
}

Resolution {
  { Name Fix;
    System { { Name A; NameOfFormulation Fix; } }
    Operation { Generate[A]; Solve[A]; SaveSolution[A]; }
  }
}

PostProcessing {
  { Name Fix; NameOfFormulation Fix;
    Quantity {
      { Name f; Value { Term { [ f[] ]; In Domain; Jacobian Vol; } } }
      { Name hax; Value { Term { [ h * CompX[{a}] ]; In Domain; Jacobian Vol; } } }
    }
  }
}

PostOperation {
  { Name Check; NameOfPostProcessing Fix;
    Operation {
      Print[ f, OnLine { {1/16, 1e-9, 0} {15/16, 1e-9, 0} } {7},
        Format Table, File "f.txt" ];
      Print[ hax, OnLine { {1/16, 1e-9, 0} {15/16, 1e-9, 0} } {7},
        Format Table, File "hax.txt" ];
    }
  }
}
