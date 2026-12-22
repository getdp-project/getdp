// TimeLoopRungeKutta with a constraint that has a TimeFunction, on the mesh of
// read_solution_schemes.geo:
//
//   getdp runge_kutta_constraint.pro -msh read_solution_schemes.msh -solve R
//
// The heat equation u_t = u_xx on [0, 1] with u(0, t) = sin(3 t) and u = 0 at
// t = 0. The imposed value followed neither its time function (it was 1 at
// all the stages) nor its time derivative in the DtDof term: u(0.3, 1) was
// 0.9513 instead of 0.4574.
//
// The classical Runge-Kutta method (500 time steps, for its stability on this
// mesh) and the Crank-Nicolson scheme (2000 time steps) solve the same
// system of ordinary differential equations: both give u(0.3, 1) = 0.4573553
// (they differ by 6e-8), and u(0, 1) = sin(3) = 0.1411200. The run stops with
// an error if they differ by more than 1e-6.

Function { g[] = Sin[3 * $Time]; }
Group { Omega = Region[1]; Left = Region[2]; }
Jacobian { { Name J; Case { { Region All; Jacobian Lin; } } } }
Integration { { Name I; Case { { Type Gauss; Case {
  { GeoElement Line; NumberOfPoints 2; } } } } } }
Constraint {
  { Name D; Case { { Region Left; Value 1; TimeFunction g[]; } } }
}
FunctionSpace {
  { Name H; Type Form0;
    BasisFunction { { Name sn; NameOfCoef un; Function BF_Node; Support Omega;
        Entity NodesOf[All]; } }
    Constraint { { NameOfCoef un; EntityType NodesOf; NameOfConstraint D; } }
  }
}
Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { DtDof[ Dof{u}, {u} ]; In Omega; Jacobian J; Integration I; }
      Integral { [ Dof{d u}, {d u} ]; In Omega; Jacobian J; Integration I; }
    }
  }
}
Resolution {
  { Name R;
    System {
      { Name A; NameOfFormulation F; }
      { Name B; NameOfFormulation F; }
    }
    Operation {
      InitSolution[A];
      TimeLoopRungeKutta[A, 0, 1, 1 / 500,
        {0, 0, 0, 0,  0.5, 0, 0, 0,  0, 0.5, 0, 0,  0, 0, 1, 0},
        {1 / 6, 1 / 3, 1 / 3, 1 / 6}, {0, 0.5, 0.5, 1}];
      PostOperation[RungeKutta];
      SetTime[0]; SetTimeStep[0];
      InitSolution[B];
      TimeLoopTheta[0, 1, 1 / 2000, 0.5] { Generate[B]; Solve[B]; }
      PostOperation[CrankNicolson];
      Test[Fabs[#1 - #2] > 1e-6 || Fabs[#3 - Sin[3]] > 1e-6] {
        Print[{#1, #2, #3}, Format
          "u(0.3, 1) = %.8g (Runge-Kutta), %.8g (Crank-Nicolson), u(0, 1) = %.8g"];
        Error["Wrong solution of TimeLoopRungeKutta with a time function"];
      }
    }
  }
}
PostProcessing {
  { Name PA; NameOfFormulation F; NameOfSystem A;
    Quantity { { Name u; Value { Term { [ {u} ]; In Omega; Jacobian J; } } } }
  }
  { Name PB; NameOfFormulation F; NameOfSystem B;
    Quantity { { Name u; Value { Term { [ {u} ]; In Omega; Jacobian J; } } } }
  }
}
PostOperation {
  { Name RungeKutta; NameOfPostProcessing PA;
    Operation {
      Print[ u, OnPoint{0.3, 0, 0}, LastTimeStepOnly, Format Table,
        File "runge_kutta_constraint.txt", StoreInRegister 1 ];
      Print[ u, OnPoint{0, 0, 0}, LastTimeStepOnly, Format Table,
        File "runge_kutta_constraint_left.txt", StoreInRegister 3 ];
    }
  }
  { Name CrankNicolson; NameOfPostProcessing PB;
    Operation {
      Print[ u, OnPoint{0.3, 0, 0}, LastTimeStepOnly, Format Table,
        File "", StoreInRegister 2 ];
    }
  }
}
