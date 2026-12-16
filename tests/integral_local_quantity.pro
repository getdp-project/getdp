// A local quantity used again after an integral quantity that depends on it
// (#240): the current density j = 1 + x, along z, is projected on the elements
// of a square conductor (system J), and its field h is an integral quantity
// (Biot-Savart law), in the plane x-y. The component z of j + h + j, with one
// term for each quantity, must be 2 j, as an unknown of a second system S
// (three terms in its equation) and as a quantity of the PostProcessing (three
// terms), also at the second point of an element. (The terms after the
// integral quantity got j in the last element of the source.)

Group { Conductor = Region[1]; }

Function { js[] = Vector[0, 0, 1 + X[]]; }

Jacobian { { Name Vol; Case { { Region All; Jacobian Vol; } } } }

Integration {
  { Name OnePoint; Case { { Type Gauss;
        Case { { GeoElement Triangle; NumberOfPoints 1; } } } } }
  // (another rule for the source: its points are not those of the field)
  { Name Source; Case { { Type Gauss;
        Case { { GeoElement Triangle; NumberOfPoints 3; } } } } }
}

FunctionSpace {
  { Name CurrentDensity; Type Vector;
    BasisFunction {
      { Name sz; NameOfCoef jz; Function BF_VolumeZ;
        Support Conductor; Entity VolumesOf[All]; }
    }
  }
  { Name Sum; Type Vector;
    BasisFunction {
      { Name sz; NameOfCoef sumz; Function BF_VolumeZ;
        Support Conductor; Entity VolumesOf[All]; }
    }
  }
}

Formulation {
  { Name CurrentDensity; Type FemEquation;
    Quantity { { Name j; Type Local; NameOfSpace CurrentDensity; } }
    Equation {
      Integral { [ Dof{j}, {j} ];
        In Conductor; Jacobian Vol; Integration OnePoint; }
      Integral { [ -js[], {j} ];
        In Conductor; Jacobian Vol; Integration OnePoint; }
    }
  }
  { Name Sum; Type FemEquation;
    Quantity {
      { Name s; Type Local; NameOfSpace Sum; }
      { Name j; Type Local; NameOfSpace CurrentDensity; }
      { Name h; Type Integral; [ {j} /\ BiotSavart[]{2} ];
        In Conductor; Jacobian Vol; Integration Source; }
    }
    Equation {
      Integral { [ Dof{s}, {s} ];
        In Conductor; Jacobian Vol; Integration OnePoint; }
      Integral { [ -{j}, {s} ];
        In Conductor; Jacobian Vol; Integration OnePoint; }
      Integral { [ -{h}, {s} ];
        In Conductor; Jacobian Vol; Integration OnePoint; }
      Integral { [ -{j}, {s} ];
        In Conductor; Jacobian Vol; Integration OnePoint; }
    }
  }
}

Resolution {
  { Name Run;
    System {
      { Name J; NameOfFormulation CurrentDensity; }
      { Name S; NameOfFormulation Sum; }
    }
    Operation {
      Generate[J]; Solve[J]; SaveSolution[J];
      Generate[S]; Solve[S]; SaveSolution[S];
      PostOperation[Values];
      Test[Abs[$s - 2 * $j] <= 1e-10 * Abs[$j]]{}{
        Error["Wrong j after the integral quantity in the equation"]; }
      Test[Abs[$sum - 2 * $j] <= 1e-10 * Abs[$j] &&
           Abs[$sum2 - 2 * $j2] <= 1e-10 * Abs[$j2]]{}{
        Error["Wrong j after the integral quantity in the PostProcessing"]; }
    }
  }
}

PostProcessing {
  { Name Sum; NameOfFormulation Sum; NameOfSystem S;
    Quantity {
      { Name j; Value { Term { [ CompZ[{j}] ]; In Conductor; Jacobian Vol; } } }
      { Name s; Value { Term { [ CompZ[{s}] ]; In Conductor; Jacobian Vol; } } }
      { Name sum;
        Value {
          Term { [ CompZ[{j}] ]; In Conductor; Jacobian Vol; }
          Term { [ CompZ[{h}] ]; In Conductor; Jacobian Vol; }
          Term { [ CompZ[{j}] ]; In Conductor; Jacobian Vol; }
        }
      }
    }
  }
}

PostOperation {
  { Name Values; NameOfPostProcessing Sum;
    Operation {
      Print[ j, OnPoint {0.3, 0.4, 0}, Format Table, File "values.txt",
        StoreInVariable $j ];
      Print[ s, OnPoint {0.3, 0.4, 0}, Format Table, File >> "values.txt",
        StoreInVariable $s ];
      Print[ sum, OnPoint {0.3, 0.4, 0}, Format Table, File >> "values.txt",
        StoreInVariable $sum ];
      // (a second point, in the same element as the first one)
      Print[ j, OnPoint {0.31, 0.41, 0}, Format Table, File >> "values.txt",
        StoreInVariable $j2 ];
      Print[ sum, OnPoint {0.31, 0.41, 0}, Format Table, File >> "values.txt",
        StoreInVariable $sum2 ];
      Print[ sum, OnLine {{0.05, 0.5, 0}{0.95, 0.5, 0}}{9}, Format Table,
        File "sum_line.txt" ];
    }
  }
}
