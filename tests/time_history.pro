/* Functions of the time history of a quantity, and constraints that depend
   on the time step, in a post-processing run on its own. On the mesh of
   time_schemes.geo:

   gmsh time_schemes.geo -1
   getdp time_history.pro -msh time_schemes.msh -solve Steps
   getdp time_history.pro -msh time_schemes.msh -pos Values

   u is fixed to the number of the time step on the left ($TimeStep in the
   time function of its constraint) and free on the right: it is equal to it
   everywhere.

   - In the post-processing alone, the values of the constraint are those of
     each time step (they were all computed with $TimeStep = 0).
   - MaxOverTime and FourierSteinmetz go through the solutions of the time
     steps: what is evaluated after them in an expression is evaluated with
     the solution of the current time step (it was with the last solution
     they had used). */

Group {
  Omega = Region[{1, 2}];
  Left = Region[1];
}

Function {
  step[] = $TimeStep;
}

Constraint {
  { Name Step; Case { { Region Left; Value 1; TimeFunction step[]; } } }
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Lin; } } }
}

Integration {
  { Name Int;
    Case { { Type Gauss; Case { { GeoElement Line; NumberOfPoints 2; } } } }
  }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name s; NameOfCoef u; Function BF_Node;
        Support Omega; Entity NodesOf[All]; }
    }
    Constraint {
      { NameOfCoef u; EntityType NodesOf; NameOfConstraint Step; }
    }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{d u}, {d u} ]; In Omega; Jacobian Vol; Integration Int; }
    }
  }
}

Resolution {
  { Name Steps;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      InitSolution[A]; SaveSolution[A];
      TimeLoopTheta[0, 1, 0.25, 1] {
        Generate[A]; Solve[A]; SaveSolution[A];
      }
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name u; Value { Term { [ {u} ]; In Omega; Jacobian Vol; } } }
      { Name max; Value { Term { [ MaxOverTime[{u}, 0, 1] ]; In Omega;
            Jacobian Vol; } } }
      { Name afterMax; Value { Term { [ 0 * MaxOverTime[{u}, 0, 1] + {u} ];
            In Omega; Jacobian Vol; } } }
      { Name afterFourier; Value { Term { [
              0 * FourierSteinmetz[{u}, 0, 0.8, 1, 1, 2] + {u} ];
            In Omega; Jacobian Vol; } } }
    }
  }
}

PostOperation {
  { Name Values; NameOfPostProcessing P;
    Operation {
      Print[ u, OnPoint {0.1, 0, 0}, Format TimeTable, File "u.txt" ];
      Print[ max, OnPoint {0.1, 0, 0}, Format TimeTable, File "max.txt" ];
      Print[ afterMax, OnPoint {0.1, 0, 0}, Format TimeTable,
        File "after_max.txt" ];
      Print[ afterFourier, OnPoint {0.1, 0, 0}, Format TimeTable,
        File "after_fourier.txt" ];
    }
  }
}
