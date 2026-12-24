/* Scattering by a disk in a square partitioned in rectangles, solved by the
   substructured solver with the transmission conditions and the cross-point
   treatment of

     A. Modave, A. Royer, X. Antoine and C. Geuzaine, A non-overlapping domain
     decomposition method with high-order transmission conditions and
     cross-point treatment for Helmholtz problems, CMAME 368 (2020)

   e.g.

     gmsh helmholtz_crosspoints.geo -save -save_all -o crosspoints.msh
     mpiexec -n 9 getdp helmholtz_crosspoints.pro -msh crosspoints.msh
       -solve Helmholtz -getdp_substructured -ksp_type gmres -ksp_rtol 1e-6

   These are the equations of the model HelmholtzDDMwithCrosspoints
   (ddmHelmholtzCrossPoints.pro and domRectangle.pro, by A. Modave), with its
   names and its parameters, on its mesh. The model has a mesh, a formulation
   and the fields of the transmitted data for each subdomain and each of its
   edges, with their connections, and its own iteration (IterativeLinearSolver).
   Here there is one mesh and one formulation:

   - the fields of the transmission condition (TBC) are auxiliary unknowns on
     the edges of the subdomains along which x is constant
     (SubdomainBoundary[Omega, WithConstant X]) and on those along which y is
     (WithConstant Y);
   - the condition of the fields of an edge at its end on another edge, i.e. at
     a cross-point (SubdomainBoundary[Omega, WithConstant X, WithConstant Y] for
     the ends of the first ones), is the TBC of the other edge, with auxiliary
     unknowns that only exist at this point; the solver exchanges its data with
     the neighbor across the other edge;
   - the fields of the absorbing condition (ABC, nPadeABC > 0) on the sides of
     the square and the unknowns at its corners are unknowns of the system;
     where an edge ends on a side (SubdomainBoundary[SigmaMain~{0}, WithConstant
     X], etc.) the condition of the fields of the edge is the ABC, and that of
     the fields of the side is the TBC, with data from the neighbor across the
     edge;
   - the multipliers du of the model are replaced by their expression.

   With CROSSPOINT_TREAT = 0 the fields of the TBC are on the whole boundary of
   a subdomain, for each neighbor, without condition at their ends, as in the
   model (which is then only right with nPadeABC = 0).

   GMRES needs as many iterations as in the model, or one less with the
   cross-point treatment (its unknowns are the integrals of the data, instead of
   their nodal values), for a relative decrease of 1e-6 of the residual:

     subdomains  nPadeABC  nPadeTBC  CROSSPOINT_TREAT  model  here
       3 x 3        0         3            0            27     27
       3 x 3        0         3            2            19     18
       3 x 3        0         4            0            29     29
       3 x 3        0         4            2            19     18
       3 x 3        3         3            2            14     14
       2 x 2        0         3            0            15     15
       2 x 2        0         3            2            11     10
       2 x 2        2         4            2            10     10
       3 x 1        0         3            0            12     12
       3 x 1        0         3            2            10     10
       3 x 1        3         3            2             8      8

   With the cross-point treatment the data that a subdomain sends only depends
   on its own terms: the conditions must be the same on the two sides of an
   edge, four rectangles must meet at a cross-point, and two rectangles of a
   rank must not touch (3 x 3 rectangles can thus be solved on 8 ranks, not on
   4). */

DefineConstant[ WAVENUMBER = 4 * Pi, nPadeABC = 0, thetaPadeInputABC = 0,
                nPadeTBC = 3, thetaPadeInputTBC = 0.3, stretchPadeInputTBC = 1,
                CROSSPOINT_TREAT = 2 ];

// The part of the edges of the subdomains (1: x is constant, 2: y is constant)
// that ends on each side of the square
Part~{0} = 1; Part~{1} = 2; Part~{2} = 1; Part~{3} = 2;
For e In {0:3}
  TAG_BND~{e} = 10 + e;
  TAG_CRN~{e} = 20 + e;
EndFor

