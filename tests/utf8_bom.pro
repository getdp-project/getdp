// A problem file that starts with a UTF-8 byte order mark (the bytes EF BB BF,
// invisible in most editors, before these comments), as saved by some Windows
// editors and by PowerShell (Set-Content -Encoding utf8), and includes a file
// that also starts with one (#236): the marks must be skipped. The whole file
// was ignored ("Unknown Resolution"), and so were the definitions of the
// included file. Keep the marks when editing these files (tests/CMakeLists.txt
// checks that they are there).
//
// 1D Laplace problem with v(0) = 0 and v(1) = V_RIGHT = 2: v(0.5) = 1.
Include "utf8_bom_include.pro";

Group {
  Domain = Region[1];
  Left = Region[2];
  Right = Region[3];
}

Constraint {
  { Name Voltage;
    Case {
      { Region Left; Value 0; }
      { Region Right; Value V_RIGHT; }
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
      PostOperation[Print_v];
      Test[Fabs[$v - 1] > 1e-10] {
        Error["v(0.5) is not 1 (see utf8_bom.txt)"]; }
    }
  }
}

PostProcessing {
  { Name Laplace; NameOfFormulation Laplace;
    Quantity {
      { Name v; Value { Term { [ {v} ]; In Domain; Jacobian Lin; } } }
    }
  }
}

PostOperation {
  { Name Print_v; NameOfPostProcessing Laplace;
    Operation {
      Print[ v, OnPoint {0.5, 0, 0}, Format Table, File "utf8_bom.txt",
        StoreInVariable $v ];
    }
  }
}
