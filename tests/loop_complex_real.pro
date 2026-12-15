// The residual recomputed by IterativeLoopAdvanced (RecalcResidual) for a
// complex system A when the last operation of the loop is on a real system B:
// A was generated again with the number of harmonics of B, without the
// imaginary part of its DtDof term, and the loop never converged.
//
// v'' - j w v = -10 x on [0, 1] with v(0) = 0 and v(1) = 1 (system A, complex)
// and w'' = -10 x with the same conditions (system B, real, its own function
// space), with B generated after A in the loop; the problems are linear, so
// that the loop must converge at the second iteration.

Group { Omega = Region[1]; Left = Region[2]; Right = Region[3]; }

Function { f[] = 10 * X[]; }

Constraint {
  { Name D; Case { { Region Left; Value 0; } { Region Right; Value 1; } } }
}

FunctionSpace {
  { Name HA; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef vn; Function BF_Node; Support Omega;
        Entity NodesOf[All]; }
    }
    Constraint { { NameOfCoef vn; EntityType NodesOf; NameOfConstraint D; } }
  }
  { Name HB; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef wn; Function BF_Node; Support Omega;
        Entity NodesOf[All]; }
    }
    Constraint { { NameOfCoef wn; EntityType NodesOf; NameOfConstraint D; } }
  }
}

Jacobian { { Name J; Case { { Region All; Jacobian Lin; } } } }

Integration {
  { Name I; Case { { Type Gauss;
        Case { { GeoElement Line; NumberOfPoints 2; } } } } }
}

Formulation {
  { Name FA; Type FemEquation;
    Quantity { { Name v; Type Local; NameOfSpace HA; } }
    Equation {
      Integral { [ Dof{d v}, {d v} ]; In Omega; Jacobian J; Integration I; }
      Integral { DtDof[ Dof{v}, {v} ]; In Omega; Jacobian J; Integration I; }
      Integral { [ -f[], {v} ]; In Omega; Jacobian J; Integration I; }
    }
  }
  { Name FB; Type FemEquation;
    Quantity { { Name w; Type Local; NameOfSpace HB; } }
    Equation {
      Integral { [ Dof{d w}, {d w} ]; In Omega; Jacobian J; Integration I; }
      Integral { [ -f[], {w} ]; In Omega; Jacobian J; Integration I; }
    }
  }
}

Resolution {
  { Name Check;
    System {
      { Name A; NameOfFormulation FA; Type Complex; Frequency 1; }
      { Name B; NameOfFormulation FB; }
    }
    Operation {
      InitSolution[A]; InitSolution[B];
      Evaluate[ $it = 0 ];
      IterativeLoopAdvanced[10, 1,
        System { { A, 1e-10, 1e-12, RecalcResidual MeanL2Norm } }] {
        Evaluate[ $it = $it + 1 ];
        GenerateJac[A]; SolveJac[A]; Generate[B];
      }
      Test[$NonlinearConverged != 1 || $it > 2] {
        Error["IterativeLoopAdvanced did not converge at the second iteration"];
      }
      PostOperation[V];
    }
  }
}

PostProcessing {
  { Name V; NameOfFormulation FA; NameOfSystem A;
    Quantity { { Name v; Value { Term { [ {v} ]; In Omega; Jacobian J; } } } }
  }
}

PostOperation {
  { Name V; NameOfPostProcessing V;
    Operation {
      Print[ v, OnPoint {0.5, 0, 0}, Format Table, File "v.txt" ];
    }
  }
}