Group {
  Omega = Region[1]; GammaD = Region[2];
  // the sides of the square (0: bottom, 1: right, 2: top, 3: left) and its
  // corners (corner c is between the sides (c + 3) % 4 and c)
  For e In {0:3}
    SigmaMain~{e} = Region[{TAG_BND~{e}}];
    CornerMain~{e} = Region[{TAG_CRN~{e}}];
  EndFor
  SigmaMain = Region[{10, 11, 12, 13}];
  CornerMain = Region[{20, 21, 22, 23}];
  Sigma = SubdomainBoundary[Omega];
  If(CROSSPOINT_TREAT)
    // the edges of the subdomains along which x is constant, and those along
    // which y is constant
    NbrParts = 2;
    Sigma~{1} = SubdomainBoundary[Omega, WithConstant X];
    Sigma~{2} = SubdomainBoundary[Omega, WithConstant Y];
    // the ends of the ones on the others (the cross-points)
    Corner~{1} = SubdomainBoundary[Omega, WithConstant X, WithConstant Y];
    Corner~{2} = SubdomainBoundary[Omega, WithConstant Y, WithConstant X];
    // their ends on the sides of the square, which are also the ends of the
    // sides on them
    End~{0} = SubdomainBoundary[SigmaMain~{0}, WithConstant X];
    End~{1} = SubdomainBoundary[SigmaMain~{1}, WithConstant Y];
    End~{2} = SubdomainBoundary[SigmaMain~{2}, WithConstant X];
    End~{3} = SubdomainBoundary[SigmaMain~{3}, WithConstant Y];
  Else
    NbrParts = 1;
    Sigma~{1} = SubdomainBoundary[Omega];
  EndIf
}

mPadeABC = 2 * nPadeABC + 1;
mPadeTBC = 2 * nPadeTBC + 1;
sumPadeABC = 0;
For i In {1:nPadeABC}
  cPadeABC~{i} = Tan[i * Pi / mPadeABC]^2;
  sumPadeABC += cPadeABC~{i};
EndFor
sumPadeTBC = 0;
For i In {1:nPadeTBC}
  cPadeTBC~{i} = Tan[i * Pi / mPadeTBC]^2;
  sumPadeTBC += cPadeTBC~{i};
EndFor

Function {
  I[] = Complex[0, 1];
  k[] = WAVENUMBER;
  alphaPadeABC[] = Complex[Cos[thetaPadeInputABC * Pi / 2],
                           Sin[thetaPadeInputABC * Pi / 2]];
  alphaPadeTBC[] = stretchPadeInputTBC *
    Complex[Cos[thetaPadeInputTBC * Pi / 2], Sin[thetaPadeInputTBC * Pi / 2]];
  // the conditions d_n u = I k alpha (u + 2/M sum_i c_i (u + u_i)): the
  // factors of u and of u_i
  factorABC[] = -I[] * k[] * alphaPadeABC[] * (1 + 2 / mPadeABC * sumPadeABC);
  factorTBC[] = -I[] * k[] * alphaPadeTBC[] * (1 + 2 / mPadeTBC * sumPadeTBC);
  For i In {1:nPadeABC}
    factorABC~{i}[] = -I[] * k[] * alphaPadeABC[] * 2 / mPadeABC * cPadeABC~{i};
  EndFor
  For i In {1:nPadeTBC}
    factorTBC~{i}[] = -I[] * k[] * alphaPadeTBC[] * 2 / mPadeTBC * cPadeTBC~{i};
  EndFor
  f_inc[] = Complex[Cos[WAVENUMBER * X[]], Sin[WAVENUMBER * X[]]];
}

Constraint {
  { Name Dirichlet_u; Case { { Region GammaD; Value -f_inc[]; } } }
}

Jacobian {
  { Name JVol; Case { { Region All; Jacobian Vol; } } }
  { Name JSur; Case { { Region All; Jacobian Sur; } } }
  { Name JLin; Case { { Region All; Jacobian Lin; } } }
}

Integration {
  { Name I1; Case { { Type Gauss; Case {
    { GeoElement Point; NumberOfPoints 1; }
    { GeoElement Line; NumberOfPoints 4; }
    { GeoElement Triangle; NumberOfPoints 6; } } } } }
}

