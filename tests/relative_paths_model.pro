// The model of relative_paths.pro, included from another directory (the test
// copies it as inc/model.pro, see relative_paths.pro): its output files are
// written in out_rp/, next to the main file, and it reads table.tab, next to
// this file.

// at the top level, when the file is read
CreateDir["out_rp"];
Printf("%g", 1) > "out_rp/printf.txt";
l() = ReadTable["table.tab", "T"];
Printf("%g %g %g %g %g", l()) > "out_rp/table.txt";
// (MainDirectory is absolute: FileExists would look for a relative name in
// the directory of this file)
Printf("%g", FileExists[StrCat[MainDirectory, "main.pro"]]) >
  "out_rp/main_directory.txt";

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
    { GeoElement Line; NumberOfPoints 2; } } } } }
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
    Operation {
      // in a resolution, and then in out_rp/res/ (created by the
      // post-operation below)
      CreateDir["out_rp/sol"];
      Generate[A]; Solve[A]; SaveSolution[A];
      // (read next to this file)
      ReadTable["table.tab", "T2"];
      Print[ {ValueFromMap[2]{"T2"}}, Format "%g", File "out_rp/map.txt" ];
    }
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
  { Name Map; NameOfPostProcessing Poisson;
    Operation {
      CreateDir["out_rp/res"];
      Print[ u, OnPoint {0.5, 0.5, 0}, Format Table, File "out_rp/sol/u.txt" ];
      Print[ u, OnPoint {0.5, 0.5, 0}, Format Table, File "out_rp/res/u.txt" ];
      Print[ u, OnPoint {0.25, 0.5, 0}, Format Table,
        File StrCat[MainDirectory, "out_rp/main.txt"] ];
      // (CurrentDirectory is that of this file, when it is read)
      Print[ u, OnPoint {0.75, 0.5, 0}, Format Table,
        File StrCat[CurrentDirectory, "here.txt"] ];
    }
  }
}
