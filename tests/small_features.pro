/* Features that no other test uses, on the meshes of small_features.geo:

   gmsh small_features.geo -3
   getdp small_features.pro -solve Check

   - SubRegion2 with WithConstant in a tree of edges: on the face x = 1 of a
     cube of 2 x 2 x 2 hexahedra, the edges along which z is constant are 3
     rows of 2 edges along y, without loop: they must all be in the tree. The
     edges of the tree have the value 1, thus the component along y of the
     field is 2 or -2 in the middle of each of the 6 edges;
   - Collocation: the integral of x^2 with the vertices as points, 1/2 on the
     unit square made of two triangles and 3/8 on the unit segment made of two
     lines;
   - NormalG on the quadrangle z = 5 + h x y: the unit vector along
     (-h y, -h x, 1) at each point;
   - DyadicProduct[a, b] * c = a (b . c);
   - SetQuadraturePointValue and QuadraturePointValue: a value computed in a
     term and used in another one;
   - ValueFromFile, ReadTable with a value for the name of the file (used by
     ValueFromTable), GetRank, and CopySolution, CopyRightHandSide,
     CopyResidual and CopyIncrement with a list and SendToServer.

   getdp stops with an error if a value is wrong. */

Group {
  Cube = Region[1];
  Side = Region[2];
  Triangles = Region[3];
  Line = Region[4];
  Warped = Region[5];
  Edge = Region[6];
  // (EdgesOfTreeIn must start on something)
  Nothing = Region[{}];
}

Function {
  h = 0.4;
  a[] = Vector[1, 2, 3];
  b[] = Vector[-1, 4, 2];
  c[] = Vector[5, 1, -2];
  value[] = 1 + X[] * Y[];
}

Jacobian {
  { Name J;
    Case {
      { Region Cube; Jacobian Vol; }
      { Region Region[{Line, Edge}]; Jacobian Lin; }
      { Region All; Jacobian Sur; }
    }
  }
}

Integration {
  { Name I;
    Case { { Type Gauss;
        Case {
          { GeoElement Triangle; NumberOfPoints 3; }
          { GeoElement Quadrangle; NumberOfPoints 4; }
          { GeoElement Hexahedron; NumberOfPoints 6; }
        } } }
  }
  { Name Vertices;
    Case { { Type Collocation;
        Case {
          { GeoElement Line; NumberOfPoints 2; }
          { GeoElement Triangle; NumberOfPoints 3; }
        } } }
  }
}

Constraint {
  { Name Tree;
    Case { { Region Cube; SubRegion Nothing; Value 1;
        SubRegion2 Region[Side, WithConstant Z]; } }
  }
}

FunctionSpace {
  { Name HcurlTree; Type Form1;
    BasisFunction {
      { Name se; NameOfCoef ae; Function BF_Edge; Support Cube;
        Entity EdgesOf[All]; }
    }
    Constraint {
      { NameOfCoef ae; EntityType EdgesOfTreeIn; EntitySubType StartingOn;
        NameOfConstraint Tree; }
    }
  }
  { Name Hgrad; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node; Support Triangles;
        Entity NodesOf[All]; }
    }
  }
}

Formulation {
  { Name Tree; Type FemEquation;
    Quantity { { Name a; Type Local; NameOfSpace HcurlTree; } }
    Equation {
      Integral { [ Dof{a}, {a} ]; In Cube; Jacobian J; Integration I; }
    }
  }
  { Name Values; Type FemEquation; // u = 2
    Quantity { { Name u; Type Local; NameOfSpace Hgrad; } }
    Equation {
      Integral { [ SetQuadraturePointValue[value[], 1] * Dof{u}, {u} ];
        In Triangles; Jacobian J; Integration I; }
      Integral { [ -2 * QuadraturePointValue[1], {u} ];
        In Triangles; Jacobian J; Integration I; }
    }
  }
}

