/* The second order facet functions on prisms and pyramids for the vectors
   (BF_NodeX/Y/Z_2F), the edges perpendicular to the plane
   (BF_PerpendicularEdge_2F) and the groups of facets (BF_GroupOfNodes_2F,
   BF_GroupOfPerpendicularEdges_2F): they were left out without a message,
   whereas BF_Node_2F has them. As for BF_Node_2F, the quadrangles only have
   one. On the mesh of facet_functions.geo:

   gmsh facet_functions.geo -3
   getdp facet_functions.pro -msh facet_functions.msh -solve R

   The projections of w in each of these spaces must be exact: w is a
   polynomial of degree 2 in the hexahedron, the pyramid and the tetrahedra,
   and one of degree 2 in (x, y) times one of degree 2 in z in the prisms. (The
   functions of the edges perpendicular to the plane are only defined in the
   prisms, extruded along z.)

   Also on this mesh:
   - the divergence of the projection of (x, y, z) on BF_Facet must be 3
     everywhere (it was 0 at the apex of the pyramid);
   - the functions of groups of one facet or one edge that were left out on some
     elements: the integral of BF_GroupOfNodes_3F on a triangle of area A must
     be A / 60, and the norms of BF_GroupOfEdges_2E and BF_GroupOfEdges_3F_a in
     the volumes those of BF_Edge_2E and BF_Edge_3F_a.

   getdp stops with an error if one of these is not true.

   With -setnumber per 1, on the prisms of legendre.geo (3D, shape 2, per 1), a
   function that is not in the spaces is projected, the unknowns at x = 1 being
   linked to those at x = 0: all the projections must be that of BF_Node,
   BF_Node_2E and BF_Node_2F, and be periodic. */

DefineConstant[ per = 0 ];

Group {
  If(per)
    Vol = Region[1];
    Prisms = Region[1];
    Left = Region[3];
    Right = Region[4];
    Groups = Region[{Left, Right}];
    Dom = Region[{Vol, Groups}];
    DomP = Region[{Vol, Groups}];
  Else
    Hexa = Region[1];
    Pyra = Region[2]; // and tetrahedra
    Prisms = Region[3];
    Vol = Region[{1:3}];
    Groups = Region[{4:7}]; // of one facet each
    Quadrangle1 = Region[6];
    Triangle1 = Region[7];
    Edge1 = Region[8];
    Dom = Region[{Vol, Groups, Edge1}];
    DomP = Region[{Prisms, Quadrangle1, Triangle1}];
  EndIf
}

Function {
  If(per)
    w[] = Cos[2*Pi*X[]] * Exp[Y[]] * Sin[3*Z[]] + Sin[2*Pi*X[]] * Y[] * Z[];
  Else
    p[] = 1 + X[] - 2*Y[] + 3*X[]*Y[] + X[]^2 - 2*Y[]^2;
    w[Region[{Hexa, Pyra}]] = p[] + Z[] * (2 - X[] + 3*Y[]) - 4*Z[]^2;
    w[Prisms] = p[] * (1 + Z[] - 3*Z[]^2);
  EndIf
}

Constraint {
  { Name Periodic; Case {
      If(per)
        { Region Right; Type Link; RegionRef Left; Coefficient 1;
          Function Vector[X[] - 1, Y[], Z[]]; }
      EndIf
    } }
  { Name Unit; Case {
      If(!per)
        { Region Quadrangle1; Value 1; }
        { Region Triangle1; Value 1; }
        { Region Edge1; Value 1; }
      EndIf
    } }
}

Jacobian {
  { Name J; Case { { Region Groups; Jacobian Sur; }
                   { Region All; Jacobian Vol; } } }
}

