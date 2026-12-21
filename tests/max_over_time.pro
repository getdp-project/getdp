/* MaxOverTime over all the solutions of a time loop, or a part of them. On the
   mesh of time_schemes.geo:

   getdp max_over_time.pro -msh time_schemes.msh -solve R

   u is uniform and decreases with the time steps: 4, 3, 2 at the times 0,
   0.5, 1 (the solutions of a longer time loop are not all kept in memory). So the maximum of u in a time interval is its first
   solution, which is the initial solution (4) if the interval starts at 0; the
   maximum of -u is its last solution. getdp stops with an error if one of them
   is wrong. */

Group {
  Omega = Region[{1, 2}];
  Left = Region[1];
}

Constraint {
  { Name Step; Case { { Region Left; Value 1; TimeFunction 4 - $TimeStep; } } }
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
      { Name s; NameOfCoef u; Function BF_Node; Support Omega;
        Entity NodesOf[All]; }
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
  { Name R;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      InitSolution[A]; SaveSolution[A];
      TimeLoopTheta[0, 1, 0.5, 1] {
        Generate[A]; Solve[A]; SaveSolution[A];
      }
      PostOperation[Maxima];
      Test[Fabs[#1 - 4] > 1e-9 || Fabs[#2 - 3] > 1e-9 || Fabs[#3 + 3] > 1e-9] {
        Error["Wrong maximum over time"];
      }
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name all; Value { Term { [ MaxOverTime[{u}, 0, 1] ]; In Omega;
            Jacobian Vol; } } }
      { Name part; Value { Term { [ MaxOverTime[{u}, 0.2, 1] ]; In Omega;
            Jacobian Vol; } } }
      { Name negative; Value { Term { [ MaxOverTime[-{u}, 0, 0.6] ]; In Omega;
            Jacobian Vol; } } }
    }
  }
}

PostOperation {
  { Name Maxima; NameOfPostProcessing P; LastTimeStepOnly;
    Operation {
      Print[ all, OnPoint {0.1, 0, 0}, Format Table, File "max_over_time.txt",
        StoreInRegister 1 ];
      Print[ part, OnPoint {0.1, 0, 0}, Format Table,
        File > "max_over_time.txt", StoreInRegister 2 ];
      Print[ negative, OnPoint {0.1, 0, 0}, Format Table,
        File > "max_over_time.txt", StoreInRegister 3 ];
    }
  }
}
