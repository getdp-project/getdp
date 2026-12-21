/* BF_Volume and BF_VolumeZ on elements of order 2, on the mesh of
   bf_volume_order2.geo:

   gmsh bf_volume_order2.geo -3 -order 2
   getdp bf_volume_order2.pro -msh bf_volume_order2.msh -solve R

   The projections of 1 on BF_Volume and of 2 on BF_VolumeZ must be exact in
   each element, so that their integrals over each region are its measure and
   twice its measure. getdp stops with an error if one of them is off by more
   than 1e-8. */

Group {
  Lin = Region[1];
  Tri = Region[2];
  Qua = Region[3];
  Tet = Region[4];
  Hex = Region[5];
  Dom = Region[{Lin, Tri, Qua, Tet, Hex}];
}

Jacobian {
  { Name J; Case {
      { Region Lin; Jacobian Lin; }
      { Region Region[{Tri, Qua}]; Jacobian Sur; }
      { Region Region[{Tet, Hex}]; Jacobian Vol; } } }
}

Integration {
  { Name I; Case { { Type Gauss; Case {
          { GeoElement Line2; NumberOfPoints 3; }
          { GeoElement Triangle2; NumberOfPoints 6; }
          { GeoElement Quadrangle2; NumberOfPoints 4; }
          { GeoElement Tetrahedron2; NumberOfPoints 5; }
          { GeoElement Hexahedron2; NumberOfPoints 6; } } } } }
}

FunctionSpace {
  { Name S; Type Scalar;
    BasisFunction {
      { Name s; NameOfCoef q; Function BF_Volume; Support Dom;
        Entity VolumesOf[All]; }
    }
  }
  { Name V; Type Vector;
    BasisFunction {
      { Name v; NameOfCoef b; Function BF_VolumeZ; Support Dom;
        Entity VolumesOf[All]; }
    }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity {
      { Name q; Type Local; NameOfSpace S; }
      { Name b; Type Local; NameOfSpace V; }
    }
    Equation {
      Integral { [ Dof{q}, {q} ]; In Dom; Jacobian J; Integration I; }
      Integral { [ -1, {q} ]; In Dom; Jacobian J; Integration I; }
      Integral { [ Dof{b}, {b} ]; In Dom; Jacobian J; Integration I; }
      Integral { [ -Vector[0, 0, 2], {b} ]; In Dom; Jacobian J; Integration I; }
    }
  }
}

// the measures of the regions 1 to 5
measures() = {3, 2, 1.5, 2, 1.5};

Resolution {
  { Name R; System { { Name A; NameOfFormulation F; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      For r In {1:5}
        PostOperation[Integrals~{r}];
        Test[Fabs[#1 / measures(r - 1) - 1] > 1e-8 ||
          Fabs[#2 / measures(r - 1) - 2] > 1e-8 || Fabs[#3] > 1e-8] {
          Error["Wrong projection on BF_Volume or BF_VolumeZ of order 2"];
        }
      EndFor
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name q; Value { Integral { [ {q} ]; In Dom; Jacobian J;
            Integration I; } } }
      { Name b; Value { Integral { [ CompZ[{b}] ]; In Dom; Jacobian J;
            Integration I; } } }
      { Name e; Value { Integral { [ ({q} - 1)^2 + SquNorm[{b} - Vector[0, 0, 2]] ];
            In Dom; Jacobian J; Integration I; } } }
    }
  }
}

PostOperation {
  For r In {1:5}
    { Name Integrals~{r}; NameOfPostProcessing P; Format Table;
      Operation {
        Print[ q[Region[r]], OnGlobal, File Sprintf("bf_volume_order2_%g.txt", r),
          StoreInRegister 1 ];
        Print[ b[Region[r]], OnGlobal,
          File > Sprintf("bf_volume_order2_%g.txt", r), StoreInRegister 2 ];
        Print[ e[Region[r]], OnGlobal,
          File > Sprintf("bf_volume_order2_%g.txt", r), StoreInRegister 3 ];
        Print[ {#1, #2, #3},
          Format Sprintf("Region %g: integrals %%.10g, %%.10g, error %%.3g", r) ];
      }
    }
  EndFor
}
