/* OnSection on a mesh of order 1 or 2 (gmsh parallel.geo -2 -order 2): all
   the elements are cut, or with "Dimension 2" only the surfaces (the line of
   the boundary that the plane crosses gives no segment): the same cut on both
   meshes (the elements of order 2 have other types than those of order 1)

   getdp on_section.pro -msh parallel.msh -solve Poisson -pos Cut */

Group {
  Domain = Region[1];
  Left = Region[2];
  Everything = Region[{1, 2, 3}];
}

Function {
  f[] = 10 * Sin[3 * X[]] * Cos[2 * Y[]];
}

Jacobian {
  { Name Vol; Case { { Region Everything; Jacobian Vol; } } }
}

Integration {
  { Name Int; Case { { Type Gauss; Case {
    { GeoElement Triangle; NumberOfPoints 3; }
    { GeoElement Line; NumberOfPoints 2; }
    { GeoElement Triangle2; NumberOfPoints 6; }
    { GeoElement Line2; NumberOfPoints 3; } } } } }
}

Constraint {
  { Name Dirichlet; Case { { Region Left; Value 0; } } }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node; Support Everything;
        Entity NodesOf[All]; }
    }
    Constraint {
      { NameOfCoef un; EntityType NodesOf; NameOfConstraint Dirichlet; }
    }
  }
}

Formulation {
  { Name Poisson; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{d u}, {d u} ]; In Domain; Jacobian Vol; Integration Int; }
      Integral { [ -f[], {u} ]; In Domain; Jacobian Vol; Integration Int; }
    }
  }
}

Resolution {
  { Name Poisson;
    System { { Name A; NameOfFormulation Poisson; } }
    Operation { Generate[A]; Solve[A]; SaveSolution[A]; }
  }
}

PostProcessing {
  { Name Poisson; NameOfFormulation Poisson;
    Quantity {
      { Name u; Value { Term { [ {u} ]; In Domain; Jacobian Vol; } } }
    }
  }
}

PostOperation {
  { Name Cut; NameOfPostProcessing Poisson;
    Operation {
      Print[ u, OnSection {{0.5, 0, 0} {0.5, 1, 0} {0.5, 0, 1}}, Format Table,
        File "all.txt" ];
      Print[ u, OnSection {{0.5, 0, 0} {0.5, 1, 0} {0.5, 0, 1}}, Dimension 2,
        Format Table, File "surfaces.txt" ];
    }
  }
}
