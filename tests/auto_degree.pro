/* The degree of the quadrature of Integration Auto (the default integration),
   in three cases where it was too small. In each case the matrix of a
   projection, (u, v) + (d u, d v), is integrated in two ways that must give
   the same solution up to rounding errors: the comparison stops getdp with an
   error otherwise.

   gmsh parallel.geo -2 -clscale 4
   getdp auto_degree.pro -msh parallel.msh -solve Axi

   Axisymmetric Jacobian (VolAxi), second-order nodal functions on triangles:
   Integration Auto against a quadrature that is more accurate than needed.
   The radius, which multiplies the integrand, was not counted in its degree:
   the solutions differed by 3e-5.

   gmsh auto_degree.geo -2 -order 2
   getdp auto_degree.pro -msh auto_degree.msh -solve Curved

   Curved triangles of order 2: BF_Node (Form0) against BF_PerpendicularEdge
   (Form1P), which is the same function, of the order of the mesh, along z;
   both with Integration Auto. BF_Node alone was given the order of the mesh:
   the solutions differed by 3e-5.

   gmsh legendre.geo -2 -setnumber shape 5
   getdp auto_degree.pro -msh legendre.msh -solve Edges

   Quadrangles, the functions of BF_HcurlLegendre of order 2 of the edges
   alone (Entity EdgesOf): Integration Auto against a quadrature that is more
   accurate than needed. The functions of the edges were given their degree on
   the triangles, one less than on the quadrangles: the solutions differed by
   1e-4. */

Group {
  Omega = Region[1];
}

Function {
  f[] = 1 + X[] + Y[]^2;
  g[] = Vector[1 + Y[], X[]^2, 0];
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Vol; } } }
  { Name VolAxi; Case { { Region All; Jacobian VolAxi; } } }
}

Integration {
  { Name Int;
    Case {
      { Type Gauss;
        Case {
          { GeoElement Triangle; NumberOfPoints 16; }
          { GeoElement Triangle2; NumberOfPoints 16; }
        }
      }
    }
  }
  { Name IntQ;
    Case {
      { Type GaussLegendre;
        Case {
          { GeoElement Quadrangle; NumberOfPoints 36; }
        }
      }
    }
  }
}

FunctionSpace {
  For i In {1:2}
    { Name Axi~{i}; Type Form0;
      BasisFunction {
        { Name sn; NameOfCoef un; Function BF_Node; Support Omega;
          Entity NodesOf[All]; }
        { Name se; NameOfCoef ue; Function BF_Node_2E; Support Omega;
          Entity EdgesOf[All]; }
      }
    }
    { Name Edges~{i}; Type Form1;
      BasisFunction {
        { Name se; NameOfCoef ue; Function BF_HcurlLegendre; Order 2;
          Support Omega; Entity EdgesOf[All]; }
      }
    }
  EndFor
  { Name Curved_1; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node; Support Omega;
        Entity NodesOf[All]; }
    }
  }
  { Name Curved_2; Type Form1P;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_PerpendicularEdge; Support Omega;
        Entity NodesOf[All]; }
    }
  }
}

