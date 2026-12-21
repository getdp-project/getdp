// Values at points of elements that are in two physical groups, of which the
// problem only uses the one with the largest number: a term In ElementsOf, and
// a quantity at given coordinates, are evaluated in the elements of that group.
// With the mesh of interface_points.geo: 0 V at x = 0 and 1 V at x = 2, the
// surface 1 < x < 2 is in the groups 2 (not used) and 6; v = x / 2.

Group {
  Left = Region[1]; Right = Region[6]; Ground = Region[3]; Electrode = Region[4];
  Domain = Region[{Left, Right}];
  RightElements = ElementsOf[Right];
}

Constraint {
  { Name V; Case { { Region Ground; Value 0; } { Region Electrode; Value 1; } } }
}

Jacobian { { Name Vol; Case { { Region All; Jacobian Vol; } } } }

Integration {
  { Name I; Case { { Type Gauss;
        Case { { GeoElement Triangle; NumberOfPoints 1; } } } } }
}

FunctionSpace {
  { Name V; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef vn; Function BF_Node;
        Support Domain; Entity NodesOf[All]; }
    }
    Constraint { { NameOfCoef vn; EntityType NodesOf; NameOfConstraint V; } }
  }
}

Formulation {
  { Name V; Type FemEquation;
    Quantity { { Name v; Type Local; NameOfSpace V; } }
    Equation {
      Integral { [ Dof{d v}, {d v} ]; In Domain; Jacobian Vol; Integration I; }
    }
  }
}

PostProcessing {
  { Name V; NameOfFormulation V;
    Quantity {
      { Name e; Value { Term { [ CompX[-{d v}] ];
            In Right; Jacobian Vol; } } }
      { Name elements; Value { Term { [ CompX[-{d v}] ];
            In RightElements; Jacobian Vol; } } }
      { Name xyz; Value { Term { [ {v}[1.5, 0.45, 0] ];
            In Left; Jacobian Vol; } } }
    }
  }
}

PostOperation {
  { Name V; NameOfPostProcessing V;
    Operation {
      // (the first search: no element found before)
      Print[ elements, OnPoint {1.5, 0.45, 0}, Format Table, File "points.txt",
        StoreInVariable $elements ];
      Print[ e, OnPoint {1.5, 0.45, 0}, Format Table, File >> "points.txt",
        StoreInVariable $e ];
      // (on the interface, and outside of the elements)
      Print[ elements, OnPoint {1, 0.45, 0}, Format Table, File >> "points.txt",
        StoreInVariable $interface ];
      Print[ elements, OnPoint {0.5, 0.45, 0}, Format Table,
        File >> "points.txt", StoreInVariable $outside ];
      Print[ xyz, OnPoint {0.5, 0.45, 0}, Format Table, File >> "points.txt",
        StoreInVariable $xyz ];
      Print[ elements, OnGrid {$A, 0.45, 0}{0.1:1.9:0.2, 0, 0}, Format Table,
        File "grid.txt" ];
      Print[ elements, OnGrid Electrode, Format Table, File "group.txt" ];
    }
  }
}

Resolution {
  { Name Run;
    System { { Name A; NameOfFormulation V; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      PostOperation[V];
      Test[Abs[$elements + 0.5] < 1e-8 && Abs[$e + 0.5] < 1e-8 &&
           Abs[$interface + 0.5] < 1e-8 && $outside == 0 &&
           Abs[$xyz - 0.75] < 1e-8]{}{
        Error["Wrong value at a point of an element in two groups"]; }
    }
  }
}
