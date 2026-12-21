/* The hysteresis models evaluated at given fields and past states, at the
   points of hysteresis_functions.geo, to check that their values do not
   change (the results are compared with the references):

   getdp hysteresis_functions.pro -msh hysteresis_functions.msh -solve R \
     -setnumber Set s

   Energy-based model (h_EB, b_EB, dbdh_EB, dhdb_EB, Cell_EB, hrev_EB,
   Jrev_EB), N = 3 cells, with the parameters of the TEAM 32 model:
   Set 1: vector play model, double Langevin, analytic Jacobian, 2D, HOMO 1
   Set 2: differential approach, 3D, HOMO 0
   Set 3: variational approach, steepest descent
   Set 4: vector play model, tanh law, numerical Jacobian and inversion
   Set 5: variational approach, conjugate gradient (GSL), BFGS inversion
   Set 6: Jiles-Atherton model (h_Jiles, b_Jiles, dhdb_Jiles, dbdh_Jiles)
   Set 7: Ducharne model (h_Ducharne, nu_Ducharne, dhdb_Ducharne), with a
   table of slopes dh/db on a 5 x 5 grid of (h, b) */

DefineConstant[ Set = 1 ];

Group { Pts = Region[1]; }

Function {
  // { dim, N, Ja, ha, Jb, hb, w_1, kappa_1, ..., w_N, kappa_N, INVMETHOD,
  // JACEVAL, APPROACH, MINMETHOD, ANHYLAW, WARNING, TOL_JS, TOL_0, TOL_NR,
  // MAXIT_NR, TOL_OM, MAXIT_OM, ANA, TOL_NJ, DELTA_0, HOMO }
  dim = 2; inv = 1; jac = 1; app = 2; minm = 1; law = 2; homo = 1;
  If(Set == 2) dim = 3; app = 3; homo = 0; EndIf
  If(Set == 3) app = 1; EndIf
  If(Set == 4) law = 1; jac = 2; inv = 2; EndIf
  If(Set == 5) app = 1; minm = 2; inv = 3; EndIf
  If(law == 1) Ja = 1.22; ha = 65; Jb = 0; hb = 0; EndIf
  If(law == 2) Ja = 0.792234; ha = 9.082095; Jb = 0.790993; hb = 137.121351;
  EndIf
  par() = {dim, 3, Ja, ha, Jb, hb, 0.1, 0, 0.6, 16, 0.3, 47,
           inv, jac, app, minm, law, 0, 1e-3, 1e-7, 1e-7, 200, 1e-11, 1000,
           1, 1e-14, 1, homo};

  h[] = Vector[40 + 30 * X[], 20 - 25 * Y[], 10 * Z[]];
  b[] = Vector[1.1 + 0.2 * X[], 0.4 - 0.6 * Y[], 0.1 * Z[]];
  h0[] = Vector[50, 10, 0];
  If(app == 1) // magnetizations of the cells
    x1[] = Vector[0.05, 0.02, 0]; x2[] = Vector[0.3 * X[], -0.1, 0];
    x3[] = Vector[0.1, 0.2 * Y[], 0.05 * Z[]];
  Else // reversible fields of the cells
    x1[] = Vector[5, -3, 0]; x2[] = Vector[20 * X[], 8, 0];
    x3[] = Vector[-15, 30 * Y[], 2 * Z[]];
  EndIf

  // { Msat, a, k, c, alpha }
  ja() = {1.6e6, 1100, 400, 0.2, 1e-3};

  // { NL, NC, h(1..NL), b(1..NC), dh/db(h, b) column by column }
  hi() = {-200, -100, 0, 100, 200};
  bi() = {-1.5, -0.75, 0, 0.75, 1.5};
  duc() = {5, 5, hi(), bi()};
  For j In {0:4}
    For i In {0:4}
      duc() += 150 + 40 * bi(j)^2 + 0.1 * hi(i);
    EndFor
  EndFor
  hd0[] = Vector[50 * X[], -30 * Y[], 20 * Z[]];
  bd0[] = Vector[0.3 + 0.2 * X[], -0.2, 0.1 * Z[]];
  bd[] = Vector[0.5 + 0.1 * Y[], -0.4 * X[], 0.2];
}

