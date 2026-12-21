/* $RelaxFac and $SolveJacAdaptFailed, on the mesh of time_schemes.geo:

   getdp relaxation_factor.pro -msh time_schemes.msh -solve R

   The uniform solution of u + u^3 = 50, with Newton's method from u = 0, where
   the residual is proportional to 50 and the increment is 50. A factor of 0.05
   (u = 2.5) decreases the residual, factors of 1 and 0.5 increase it. getdp
   stops with an error if:

   - SolveJac_AdaptRelax with the only factor 0.05 fails, or does not fail with
     1 and 0.5 (it failed when the last factor of the list was reached, unless
     all the factors were to be tried);
   - an IterativeLoop keeps the failure of a previous one;
   - $RelaxFac is not the factor of the last iteration of SolveJac (it was that
     of the first one). */

Group {
  Omega = Region[{1, 2}];
}

Constraint {
  { Name Init; Case { { Region Omega; Type Init; Value 0; } } }
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Lin; } } }
}

Integration {
  { Name Int;
    Case { { Type Gauss; Case { { GeoElement Line; NumberOfPoints 4; } } } }
  }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name s; NameOfCoef u; Function BF_Node; Support Omega;
        Entity NodesOf[All]; }
    }
    Constraint {
      { NameOfCoef u; EntityType NodesOf; NameOfConstraint Init; }
    }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Omega; Jacobian Vol; Integration Int; }
      Integral { [ {u}^3 - 50, {u} ]; In Omega; Jacobian Vol; Integration Int; }
      Integral { JacNL[ 3 * {u}^2 * Dof{u}, {u} ]; In Omega; Jacobian Vol;
        Integration Int; }
    }
  }
}

Resolution {
  { Name R;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      InitSolution[A]; GenerateJac[A];
      SolveJac_AdaptRelax[A, List[{0.05}], 0];
      Print[ {$RelaxFac, $SolveJacAdaptFailed}, File "factors.txt",
        Format "%g %g" ];
      Test[$SolveJacAdaptFailed != 0 || $RelaxFac != 0.05] {
        Error["SolveJac_AdaptRelax failed with a decrease of the residual"];
      }
      For all In {0:1}
        RemoveLastSolution[A]; InitSolution[A]; GenerateJac[A];
        SolveJac_AdaptRelax[A, List[{1, 0.5}], all];
        Print[ {$RelaxFac, $SolveJacAdaptFailed}, File "factors.txt",
          Format "%g %g" ];
        Test[$SolveJacAdaptFailed != 1 || $RelaxFac != 0.5] {
          Error["SolveJac_AdaptRelax did not fail"];
        }
      EndFor
      RemoveLastSolution[A]; InitSolution[A];
      IterativeLoop[30, 1e-12, ($Iteration < 3) ? 0.05 : 1] {
        GenerateJac[A]; SolveJac[A];
      }
      PostOperation[Solution];
      Print[ {$RelaxFac, $SolveJacAdaptFailed}, File "factors.txt",
        Format "%g %g" ];
      Test[$SolveJacAdaptFailed != 0 || $RelaxFac != 1 ||
           Fabs[#1 + #1^3 - 50] > 1e-6] {
        Error["Wrong relaxation factor or solution after IterativeLoop"];
      }
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name u; Value { Term { [ {u} ]; In Omega; Jacobian Vol; } } }
    }
  }
}

PostOperation {
  { Name Solution; NameOfPostProcessing P;
    Operation {
      Print[ u, OnPoint {0.1, 0, 0}, Format Table, File "u.txt",
        StoreInRegister 1 ];
    }
  }
}
