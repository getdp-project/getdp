/* The second-order edge functions BF_Edge_2E on prisms and pyramids: they were
   ignored there, without a message, so that the second-order edge elements
   were of first order on the prisms and the pyramids, and not conforming on
   the edges shared with tetrahedra or hexahedra. On the meshes of
   prism_node_2f.geo (hexahedra and prisms) and pyramids.geo (hexahedra,
   pyramids and tetrahedra):

   gmsh prism_node_2f.geo -3
   getdp edge_2e.pro -msh prism_node_2f.msh -solve Check
   gmsh pyramids.geo -3 -setnumber n 2
   getdp edge_2e.pro -msh pyramids.msh -solve Check

   the projection in H(curl) of the linear field u = (1 + 2 y - z, x + 3 z,
   2 x - y + z), curl u = (-4, -3, -1), which BF_Edge and BF_Edge_2E contain on
   these meshes, must be exact: the errors on u and curl u (error.txt) must be
   rounding errors. The error on u (L2 norm) was 0.26 on the first mesh and
   0.06 on the second one. */

Group {
  Omega = Region[{1, 2}];
}

Function {
  u[] = Vector[1 + 2*Y[] - Z[], X[] + 3*Z[], 2*X[] - Y[] + Z[]];
  curlu[] = Vector[-4, -3, -1];
}

FunctionSpace {
  { Name Hcurl; Type Form1;
    BasisFunction {
      { Name se; NameOfCoef ve; Function BF_Edge;
        Support Omega; Entity EdgesOf[All]; }
      { Name se2; NameOfCoef ve2; Function BF_Edge_2E;
        Support Omega; Entity EdgesOf[All]; }
    }
  }
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Vol; } } }
}

Formulation {
  { Name Projection; Type FemEquation;
    Quantity { { Name v; Type Local; NameOfSpace Hcurl; } }
    Equation {
      Integral { [ Dof{d v}, {d v} ]; In Omega; Jacobian Vol; Integration Auto; }
      Integral { [ -curlu[], {d v} ]; In Omega; Jacobian Vol; Integration Auto; }
      Integral { [ Dof{v}, {v} ]; In Omega; Jacobian Vol; Integration Auto; }
      Integral { [ -u[], {v} ]; In Omega; Jacobian Vol; Integration Auto; }
    }
  }
}

PostProcessing {
  { Name Projection; NameOfFormulation Projection;
    Quantity {
      { Name e0; Value { Integral { [ SquNorm[{v} - u[]] ];
            In Omega; Jacobian Vol; Integration Auto; } } }
      { Name e1; Value { Integral { [ SquNorm[{d v} - curlu[]] ];
            In Omega; Jacobian Vol; Integration Auto; } } }
      { Name n0; Value { Integral { [ SquNorm[u[]] ];
            In Omega; Jacobian Vol; Integration Auto; } } }
    }
  }
}

PostOperation {
  { Name Projection; NameOfPostProcessing Projection;
    Operation {
      Print[ e0[Omega], OnGlobal, Format Table, File > "error.txt",
        StoreInVariable $e0 ];
      Print[ e1[Omega], OnGlobal, Format Table, File > "error.txt",
        StoreInVariable $e1 ];
      Print[ n0[Omega], OnGlobal, Format Table, File > "error.txt",
        StoreInVariable $n0 ];
    }
  }
}

Resolution {
  { Name Check;
    System { { Name A; NameOfFormulation Projection; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      PostOperation[Projection];
      Test[$e0 > 1e-20 * $n0 || $e1 > 1e-20 * $n0] {
        Error["BF_Edge and BF_Edge_2E do not contain u (see error.txt)"];
      }
    }
  }
}
