/* The second-order nodal functions of the edges for the components of a vector
   (BF_NodeX_2E, BF_NodeY_2E, BF_NodeZ_2E): they are defined on the same
   elements as BF_Node_2E. They were ignored on the quadrangles (and the prisms
   and pyramids), without a message. On the mesh of node_xyz_2e.geo
   (quadrangles and triangles):

   gmsh node_xyz_2e.geo -2
   getdp node_xyz_2e.pro -solve Check

   the projection of the quadratic field u = (1 + x - 2 y + 3 x y + x^2,
   2 - x + y^2 - x y), which the functions contain, must be exact: the error
   must be a rounding error (error.txt). */

Group {
  Quadrangles = Region[1];
  Triangles = Region[2];
  Omega = Region[{Quadrangles, Triangles}];
}

Function {
  u[] = Vector[1 + X[] - 2*Y[] + 3*X[]*Y[] + X[]^2,
               2 - X[] + Y[]^2 - X[]*Y[], 0];
}

FunctionSpace {
  { Name H1; Type Vector;
    BasisFunction {
      { Name sx; NameOfCoef ux; Function BF_NodeX;
        Support Omega; Entity NodesOf[All]; }
      { Name sy; NameOfCoef uy; Function BF_NodeY;
        Support Omega; Entity NodesOf[All]; }
      { Name sx2; NameOfCoef ux2; Function BF_NodeX_2E;
        Support Omega; Entity EdgesOf[All]; }
      { Name sy2; NameOfCoef uy2; Function BF_NodeY_2E;
        Support Omega; Entity EdgesOf[All]; }
    }
  }
}

Jacobian {
  { Name Sur; Case { { Region All; Jacobian Sur; } } }
}

Integration {
  { Name I; Case { { Type Gauss; Case {
    { GeoElement Quadrangle; NumberOfPoints 7; }
    { GeoElement Triangle; NumberOfPoints 7; } } } } }
}

Formulation {
  { Name Projection; Type FemEquation;
    Quantity { { Name v; Type Local; NameOfSpace H1; } }
    Equation {
      Integral { [ Dof{v}, {v} ]; In Omega; Jacobian Sur; Integration I; }
      Integral { [ -u[], {v} ]; In Omega; Jacobian Sur; Integration I; }
    }
  }
}

PostProcessing {
  { Name Projection; NameOfFormulation Projection;
    Quantity {
      { Name e0; Value { Integral { [ SquNorm[{v} - u[]] ];
            In Omega; Jacobian Sur; Integration I; } } }
      { Name n0; Value { Integral { [ SquNorm[u[]] ];
            In Omega; Jacobian Sur; Integration I; } } }
      { Name v; Value { Term { [ {v} ]; In Omega; Jacobian Sur; } } }
    }
  }
}

PostOperation {
  { Name Projection; NameOfPostProcessing Projection;
    Operation {
      Print[ e0[Omega], OnGlobal, Format Table, File "error.txt",
        StoreInVariable $e0 ];
      Print[ n0[Omega], OnGlobal, Format Table, File > "error.txt",
        StoreInVariable $n0 ];
      // in a quadrangle and in a triangle
      Print[ v, OnPoint {0.2, 0.3, 0}, Format Table, File > "error.txt" ];
      Print[ v, OnPoint {0.8, 0.6, 0}, Format Table, File > "error.txt" ];
    }
  }
}

Resolution {
  { Name Check;
    System { { Name A; NameOfFormulation Projection; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      PostOperation[Projection];
      Test[$e0 > 1e-24 * $n0] {
        Error["The second-order functions do not contain u (see error.txt)"];
      }
    }
  }
}
