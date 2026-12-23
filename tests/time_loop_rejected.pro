/* TimeLoopAdaptive on a nonlinear diffusion problem whose coefficient is NaN
   when the time step is above DTimeBad, like a nonlinear iteration that blows
   up: the time step must be rejected, and the next tries, with smaller time
   steps, must work up to the end time:

   gmsh time_loop_rejected.geo -1
   getdp time_loop_rejected.pro -msh time_loop_rejected.msh -solve R
     -setnumber PostCriterion 0 (or 1) -setnumber AddByHand 0 (or 1)

   PostCriterion = 1: the error is estimated with a PostOperation, and no system
   is in the criterion: the next try started from the rejected solution, with
   NaNs. AddByHand = 1: the solution is updated by hand, as for a relaxation,
   with AddVector in vectors that had NaNs, which it kept when its first factor
   is 1. In both cases all the tries failed, until the time step was too small.

   The energy at the end time is written in energy.txt. */

DefineConstant[ PostCriterion = 0, AddByHand = 0, DTimeBad = 0.021 ];

Group {
  Bar = Region[1];
  Left = Region[2];
  Domain = Region[{Bar, Left, 3}];
}

Function {
  nan[] = ($DTime > DTimeBad && $Time > 0.05) ? 0 / ($Time - $Time) : 0;
  k[] = 1 + $1^2 + nan[];
  dkdu[] = 2 * $1 + nan[];
  source[] = 10 * Sin[6 * $Time];
}

Constraint {
  { Name u; Case { { Region Left; Value 0; } } }
}

FunctionSpace {
  { Name H1; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node; Support Domain;
        Entity NodesOf[All]; }
    }
    Constraint {
      { NameOfCoef un; EntityType NodesOf; NameOfConstraint u; }
    }
  }
}

Jacobian {
  { Name Lin; Case { { Region All; Jacobian Lin; } } }
}

Integration {
  { Name I; Case { { Type Gauss;
        Case { { GeoElement Line; NumberOfPoints 3; } } } } }
}

Formulation {
  { Name Diffusion; Type FemEquation;
    Quantity {
      { Name u; Type Local; NameOfSpace H1; }
    }
    Equation {
      Integral { DtDof [ Dof{u}, {u} ]; In Bar; Jacobian Lin; Integration I; }
      Integral { [ k[{u}] * Dof{d u}, {d u} ]; In Bar; Jacobian Lin;
        Integration I; }
      Integral { JacNL [ dkdu[{u}] * {d u} * Dof{u}, {d u} ]; In Bar;
        Jacobian Lin; Integration I; }
      Integral { [ -source[], {u} ]; In Bar; Jacobian Lin; Integration I; }
    }
  }
}

Macro SolveStep
  CopySolution[A, 'x0'];
  IterativeLoopAdvanced[20, 1, System { { A, 1e-8, 1e-8, Solution LinfNorm } }]
  {
    GenerateJac[A]; SolveJac[A];
  }
  If(AddByHand)
    CopySolution[A, 'x1'];
    AddVector[A, 1, 'x1', -1, 'x0', 'dx']; // dx = x1 - x0
    AddVector[A, 1, 'x0', 1, 'dx', 'x1']; // x1 = x0 + dx
    CopySolution['x1', A];
  EndIf
Return

Resolution {
  { Name R;
    System { { Name A; NameOfFormulation Diffusion; } }
    Operation {
      InitSolution[A];
      CopySolution[A, 'dx']; // (creates the vector)
      If(PostCriterion == 0)
        TimeLoopAdaptive[0, 0.3, 0.01, 1e-6, 0.05, "Euler", {},
          System { { A, 1e-2, 1e-2, LinfNorm } }] {
          Call SolveStep;
        } {
          SaveSolution[A];
        }
      Else
        TimeLoopAdaptive[0, 0.3, 0.01, 1e-6, 0.05, "Euler", {},
          PostOperation { { Energy, 1e-2, 1e-2, LinfNorm } }] {
          Call SolveStep;
        } {
          SaveSolution[A];
        }
      EndIf
      PostOperation[EnergyAtEnd];
    }
  }
}

PostProcessing {
  { Name Energy; NameOfFormulation Diffusion;
    Quantity {
      { Name energy; Value { Integral { [ {u}^2 ]; In Bar; Jacobian Lin;
            Integration I; } } }
    }
  }
}

PostOperation {
  { Name Energy; NameOfPostProcessing Energy; LastTimeStepOnly 1;
    Operation {
      Print[ energy, OnGlobal, Format Table, StoreInVariable $energy,
        File "" ];
    }
  }
  { Name EnergyAtEnd; NameOfPostProcessing Energy; LastTimeStepOnly 1;
    Operation {
      Print[ energy, OnGlobal, Format Table, File >> "energy.txt" ];
    }
  }
}
