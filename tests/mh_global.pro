/* MHCouplingFromTime in a GlobalTerm (the Jacobian of a nonlinear circuit
   element in a harmonic balance), on the mesh of line_search.geo:

   getdp mh_global.pro -msh line_search.msh -solve Newton

   A loop with a voltage source Vs = V0 + V1 cos(w t), a resistor R and a
   nonlinear element v = g(i) = i + i^3, whose current i is a global quantity,
   is solved for the harmonics of i (with and without the DC frequency, DC =
   1 or 0). The residual of the nonlinear element is a MHFromTime and its
   Jacobian a MHCouplingFromTime, both in a GlobalTerm: Newton's method must
   converge in a few iterations, which it only does with the exact Jacobian.
   (With DC, i has 0.271077 for DC and 0.897917 for the cosine of w; without,
   0.943399 and -0.077584 for the cosines of w and 3 w, the solution in time at
   each instant; the harmonic balance with NbH = 9 gives them to 1e-5.) */

DefineConstant[ DC = 1, NbH = 9, NbS = 32 ];

Group { Loop = Region[{100}]; } // (not in the mesh)

Function {
  R = 0.5; V0 = 0.7; V1 = 2; Freq = 50;
  g[] = $1 + $1^3;
  dg[] = 1 + 3 * $1^2;
  If(DC)
    Frequencies() = {0 : NbH * Freq : Freq};
    Vs[] = Complex[V0, 0, V1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
  Else
    Frequencies() = {Freq : NbH * Freq : Freq};
    Vs[] = Complex[V1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
  EndIf
}

FunctionSpace {
  { Name Hi; Type Scalar;
    BasisFunction {
      { Name s; NameOfCoef ii; Function BF_Region; Support Loop; Entity Loop; }
    }
    GlobalQuantity { { Name I; Type AliasOf; NameOfCoef ii; } }
  }
}

Formulation {
  { Name Circuit; Type FemEquation;
    Quantity { { Name I; Type Global; NameOfSpace Hi [I]; } }
    Equation {
      GlobalTerm { [ R * Dof{I}, {I} ]; In Loop; }
      GlobalTerm { [ MHFromTime[ g[{I}] ]{NbS}, {I} ]; In Loop; }
      GlobalTerm { JacNL[ MHCouplingFromTime[ dg[{I}] ]{NbS} * Dof{I}, {I} ];
        In Loop; }
      GlobalTerm { [ -Vs[], {I} ]; In Loop; }
    }
  }
}

Resolution {
  { Name Newton;
    System {
      { Name A; NameOfFormulation Circuit; Type Complex;
        Frequency Frequencies(); }
    }
    Operation {
      InitSolution[A];
      // (7 iterations with the exact Jacobian)
      IterativeLoopAdvanced[10, 1, System { {A, 1e-10, 1e-12, Solution LinfNorm} }] {
        GenerateJac[A]; SolveJac[A];
      }
      Test[$NonlinearConverged == 1]{ }{
        Error["Newton's method did not converge in 10 iterations"]; }
      PostOperation[I];
    }
  }
}

PostProcessing {
  { Name Circuit; NameOfFormulation Circuit;
    Quantity { { Name I; Value { Term { [ {I} ]; In Loop; } } } }
  }
}

PostOperation {
  { Name I; NameOfPostProcessing Circuit;
    Operation { Print[ I, OnRegion Loop, Format Table, File "I.txt" ]; }
  }
}