Jacobian { { Name J; Case { { Region All; Jacobian Lin; } } } }

Integration {
  { Name I; Case { { Type Gauss; Case { { GeoElement Point; NumberOfPoints 1; } } } } }
}

FunctionSpace {
  { Name S; Type Form0;
    BasisFunction {
      { Name s; NameOfCoef u; Function BF_Node; Support Pts;
        Entity NodesOf[All]; }
    }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace S; } }
    Equation { Galerkin { [ Dof{u}, {u} ]; In Pts; Jacobian J;
        Integration I; } }
  }
}

Resolution {
  { Name R; System { { Name A; NameOfFormulation F; } }
    Operation { Generate[A]; Solve[A]; PostOperation[P]; }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      If(Set <= 5)
        { Name h; Value { Local { [ h_EB[h0[], b[], x1[], x2[], x3[]]{par()} ];
              In Pts; Jacobian J; } } }
        { Name b; Value { Local { [ b_EB[h[], x1[], x2[], x3[]]{par()} ];
              In Pts; Jacobian J; } } }
        { Name dbdh; Value { Local { [ dbdh_EB[h[], x1[], x2[], x3[]]{par()} ];
              In Pts; Jacobian J; } } }
        { Name dhdb; Value { Local { [ dhdb_EB[h[], x1[], x2[], x3[]]{par()} ];
              In Pts; Jacobian J; } } }
        { Name cell; Value { Local { [ Cell_EB[1, h[], x1[]]{par()}
                + Cell_EB[2, h[], x2[]]{par()} + 10 * Cell_EB[3, h[], x3[]]{par()} ];
              In Pts; Jacobian J; } } }
        { Name rev; Value { Local { [ hrev_EB[1, x1[]]{par()}
                + 10 * hrev_EB[3, x3[]]{par()} + 100 * Jrev_EB[2, x2[]]{par()} ];
              In Pts; Jacobian J; } } }
      ElseIf(Set == 6)
        { Name h; Value { Local { [ h_Jiles[h[], b[], 1.01 * b[]]{ja()} ];
              In Pts; Jacobian J; } } }
        { Name b; Value { Local { [ b_Jiles[b[], h[], 1.2 * h[]]{ja()} ];
              In Pts; Jacobian J; } } }
        { Name dbdh; Value { Local { [ dbdh_Jiles[h[], b[], 0.1 * h[]]{ja()} ];
              In Pts; Jacobian J; } } }
        { Name dhdb; Value { Local { [ dhdb_Jiles[h[], b[], 0.1 * h[]]{ja()} ];
              In Pts; Jacobian J; } } }
      Else
        { Name h; Value { Local { [ h_Ducharne[hd0[], bd0[], bd[]]{duc()} ];
              In Pts; Jacobian J; } } }
        { Name b; Value { Local { [ nu_Ducharne[hd0[], bd0[], bd[]]{duc()} ];
              In Pts; Jacobian J; } } }
        { Name dbdh; Value { Local { [ dhdb_Ducharne[hd0[], bd0[], bd[]]{duc()} ];
              In Pts; Jacobian J; } } }
        { Name dhdb; Value { Local { [ h_Ducharne[hd0[], bd0[], -bd[]]{duc()} ];
              In Pts; Jacobian J; } } }
      EndIf
    }
  }
}

PostOperation {
  { Name P; NameOfPostProcessing P;
    Operation {
      f = Sprintf("hysteresis_%g.txt", Set);
      Print[ h, OnElementsOf Pts, Format Table, File f ];
      Print[ b, OnElementsOf Pts, Format Table, File >> f ];
      Print[ dbdh, OnElementsOf Pts, Format Table, File >> f ];
      Print[ dhdb, OnElementsOf Pts, Format Table, File >> f ];
      If(Set <= 5)
        Print[ cell, OnElementsOf Pts, Format Table, File >> f ];
        Print[ rev, OnElementsOf Pts, Format Table, File >> f ];
      EndIf
    }
  }
}
