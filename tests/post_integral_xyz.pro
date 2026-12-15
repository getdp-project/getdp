// The coordinates of the integration points of the Integrals of a
// PostProcessing, for the functions that read them (as the assembly does):
// u = t across a foil winding, with t = (x - x0) / (x1 - x0) going from 0 to
// 1, projected on the basis functions 1 and t of FoilWindingPolynomialBF; the
// integral of u over the winding (area 0.5) must be that of t, 0.25 (it was
// that of the value at x = 0 when Current.x was left at 0 for local
// quantities, -0.2)

Group { Winding = Region[1]; }

Function { x0 = 0.2; x1 = 0.7; t[] = (X[] - x0) / (x1 - x0); }

FunctionSpace {
  { Name Powers; Type Form1P;
    BasisFunction {
      { Name sr; NameOfCoef ur; Function BF_RegionZ;
        SubFunction { Function FoilWindingPolynomialBF[]{-1, x0, x1, 0};
          Parameter {0:1}; };
        Support Winding; Entity Winding; }
    }
  }
}

Jacobian { { Name Vol; Case { { Region All; Jacobian Vol; } } } }

Integration {
  { Name Int; Case { { Type Gauss;
        Case { { GeoElement Triangle; NumberOfPoints 6; } } } } }
}

Formulation {
  { Name P; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace Powers; } }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Winding; Jacobian Vol; Integration Int; }
      Integral { [ -Vector[0, 0, t[]], {u} ]; In Winding; Jacobian Vol;
        Integration Int; }
    }
  }
}

PostProcessing {
  { Name V; NameOfFormulation P;
    Quantity {
      { Name Int_u; Value { Integral { [ CompZ[{u}] ]; In Winding;
            Jacobian Vol; Integration Int; } } }
    }
  }
}

PostOperation {
  { Name V; NameOfPostProcessing V;
    Operation {
      Print[ Int_u[Winding], OnGlobal, Format Table, File "int_u.txt",
        StoreInVariable $Int_u ];
    }
  }
}

Resolution {
  { Name R;
    System { { Name A; NameOfFormulation P; } }
    Operation {
      Generate[A]; Solve[A]; PostOperation[V];
      Test[Abs[$Int_u - 0.25] > 1e-10]{
        Error["The integral of u is not that of t"]; }
    }
  }
}
