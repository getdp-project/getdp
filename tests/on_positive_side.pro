/* ElementsOf[..., OnPositiveSideOf ...] around the corners of a surface whose
   elements have very different sizes on the two sides of a corner
   (on_positive_side.geo: the boundary of the unit square, with 20 elements on
   two of its sides and 2 on the others):

   gmsh on_positive_side.geo -2
   getdp on_positive_side.pro -solve Check

   The elements on the positive side of the boundary (its normal points
   outwards) are all the elements outside the square that touch it, and none
   of those inside. An element that only touches the boundary by a corner is
   outside of it but behind the plane of one of the two sides, and the center
   of the element of that side can be the closest (some elements at the
   corners were then left out). */

Group {
  Inside = Region[1];
  Outside = Region[2];
  Boundary = Region[10];
  Domain = Region[{Inside, Outside}];
  Positive = ElementsOf[Domain, OnPositiveSideOf Boundary];
  Negative = ElementsOf[Domain, OnNegativeSideOf Boundary];
  TouchingOutside = ElementsOf[Outside, OnOneSideOf Boundary];
  TouchingInside = ElementsOf[Inside, OnOneSideOf Boundary];
}

Function {
  inside[Inside] = 1;
  inside[Outside] = 0;
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Vol; } } }
}

Integration {
  { Name Int;
    Case { { Type Gauss; Case { { GeoElement Triangle; NumberOfPoints 1; } } } }
  }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name s; NameOfCoef u; Function BF_Node;
        Support Domain; Entity NodesOf[All]; }
    }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Domain; Jacobian Vol; Integration Int; }
    }
  }
}

PostProcessing {
  { Name Areas; NameOfFormulation F;
    Quantity {
      { Name positive; Value { Integral { [ 1 ]; In Positive;
            Jacobian Vol; Integration Int; } } }
      { Name positiveInside; Value { Integral { [ inside[] ]; In Positive;
            Jacobian Vol; Integration Int; } } }
      { Name negative; Value { Integral { [ 1 ]; In Negative;
            Jacobian Vol; Integration Int; } } }
      { Name negativeOutside; Value { Integral { [ 1 - inside[] ]; In Negative;
            Jacobian Vol; Integration Int; } } }
      { Name outside; Value { Integral { [ 1 ]; In TouchingOutside;
            Jacobian Vol; Integration Int; } } }
      { Name inside; Value { Integral { [ 1 ]; In TouchingInside;
            Jacobian Vol; Integration Int; } } }
    }
  }
}

PostOperation {
  { Name Areas; NameOfPostProcessing Areas;
    Operation {
      Print[ positive[Domain], OnGlobal, Format Table,
        StoreInVariable $positive, File "positive.txt" ];
      Print[ positiveInside[Domain], OnGlobal, Format Table,
        StoreInVariable $positiveInside, File "positive_inside.txt" ];
      Print[ negative[Domain], OnGlobal, Format Table,
        StoreInVariable $negative, File "negative.txt" ];
      Print[ negativeOutside[Domain], OnGlobal, Format Table,
        StoreInVariable $negativeOutside, File "negative_outside.txt" ];
      Print[ outside[Domain], OnGlobal, Format Table,
        StoreInVariable $outside, File "outside.txt" ];
      Print[ inside[Domain], OnGlobal, Format Table,
        StoreInVariable $inside, File "inside.txt" ];
    }
  }
}

Resolution {
  { Name Check;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      InitSolution[A]; SaveSolution[A];
      PostOperation[Areas];
      Test[Fabs[$positive - $outside] > 1e-12 || $positiveInside > 1e-12] {
        Error["Wrong elements on the positive side"];
      }
      Test[Fabs[$negative - $inside] > 1e-12 || $negativeOutside > 1e-12] {
        Error["Wrong elements on the negative side"];
      }
    }
  }
}
