/* Loops that check the convergence of a post-operation, on the unit square of
   parallel.geo, run without MPI and on several ranks (see run_test.py):

   getdp parallel_loop.pro -msh parallel.msh -solve Loop -pos Loop
     a nonlinear diffusion problem, with a tolerance on the maximum of the
     solution in TimeLoopAdaptive and in IterativeLoopAdvanced. The first Print
     of the post-operation is written by the first rank only and the second one
     by all of them, but all the ranks need the values of both. */

Group {
  Domain = Region[1];
  Left = Region[2];
  Right = Region[3];
  Everything = Region[{Domain, Left, Right}];
}

Function {
  // the sources grow with time from the zero initial solution
  f[] = 10 * Sin[3 * X[]] * Cos[2 * Y[]] * $Time;
  k[] = 1 + $1^2;
}

Jacobian {
  { Name Vol; Case { { Region Everything; Jacobian Vol; } } }
}

Integration {
  { Name Int;
    Case {
      { Type Gauss;
        Case {
          { GeoElement Triangle; NumberOfPoints 4; }
          { GeoElement Line; NumberOfPoints 2; }
        }
      }
    }
  }
}

Constraint {
  { Name Dirichlet;
    Case {
      { Region Left; Value 0; }
      { Region Right; Value 1; TimeFunction $Time; }
    }
  }
}

FunctionSpace {
  { Name H_u; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node; Support Domain;
        Entity NodesOf[Everything]; }
    }
    Constraint {
      { NameOfCoef un; EntityType NodesOf; NameOfConstraint Dirichlet; }
    }
  }
}

Formulation {
  // Dt u - div((1 + u^2) grad u) = f, by fixed point iterations
  { Name Diffusion; Type FemEquation;
    Quantity {
      { Name u; Type Local; NameOfSpace H_u; }
    }
    Equation {
      Integral { DtDof[ Dof{u}, {u} ]; In Domain; Jacobian Vol;
        Integration Int; }
      Integral { [ k[{u}] * Dof{d u}, {d u} ]; In Domain; Jacobian Vol;
        Integration Int; }
      Integral { [ -f[], {u} ]; In Domain; Jacobian Vol; Integration Int; }
    }
  }
}

Resolution {
  { Name Loop;
    System {
      { Name A; NameOfFormulation Diffusion; }
    }
    Operation {
      InitSolution[A]; SaveSolution[A];
      TimeLoopAdaptive[ 0, 0.5, 0.01, 1e-4, 0.1, "Euler", {},
        System { { A, 0.05, 0.05, LinfNorm } }
        PostOperation { { Maximum, 0.05, 0.05, LinfNorm } } ] {
        IterativeLoopAdvanced[ 30, 1,
          System { { A, 1e-8, 1e-8, Solution LinfNorm } }
          PostOperation { { Maximum, 1e-8, 1e-8, LinfNorm } } ] {
          Generate[A]; Solve[A];
        }
      } {
        SaveSolution[A];
      }
    }
  }
}

PostProcessing {
  { Name Diffusion; NameOfFormulation Diffusion;
    Quantity {
      { Name u; Value { Term { [ {u} ]; In Domain; Jacobian Vol; } } }
      { Name max; Value { Term { Type Global; [ #7 ]; In Domain; } } }
    }
  }
}

PostOperation {
  { Name Maximum; NameOfPostProcessing Diffusion;
    Operation {
      Print[ u, OnElementsOf Domain, StoreMaxInRegister 7, Format Table,
        LastTimeStepOnly, File "loop_u.txt" ];
      Print[ max, OnRegion Domain, Format TimeTable, LastTimeStepOnly,
        File "loop_max.txt" ];
    }
  }
  { Name Loop; NameOfPostProcessing Diffusion;
    Operation {
      // (all the steps: the same ones must be taken on any number of ranks)
      Print[ u, OnElementsOf Domain, Format TimeTable, File "u.txt" ];
    }
  }
}
