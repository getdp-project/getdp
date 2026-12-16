// The field of a circular coil with a given azimuthal current density, as an
// integral quantity with BiotSavart[] (after the example of #241): computed
// from the table of its source (Cal_IntegralQuantityTable.cpp), it must be the
// one computed in the general way (with 0 * X[] in the expression, which the
// table does not accept), and close to the exact field on the axis.

Group { Coil = Region[1]; Air = Region[2]; }

Function {
  // (at the source point)
  js[] = Vector[-YS[], XS[], 0] / Hypot[XS[], YS[]];
  // the exact field on the axis
  r1 = 0.8; r2 = 1.2; zc = 0.2;
  f[] = $1 * Log[(r2 + Hypot[r2, $1]) / (r1 + Hypot[r1, $1])];
  hExact[] = 0.5 * (f[Z[] + zc] - f[Z[] - zc]);
}

Jacobian { { Name Vol; Case { { Region All; Jacobian Vol; } } } }

Integration {
  { Name Source; Case { { Type Gauss;
        Case { { GeoElement Tetrahedron; NumberOfPoints 4; } } } } }
}

FunctionSpace {
  // (a formulation needs one)
  { Name Dummy; Type Scalar;
    BasisFunction { { Name s; NameOfCoef u; Function BF_Volume;
        Support Coil; Entity VolumesOf[All]; } }
  }
}

Formulation {
  { Name Field; Type FemEquation;
    Quantity {
      { Name u; Type Local; NameOfSpace Dummy; }
      { Name hT; Type Integral; [ js[] /\ BiotSavart[]{3} ];
        In Coil; Jacobian Vol; Integration Source; }
      { Name hG; Type Integral; [ js[] * (1 + 0 * X[]) /\ BiotSavart[]{3} ];
        In Coil; Jacobian Vol; Integration Source; }
    }
    Equation {
      Galerkin { [ Dof{u}, {u} ]; In Coil; Jacobian Vol; Integration Source; }
    }
  }
}

PostProcessing {
  { Name Field; NameOfFormulation Field;
    Quantity {
      { Name hz; Value { Term { [ CompZ[{hT}] ]; In Air; Jacobian Vol; } } }
      { Name hzExact; Value { Term { [ hExact[] ]; In Air; Jacobian Vol; } } }
      { Name d; Value { Term { [ (SquNorm[{hT} - {hG}] <=
                                 1e-20 * SquNorm[{hG}]) ? 0 : 1 ];
            In Air; Jacobian Vol; } } }
    }
  }
}

PostOperation {
  { Name Field; NameOfPostProcessing Field;
    Operation {
      Print[ d, OnElementsOf Air, Format Table, File "d.txt",
        StoreMaxInRegister 1 ];
      Print[ hz, OnPoint {0, 0, 1}, Format Table, File "hz.txt",
        StoreInVariable $hz ];
      Print[ hzExact, OnPoint {0, 0, 1}, Format Table, File >> "hz.txt",
        StoreInVariable $hzExact ];
    }
  }
}

Resolution {
  { Name Run;
    System { { Name A; NameOfFormulation Field; } }
    Operation {
      Generate[A]; Solve[A];
      PostOperation[Field];
      Test[#1 > 0.5]{
        Error["The field from the table is not the one of the general way"]; }
      Test[Abs[$hz - $hzExact] <= 0.05 * Abs[$hzExact]]{}{
        Error["The field on the axis is not close to the exact one"]; }
    }
  }
}
