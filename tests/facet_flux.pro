/* The flux of a facet function through its facet is 1 (#232): it was 2 for the
   quadrangular facets of the hexahedra and prisms, and of the quadrangles, and
   1 for the base of the pyramids and the triangles. On the mesh of
   facet_flux.geo:

   gmsh facet_flux.geo -3
   getdp facet_flux.pro -solve Check
   getdp facet_flux.pro -setnumber legendre 1 -solve Check

   - Projection: the uniform field b0 = (0, 0, 1), which the facet functions
     contain, is projected on them; the error must be zero. It was not with
     the pyramids next to the hexahedra: the normal component of the facet
     functions was not continuous through their bases.
   - Flux: the value 1 is given to the 8 quadrangles on z = 0 (regions 4 and 5,
     of area 1/4, 4 facets of hexahedra and 4 of prisms), the norm of the field
     in the hexahedra and prisms being minimized: the flux through each one
     must be 1, i.e. |b . n| = 4 at their centers (with the functions of the
     hexahedra and prisms), and the integral of |b . n| on them 8 (with those
     of the quadrangles); they were 8 and 16.

   With legendre = 1 the same problems are solved on the hexahedra and prisms
   (the Legendre functions have none on the pyramids) with the Legendre
   functions of H(div) of order 0 (BF_HdivLegendre), which must be BF_Facet:
   the same projection, the same flux, and the same field (the same norm) as
   with BF_Facet. Their functions of the quadrangular facets, of flux 4 in
   Gmsh, are scaled. */

DefineConstant[ legendre = 0 ];

Group {
  Hexahedra = Region[1];
  Tetrahedra = Region[2]; // and pyramids
  Prisms = Region[3];
  Bottom = Region[{4, 5}];
  VolF = Region[{Hexahedra, Prisms}];
  If(legendre)
    Vol = Region[{VolF}];
  Else
    Vol = Region[{Hexahedra, Tetrahedra, Prisms}];
  EndIf
}

Function {
  b0[] = Vector[0, 0, 1];
}

Constraint {
  { Name Flux; Case { { Region Bottom; Value 1; } } }
}

// spaces 0: BF_Facet; 1: BF_HdivLegendre of order 0
FunctionSpace {
  { Name H_0; Type Form2;
    BasisFunction {
      { Name s; NameOfCoef b; Function BF_Facet;
        Support Region[{Vol, Bottom}]; Entity FacetsOf[All]; }
    }
  }
  { Name HF_0; Type Form2;
    BasisFunction {
      { Name s; NameOfCoef b; Function BF_Facet;
        Support Region[{VolF, Bottom}]; Entity FacetsOf[All]; }
    }
    Constraint {
      { NameOfCoef b; EntityType FacetsOf; NameOfConstraint Flux; }
    }
  }
  If(legendre)
    { Name H_1; Type Form2;
      BasisFunction {
        { Name s; NameOfCoef b; Function BF_HdivLegendre; Order 0;
          Support Vol; Entity Auto; }
      }
    }
    { Name HF_1; Type Form2;
      BasisFunction {
        { Name s; NameOfCoef b; Function BF_HdivLegendre; Order 0;
          Support VolF; Entity Auto; }
      }
      Constraint {
        { NameOfCoef b; EntityType Auto; NameOfConstraint Flux; }
      }
    }
  EndIf
}

Jacobian {
  { Name J; Case { { Region Bottom; Jacobian Sur; }
                   { Region All; Jacobian Vol; } } }
}

Integration {
  { Name I; Case { { Type Gauss; Case {
    { GeoElement Quadrangle; NumberOfPoints 4; }
    { GeoElement Tetrahedron; NumberOfPoints 4; }
    { GeoElement Hexahedron; NumberOfPoints 6; }
    { GeoElement Prism; NumberOfPoints 9; }
    { GeoElement Pyramid; NumberOfPoints 8; } } } } }
}

nf = legendre ? 1 : 0;