FunctionSpace {
  { Name V; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node;
        Support Dom; Entity NodesOf[All]; }
      { Name se; NameOfCoef ue; Function BF_Node_2E;
        Support Dom; Entity EdgesOf[All]; }
      { Name sf; NameOfCoef uf; Function BF_Node_2F;
        Support Dom; Entity FacetsOf[All]; }
      If(!per)
        { Name sv; NameOfCoef uv; Function BF_Node_2V;
          Support Hexa; Entity VolumesOf[All]; }
      EndIf
    }
    Constraint {
      { NameOfCoef un; EntityType NodesOf; NameOfConstraint Periodic; }
      { NameOfCoef ue; EntityType EdgesOf; NameOfConstraint Periodic; }
      { NameOfCoef uf; EntityType FacetsOf; NameOfConstraint Periodic; }
    }
  }
  { Name U; Type Vector;
    BasisFunction {
      { Name snx; NameOfCoef unx; Function BF_NodeX;
        Support Dom; Entity NodesOf[All]; }
      { Name sex; NameOfCoef uex; Function BF_NodeX_2E;
        Support Dom; Entity EdgesOf[All]; }
      { Name sfx; NameOfCoef ufx; Function BF_NodeX_2F;
        Support Dom; Entity FacetsOf[All]; }
      If(!per)
        { Name svx; NameOfCoef uvx; Function BF_NodeX_2V;
          Support Hexa; Entity VolumesOf[All]; }
      EndIf
      { Name sny; NameOfCoef uny; Function BF_NodeY;
        Support Dom; Entity NodesOf[All]; }
      { Name sey; NameOfCoef uey; Function BF_NodeY_2E;
        Support Dom; Entity EdgesOf[All]; }
      { Name sfy; NameOfCoef ufy; Function BF_NodeY_2F;
        Support Dom; Entity FacetsOf[All]; }
      If(!per)
        { Name svy; NameOfCoef uvy; Function BF_NodeY_2V;
          Support Hexa; Entity VolumesOf[All]; }
      EndIf
      { Name snz; NameOfCoef unz; Function BF_NodeZ;
        Support Dom; Entity NodesOf[All]; }
      { Name sez; NameOfCoef uez; Function BF_NodeZ_2E;
        Support Dom; Entity EdgesOf[All]; }
      { Name sfz; NameOfCoef ufz; Function BF_NodeZ_2F;
        Support Dom; Entity FacetsOf[All]; }
      If(!per)
        { Name svz; NameOfCoef uvz; Function BF_NodeZ_2V;
          Support Hexa; Entity VolumesOf[All]; }
      EndIf
    }
    Constraint {
      { NameOfCoef unx; EntityType NodesOf; NameOfConstraint Periodic; }
      { NameOfCoef uex; EntityType EdgesOf; NameOfConstraint Periodic; }
      { NameOfCoef ufx; EntityType FacetsOf; NameOfConstraint Periodic; }
      { NameOfCoef uny; EntityType NodesOf; NameOfConstraint Periodic; }
      { NameOfCoef uey; EntityType EdgesOf; NameOfConstraint Periodic; }
      { NameOfCoef ufy; EntityType FacetsOf; NameOfConstraint Periodic; }
      { NameOfCoef unz; EntityType NodesOf; NameOfConstraint Periodic; }
      { NameOfCoef uez; EntityType EdgesOf; NameOfConstraint Periodic; }
      { NameOfCoef ufz; EntityType FacetsOf; NameOfConstraint Periodic; }
    }
  }
  { Name A; Type Form1P;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_PerpendicularEdge;
        Support DomP; Entity NodesOf[All]; }
      { Name se; NameOfCoef ue; Function BF_PerpendicularEdge_2E;
        Support DomP; Entity EdgesOf[All]; }
      { Name sf; NameOfCoef uf; Function BF_PerpendicularEdge_2F;
        Support DomP; Entity FacetsOf[All]; }
    }
    Constraint {
      { NameOfCoef un; EntityType NodesOf; NameOfConstraint Periodic; }
      { NameOfCoef ue; EntityType EdgesOf; NameOfConstraint Periodic; }
      { NameOfCoef uf; EntityType FacetsOf; NameOfConstraint Periodic; }
    }
  }
  If(!per)
    { Name VG; Type Form0;
      BasisFunction {
        { Name sn; NameOfCoef un; Function BF_Node;
          Support Dom; Entity NodesOf[All]; }
        { Name se; NameOfCoef ue; Function BF_Node_2E;
          Support Dom; Entity EdgesOf[All]; }
        { Name sf; NameOfCoef uf; Function BF_Node_2F;
          Support Dom; Entity FacetsOf[All, Not Groups]; }
        { Name sg; NameOfCoef ug; Function BF_GroupOfNodes_2F;
          Support Dom; Entity GroupsOfFacetsOf[Groups]; }
        { Name sv; NameOfCoef uv; Function BF_Node_2V;
          Support Hexa; Entity VolumesOf[All]; }
      }
    }
    { Name AG; Type Form1P;
      BasisFunction {
        { Name sn; NameOfCoef un; Function BF_PerpendicularEdge;
          Support DomP; Entity NodesOf[All]; }
        { Name se; NameOfCoef ue; Function BF_PerpendicularEdge_2E;
          Support DomP; Entity EdgesOf[All]; }
        { Name sf; NameOfCoef uf; Function BF_PerpendicularEdge_2F;
          Support DomP; Entity FacetsOf[All, Not {Quadrangle1, Triangle1}]; }
        { Name sg; NameOfCoef ug; Function BF_GroupOfPerpendicularEdges_2F;
          Support DomP; Entity GroupsOfFacetsOf[{Quadrangle1, Triangle1}]; }
      }
    }
    { Name B; Type Form2;
      BasisFunction {
        { Name s; NameOfCoef b; Function BF_Facet; Support Vol;
          Entity FacetsOf[All]; }
      }
    }
    { Name T; Type Form0;
      BasisFunction {
        { Name s; NameOfCoef t; Function BF_GroupOfNodes_3F; Support Triangle1;
          Entity GroupsOfFacetsOf[Triangle1]; }
      }
      Constraint {
        { NameOfCoef t; EntityType GroupsOfFacetsOf; NameOfConstraint Unit; }
      }
    }
    // the function of an edge and the first one of a facet, and the same as
    // functions of a group (g)
    { Name E; Type Form1;
      BasisFunction {
        { Name se; NameOfCoef e; Function BF_Edge_2E; Support Vol;
          Entity EdgesOf[Edge1]; }
        { Name sf; NameOfCoef f; Function BF_Edge_3F_a; Support Vol;
          Entity FacetsOf[Quadrangle1]; }
      }
      Constraint {
        { NameOfCoef e; EntityType EdgesOf; NameOfConstraint Unit; }
        { NameOfCoef f; EntityType FacetsOf; NameOfConstraint Unit; }
      }
    }
    { Name EG; Type Form1;
      BasisFunction {
        { Name se; NameOfCoef e; Function BF_GroupOfEdges_2E; Support Vol;
          Entity GroupsOfEdgesOf[Edge1]; }
        { Name sf; NameOfCoef f; Function BF_GroupOfEdges_3F_a; Support Vol;
          Entity GroupsOfFacetsOf[Quadrangle1]; }
      }
      Constraint {
        { NameOfCoef e; EntityType GroupsOfEdgesOf; NameOfConstraint Unit; }
        { NameOfCoef f; EntityType GroupsOfFacetsOf; NameOfConstraint Unit; }
      }
    }
  EndIf
}

