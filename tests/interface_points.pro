// Prints at points on the interface between two regions, for quantities defined
// in one of them only (#247): they are evaluated in an element of that region,
// whatever the numbers of the elements. Two conductors in series, of
// conductivities 1 and 3, between 0 V (x = 0) and 1 V (x = 2): the field -d v/dx
// is -0.75 in the first one and -0.25 in the second one; the interface is x = 1.
// The second one is also in another physical group (Twin), whose elements are
// the same: a quantity defined in Twin is evaluated in them, also inside.

Group {
  Left = Region[1]; Right = Region[2]; Ground = Region[3]; Electrode = Region[4];
  Interface = Region[5]; Twin = Region[6];
  Domain = Region[{Left, Right}];
}

Function { sigma[Left] = 1; sigma[Right] = 3; }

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
        Support Region[{Domain, Interface, Twin}]; Entity NodesOf[All]; }
    }
    Constraint { { NameOfCoef vn; EntityType NodesOf; NameOfConstraint V; } }
  }
}

Formulation {
  { Name V; Type FemEquation;
    Quantity { { Name v; Type Local; NameOfSpace V; } }
    Equation {
      Integral { [ sigma[] * Dof{d v}, {d v} ];
        In Domain; Jacobian Vol; Integration I; }
    }
  }
}

PostProcessing {
  { Name V; NameOfFormulation V;
    Quantity {
      { Name left; Value { Term { [ CompX[-{d v}] ];
            In Left; Jacobian Vol; } } }
      { Name right; Value { Term { [ CompX[-{d v}] ];
            In Right; Jacobian Vol; } } }
      { Name twin; Value { Term { [ CompX[-{d v}] ];
            In Twin; Jacobian Vol; } } }
      // (a quantity of the interface is only searched on it with Dimension 1)
      { Name v; Value { Term { [ {v} ]; In Interface; Jacobian Vol; } } }
    }
  }
}

PostOperation {
  { Name V; NameOfPostProcessing V;
    Operation {
      Print[ left, OnPoint {1, 0.45, 0}, Format Table, File "points.txt",
        StoreInVariable $left ];
      Print[ right, OnPoint {1, 0.45, 0}, Format Table, File >> "points.txt",
        StoreInVariable $right ];
      // (within the tolerance of the search, and after a point in Left)
      Print[ left, OnPoint {0.51, 0.45, 0}, Format Table, File >> "points.txt" ];
      Print[ right, OnPoint {1 + 1e-9, 0.45, 0}, Format Table,
        File >> "points.txt", StoreInVariable $rightIn ];
      Print[ right, OnPoint {0.51, 0.45, 0}, Format Table, File >> "points.txt",
        StoreInVariable $rightOut ];
      Print[ v, OnPoint {1, 0.45, 0}, Dimension 1, Format Table,
        File >> "points.txt", StoreInVariable $v ];
      // (inside an element of Right, after a point in it)
      Print[ right, OnPoint {1.5, 0.45, 0}, Format Table, File >> "points.txt" ];
      Print[ twin, OnPoint {1.5, 0.45, 0}, Format Table, File >> "points.txt",
        StoreInVariable $twin ];
      Print[ twin, OnLine {{1.1, 0.3, 0}{1.9, 0.6, 0}}{8}, Format Table,
        File "line_twin.txt" ];
      Print[ left, OnLine {{1, 0, 0}{1, 1, 0}}{10}, Format Table,
        File "line_left.txt" ];
      Print[ right, OnLine {{1, 0, 0}{1, 1, 0}}{10}, Format Table,
        File "line_right.txt" ];
      Print[ right, OnPlane {{0, 0, 0}{2, 0, 0}{0, 1, 0}}{8, 4}, Format Table,
        File "plane.txt" ];
      Print[ right, OnGrid {1, $A, 0}{0:1:0.1, 0, 0}, Format Table,
        File "grid.txt" ];
      Print[ left, OnGrid Interface, Format Table, File "group_left.txt" ];
      Print[ right, OnGrid Interface, Format Table, File "group_right.txt" ];
    }
  }
}

Resolution {
  { Name Run;
    System { { Name A; NameOfFormulation V; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      PostOperation[V];
      Test[Abs[$left + 0.75] < 1e-8 && Abs[$right + 0.25] < 1e-8 &&
           Abs[$rightIn + 0.25] < 1e-8 && $rightOut == 0 &&
           Abs[$v - 0.75] < 1e-8 && Abs[$twin + 0.25] < 1e-8]{}{
        Error["Wrong value at a point of the interface"]; }
    }
  }
}
