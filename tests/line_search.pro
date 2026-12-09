// The line search of IterativeLoopAdvanced (LineSearch): Newton's method on
// atan(u) = 0 from u = 2 diverges (2, -3.54, 13.95, ...); with the line search
// the second iterate is halved back (-0.77) and the iterations converge to 0
DefineConstant[ LS = 1 ]; // 0: no line search (diverges)

Group { Omega = Region[1]; }

Function { u0 = 2; }

Constraint {
  { Name Init; Case { { Region Omega; Type Init; Value u0; } } }
}

Jacobian { { Name J; Case { { Region All; Jacobian Lin; } } } }

Integration {
  { Name I; Case { { Type Gauss;
        Case { { GeoElement Line; NumberOfPoints 3; } } } } }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction { { Name sn; NameOfCoef un; Function BF_Node; Support Omega;
        Entity NodesOf[All]; } }
    Constraint { { NameOfCoef un; EntityType NodesOf; NameOfConstraint Init; } }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Atan[{u}], {u} ]; In Omega; Jacobian J; Integration I; }
      Integral { JacNL [ 1 / (1 + SquNorm[{u}]) * Dof{u}, {u} ]; In Omega;
        Jacobian J; Integration I; }
    }
  }
}

Resolution {
  { Name Newton;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      InitSolution[A];
      If(LS)
        IterativeLoopAdvanced[20, 1,
          System { { A, 1e-10, 1e-12, Residual MeanL2Norm } },
          LineSearch { 1/16 } ] {
          GenerateJac[A]; SolveJac[A];
        }
      Else
        IterativeLoopAdvanced[20, 1,
          System { { A, 1e-10, 1e-12, Residual MeanL2Norm } }] {
          GenerateJac[A]; SolveJac[A];
        }
      EndIf
      SaveSolution[A];
      PostOperation[U];
      // (also an error if u is NaN)
      Test[Abs[$u] < 1e-8]{ }{ Error["Newton did not converge to 0"]; }
      Test[$NonlinearConverged == 1]{ }{
        Error["The loop is not reported as converged"]; }
    }
  }
}

PostProcessing {
  { Name U; NameOfFormulation F;
    Quantity { { Name u; Value { Term { [ {u} ]; In Omega; Jacobian J; } } } } }
}

PostOperation {
  { Name U; NameOfPostProcessing U;
    Operation {
      Print[ u, OnPoint{0.5, 0, 0}, Format Table, File "u.txt",
        StoreInVariable $u ];
    }
  }
}