Resolution {
  { Name Check;
    System {
      { Name T; NameOfFormulation Tree; }
      { Name V; NameOfFormulation Values; }
    }
    Operation {
      Generate[T]; Solve[T]; SaveSolution[T];
      ReadTable["small_features_table_%g.txt", "table", 3 + 4];

      InitSolution[V]; Generate[V]; Solve[V]; SaveSolution[V];
      PostOperation[Checks];
      Test[Norm[$u - 2] > 1e-10] {
        Error["Wrong value with QuadraturePointValue"]; }
      Test[Norm[$triangles - 1/2] > 1e-12 || Norm[$line - 3/8] > 1e-12] {
        Error["Wrong integral with Collocation"]; }
      Test[$normal > 1e-12] { Error["Wrong value of NormalG"]; }

      // the lists of the solution and of the right-hand side: M u = b
      CopySolution[V, x(), SendToServer "Solution"];
      CopyRightHandSide[V, rhs(), SendToServer "Right-hand side"];
      CopyResidual[V, res(), SendToServer "Residual"];
      CopyIncrement[V, dx(), SendToServer "Increment"];
      CreateSolution[V]; // (a zero solution)
      GetNormSolution[V, $zero];
      CopySolution[x(), V];
      GetNormSolution[V, $norm]; // (4 nodes)
      Test[$zero > 1e-12 || Norm[$norm - 4] > 1e-10] {
        Error["Wrong solution copied from a list"]; }

      Test[Norm[DyadicProduct[a[], b[]] * c[] - a[] * (b[] * c[])] > 1e-12] {
        Error["Wrong value of DyadicProduct"]; }
      Test[Norm[ValueFromFile[]{"small_features_value.txt"} - 3.25] > 1e-12] {
        Error["Wrong value of ValueFromFile"]; }
      Test[GetRank[] != MPI_Rank] { Error["Wrong value of GetRank"]; }

      PostOperation[Tree];
      For i In {0:1}
        For j In {0:2}
          Test[Norm[$ay~{i}~{j} - 2] > 1e-9] {
            Error["An edge of WithConstant is not in the tree"]; }
        EndFor
      EndFor
    }
  }
}

PostProcessing {
  { Name Tree; NameOfFormulation Tree;
    Quantity {
      { Name ay; Value { Term { [ Norm[CompY[{a}]] ]; In Cube; Jacobian J; } } }
    }
  }
  { Name Checks; NameOfFormulation Values;
    Quantity {
      { Name u; Value { Term { [ {u} ]; In Triangles; Jacobian J; } } }
      { Name x2;
        Value { Integral { [ X[]^2 ]; In Region[{Triangles, Line}]; Jacobian J;
            Integration Vertices; } } }
      { Name normal; // (0, whatever the orientation of the element)
        Value { Integral {
            [ 1 - Norm[NormalG[] * Unit[Vector[-h * Y[], -h * X[], 1]]] ];
            In Warped; Jacobian J; Integration I; } } }
      { Name table;
        Value { Term { [ ValueFromTable[-1]{"table"} ]; In Edge;
            Jacobian J; } } }
    }
  }
}

PostOperation {
  { Name Tree; NameOfPostProcessing Tree;
    Operation {
      For i In {0:1}
        For j In {0:2}
          Print[ ay, OnPoint { 1, 0.25 + 0.5 * i, 0.5 * j }, Format Table,
            File >> "small_features_tree.txt", StoreInVariable $ay~{i}~{j} ];
        EndFor
      EndFor
    }
  }
  { Name Checks; NameOfPostProcessing Checks;
    Operation {
      Print[ u, OnPoint { 0.3, 0.6, 3 }, Format Table, StoreInVariable $u,
        File "small_features_u.txt" ];
      Print[ x2[Triangles], OnGlobal, Format Table, StoreInVariable $triangles,
        File > "small_features_u.txt" ];
      Print[ x2[Line], OnGlobal, Format Table, StoreInVariable $line,
        File > "small_features_u.txt" ];
      Print[ normal[Warped], OnGlobal, Format Table, StoreInVariable $normal,
        File "" ];
      Print[ table, OnRegion NodesOf[Edge], Format NodeTable,
        File "small_features_nodes.txt" ];
    }
  }
}
