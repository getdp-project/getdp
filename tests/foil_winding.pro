/* Polynomial basis functions across a foil winding, on the mesh of
   foil_winding.geo:

   getdp foil_winding.pro -msh foil_winding.msh -solve Check

   t^3, where t goes from 0 to 1 across the winding, is projected on the
   functions of degree 0 to 3 of FoilWindingPolynomialBF (Powers) and
   FoilWindingLegendrePolynomialBF (Legendre): both must give it exactly, also
   on the sides of the winding and in the integrals of the PostProcessing. The
   integrals of the products of the Legendre functions must be those of
   orthogonal functions, 1/(2 m + 1) times the area for the square of that of
   degree m, and the integrals of their products with t^3 those of
   t^3 = P_0/4 + 9 P_1/20 + P_2/4 + P_3/20. */

Group { Winding = Region[1]; Air = Region[2]; }

Function {
  x0 = 0.2; x1 = 0.7;
  t[] = (X[] - x0) / (x1 - x0);
  For m In {0:3}
    P~{m}[] = FoilWindingLegendrePolynomialBF[]{m, x0, x1, 0};
  EndFor
  c_0 = 1/4; c_1 = 9/20; c_2 = 1/4; c_3 = 1/20;
  // (the last expression before the parametric SubFunctions, which must not be
  // added to it: it is evaluated below in the air, outside the winding)
  zero[] = 0;
}

// (Parameter gives the degree, the first parameter of the functions)
FunctionSpace {
  { Name Powers; Type Form1P;
    BasisFunction {
      { Name sr; NameOfCoef ur; Function BF_RegionZ;
        SubFunction { Function FoilWindingPolynomialBF[]{-1, x0, x1, 0};
          Parameter {0:3}; };
        Support Winding; Entity Winding; }
    }
  }
  { Name Legendre; Type Form1P;
    BasisFunction {
      { Name sr; NameOfCoef ur; Function BF_RegionZ;
        SubFunction { Function FoilWindingLegendrePolynomialBF[]{-1, x0, x1, 0};
          Parameter {0:3}; };
        Support Winding; Entity Winding; }
    }
  }
}

Jacobian { { Name Vol; Case { { Region All; Jacobian Vol; } } } }

Integration {
  { Name Int; Case { { Type Gauss; Case {
    { GeoElement Triangle; NumberOfPoints 13; } } } } }
}

Formulation {
  { Name Projection; Type FemEquation;
    Quantity {
      { Name u; Type Local; NameOfSpace Powers; }
      { Name v; Type Local; NameOfSpace Legendre; }
    }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Winding; Jacobian Vol; Integration Int; }
      Integral { [ -Vector[0, 0, t[]^3], {u} ];
        In Winding; Jacobian Vol; Integration Int; }
      Integral { [ Dof{v}, {v} ]; In Winding; Jacobian Vol; Integration Int; }
      Integral { [ -Vector[0, 0, t[]^3], {v} ];
        In Winding; Jacobian Vol; Integration Int; }
    }
  }
}

PostProcessing {
  { Name Values; NameOfFormulation Projection;
    Quantity {
      { Name u; Value { Term { [ CompZ[{u}] ]; In Winding; Jacobian Vol; } } }
      { Name v; Value { Term { [ CompZ[{v}] ]; In Winding; Jacobian Vol; } } }
      { Name Error_u; Value { Integral { [ (CompZ[{u}] - t[]^3)^2 ];
            In Winding; Jacobian Vol; Integration Int; } } }
      { Name Error_v; Value { Integral { [ (CompZ[{v}] - t[]^3)^2 ];
            In Winding; Jacobian Vol; Integration Int; } } }
      { Name Zero; Value { Integral { [ zero[] ];
            In Air; Jacobian Vol; Integration Int; } } }
      // (divided by the area of the winding, 0.5)
      For m In {0:3}
        { Name c~{m}; Value { Integral { [ (2*m + 1) / 0.5 * P~{m}[] * t[]^3 ];
              In Winding; Jacobian Vol; Integration Int; } } }
        For n In {m:3}
          { Name M~{m}~{n}; Value { Integral { [ P~{m}[] * P~{n}[] / 0.5 ];
                In Winding; Jacobian Vol; Integration Int; } } }
        EndFor
      EndFor
    }
  }
}

PostOperation {
  { Name Values; NameOfPostProcessing Values;
    Operation {
      Print[ u, OnLine {{x0, 0.5, 0}{x1, 0.5, 0}}{10}, Format Table,
        File "foil_winding_powers.txt" ];
      Print[ v, OnLine {{x0, 0.5, 0}{x1, 0.5, 0}}{10}, Format Table,
        File "foil_winding_legendre.txt" ];
      Print[ v, OnElementsOf Winding, Format Table,
        File "foil_winding_elements.txt" ];
      Print[ Zero[Air], OnGlobal, Format Table, File "foil_winding_zero.txt" ];
      Print[ Error_u[Winding], OnGlobal, Format Table, File "",
        StoreInVariable $Error_u ];
      Print[ Error_v[Winding], OnGlobal, Format Table, File "",
        StoreInVariable $Error_v ];
      For m In {0:3}
        Print[ c~{m}[Winding], OnGlobal, Format Table, File "",
          StoreInVariable $c~{m} ];
        For n In {m:3}
          Print[ M~{m}~{n}[Winding], OnGlobal, Format Table, File "",
            StoreInVariable $M~{m}~{n} ];
        EndFor
      EndFor
    }
  }
}

Resolution {
  { Name Check;
    System { { Name A; NameOfFormulation Projection; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      PostOperation[Values];
      Test[$Error_u > 1e-16 || $Error_v > 1e-16] {
        Error["The projections of t^3 are not t^3"]; }
      For m In {0:3}
        Test[Fabs[$c~{m} - c~{m}] > 1e-10] {
          Error["Wrong coefficient of t^3 on a Legendre polynomial"]; }
        For n In {m:3}
          Test[Fabs[$M~{m}~{n} - ((m == n) ? 1 / (2*m + 1) : 0)] > 1e-10] {
            Error["The Legendre functions are not orthogonal"]; }
        EndFor
      EndFor
    }
  }
}
