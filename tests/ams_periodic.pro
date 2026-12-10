// hypre's AMS (Hiptmair-Xu) preconditioner with periodic Link constraints:
// (curl u, curl v) + eps (u, v) = (f, v) with BF_Edge on the unit cube of
// legendre.geo (dim = 3), with n x u = 0 on Bnd and the unknowns at x = 1
// linked to those at x = 0 (per = 1), and at y = 1 to those at y = 0 (per = 2,
// with the edges of the corner lines linked twice). The discrete gradient must
// merge the periodic copies of the nodes: otherwise A G != 0 and AMS needs
// many more iterations (the test runs CG with a maximum number of iterations).
// With p > 0, the space is BF_HcurlLegendreNoGrad of order p, for
// -getdp_solver auto: AMS on its Whitney functions and a smoother on the others
DefineConstant[ dim = 3, eps = 1e-6, p = 0 ];
Include "legendre_common.pro";
Constraint {
  { Name Dirichlet; Case { { Region Bnd; Value 0; } } }
}
Function {
  // divergence-free, periodic along x and y
  f[] = Vector[Sin[2*Pi*Y[]], Sin[2*Pi*Z[]], Sin[2*Pi*X[]]];
}
FunctionSpace {
  { Name H; Type Form1;
    BasisFunction {
      If(p == 0)
        { Name s; NameOfCoef u; Function BF_Edge; Support Dom; Entity EdgesOf[All]; }
      Else
        { Name s; NameOfCoef u; Function BF_HcurlLegendreNoGrad; Order p;
          Support Dom; }
      EndIf
    }
    Constraint {
      { NameOfCoef u; NameOfConstraint Dirichlet; }
      If(link)
        { NameOfCoef u; NameOfConstraint Periodic; }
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
      { Name b2; Value { Integral { [ SquNorm[{d u}] ]; In Omega; Jacobian Vol; Integration I; } } }
    }
  }
}
PostOperation {
  { Name P; NameOfPostProcessing P;
    Operation {
      Print[ b2[Omega], OnGlobal, Format Table, File "b2.txt" ];
    }
  }
}
