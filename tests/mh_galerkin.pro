/* Harmonic balance with Galerkin terms (MHFromTime, MHCouplingFromTime), on
   the mesh of line_search.geo:

   getdp mh_galerkin.pro -msh line_search.msh -setnumber CASE 0 -solve R

   The nonlinear "circuit" R u + g(u) = Vs, with g(u) = u + u^3, is written
   with Galerkin terms on a line: u is the same everywhere, and its harmonics
   are printed in mh_galerkin.txt.

   - CASE 0: frequencies 0, f, ..., 5 f, Vs = V0 + V1 cos(w t); the residual
     with MHFromTime and the Jacobian with MHCouplingFromTime (JacNL), Newton
     (u = 0.271173 for DC and 0.897631 for the cosine of f);
   - CASE 1: the same, with the secant term g(u)/u in the matrix of the system
     (MHCouplingFromTime without JacNL) and the rest of the Jacobian in a JacNL
     term, as in Lib_Magnetodynamics, solved with SolveJac_AdaptRelax (whose
     residual left out the secant term: no convergence);
   - CASE 2: the DC frequency only, 1.5 u + u^3 = 0.7 (u = 0.417983; the
     nonlinear terms were left out);
   - CASE 3: frequencies 2 f and 3 f, which are not multiples of the smallest
     one, with g(u) = u: u = Vs / 1.5 (the period sampled was not common to
     the two frequencies). */

DefineConstant[ CASE = 0, NbS = 32 ];

Group { Omega = Region[{1}]; }

Function {
  R = 0.5; V0 = 0.7; V1 = 2; Freq = 50;
  If(CASE == 3)
    g[] = $1; dg[] = 1; gs[] = 1; dgNL[] = 0;
  Else
    g[] = $1 + $1^3; dg[] = 1 + 3 * $1^2; gs[] = 1 + $1^2; dgNL[] = 2 * $1^2;
  EndIf
  If(CASE <= 1)
    Frequencies() = {0 : 5 * Freq : Freq};
    Vs[] = Complex[V0, 0, V1, 0, 0, 0, 0, 0, 0, 0, 0, 0];
  ElseIf(CASE == 2)
    Frequencies() = {0};
    Vs[] = Complex[V0, 0];
  Else
    Frequencies() = {2 * Freq, 3 * Freq};
    Vs[] = Complex[1, 0.5, 2, -1];
  EndIf
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Vol; } } }
}

Integration {
  { Name I; Case { { Type Gauss; Case { { GeoElement Line; NumberOfPoints 4; } } } } }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node; Support Omega; Entity NodesOf[All]; }
    }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ R * Dof{u}, {u} ]; In Omega; Jacobian Vol; Integration I; }
      If(CASE != 1)
        Integral { [ MHFromTime[ g[{u}] ]{NbS}, {u} ];
          In Omega; Jacobian Vol; Integration I; }
        Integral { JacNL[ MHCouplingFromTime[ dg[{u}] ]{NbS} * Dof{u}, {u} ];
          In Omega; Jacobian Vol; Integration I; }
      Else
        Integral { [ MHCouplingFromTime[ gs[{u}] ]{NbS} * Dof{u}, {u} ];
          In Omega; Jacobian Vol; Integration I; }
        Integral { JacNL[ MHCouplingFromTime[ dgNL[{u}] ]{NbS} * Dof{u}, {u} ];
          In Omega; Jacobian Vol; Integration I; }
      EndIf
      Integral { [ -Vs[], {u} ]; In Omega; Jacobian Vol; Integration I; }
    }
  }
}

Resolution {
  { Name R;
    System { { Name A; NameOfFormulation F; Type Complex; Frequency Frequencies(); } }
    Operation {
      InitSolution[A];
      If(CASE != 1)
        IterativeLoop[30, 1e-10, 1] { GenerateJac[A]; SolveJac[A]; }
      Else
        IterativeLoop[30, 1e-10, 1] {
          GenerateJac[A]; SolveJac_AdaptRelax[A, {1, 0.5, 0.25, 0.1}, 0];
        }
      EndIf
      PostOperation[P];
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity { { Name u; Value { Term { [ {u} ]; In Omega; Jacobian Vol; } } } }
  }
}

PostOperation {
  { Name P; NameOfPostProcessing P;
    Operation {
      Print[ u, OnPoint {0.3, 0, 0}, Format Table, File "mh_galerkin.txt" ];
    }
  }
}
