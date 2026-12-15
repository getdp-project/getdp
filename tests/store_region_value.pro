// The value of a Print in Format RegionValue stored in a run-time variable and
// a register (#234), with no output file (File "") and with a file: it was
// only stored when there was an output file, and thus, in parallel, only by
// the rank that writes it; the variable was then zero (with the warning
// "Unknown current value"). The values are checked by all the ranks.
//
// 1D Laplace problem with v = x: the integral of v on the unit segment is 0.5.
Group {
  Domain = Region[1];
  Left = Region[2];
  Right = Region[3];
}

Constraint {
  { Name Voltage;
    Case {
      { Region Left; Value 0; }
      { Region Right; Value 1; }
    }
  }
}

FunctionSpace {
  { Name H1; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef vn; Function BF_Node;
        Support Domain; Entity NodesOf[All]; }
    }
    Constraint {
      { NameOfCoef vn; EntityType NodesOf; NameOfConstraint Voltage; }
    }
  }
}

Jacobian {
  { Name Lin; Case { { Region All; Jacobian Lin; } } }
}

Integration {
  { Name Gauss;
    Case { { Type Gauss;
        Case { { GeoElement Line; NumberOfPoints 2; } } } }
  }
}

Formulation {
  { Name Laplace; Type FemEquation;
    Quantity {
      { Name v; Type Local; NameOfSpace H1; }
    }
    Equation {
      Integral { [ Dof{d v}, {d v} ];
        In Domain; Jacobian Lin; Integration Gauss; }
    }
  }
}

Resolution {
  { Name Check;
    System { { Name A; NameOfFormulation Laplace; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      PostOperation[Values];
      Test[Fabs[$table - 0.5] > 1e-10] {
        Error["Table with no file: wrong value stored"]; }
      Test[Fabs[$global - 0.5] > 1e-10] {
        Error["RegionValue, OnGlobal with no file: wrong value stored"]; }
      Test[Fabs[$region - 0.5] > 1e-10] {
        Error["RegionValue, OnRegion with no file: wrong value stored"]; }
      Test[Fabs[$file - 0.5] > 1e-10] {
        Error["RegionValue with a file: wrong value stored"]; }
      Test[Fabs[#1 - 0.5] > 1e-10] {
        Error["RegionValue with no file: wrong value in register 1"]; }
    }
  }
}

PostProcessing {
  { Name Laplace; NameOfFormulation Laplace;
    Quantity {
      { Name Integral_v;
        Value {
          Integral { [ {v} ]; In Domain; Jacobian Lin; Integration Gauss; }
        }
      }
    }
  }
}

PostOperation {
  { Name Values; NameOfPostProcessing Laplace;
    Operation {
      Print[ Integral_v[Domain], OnGlobal, Format Table,
        File "", StoreInVariable $table ];
      Print[ Integral_v[Domain], OnGlobal, Format RegionValue,
        File "", StoreInVariable $global ];
      Print[ Integral_v, OnRegion Domain, Format RegionValue,
        File "", StoreInVariable $region, StoreInRegister 1 ];
      Print[ {$table, $global, $region, #1}, Format "%g %g %g %g",
        File "store_region_value.txt" ];
      // (written by the first rank only in parallel)
      Print[ Integral_v[Domain], OnGlobal, Format RegionValue,
        File > "store_region_value.txt", StoreInVariable $file ];
    }
  }
}