FunctionSpace {
  { Name Hu; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node;
        Support Region[{Omega, SigmaMain, CornerMain}]; Entity NodesOf[All]; }
    }
    Constraint {
      { NameOfCoef un; EntityType NodesOf; NameOfConstraint Dirichlet_u; }
    }
  }
  // the fields of the ABC on each side of the square, and the unknowns at its
  // corners
  For i In {1:nPadeABC}
    For e In {0:3}
      { Name Habc~{i}~{e}; Type Form0;
        BasisFunction {
          { Name sn; NameOfCoef un; Function BF_Node;
            Support Region[{SigmaMain~{e}, CornerMain~{e},
                            CornerMain~{(e + 1) % 4}}];
            Entity NodesOf[All]; }
        }
      }
    EndFor
    For j In {1:nPadeABC}
      For c In {0:3}
        { Name Habc~{i}~{j}~{c}; Type Form0;
          BasisFunction {
            { Name sn; NameOfCoef un; Function BF_Node; Support CornerMain~{c};
              Entity NodesOf[All]; }
          }
        }
      EndFor
    EndFor
  EndFor
  // the fields of the TBC on each part of the edges of the subdomains
  // (auxiliary unknowns)
  For i In {1:nPadeTBC}
    For p In {1:NbrParts}
      { Name Htbc~{i}~{p}; Type Form0;
        BasisFunction {
          { Name sn; NameOfCoef un; Function BF_Node;
            Support Region[{Omega, SigmaMain}]; Entity NodesOf[Sigma]; }
        }
      }
    EndFor
  EndFor
  If(CROSSPOINT_TREAT)
    // the unknowns at the cross-points, for the field i of the first part and
    // the field j of the second one
    For i In {1:nPadeTBC}
      For j In {1:nPadeTBC}
        { Name Hcross~{i}~{j}; Type Form0;
          BasisFunction {
            { Name sn; NameOfCoef un; Function BF_Node; Support Omega;
              Entity NodesOf[All]; }
          }
        }
      EndFor
    EndFor
    // and where an edge ends on a side, for the field i of the side and the
    // field j of the edge
    For i In {1:nPadeABC}
      For j In {1:nPadeTBC}
        { Name Hend~{i}~{j}; Type Form0;
          BasisFunction {
            { Name sn; NameOfCoef un; Function BF_Node; Support SigmaMain;
              Entity NodesOf[All]; }
          }
        }
      EndFor
    EndFor
  EndIf
}

