/* DeformMesh with a single scalar quantity, on the mesh of
   on_positive_side.geo:

   gmsh on_positive_side.geo -2
   getdp deform_mesh_scalar.pro -msh on_positive_side.msh -solve Check

   The quantity is the displacement along x: with a displacement of 1 the
   integral of x over the domain (of area 9) grows by 9, and those of y and z
   do not change (the nodes were also moved along y and z, the second and the
   third quantities, which are not given, being taken as the first one). */

Group {
  Domain = Region[{1, 2}];
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Sur; } } }
}

Integration {
  { Name Int;
    Case { { Type Gauss; Case { { GeoElement Triangle; NumberOfPoints 3; } } } }
  }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name s; NameOfCoef u; Function BF_Node;
        Support Domain; Entity NodesOf[All]; }
    }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name ux; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{ux}, {ux} ]; In Domain; Jacobian Vol; Integration Int; }
      Integral { [ -1, {ux} ]; In Domain; Jacobian Vol; Integration Int; }
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name x; Value { Integral { [ X[] ]; In Domain; Jacobian Vol;
            Integration Int; } } }
      { Name y; Value { Integral { [ Y[] ]; In Domain; Jacobian Vol;
            Integration Int; } } }
      { Name z; Value { Integral { [ Z[] ]; In Domain; Jacobian Vol;
            Integration Int; } } }
    }
  }
}

PostOperation {
  For i In {0:1}
    { Name P~{i}; NameOfPostProcessing P;
      Operation {
        Print[ x[Domain], OnGlobal, Format Table, StoreInVariable $x~{i},
          File Sprintf["x_%g.txt", i] ];
        Print[ y[Domain], OnGlobal, Format Table, StoreInVariable $y~{i},
          File Sprintf["y_%g.txt", i] ];
        Print[ z[Domain], OnGlobal, Format Table, StoreInVariable $z~{i} ];
      }
    }
  EndFor
}

Resolution {
  { Name Check;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      PostOperation[P_0];
      DeformMesh[A, ux];
      PostOperation[P_1];
      Test[Fabs[$x_1 - $x_0 - 9] > 1e-8 || Fabs[$y_1 - $y_0] > 1e-8 ||
           Fabs[$z_1 - $z_0] > 1e-8] {
        Error["DeformMesh with one quantity did not only move the nodes along x"];
      }
    }
  }
}
