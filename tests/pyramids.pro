/* Second-order edge and nodal elements on pyramids (#227), on the meshes of
   pyramids.geo (of order 1 or 2):

   getdp pyramids.pro -msh pyramids.msh -solve MagSta_a

   Magnetostatics of a cube with a remanent flux density br = (z, x, y), without
   currents and with n x h = 0 on the boundary, in the vector potential a with
   the second-order edge elements without the gradients (the tree gauge removes
   those of the nodal functions; BF_Edge_2E, BF_Edge_3F_c and, outside the
   tetrahedra, BF_Edge_3V_f are left out). As div br = 0 the exact solution is
   b = br, linear, which the second-order elements must give exactly. They did
   not on the pyramids, which had no interior functions BF_Edge_3V_a..f and
   whose rational functions were integrated approximately by the quadratures
   for polynomials; nor on the second-order pyramids, where the functions of
   the triangular facets were built from the Lagrange functions of the
   second-order nodes.

   getdp pyramids.pro -msh pyramids.msh -solve Projection

   The projection of a polynomial of degree 2 on the second-order nodal
   functions, which must give it, and its gradient, exactly. On second-order
   pyramids BF_Node_2E and BF_Node_2F were also built from the Lagrange
   functions of the second-order nodes. */

Group {
  Hexahedra = Region[1];
  Tetrahedra = Region[2]; // and pyramids
  Domain = Region[{Hexahedra, Tetrahedra}];
}

Function {
  nu[] = 1;
  br[] = Vector[Z[], X[], Y[]];
  p[] = 1 + X[] - 2 * Y[] + 3 * X[] * Y[] + X[]^2 - 2 * Y[]^2 +
    Z[] * (2 - X[] + 3 * Y[]) - 4 * Z[]^2;
  dp[] = Vector[1 + 3 * Y[] + 2 * X[] - Z[], -2 + 3 * X[] - 4 * Y[] + 3 * Z[],
    2 - X[] + 3 * Y[] - 8 * Z[]];
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Vol; } } }
}

Constraint {
  { Name Gauge; Case { { Region Domain; Value 0; } } }
}

FunctionSpace {
  { Name Hcurl_a; Type Form1;
    BasisFunction {
      { Name se; NameOfCoef ae; Function BF_Edge;
        Support Domain; Entity EdgesOf[All]; }
      { Name sfa; NameOfCoef afa; Function BF_Edge_3F_a;
        Support Domain; Entity FacetsOf[All]; }
      { Name sfb; NameOfCoef afb; Function BF_Edge_3F_b;
        Support Domain; Entity FacetsOf[All]; }
      { Name sfd; NameOfCoef afd; Function BF_Edge_3F_d;
        Support Domain; Entity FacetsOf[All]; }
      { Name sva; NameOfCoef ava; Function BF_Edge_3V_a;
        Support Domain; Entity VolumesOf[All]; }
      { Name svb; NameOfCoef avb; Function BF_Edge_3V_b;
        Support Domain; Entity VolumesOf[All]; }
      { Name svc; NameOfCoef avc; Function BF_Edge_3V_c;
        Support Domain; Entity VolumesOf[All]; }
      { Name svd; NameOfCoef avd; Function BF_Edge_3V_d;
        Support Domain; Entity VolumesOf[All]; }
      { Name sve; NameOfCoef ave; Function BF_Edge_3V_e;
        Support Domain; Entity VolumesOf[All]; }
      { Name svf; NameOfCoef avf; Function BF_Edge_3V_f;
        Support Tetrahedra; Entity VolumesOf[All]; }
    }
    Constraint {
      { NameOfCoef ae; EntityType EdgesOfTreeIn; NameOfConstraint Gauge; }
    }
  }
  { Name Hgrad_v; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef vn; Function BF_Node_1N;
        Support Domain; Entity NodesOf[All]; }
      { Name se; NameOfCoef ve; Function BF_Node_2E;
        Support Domain; Entity EdgesOf[All]; }
      { Name sf; NameOfCoef vf; Function BF_Node_2F;
        Support Domain; Entity FacetsOf[All]; }
      { Name sv; NameOfCoef vv; Function BF_Node_2V;
        Support Hexahedra; Entity VolumesOf[All]; }
    }
  }
}

