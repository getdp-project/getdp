/* DeformMesh with a reference mesh in another file: the nodes of the mesh of
   the system are moved, from the positions of the reference mesh, and the
   search of the elements that contain a point must then be done on the moved
   mesh. It was done on the elements at their old positions (only the search
   of the reference mesh was reset), and the points of the moved mesh were not
   found. With two copies of the mesh of deform_mesh.geo:

   gmsh deform_mesh.geo -2
   gmsh deform_mesh.geo -2 -o deform_mesh_ref.msh
   getdp deform_mesh.pro -solve Check

   v = x is projected on the unit square, which is then moved by u = (1, 0):
   v is 0.25 at (1.25, 0.5) of the moved square (v.txt). */

Group { Omega = Region[1]; }

FunctionSpace {
  { Name Hu; Type Vector;
    BasisFunction {
      { Name sx; NameOfCoef ux; Function BF_NodeX;
        Support Omega; Entity NodesOf[All]; }
      { Name sy; NameOfCoef uy; Function BF_NodeY;
        Support Omega; Entity NodesOf[All]; }
    }
  }
  { Name Hv; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef vn; Function BF_Node;
        Support Omega; Entity NodesOf[All]; }
    }
  }
}

Jacobian { { Name J; Case { { Region All; Jacobian Sur; } } } }

Integration {
  { Name I; Case { { Type Gauss;
        Case { { GeoElement Quadrangle; NumberOfPoints 4; } } } } }
}

Formulation {
  { Name Projection; Type FemEquation;
    Quantity {
      { Name u; Type Local; NameOfSpace Hu; }
      { Name v; Type Local; NameOfSpace Hv; }
    }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Omega; Jacobian J; Integration I; }
      Integral { [ -Vector[1, 0, 0], {u} ];
        In Omega; Jacobian J; Integration I; }
      Integral { [ Dof{v}, {v} ]; In Omega; Jacobian J; Integration I; }
      Integral { [ -X[], {v} ]; In Omega; Jacobian J; Integration I; }
    }
  }
}

PostProcessing {
  { Name Projection; NameOfFormulation Projection;
    Quantity { { Name v; Value { Term { [ {v} ]; In Omega; Jacobian J; } } } }
  }
}

PostOperation {
  // (the first search of the elements is done on the mesh before it moves)
  { Name Before; NameOfPostProcessing Projection;
    Operation {
      Print[ v, OnPoint {0.25, 0.5, 0}, Format Table, File "v.txt" ];
    }
  }
  { Name After; NameOfPostProcessing Projection;
    Operation {
      Print[ v, OnPoint {1.25, 0.5, 0}, Format Table, File > "v.txt",
        StoreInVariable $v ];
    }
  }
}

Resolution {
  { Name Check;
    System {
      { Name A; NameOfFormulation Projection; }
      // (only to read the reference mesh)
      { Name R; NameOfFormulation Projection;
        NameOfMesh "deform_mesh_ref.msh"; }
    }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      PostOperation[Before];
      DeformMesh[A, u, NameOfMesh "deform_mesh_ref.msh"];
      PostOperation[After];
      Test[Abs[$v - 0.25] > 1e-12] {
        Error["v is not 0.25 at (1.25, 0.5) of the moved mesh (see v.txt)"];
      }
    }
  }
}
