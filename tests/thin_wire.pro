/* The electric field of a wire at a potential of 1 V above the ground, from
   the charge per unit length on the wire, with the analytic integration of the
   thin-wire kernel (the radius of the wire is the second parameter of
   Laplace[] and GradLaplace[]), on the mesh of thin_wire.geo:

   getdp thin_wire.pro -msh thin_wire.msh -solve R

   The ground (y = 0) is taken into account by the image of the wire
   (Symmetry 1). On the ground, the vertical field must be that of an infinite
   wire and its image, 2 h / ((x^2 + h^2) ln(2 h / radius)), to 1e-3, for a
   radius of 0.0153 and of 0.155; and at the middle of the wire, the charge per
   unit length {q} must be that of the infinite wire, 2 pi eps0 / ln(2 h /
   radius), to 1e-3: getdp stops with an error otherwise. */

DefineConstant[ radius = 0.0153 ];

Group {
  Wire = Region[1];
  Points = Region[2];
}

Function {
  eps0 = 8.854187817e-12;
  h = 20;
  ey[] = 2 * h / (X[]^2 + h^2) / Log[2 * h / radius];
  lambda = 2 * Pi * eps0 / Log[2 * h / radius];
}

Constraint {
  { Name V; Case { { Region Wire; Value 1; } } }
}

Jacobian {
  { Name J; Case { { Region All; Jacobian Lin; } } }
}

Integration {
  { Name I1; Case { { Type Gauss; Case { { GeoElement Line; NumberOfPoints 1; }
          { GeoElement Point; NumberOfPoints 1; } } } } }
  { Name I5; Case { { Type Gauss; Case { { GeoElement Line; NumberOfPoints 5; }
          { GeoElement Point; NumberOfPoints 1; } } } } }
  { Name Analytic; Case { { Type Analytic; } } }
}

FunctionSpace {
  { Name V; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef vn; Function BF_Node; Support Wire;
        Entity NodesOf[All]; }
    }
    Constraint { { NameOfCoef vn; EntityType NodesOf; NameOfConstraint V; } }
  }
  { Name Q; Type Form3;
    BasisFunction {
      { Name sv; NameOfCoef qv; Function BF_Volume; Support Wire;
        Entity VolumesOf[All]; }
    }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity {
      { Name v; Type Local; NameOfSpace V; }
      { Name q; Type Local; NameOfSpace Q; }
      { Name G; Type Integral; [ Laplace[]{3D, radius} * Dof{q} ];
        In Wire; Symmetry 1; Jacobian J; Integration Analytic; }
      { Name dG; Type Integral; [ GradLaplace[]{3D, radius} * Dof{q} ];
        In Wire; Symmetry 1; Jacobian J; Integration Analytic; }
    }
    Equation {
      // the potential of the charges, on the surface of the wire, is that of
      // the wire
      Integral { [ Dof{v}, {q} ]; In Wire; Jacobian J; Integration I1; }
      Integral { [ -1 / eps0 * Dof{G}, {q} ]; In Wire; Jacobian J;
        Integration I5; }
    }
  }
}

Resolution {
  { Name R; System { { Name A; NameOfFormulation F; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A]; PostOperation[P];
      Print[{#1, #2}, Format "Ratio to the analytic field: %g to %g"];
      Test[#1 < 0.999 || #2 > 1.001] {
        Error["Wrong field of the thin wire"];
      }
      Print[{#3}, Format "Ratio to the analytic charge per unit length: %g"];
      Test[Fabs[#3 - 1] > 1e-3] {
        Error["Wrong charge per unit length of the thin wire"];
      }
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name e; Value { Local { [ -1 / eps0 * {dG} ]; In Points; Jacobian J; } } }
      { Name ratio; Value { Local { [ Fabs[CompY[-1 / eps0 * {dG}]] / ey[] ];
            In Points; Jacobian J; } } }
      { Name q; Value { Local { [ {q} / lambda ]; In Wire; Jacobian J; } } }
    }
  }
}

PostOperation {
  { Name P; NameOfPostProcessing P;
    Operation {
      Print[ e, OnElementsOf Points, Format Table, File "e.txt" ];
      Print[ ratio, OnElementsOf Points, Format Table, File "ratio.txt",
        StoreMinInRegister 1, StoreMaxInRegister 2 ];
      Print[ q, OnPoint {0, h, 5}, Format Table, File "q.txt",
        StoreInRegister 3 ];
    }
  }
}
