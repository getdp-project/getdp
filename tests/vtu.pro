/* The VTU formats: a Poisson problem (u = 0 on the left side, or on the bottom
   of the cube, and u = 1 on the opposite one), u and its gradient written
   with NodeVTU, NodeVTUComponent and ElementVTU, also on elements divided with
   Depth 2 (in 2D), and with a complex system and HarmonicToTime (Complex = 1):
   the files are checked by their numbers, which include the numbers of points
   and cells, the points, the connectivity and the types of the cells (with
   Shape 1, prisms, whose nodes are ordered for VTK)

   getdp vtu.pro -msh vtu.msh -solve R -pos Map */

DefineConstant[ Complex = 0 ];

Group {
  Omega = Region[1];
  Left = Region[2];
  Right = Region[3];
}

Constraint {
  { Name D; Case { { Region Left; Value 0; } { Region Right; Value 1; } } }
}

Jacobian { { Name J; Case { { Region All; Jacobian Vol; } } } }

Integration {
  { Name I; Case { { Type Gauss; Case {
    { GeoElement Triangle; NumberOfPoints 3; }
    { GeoElement Prism; NumberOfPoints 6; } } } } }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node; Support Omega;
        Entity NodesOf[All]; }
    }
    Constraint { { NameOfCoef un; EntityType NodesOf; NameOfConstraint D; } }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{d u}, {d u} ]; In Omega; Jacobian J; Integration I; }
      If(Complex)
        Integral { DtDof [ Dof{u}, {u} ]; In Omega; Jacobian J; Integration I; }
      EndIf
    }
  }
}

Resolution {
  { Name R;
    System {
      { Name A; NameOfFormulation F;
        If(Complex) Type Complex; Frequency 0.1; EndIf }
    }
    Operation { Generate[A]; Solve[A]; SaveSolution[A]; }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name u; Value { Term { [ {u} ]; In Omega; Jacobian J; } } }
      { Name gu; Value { Term { [ {d u} ]; In Omega; Jacobian J; } } }
    }
  }
}

PostOperation {
  { Name Map; NameOfPostProcessing P;
    Operation {
      Print[ u, OnElementsOf Omega, Format NodeVTU, File "u.vtu" ];
      Print[ gu, OnElementsOf Omega, Format NodeVTUComponent,
        File "gu_components.vtu" ];
      Print[ gu, OnElementsOf Omega, Format ElementVTU, File "gu_elements.vtu" ];
      Print[ u, OnElementsOf Omega, Depth 2, Format NodeVTU,
        File "u_depth.vtu" ];
      If(Complex)
        Print[ u, OnElementsOf Omega, HarmonicToTime 4, Format NodeVTU,
          File "u_time.vtu" ];
      EndIf
    }
  }
}
