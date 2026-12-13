// A tree gauge (EdgesOfTreeIn) with periodic Link constraints: magnetostatics
// (curl u, curl v) = (f, v) with BF_Edge on the unit cube of legendre.geo (dim
// = 3), n x u = 0 on Bnd and the unknowns at x = 1 linked to those at x = 0
// with the coefficient c (1: periodic, -1: anti-periodic). The tree is built
// on the nodes identified with their copies, with the sign of the links: with
// a tree that ignores the links, the gauge also sets some fluxes to zero (b2
// differs from the ungauged solution, about 0.00796 for c = 1 and 0.0216 for c
// = -1 on the mesh of the test). With gauge = 0 the problem is not gauged,
// with a small mass term (eps) for an iterative solver: AMS with
// -getdp_ams_tree_group Tree brings its solution back to the gauge of the
// tree, which then gives the same u2 as the gauged problem.
DefineConstant[ dim = 3, c = 1, gauge = 1, eps = 0 ];
Include "legendre_common.pro";
Group { Tree = EdgesOfTreeIn[ Omega, StartingOn Bnd ]; }
Constraint {
  { Name Dirichlet; Case { { Region Bnd; Value 0; } } }
  { Name Link; Case {
      { Region Right; Type Link; RegionRef Left; Coefficient c;
        Function Vector[X[]-1, Y[], Z[]]; } } }
  { Name Gauge; Case { { Region Omega; SubRegion Bnd; Value 0; } } }
}
Function {
  // divergence-free, periodic (c = 1) or anti-periodic (c = -1) along x
  If(c > 0)
    f[] = Vector[0, 0, Sin[2*Pi*X[]] + 0.3*Cos[2*Pi*X[]]];
  Else
    f[] = Vector[0, 0, Sin[Pi*X[]] + 0.3*Cos[Pi*X[]]];
  EndIf
}
FunctionSpace {
  { Name H; Type Form1;
    BasisFunction {
      { Name s; NameOfCoef u; Function BF_Edge; Support Dom; Entity EdgesOf[All]; }
    }
    Constraint {
      { NameOfCoef u; NameOfConstraint Dirichlet; }
      { NameOfCoef u; NameOfConstraint Link; }
      If(gauge)
        { NameOfCoef u; EntityType EdgesOfTreeIn; EntitySubType StartingOn;
          NameOfConstraint Gauge; }
      EndIf
    }
  }
}
Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Galerkin { [ Dof{d u}, {d u} ]; In Omega; Jacobian Vol; Integration I; }
      Galerkin { [ eps * Dof{u}, {u} ]; In Omega; Jacobian Vol; Integration I; }
      Galerkin { [ -f[], {u} ]; In Omega; Jacobian Vol; Integration I; }
    }
  }
}
Resolution {
  { Name R; System { { Name A; NameOfFormulation F; } }
    Operation { Generate[A]; Solve[A]; SaveSolution[A]; } }
}
PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name u2; Value { Integral { [ SquNorm[{u}] ]; In Omega; Jacobian Vol; Integration I; } } }
      { Name b2; Value { Integral { [ SquNorm[{d u}] ]; In Omega; Jacobian Vol; Integration I; } } }
    }
  }
}
PostOperation {
  { Name P; NameOfPostProcessing P;
    Operation {
      Print[ u2[Omega], OnGlobal, Format Table, File "u2.txt" ];
      Print[ b2[Omega], OnGlobal, Format Table, File "b2.txt" ];
    }
  }
}