Formulation {
  For i In {0:nf}
    { Name Projection~{i}; Type FemEquation;
      Quantity { { Name b; Type Local; NameOfSpace H~{i}; } }
      Equation {
        Integral { [ Dof{b}, {b} ]; In Vol; Jacobian J; Integration I; }
        Integral { [ -b0[], {b} ]; In Vol; Jacobian J; Integration I; }
      }
    }
    { Name Flux~{i}; Type FemEquation;
      Quantity { { Name b; Type Local; NameOfSpace HF~{i}; } }
      Equation {
        Integral { [ Dof{b}, {b} ]; In VolF; Jacobian J; Integration I; }
      }
    }
  EndFor
}

// the centers of the quadrangles on z = 0
xc() = {0.25, 0.75, 0.25, 0.75, 2.25, 2.75, 2.25, 2.75};
yc() = {0.25, 0.25, 0.75, 0.75, 0.25, 0.25, 0.75, 0.75};

PostProcessing {
  For i In {0:nf}
    { Name Projection~{i}; NameOfFormulation Projection~{i};
      Quantity {
        { Name e; Value { Integral { [ SquNorm[{b} - b0[]] ];
              In Vol; Jacobian J; Integration I; } } }
      }
    }
    { Name Flux~{i}; NameOfFormulation Flux~{i};
      Quantity {
        { Name bn; Value { Term { [ Norm[CompZ[{b}]] ];
              In VolF; Jacobian J; } } }
        { Name W; Value { Integral { [ SquNorm[{b}] ];
              In VolF; Jacobian J; Integration I; } } }
        If(i == 0)
          { Name F; Value { Integral { [ Norm[{b}] ];
                In Bottom; Jacobian J; Integration I; } } }
        EndIf
      }
    }
  EndFor
}

PostOperation {
  For i In {0:nf}
    { Name Projection~{i}; NameOfPostProcessing Projection~{i};
      Operation {
        Print[ e[Vol], OnGlobal, Format Table, File Sprintf["flux%g.txt", i],
          StoreInVariable $e~{i} ];
      }
    }
    { Name Flux~{i}; NameOfPostProcessing Flux~{i};
      Operation {
        Print[ W[VolF], OnGlobal, Format Table, File > Sprintf["flux%g.txt", i],
          StoreInVariable $W~{i} ];
        If(i == 0)
          Print[ F[Bottom], OnGlobal, Format Table,
            File > Sprintf["flux%g.txt", i], StoreInVariable $F ];
        EndIf
        For k In {0:#xc()-1}
          Print[ bn, OnPoint {xc(k), yc(k), 0}, Format Table,
            File > Sprintf["flux%g.txt", i], StoreInVariable $bn~{i}~{k} ];
        EndFor
      }
    }
  EndFor
}

Resolution {
  { Name Check;
    System {
      For i In {0:nf}
        { Name P~{i}; NameOfFormulation Projection~{i}; }
        { Name F~{i}; NameOfFormulation Flux~{i}; }
      EndFor
    }
    Operation {
      For i In {0:nf}
        Generate[P~{i}]; Solve[P~{i}]; SaveSolution[P~{i}];
        PostOperation[Projection~{i}];
        Generate[F~{i}]; Solve[F~{i}]; SaveSolution[F~{i}];
        PostOperation[Flux~{i}];
        Test[$e~{i} > 1e-20] {
          Error[Sprintf["Space %g: inexact projection (see flux%g.txt)", i, i]];
        }
        For k In {0:#xc()-1}
          Test[Fabs[$bn~{i}~{k} - 4] > 1e-10] {
            Error[Sprintf["Space %g: flux through facet %g not 1 (flux%g.txt)",
                          i, k, i]];
          }
        EndFor
      EndFor
      Test[Fabs[$F - 8] > 1e-10] {
        Error["The flux through the 8 quadrangles is not 8 (see flux0.txt)"];
      }
      If(legendre)
        Test[Fabs[$W_1 - $W_0] > 1e-10 * $W_0] {
          Error["BF_HdivLegendre of order 0 is not BF_Facet (see flux*.txt)"];
        }
      EndIf
    }
  }
}
