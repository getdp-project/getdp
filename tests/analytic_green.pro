/* The analytic integration of the Green functions (Integration of Type
   Analytic), on the mesh of analytic_green.geo:

   getdp analytic_green.pro -msh analytic_green.msh -solve R

   - Laplace[]{2D} with BF_Volume on the line from (0, 0) to (2, 0), with a
     density of 1, at a node of this line and at a point off the line: the
     potential, -1/(4 Pi) times the integral of ln(r^2), is
       at (2, 0): -(2 ln(4) - 4) / (4 Pi) = 0.0976742860311
       at (2, 1): -(2 ln(5) - 4 + 2 atan(2)) / (4 Pi) = -0.114048304354
     (the value at the node was half of it);
   - Laplace[]{3D} and Helmholtz[]{3D, k} (k = 2.5) with BF_Node on a
     triangle, with the density 1 + x + y / 2, at two points; the integrals,
     computed with an adaptive quadrature, are
       at (0.4, 2.3, 0.5): 0.143604494634 and 0.021129550765 - 0.140660577901 i
       at (2.6, 2.5, 0.3): 0.037575925952 and 0.021867158293 + 0.024650399364 i
     The regular part of Helmholtz[] is integrated with 7 Gauss points: it is
     compared to 1e-4. (Helmholtz[] ignored the basis function: its values
     were those of BF_Volume, 7 times larger.)
   - Laplace[]{3D} with BF_Volume on this triangle, with a density of 1, in the
     middle of two of its edges: the potential is
       at (0.5, 2, 0): 0.123341294734
       at (0.65, 2.4, 0): 0.124388748339
     (it was not a number).

   getdp stops with an error if a value is wrong.

   The functions of BF_Node on a quadrangle are not available: the analytic
   integration of Laplace[] (-setnumber Source 4 -setnumber Green 1) and of
   Helmholtz[] (-setnumber Source 4 -setnumber Green 2) on the quadrangle must
   stop with an error (they gave wrong values). */

DefineConstant[ Source = 3, Green = 0 ];

Group {
  Line = Region[1];
  Next = Region[2];
  Surface = Region[Source];
  Points = Region[5];
  Edges = Region[6];
}

Function {
  k = 2.5;
  density[] = 1 + X[] + 0.5 * Y[];
  // (at the two evaluation points)
  exactL[] = (X[] < 1) ? 0.143604494634 : 0.037575925952;
  exactH[] = (X[] < 1) ? Complex[0.021129550765, -0.140660577901] :
    Complex[0.021867158293, 0.024650399364];
  exactV[] = (X[] < 0.6) ? 0.123341294734 : 0.124388748339;
}

Jacobian {
  { Name J; Case { { Region All; Jacobian Sur; } } }
}

Integration {
  { Name Gauss;
    Case { { Type Gauss; Case { { GeoElement Line; NumberOfPoints 4; }
          { GeoElement Triangle; NumberOfPoints 16; }
          { GeoElement Quadrangle; NumberOfPoints 7; } } } }
  }
  { Name Analytic; Case { { Type Analytic; } } }
}

FunctionSpace {
  { Name Q; Type Form3;
    BasisFunction {
      { Name sv; NameOfCoef qv; Function BF_Volume;
        Support Region[{Line, Surface}];
        Entity VolumesOf[All]; }
    }
  }
  { Name N; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef qn; Function BF_Node; Support Surface;
        Entity NodesOf[All]; }
    }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity {
      { Name q; Type Local; NameOfSpace Q; }
      { Name n; Type Local; NameOfSpace N; }
      { Name G2; Type Integral; [ Laplace[]{2D} * Dof{q} ]; In Line;
        Jacobian J; Integration Analytic; }
      { Name V; Type Integral; [ Laplace[]{3D} * Dof{q} ]; In Surface;
        Jacobian J; Integration Analytic; }
      If(Green != 2)
        { Name L; Type Integral; [ Laplace[]{3D} * Dof{n} ]; In Surface;
          Jacobian J; Integration Analytic; }
      EndIf
      If(Green != 1)
        { Name H; Type Integral; [ Helmholtz[]{3D, k} * Dof{n} ]; In Surface;
          Jacobian J; Integration Analytic; }
      EndIf
    }
    Equation {
      // the densities: 1 with BF_Volume, and the given one with BF_Node
      Integral { [ Dof{q}, {q} ]; In Region[{Line, Surface}]; Jacobian J;
        Integration Gauss; }
      Integral { [ -1, {q} ]; In Region[{Line, Surface}]; Jacobian J;
        Integration Gauss; }
      Integral { [ Dof{n}, {n} ]; In Surface; Jacobian J; Integration Gauss; }
      Integral { [ -density[], {n} ]; In Surface; Jacobian J;
        Integration Gauss; }
    }
  }
}

Resolution {
  { Name R;
    System { { Name A; NameOfFormulation F; Type Complex; Frequency 1; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A]; PostOperation[P];
      Print[{#1, #2},
        Format "Laplace 2D: %.12g at the node, %.12g off the line"];
      Test[Fabs[#1 - 0.0976742860311] > 1e-10 ||
           Fabs[#2 + 0.114048304354] > 1e-10] {
        Error["Wrong analytic integration of Laplace[]{2D} on a line"];
      }
      Print[{#3, #4}, Format
        "Errors with BF_Node on the triangle: Laplace %g, Helmholtz %g"];
      Test[!(#3 < 1e-10)] {
        Error["Wrong analytic integration of Laplace[]{3D} with BF_Node"];
      }
      Test[!(#4 < 1e-4)] {
        Error["Wrong analytic integration of Helmholtz[]{3D} with BF_Node"];
      }
      Test[!(#5 < 1e-10)] {
        Error["Wrong analytic integration of Laplace[]{3D} on an edge"];
      }
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name G2; Value { Term { [ {G2} ]; In Next; Jacobian J; } } }
      { Name V; Value { Term { [ {V} ]; In Edges; Jacobian J; } } }
      { Name errorV; Value { Term { [ Norm[{V} - exactV[]] ]; In Edges;
            Jacobian J; } } }
      If(Green != 2)
        { Name L; Value { Term { [ {L} ]; In Points; Jacobian J; } } }
        { Name errorL; Value { Term { [ Norm[{L} - exactL[]] ]; In Points;
              Jacobian J; } } }
      EndIf
      If(Green != 1)
        { Name H; Value { Term { [ {H} ]; In Points; Jacobian J; } } }
        { Name errorH; Value { Term { [ Norm[{H} - exactH[]] ]; In Points;
              Jacobian J; } } }
      EndIf
    }
  }
}

PostOperation {
  { Name P; NameOfPostProcessing P;
    Operation {
      Print[ G2, OnElementsOf Next, Format Table, File "laplace_2d.txt",
        StoreMaxInRegister 1, StoreMinInRegister 2 ];
      Print[ V, OnElementsOf Edges, Format Table, File "laplace_edge.txt" ];
      Print[ errorV, OnElementsOf Edges, Format Table, File "error_edge.txt",
        StoreMaxInRegister 5 ];
      If(Green != 2)
        Print[ L, OnElementsOf Points, Format Table, File "laplace_node.txt" ];
        Print[ errorL, OnElementsOf Points, Format Table, File "error.txt",
          StoreMaxInRegister 3 ];
      EndIf
      If(Green != 1)
        Print[ H, OnElementsOf Points, Format Table,
          File "helmholtz_node.txt" ];
        Print[ errorH, OnElementsOf Points, Format Table, File >> "error.txt",
          StoreMaxInRegister 4 ];
      EndIf
    }
  }
}
