// Field[] evaluated on several fields (#233): Field[XYZ[]]{1, 2} returns the
// average of the values of the fields 1 and 2, as ScalarField (it was 0).
//
// 1D Laplace problem with v = x: v and 3 v are stored in the fields 1 and 2,
// which are evaluated at x = 0.6, where they are 0.6 and 1.8, and their
// average 1.2.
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
      PostOperation[StoreFields];
      PostOperation[Values];
      Test[Fabs[$f1 - 0.6] > 1e-10 || Fabs[$f2 - 1.8] > 1e-10] {
        Error["Field[]{1} or Field[]{2} is wrong (see the .txt file)"]; }
      Test[Fabs[$f12 - 1.2] > 1e-10] {
        Error["Field[]{1, 2} is not the average 1.2 (see the .txt file)"]; }
      Test[Fabs[$s12 - 1.2] > 1e-10] {
        Error["ScalarField[]{1, 2} is not 1.2 (see the .txt file)"]; }
    }
  }
}

PostProcessing {
  { Name Laplace; NameOfFormulation Laplace;
    Quantity {
      { Name v1; Value { Term { [ {v} ]; In Domain; Jacobian Lin; } } }
      { Name v2; Value { Term { [ 3 * {v} ]; In Domain; Jacobian Lin; } } }
      { Name Field_1;
        Value { Term { [ Field[XYZ[]]{1} ]; In Domain; Jacobian Lin; } } }
      { Name Field_2;
        Value { Term { [ Field[XYZ[]]{2} ]; In Domain; Jacobian Lin; } } }
      { Name Field_1_2;
        Value { Term { [ Field[XYZ[]]{1, 2} ]; In Domain; Jacobian Lin; } } }
      { Name ScalarField_1_2;
        Value { Term { [ ScalarField[XYZ[]]{1, 2} ]; In Domain;
            Jacobian Lin; } } }
    }
  }
}

PostOperation {
  { Name StoreFields; NameOfPostProcessing Laplace;
    Operation {
      Print[ v1, OnElementsOf Domain, StoreInField 1 ];
      Print[ v2, OnElementsOf Domain, StoreInField 2 ];
    }
  }
  { Name Values; NameOfPostProcessing Laplace;
    Operation {
      Print[ Field_1, OnPoint {0.6, 0, 0}, Format Table,
        File "field_several_views.txt", StoreInVariable $f1 ];
      Print[ Field_2, OnPoint {0.6, 0, 0}, Format Table,
        File > "field_several_views.txt", StoreInVariable $f2 ];
      Print[ Field_1_2, OnPoint {0.6, 0, 0}, Format Table,
        File > "field_several_views.txt", StoreInVariable $f12 ];
      Print[ ScalarField_1_2, OnPoint {0.6, 0, 0}, Format Table,
        File > "field_several_views.txt", StoreInVariable $s12 ];
    }
  }
}