Formulation {
  { Name F; Type FemEquation;
    Quantity {
      { Name v; Type Local; NameOfSpace V; }
      { Name u; Type Local; NameOfSpace U; }
      { Name a; Type Local; NameOfSpace A; }
      If(!per)
        { Name vg; Type Local; NameOfSpace VG; }
        { Name ag; Type Local; NameOfSpace AG; }
        { Name b; Type Local; NameOfSpace B; }
        { Name t; Type Local; NameOfSpace T; }
        { Name e; Type Local; NameOfSpace E; }
        { Name eg; Type Local; NameOfSpace EG; }
      EndIf
    }
    Equation {
      Integral { [ Dof{v}, {v} ]; In Vol; Jacobian J; Integration Auto; }
      // (one degree more, to have the same points as for the vectors)
      Integral { [ -w[], {v} ]; In Vol; Jacobian J; Integration Auto{1}; }
      Integral { [ Dof{u}, {u} ]; In Vol; Jacobian J; Integration Auto; }
      Integral { [ -Vector[w[], w[], w[]], {u} ]; In Vol; Jacobian J;
        Integration Auto; }
      Integral { [ Dof{a}, {a} ]; In Prisms; Jacobian J; Integration Auto; }
      Integral { [ -Vector[0, 0, w[]], {a} ]; In Prisms; Jacobian J;
        Integration Auto; }
      If(!per)
        Integral { [ Dof{vg}, {vg} ]; In Vol; Jacobian J; Integration Auto; }
        Integral { [ -w[], {vg} ]; In Vol; Jacobian J; Integration Auto{1}; }
        Integral { [ Dof{ag}, {ag} ]; In Prisms; Jacobian J; Integration Auto; }
        Integral { [ -Vector[0, 0, w[]], {ag} ]; In Prisms; Jacobian J;
          Integration Auto; }
        Integral { [ Dof{b}, {b} ]; In Vol; Jacobian J; Integration Auto; }
        Integral { [ -XYZ[], {b} ]; In Vol; Jacobian J; Integration Auto; }
        Integral { [ Dof{t}, {t} ]; In Triangle1; Jacobian J;
          Integration Auto; }
        Integral { [ Dof{e}, {e} ]; In Vol; Jacobian J; Integration Auto; }
        Integral { [ Dof{eg}, {eg} ]; In Vol; Jacobian J; Integration Auto; }
      EndIf
    }
  }
}

