/* The second-order nodal functions of the quadrangular facets on the prisms
   (BF_Node_2F and BF_GradNode_2F, #237): with BF_Node and BF_Node_2E they give
   on a prism all the products of a polynomial of degree 2 in the triangle and
   one of degree 2 along its height (and, with BF_Node_2V, all of Q2 on a
   hexahedron). They were ignored on the prisms, without a message, and the
   field was discontinuous through the facets between hexahedra and prisms. On
   the mesh of prism_node_2f.geo (hexahedra and prisms, extruded along z):

   gmsh prism_node_2f.geo -3
   getdp prism_node_2f.pro -solve Check

   the projection in H1 of u = (1 + x - 2 y + 3 x y + x^2 - 2 y^2)
   (1 + z - 3 z^2), which the functions contain, must be exact: the errors on
   u and grad u must be rounding errors. They were not, and the values on the
   two sides of a facet between a hexahedron and a prism (error.txt) were not
   equal. */

Group {
  Hexahedra = Region[1];
  Prisms = Region[2];
  Omega = Region[{Hexahedra, Prisms}];
}

Function {
  p[] = 1 + X[] - 2*Y[] + 3*X[]*Y[] + X[]^2 - 2*Y[]^2;
  q[] = 1 + Z[] - 3*Z[]^2;
  u[] = p[] * q[];
  gradu[] = Vector[(1 + 3*Y[] + 2*X[]) * q[], (-2 + 3*X[] - 4*Y[]) * q[],
                   p[] * (1 - 6*Z[])];
}

FunctionSpace {
  { Name H1; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node;
        Support Omega; Entity NodesOf[All]; }
      { Name se; NameOfCoef ue; Function BF_Node_2E;
        Support Omega; Entity EdgesOf[All]; }
      { Name sf; NameOfCoef uf; Function BF_Node_2F;
        Support Omega; Entity FacetsOf[All]; }
      { Name sv; NameOfCoef uv; Function BF_Node_2V;
        Support Hexahedra; Entity VolumesOf[All]; }
    }
  }
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Vol; } } }
}

Integration {
  { Name I; Case { { Type Gauss; Case {
    { GeoElement Hexahedron; NumberOfPoints 34; }
    { GeoElement Prism; NumberOfPoints 21; } } } } }
}

Formulation {
  { Name Projection; Type FemEquation;
    Quantity { { Name v; Type Local; NameOfSpace H1; } }
    Equation {
      Integral { [ Dof{d v}, {d v} ]; In Omega; Jacobian Vol; Integration I; }
      Integral { [ -gradu[], {d v} ]; In Omega; Jacobian Vol; Integration I; }
      Integral { [ Dof{v}, {v} ]; In Omega; Jacobian Vol; Integration I; }
      Integral { [ -u[], {v} ]; In Omega; Jacobian Vol; Integration I; }
    }
  }
}

PostProcessing {
  { Name Projection; NameOfFormulation Projection;
    Quantity {
      { Name e0; Value { Integral { [ SquNorm[{v} - u[]] ];
            In Omega; Jacobian Vol; Integration I; } } }
      { Name e1; Value { Integral { [ SquNorm[{d v} - gradu[]] ];
            In Omega; Jacobian Vol; Integration I; } } }
      { Name n0; Value { Integral { [ SquNorm[u[]] ];
            In Omega; Jacobian Vol; Integration I; } } }
      { Name v; Value { Term { [ {v} ]; In Omega; Jacobian Vol; } } }
    }
  }
}

PostOperation {
  { Name Projection; NameOfPostProcessing Projection;
    Operation {
      Print[ e0[Omega], OnGlobal, Format Table, File "error.txt",
        StoreInVariable $e0 ];
      Print[ e1[Omega], OnGlobal, Format Table, File > "error.txt",
        StoreInVariable $e1 ];
      Print[ n0[Omega], OnGlobal, Format Table, File > "error.txt",
        StoreInVariable $n0 ];
      // on the two sides of a facet between a hexahedron and a prism, and in
      // a prism
      Print[ v, OnPoint {0.499999, 0.25, 0.25}, Format Table,
        File > "error.txt" ];
      Print[ v, OnPoint {0.500001, 0.25, 0.25}, Format Table,
        File > "error.txt" ];
      Print[ v, OnPoint {0.7, 0.6, 0.8}, Format Table, File > "error.txt" ];
    }
  }
}

Resolution {
  { Name Check;
    System { { Name A; NameOfFormulation Projection; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      PostOperation[Projection];
      Test[$e0 > 1e-24 * $n0 || $e1 > 1e-24 * $n0] {
        Error["The second-order functions do not contain u (see error.txt)"];
      }
    }
  }
}