Formulation {
  { Name MagSta_a; Type FemEquation;
    Quantity {
      { Name a; Type Local; NameOfSpace Hcurl_a; }
    }
    Equation {
      Integral { [ nu[] * Dof{d a}, {d a} ];
        In Domain; Jacobian Vol; Integration Auto; }
      Integral { [ -nu[] * br[], {d a} ];
        In Domain; Jacobian Vol; Integration Auto; }
    }
  }
  { Name Projection; Type FemEquation;
    Quantity {
      { Name v; Type Local; NameOfSpace Hgrad_v; }
    }
    Equation {
      Integral { [ Dof{v}, {v} ];
        In Domain; Jacobian Vol; Integration Auto; }
      Integral { [ -p[], {v} ];
        In Domain; Jacobian Vol; Integration Auto; }
    }
  }
}

PostProcessing {
  { Name MagSta_a; NameOfFormulation MagSta_a;
    Quantity {
      { Name b2; Value { Integral { [ SquNorm[{d a}] ];
            In Domain; Jacobian Vol; Integration Auto; } } }
      { Name error2; Value { Integral { [ SquNorm[{d a} - br[]] ];
            In Domain; Jacobian Vol; Integration Auto; } } }
      { Name norm2; Value { Integral { [ SquNorm[br[]] ];
            In Domain; Jacobian Vol; Integration Auto; } } }
    }
  }
  { Name Projection; NameOfFormulation Projection;
    Quantity {
      { Name error2; Value { Integral { [ SquNorm[{v} - p[]] ];
            In Domain; Jacobian Vol; Integration Auto; } } }
      { Name derror2; Value { Integral { [ SquNorm[{d v} - dp[]] ];
            In Domain; Jacobian Vol; Integration Auto; } } }
    }
  }
}

PostOperation {
  { Name Check; NameOfPostProcessing MagSta_a;
    Operation {
      Print[ b2[Hexahedra], OnGlobal, Format Table, File "pyramids.txt" ];
      Print[ b2[Tetrahedra], OnGlobal, Format Table, File > "pyramids.txt" ];
      Print[ norm2[Domain], OnGlobal, Format Table, File "",
        StoreInVariable $n ];
      Print[ error2[Hexahedra], OnGlobal, Format Table, File "",
        StoreInVariable $h ];
      Print[ error2[Tetrahedra], OnGlobal, Format Table, File "",
        StoreInVariable $t ];
      Print[ {Sqrt[$h / $n], Sqrt[$t / $n]}, Format
        "b: relative error %.1e in the hexahedra, %.1e in the tetrahedra and pyramids" ];
    }
  }
  { Name CheckProjection; NameOfPostProcessing Projection;
    Operation {
      Print[ error2[Domain], OnGlobal, Format Table, File "",
        StoreInVariable $e ];
      Print[ derror2[Domain], OnGlobal, Format Table, File "",
        StoreInVariable $d ];
      Print[ {Sqrt[$e], Sqrt[$d]}, Format
        "v: error %.1e, %.1e for its gradient" ];
    }
  }
}

Resolution {
  { Name MagSta_a;
    System { { Name A; NameOfFormulation MagSta_a; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      PostOperation[Check];
      Test[$h > 1e-20 * $n || $t > 1e-20 * $n] {
        Error["The second-order edge elements do not give the linear b"];
      }
    }
  }
  { Name Projection;
    System { { Name A; NameOfFormulation Projection; } }
    Operation {
      Generate[A]; Solve[A];
      PostOperation[CheckProjection];
      Test[$e > 1e-20 || $d > 1e-20] {
        Error["The second-order nodal elements do not give the polynomial"];
      }
    }
  }
}