// the errors 0, 1...: of v (against w), and of the others against v and its
// gradient
names() = Str["v", "u", "du", "a", "da"];
If(!per)
  names() += Str["vg", "dvg", "ag", "dag"];
EndIf

Resolution {
  { Name R; System { { Name S; NameOfFormulation F; } }
    Operation {
      Generate[S]; Solve[S]; SaveSolution[S];
      PostOperation[P];
      For i In {per:#names()-1}
        Test[ $error~{i} > 1e-20 * $v2 ] {
          Error[Str[StrCat("Wrong projection: ", names(i))]];
        }
      EndFor
      If(per)
        Test[ Fabs[$left - $right] > 1e-7 * Fabs[$left] ] {
          Error["The projection is not periodic"];
        }
      Else
        Test[ Fabs[#1 - 3] > 1e-10 || Fabs[#2 - 3] > 1e-10 ] {
          Error["Wrong divergence of BF_Facet"];
        }
        // (its sign is that of the orientation of the facet)
        Test[ Fabs[Fabs[$t] / $area - 1/60] > 1e-10 ] {
          Error["Wrong BF_GroupOfNodes_3F"];
        }
        Test[ Fabs[$e2 / $eg2 - 1] > 1e-10 ] {
          Error["Wrong BF_GroupOfEdges_2E or BF_GroupOfEdges_3F_a"];
        }
      EndIf
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name v; Value { Term { [ {v} ]; In Vol; Jacobian J; } } }
      { Name v2; Value { Integral { [ SquNorm[{v}] ];
            In Vol; Jacobian J; Integration Auto{4}; } } }
      { Name error_0; Value { Integral {
            [ SquNorm[{v} - w[]] ];
            In Vol; Jacobian J; Integration Auto{4}; } } }
      { Name error_1; Value { Integral {
            [ SquNorm[{u} - Vector[1, 1, 1] * {v}] ];
            In Vol; Jacobian J; Integration Auto{4}; } } }
      // ({D1 u} = (dx ux, dy uy, dz uz), {D2 u} = (dy ux + dx uy,
      // dz uy + dy uz, dx uz + dz ux))
      { Name error_2; Value { Integral {
            [ SquNorm[{D1 u} - {d v}] + SquNorm[{D2 u} -
              Vector[CompX[{d v}] + CompY[{d v}], CompY[{d v}] + CompZ[{d v}],
              CompZ[{d v}] + CompX[{d v}]]] ];
            In Vol; Jacobian J; Integration Auto{4}; } } }
      { Name error_3; Value { Integral {
            [ SquNorm[{a} - Vector[0, 0, 1] * {v}] ];
            In Prisms; Jacobian J; Integration Auto{4}; } } }
      { Name error_4; Value { Integral {
            [ SquNorm[{d a} - Vector[CompY[{d v}], -CompX[{d v}], 0]] ];
            In Prisms; Jacobian J; Integration Auto{4}; } } }
      If(!per)
        { Name error_5; Value { Integral {
            [ SquNorm[{vg} - {v}] ];
              In Vol; Jacobian J; Integration Auto{4}; } } }
        { Name error_6; Value { Integral {
            [ SquNorm[{d vg} - {d v}] ];
              In Vol; Jacobian J; Integration Auto{4}; } } }
        { Name error_7; Value { Integral {
            [ SquNorm[{ag} - Vector[0, 0, 1] * {v}] ];
              In Prisms; Jacobian J; Integration Auto{4}; } } }
        { Name error_8; Value { Integral {
            [ SquNorm[{d ag} - Vector[CompY[{d v}], -CompX[{d v}], 0]] ];
              In Prisms; Jacobian J; Integration Auto{4}; } } }
        { Name div; Value { Term { [ {d b} ]; In Vol; Jacobian J; } } }
        { Name t; Value { Integral { [ {t} ];
              In Triangle1; Jacobian J; Integration Auto{4}; } } }
        { Name area; Value { Integral { [ 1 ];
              In Triangle1; Jacobian J; Integration Auto{4}; } } }
        { Name e2; Value { Integral { [ SquNorm[{e}] ];
              In Vol; Jacobian J; Integration Auto{4}; } } }
        { Name eg2; Value { Integral { [ SquNorm[{eg}] ];
              In Vol; Jacobian J; Integration Auto{4}; } } }
      EndIf
    }
  }
}

PostOperation {
  { Name P; NameOfPostProcessing P; Format Table;
    Operation {
      Print[ v2[Vol], OnGlobal, File Sprintf("facet_functions_%g.txt", per),
        StoreInVariable $v2 ];
      For i In {0:#names()-1}
        Print[ error~{i}[Vol], OnGlobal, StoreInVariable $error~{i} ];
      EndFor
      If(per)
        // (the centers of two quadrangles)
        Print[ v, OnPoint {0, 0.25, 0.25},
          File > Sprintf("facet_functions_%g.txt", per),
          StoreInVariable $left ];
        Print[ v, OnPoint {1, 0.25, 0.25},
          File > Sprintf("facet_functions_%g.txt", per),
          StoreInVariable $right ];
      Else
        Print[ div, OnElementsOf Vol, File "facet_functions_div.txt",
          StoreMinInRegister 1, StoreMaxInRegister 2 ];
        Print[ t[Triangle1], OnGlobal, StoreInVariable $t ];
        Print[ area[Triangle1], OnGlobal, StoreInVariable $area ];
        Print[ e2[Vol], OnGlobal, StoreInVariable $e2,
          File > Sprintf("facet_functions_%g.txt", per) ];
        Print[ eg2[Vol], OnGlobal, StoreInVariable $eg2,
          File > Sprintf("facet_functions_%g.txt", per) ];
      EndIf
    }
  }
}
