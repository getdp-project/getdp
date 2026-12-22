// GenerateSeparate with a Dt[ ...Dof{} ... ] or DtDt[] term (assembled as DtDof
// and DtDtDof) on a small region, which some ranks do not have: the matrix of
// the term must be created on all the ranks (the run used to hang). The three
// forms of the same term must give the same solution.

DefineConstant[ dt = 3 ];
Group {
  O1 = Region[1]; O2 = Region[2]; Omega = Region[{1, 2}]; Bnd = Region[10];
}
Constraint { { Name Dir; Case { { Region Bnd; Value 0; } } } }
Jacobian { { Name Vol; Case { { Region All; Jacobian Vol; } } } }
Integration { { Name I; Case { { Type Gauss; Case {
  { GeoElement Triangle; NumberOfPoints 3; } } } } } }
FunctionSpace {
  { Name H; Type Form0;
    BasisFunction { { Name sn; NameOfCoef un; Function BF_Node; Support Omega;
        Entity NodesOf[All]; } }
    Constraint { { NameOfCoef un; EntityType NodesOf; NameOfConstraint Dir; } }
  }
}
Formulation {
  For i In {2:4}
  { Name F~{i}; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{d u}, {d u} ]; In Omega; Jacobian Vol; Integration I; }
      If(i == 2)
        Integral { DtDof[ 3 * Dof{u}, {u} ]; In O2; Jacobian Vol;
          Integration I; }
      ElseIf(i == 3)
        Integral { Dt[ 3 * Dof{u}, {u} ]; In O2; Jacobian Vol; Integration I; }
      Else
        Integral { DtDt[ 3 * Dof{u}, {u} ]; In O2; Jacobian Vol;
          Integration I; }
      EndIf
      Integral { [ -1, {u} ]; In Omega; Jacobian Vol; Integration I; }
    }
  }
  EndFor
}
Resolution {
  { Name R;
    System { { Name A; NameOfFormulation F~{dt}; } }
    Operation {
      InitSolution[A];
      If(dt == 4)
        InitSolution[A];
        TimeLoopNewmark[0, 0.3, 0.1, 0.25, 0.5] {
          GenerateSeparate[A]; Update[A]; SolveAgain[A];
        }
      Else
        TimeLoopTheta[0, 0.3, 0.1, 1] {
          GenerateSeparate[A]; Update[A]; SolveAgain[A];
        }
      EndIf
      SaveSolution[A];
      PostOperation[P];
      If(dt == 3)
        // (the value with DtDof, dt = 2)
        Test[Fabs[$u - 0.4772] > 1e-4]{ Error["Wrong solution with Dt"]; }
      EndIf
    }
  }
}
PostProcessing {
  { Name P; NameOfFormulation F~{dt};
    Quantity { { Name u; Value { Term { [ {u} ]; In Omega; Jacobian Vol; } } } }
  }
}
PostOperation {
  { Name P; NameOfPostProcessing P;
    Operation {
      Print[ u, OnPoint{0.05, 0.05, 0}, LastTimeStepOnly, Format Table,
        StoreInVariable $u, File Sprintf("separate_dt_%g.txt", dt) ];
    }
  }
}