Formulation {
  // (the right-hand sides, which do not matter here, have the same
  // quadrature in the two formulations of each case)
  { Name Axi_1; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace Axi_1; } }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Omega; Jacobian VolAxi; Integration Int; }
      Integral { [ Dof{d u}, {d u} ]; In Omega; Jacobian VolAxi;
        Integration Int; }
      Integral { [ -f[], {u} ]; In Omega; Jacobian VolAxi; Integration Int; }
    }
  }
  { Name Axi_2; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace Axi_2; } }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Omega; Jacobian VolAxi; Integration Auto; }
      Integral { [ Dof{d u}, {d u} ]; In Omega; Jacobian VolAxi;
        Integration Auto; }
      Integral { [ -f[], {u} ]; In Omega; Jacobian VolAxi; Integration Int; }
    }
  }
  { Name Curved_1; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace Curved_1; } }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Omega; Jacobian Vol; Integration Auto; }
      Integral { [ Dof{d u}, {d u} ]; In Omega; Jacobian Vol;
        Integration Auto; }
      Integral { [ -f[], {u} ]; In Omega; Jacobian Vol; Integration Int; }
    }
  }
  { Name Curved_2; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace Curved_2; } }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Omega; Jacobian Vol; Integration Auto; }
      Integral { [ Dof{d u}, {d u} ]; In Omega; Jacobian Vol;
        Integration Auto; }
      Integral { [ -Vector[0, 0, f[]], {u} ]; In Omega; Jacobian Vol;
        Integration Int; }
    }
  }
  { Name Edges_1; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace Edges_1; } }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Omega; Jacobian Vol; Integration IntQ; }
      Integral { [ Dof{d u}, {d u} ]; In Omega; Jacobian Vol; Integration IntQ; }
      Integral { [ -g[], {u} ]; In Omega; Jacobian Vol; Integration IntQ; }
    }
  }
  { Name Edges_2; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace Edges_2; } }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Omega; Jacobian Vol; Integration Auto; }
      Integral { [ Dof{d u}, {d u} ]; In Omega; Jacobian Vol;
        Integration Auto; }
      Integral { [ -g[], {u} ]; In Omega; Jacobian Vol; Integration IntQ; }
    }
  }
}

Macro Compare
  Generate[A_1]; Solve[A_1]; CopySolution[A_1, "x_1"];
  Generate[A_2]; Solve[A_2]; CopySolution[A_2, "x_2"];
  GetNormSolution[A_2, $norm];
  AddVector[A_2, 1, "x_2", -1, "x_1", "diff"];
  CopySolution["diff", A_2];
  GetNormSolution[A_2, $diff];
  Print[{$diff / $norm}, Format "Relative difference: %g"];
  Test[$diff > 1e-10 * $norm] {
    Error["The two solutions differ"];
  }
  CopySolution["x_2", A_2];
  SaveSolution[A_2];
Return

Resolution {
  { Name Axi;
    System {
      { Name A_1; NameOfFormulation Axi_1; }
      { Name A_2; NameOfFormulation Axi_2; }
    }
    Operation { Call Compare; PostOperation[Axi]; }
  }
  { Name Curved;
    System {
      { Name A_1; NameOfFormulation Curved_1; }
      { Name A_2; NameOfFormulation Curved_2; }
    }
    Operation { Call Compare; PostOperation[Curved]; }
  }
  { Name Edges;
    System {
      { Name A_1; NameOfFormulation Edges_1; }
      { Name A_2; NameOfFormulation Edges_2; }
    }
    Operation { Call Compare; PostOperation[Edges]; }
  }
}

// (the integral of the square of the second solution, in norm.txt)
PostProcessing {
  { Name Axi; NameOfFormulation Axi_2; NameOfSystem A_2;
    Quantity {
      { Name n; Value { Integral { [ SquNorm[{u}] ]; In Omega; Jacobian VolAxi;
            Integration Int; } } }
    }
  }
  { Name Curved; NameOfFormulation Curved_2; NameOfSystem A_2;
    Quantity {
      { Name n; Value { Integral { [ SquNorm[{u}] ]; In Omega; Jacobian Vol;
            Integration Int; } } }
    }
  }
  { Name Edges; NameOfFormulation Edges_2; NameOfSystem A_2;
    Quantity {
      { Name n; Value { Integral { [ SquNorm[{u}] ]; In Omega; Jacobian Vol;
            Integration IntQ; } } }
    }
  }
}

PostOperation {
  { Name Axi; NameOfPostProcessing Axi;
    Operation { Print[ n[Omega], OnGlobal, Format Table, File "norm.txt" ]; }
  }
  { Name Curved; NameOfPostProcessing Curved;
    Operation { Print[ n[Omega], OnGlobal, Format Table, File > "norm.txt" ]; }
  }
  { Name Edges; NameOfPostProcessing Edges;
    Operation { Print[ n[Omega], OnGlobal, Format Table, File "norm.txt" ]; }
  }
}
