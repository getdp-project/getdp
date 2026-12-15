// The ChangeOfCoordinates option of Print with several time steps (#242): the
// points are moved by $Time along x at each step, from their coordinates in
// the mesh (and not from those of the previous step), and the quantity (the x
// coordinate in the mesh) is evaluated at the latter: its maximum over the
// steps is that of the mesh, 0.7

Group { Domain = Region[1]; }

FunctionSpace {
  { Name H1; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef vn; Function BF_Node; Support Domain;
        Entity NodesOf[All]; }
    }
  }
}

Jacobian { { Name Vol; Case { { Region All; Jacobian Vol; } } } }

Integration {
  { Name Int; Case { { Type Gauss;
        Case { { GeoElement Triangle; NumberOfPoints 3; } } } } }
}

Formulation {
  { Name P; Type FemEquation;
    Quantity { { Name v; Type Local; NameOfSpace H1; } }
    Equation {
      Integral { [ Dof{v}, {v} ]; In Domain; Jacobian Vol; Integration Int; }
      Integral { [ -$Time, {v} ]; In Domain; Jacobian Vol; Integration Int; }
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation P;
    Quantity {
      { Name x; Value { Term { [ X[] ]; In Domain; Jacobian Vol; } } }
    }
  }
}

PostOperation {
  { Name Move; NameOfPostProcessing P;
    Operation {
      Print[ x, OnElementsOf Domain, ChangeOfCoordinates {$X + $Time, $Y, $Z},
        StoreMaxInRegister 1, File "move.pos" ];
      Print[ x, OnElementsOf Domain, ChangeOfCoordinates {$X + $Time, $Y, $Z},
        Format NodeTable, File "move_nodes.txt" ];
      Print[ x, OnElementsOf Domain, ChangeOfCoordinates {$X + $Time, $Y, $Z},
        Depth 0, Format TimeTable, File "move_centers.txt" ];
      Print[ x, OnLine {{0.25, 0.5, 0}{0.65, 0.5, 0}}{4},
        ChangeOfCoordinates {$X + $Time, $Y, $Z}, Format TimeTable,
        File "move_line.txt" ];
    }
  }
}

Resolution {
  { Name R;
    System { { Name A; NameOfFormulation P; } }
    Operation {
      For k In {1:3}
        SetTime[k]; SetTimeStep[k]; Generate[A]; Solve[A]; SaveSolution[A];
      EndFor
      PostOperation[Move];
      Test[Abs[#1 - 0.7] > 1e-10]{
        Error["The quantity is not evaluated at the coordinates of the mesh"]; }
    }
  }
}