Formulation {
  { Name Helmholtz; Type FemEquation;
    Quantity {
      { Name u; Type Local; NameOfSpace Hu; }
      For i In {1:nPadeABC}
        For e In {0:3}
          { Name uabc~{i}~{e}; Type Local; NameOfSpace Habc~{i}~{e}; }
        EndFor
        For j In {1:nPadeABC}
          For c In {0:3}
            { Name uabc~{i}~{j}~{c}; Type Local;
              NameOfSpace Habc~{i}~{j}~{c}; }
          EndFor
        EndFor
      EndFor
      For i In {1:nPadeTBC}
        For p In {1:NbrParts}
          { Name utbc~{i}~{p}; Type Local; NameOfSpace Htbc~{i}~{p}; }
        EndFor
      EndFor
      If(CROSSPOINT_TREAT)
        For i In {1:nPadeTBC}
          For j In {1:nPadeTBC}
            { Name ucross~{i}~{j}; Type Local; NameOfSpace Hcross~{i}~{j}; }
          EndFor
        EndFor
        For i In {1:nPadeABC}
          For j In {1:nPadeTBC}
            { Name uend~{i}~{j}; Type Local; NameOfSpace Hend~{i}~{j}; }
          EndFor
        EndFor
      EndIf
    }
    Equation {
      Integral { [ Dof{d u}, {d u} ]; In Omega; Jacobian JVol;
        Integration I1; }
      Integral { [ -k[]^2 * Dof{u}, {u} ]; In Omega; Jacobian JVol;
        Integration I1; }

      // ABC on the sides of the square
      For e In {0:3}
        Integral { [ factorABC[] * Dof{u}, {u} ]; In SigmaMain~{e};
          Jacobian JSur; Integration I1; }
        For i In {1:nPadeABC}
          Integral { [ factorABC~{i}[] * Dof{uabc~{i}~{e}}, {u} ];
            In SigmaMain~{e}; Jacobian JSur; Integration I1; }
          // the field i of the side
          Integral { [ Dof{d uabc~{i}~{e}}, {d uabc~{i}~{e}} ];
            In SigmaMain~{e}; Jacobian JSur; Integration I1; }
          Integral { [ -k[]^2 * (alphaPadeABC[]^2 * cPadeABC~{i} + 1) *
              Dof{uabc~{i}~{e}}, {uabc~{i}~{e}} ];
            In SigmaMain~{e}; Jacobian JSur; Integration I1; }
          Integral { [ -k[]^2 * alphaPadeABC[]^2 * (cPadeABC~{i} + 1) *
              Dof{u}, {uabc~{i}~{e}} ];
            In SigmaMain~{e}; Jacobian JSur; Integration I1; }
          // at its two ends, the corners e and (e + 1) % 4 of the square, the
          // ABC of the other side, with the unknowns of the corner (whose
          // first index is that of the field of the side (c + 3) % 4)
          For s In {0:1}
            c = (e + s) % 4;
            Integral { [ factorABC[] * Dof{uabc~{i}~{e}}, {uabc~{i}~{e}} ];
              In CornerMain~{c}; Jacobian JVol; Integration I1; }
            For j In {1:nPadeABC}
              If(s == 0)
                Integral { [ factorABC~{j}[] * Dof{uabc~{j}~{i}~{c}},
                    {uabc~{i}~{e}} ];
                  In CornerMain~{c}; Jacobian JVol; Integration I1; }
              Else
                Integral { [ factorABC~{j}[] * Dof{uabc~{i}~{j}~{c}},
                    {uabc~{i}~{e}} ];
                  In CornerMain~{c}; Jacobian JVol; Integration I1; }
              EndIf
            EndFor
          EndFor
        EndFor
      EndFor
      // the unknowns at the corners of the square
      For c In {0:3}
        e0 = (c + 3) % 4;
        e1 = c;
        For i In {1:nPadeABC}
          For j In {1:nPadeABC}
            Integral { [ Dof{uabc~{i}~{j}~{c}}, {uabc~{i}~{j}~{c}} ];
              In CornerMain~{c}; Jacobian JVol; Integration I1; }
            Integral { [ alphaPadeABC[]^2 * (cPadeABC~{j} + 1) /
                (alphaPadeABC[]^2 * (cPadeABC~{i} + cPadeABC~{j}) + 1) *
                Dof{uabc~{i}~{e0}}, {uabc~{i}~{j}~{c}} ];
              In CornerMain~{c}; Jacobian JVol; Integration I1; }
            Integral { [ alphaPadeABC[]^2 * (cPadeABC~{i} + 1) /
                (alphaPadeABC[]^2 * (cPadeABC~{i} + cPadeABC~{j}) + 1) *
                Dof{uabc~{j}~{e1}}, {uabc~{i}~{j}~{c}} ];
              In CornerMain~{c}; Jacobian JVol; Integration I1; }
          EndFor
        EndFor
      EndFor

      // TBC on the edges of the subdomains: the same condition with its own
      // parameters
      For p In {1:NbrParts}
        Integral { [ factorTBC[] * Dof{u}, {u} ]; In Sigma~{p}; Jacobian JSur;
          Integration I1; }
        For i In {1:nPadeTBC}
          Integral { [ factorTBC~{i}[] * Dof{utbc~{i}~{p}}, {u} ];
            In Sigma~{p}; Jacobian JSur; Integration I1; }
          Integral { [ Dof{d utbc~{i}~{p}}, {d utbc~{i}~{p}} ];
            In Sigma~{p}; Jacobian JSur; Integration I1; }
          Integral { [ -k[]^2 * (alphaPadeTBC[]^2 * cPadeTBC~{i} + 1) *
              Dof{utbc~{i}~{p}}, {utbc~{i}~{p}} ];
            In Sigma~{p}; Jacobian JSur; Integration I1; }
          Integral { [ -k[]^2 * alphaPadeTBC[]^2 * (cPadeTBC~{i} + 1) *
              Dof{u}, {utbc~{i}~{p}} ];
            In Sigma~{p}; Jacobian JSur; Integration I1; }
        EndFor
      EndFor
      If(CROSSPOINT_TREAT)
        // at the end of an edge on another edge (a cross-point), the TBC of
        // the other edge, whose data comes from the neighbor across it
        For i In {1:nPadeTBC}
          For p In {1:2}
            Integral { [ factorTBC[] * Dof{utbc~{i}~{p}}, {utbc~{i}~{p}} ];
              In Corner~{p}; Jacobian JLin; Integration I1; }
          EndFor
          For j In {1:nPadeTBC}
            Integral { [ factorTBC~{j}[] * Dof{ucross~{i}~{j}},
                {utbc~{i}~{1}} ];
              In Corner~{1}; Jacobian JLin; Integration I1; }
            Integral { [ factorTBC~{j}[] * Dof{ucross~{j}~{i}},
                {utbc~{i}~{2}} ];
              In Corner~{2}; Jacobian JLin; Integration I1; }
            // the unknowns at the cross-points
            Integral { [ Dof{ucross~{i}~{j}}, {ucross~{i}~{j}} ];
              In Corner~{1}; Jacobian JLin; Integration I1; }
            Integral { [ alphaPadeTBC[]^2 * (cPadeTBC~{j} + 1) /
                (alphaPadeTBC[]^2 * (cPadeTBC~{i} + cPadeTBC~{j}) + 1) *
                Dof{utbc~{i}~{1}}, {ucross~{i}~{j}} ];
              In Corner~{1}; Jacobian JLin; Integration I1; }
            Integral { [ alphaPadeTBC[]^2 * (cPadeTBC~{i} + 1) /
                (alphaPadeTBC[]^2 * (cPadeTBC~{i} + cPadeTBC~{j}) + 1) *
                Dof{utbc~{j}~{2}}, {ucross~{i}~{j}} ];
              In Corner~{1}; Jacobian JLin; Integration I1; }
          EndFor
        EndFor
        // where an edge ends on a side of the square: the ABC of the side for
        // the fields of the edge, and the TBC of the edge for the fields of
        // the side, whose data comes from the neighbor across the edge
        For e In {0:3}
          p = Part~{e};
          For j In {1:nPadeTBC}
            Integral { [ factorABC[] * Dof{utbc~{j}~{p}}, {utbc~{j}~{p}} ];
              In End~{e}; Jacobian JLin; Integration I1; }
            For i In {1:nPadeABC}
              Integral { [ factorABC~{i}[] * Dof{uend~{i}~{j}},
                  {utbc~{j}~{p}} ];
                In End~{e}; Jacobian JLin; Integration I1; }
            EndFor
          EndFor
          For i In {1:nPadeABC}
            Integral { [ factorTBC[] * Dof{uabc~{i}~{e}}, {uabc~{i}~{e}} ];
              In End~{e}; Jacobian JLin; Integration I1; }
            For j In {1:nPadeTBC}
              Integral { [ factorTBC~{j}[] * Dof{uend~{i}~{j}},
                  {uabc~{i}~{e}} ];
                In End~{e}; Jacobian JLin; Integration I1; }
              // the unknowns at these points
              Integral { [ Dof{uend~{i}~{j}}, {uend~{i}~{j}} ];
                In End~{e}; Jacobian JLin; Integration I1; }
              Integral { [ alphaPadeTBC[]^2 * (cPadeTBC~{j} + 1) /
                  (alphaPadeABC[]^2 * cPadeABC~{i} +
                   alphaPadeTBC[]^2 * cPadeTBC~{j} + 1) *
                  Dof{uabc~{i}~{e}}, {uend~{i}~{j}} ];
                In End~{e}; Jacobian JLin; Integration I1; }
              Integral { [ alphaPadeABC[]^2 * (cPadeABC~{i} + 1) /
                  (alphaPadeABC[]^2 * cPadeABC~{i} +
                   alphaPadeTBC[]^2 * cPadeTBC~{j} + 1) *
                  Dof{utbc~{j}~{p}}, {uend~{i}~{j}} ];
                In End~{e}; Jacobian JLin; Integration I1; }
            EndFor
          EndFor
        EndFor
      EndIf
    }
  }
}

Resolution {
  { Name Helmholtz;
    System { { Name A; NameOfFormulation Helmholtz; Type Complex; } }
    Operation { Generate[A]; Solve[A]; SaveSolution[A]; }
  }
}

PostProcessing {
  { Name Helmholtz; NameOfFormulation Helmholtz;
    Quantity {
      { Name u; Value { Term { [ {u} ]; In Omega; Jacobian JVol; } } }
      { Name norm; Value { Integral { [ SquNorm[{u}] ]; In Omega;
        Jacobian JVol; Integration I1; } } }
    }
  }
}

PostOperation {
  { Name Helmholtz; NameOfPostProcessing Helmholtz;
    Operation {
      Print[ norm[Omega], OnGlobal, Format Table,
        File "helmholtz_crosspoints_norm.txt" ];
      Print[ u, OnLine {{-1, 2, 0} {6, 2, 0}} {50}, Format Table,
        File "helmholtz_crosspoints_line.txt" ];
    }
  }
}
