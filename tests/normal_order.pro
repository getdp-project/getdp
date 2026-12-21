/* Normal[] on elements of any order: the quadrangles of order 2 with 8 nodes
   and all the elements of order 3 or 4 were left out ("Normal computation not
   done (yet)"). On the mesh of normal_order.geo:

   gmsh normal_order.geo -2 -order 3
   getdp normal_order.pro -msh normal_order.msh -solve R

   the normal must be (1, 0, -1) / Sqrt[2] or its opposite in the plane z = x,
   and (4, 3, 0) / 5 or its opposite on the segment. getdp stops with an error
   if it is not. */

Group {
  Quadrangles = Region[1];
  Triangles = Region[2];
  Segment = Region[3];
  Omega = Region[{Quadrangles, Triangles, Segment}];
}

Function {
  n[Region[{Quadrangles, Triangles}]] = Vector[1, 0, -1] / Sqrt[2];
  n[Segment] = Vector[4, 3, 0] / 5;
}

Jacobian {
  { Name J; Case { { Region Segment; Jacobian Lin; }
                   { Region All; Jacobian Sur; } } }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name s; NameOfCoef u; Function BF_Node; Support Omega;
        Entity NodesOf[All]; }
    }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Omega; Jacobian J; Integration Auto; }
      Integral { [ -Fabs[Normal[] * n[]], {u} ]; In Omega; Jacobian J;
        Integration Auto; }
    }
  }
}

Resolution {
  { Name R;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      PostOperation[P];
      Test[ $e > 1e-12 ] {
        Error["Wrong Normal[]"];
      }
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name l; Value { Integral { [ {u} ];
            In Omega; Jacobian J; Integration Auto; } } }
      { Name e; Value { Integral {
            [ SquNorm[Fabs[Normal[] * n[]] - 1] + SquNorm[{u} - 1] ];
            In Omega; Jacobian J; Integration Auto; } } }
    }
  }
}

PostOperation {
  { Name P; NameOfPostProcessing P;
    Operation {
      // (the areas of the rectangles and the length of the segment)
      Print[ l[Quadrangles], OnGlobal, Format Table, File "normal_order.txt" ];
      Print[ l[Triangles], OnGlobal, Format Table, File > "normal_order.txt" ];
      Print[ l[Segment], OnGlobal, Format Table, File > "normal_order.txt" ];
      Print[ e[Omega], OnGlobal, Format Table, StoreInVariable $e ];
    }
  }
}
