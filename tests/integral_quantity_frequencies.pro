/* Integral quantities at several frequencies, on the mesh of
   integral_quantity_table.geo (a conductor in a square of air):

   gmsh integral_quantity_table.geo -2
   getdp integral_quantity_frequencies.pro -msh integral_quantity_table.msh
     -solve Fields -pos Fields

   The same current density at 50 and 150 Hz gives the same field and
   potential at both frequencies, with the tables of the sources or without
   them (-no-integral-cache): the kernels Laplace and BiotSavart are real, and
   the same at all the frequencies (they were only set at the first one: the
   integrals were zero at the others). */

Group {
  Conductor = Region[1];
  Air = Region[2];
  Domain = Region[{Conductor, Air}];
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Vol; } } }
}

Integration {
  { Name Int;
    Case { { Type Gauss; Case { { GeoElement Triangle; NumberOfPoints 3; } } } }
  }
}

FunctionSpace {
  { Name J; Type Vector;
    BasisFunction {
      { Name sz; NameOfCoef jz; Function BF_VolumeZ;
        Support Conductor; Entity VolumesOf[All]; }
    }
  }
}

Formulation {
  { Name J; Type FemEquation;
    Quantity {
      { Name j; Type Local; NameOfSpace J; }
      { Name h; Type Integral; [ {j} /\ BiotSavart[]{2} ]; In Conductor;
        Jacobian Vol; Integration Int; }
      { Name a; Type Integral; [ CompZ[{j}] * Laplace[]{2} ]; In Conductor;
        Jacobian Vol; Integration Int; }
    }
    Equation {
      Integral { [ Dof{j}, {j} ]; In Conductor; Jacobian Vol; Integration Int; }
      Integral { [ -Vector[0, 0, 1], {j} ]; In Conductor; Jacobian Vol;
        Integration Int; }
    }
  }
}

Resolution {
  { Name Fields;
    System {
      { Name A; NameOfFormulation J; Type Complex; Frequency {50, 150}; }
    }
    Operation { Generate[A]; Solve[A]; SaveSolution[A]; }
  }
}

PostProcessing {
  { Name Fields; NameOfFormulation J;
    Quantity {
      { Name h; Value { Term { [ {h} ]; In Domain; Jacobian Vol; } } }
      { Name a; Value { Term { [ {a} ]; In Domain; Jacobian Vol; } } }
    }
  }
}

PostOperation {
  { Name Fields; NameOfPostProcessing Fields;
    Operation {
      Print[ h, OnPoint {0.5, 0.3, 0}, Format Table, File "h.txt" ];
      Print[ a, OnPoint {0.5, 0.3, 0}, Format Table, File "a.txt" ];
    }
  }
}
