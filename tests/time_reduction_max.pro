/* IterativeTimeReduction that reaches NbrMaxIteration before its Criterion,
   on the mesh of time_reduction.geo:

   getdp time_reduction_max.pro -msh time_reduction.msh -solve R

   U = sin(2 Pi t + 0.3) changes sign at t = 0.452: the step of 0.1 that ends
   at 0.5 is reduced to 0.45 (no change of sign), then to 0.475. The time step
   ends there: OperationEnd is performed with this solution (it was not: the
   step was lost). The times are printed after each step (times_max.txt). */

Group { R = Region[1]; }

FunctionSpace {
  { Name S; Type Scalar;
    BasisFunction {
      { Name sr; NameOfCoef ur; Function BF_Region; Support R; Entity R; }
    }
    GlobalQuantity { { Name U; Type AliasOf; NameOfCoef ur; } }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name U; Type Global; NameOfSpace S[U]; } }
    Equation {
      GlobalTerm { [ Dof{U}, {U} ]; In R; }
      GlobalTerm { [ -Sin[2 * Pi * $Time + 0.3], {U} ]; In R; }
    }
  }
}

Resolution {
  { Name R;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      Evaluate[$reduced = 0];
      Generate[A]; Solve[A]; SaveSolution[A];
      TimeLoopTheta[0, 0.5, 0.1, 1] {
        IterativeTimeReduction {
          System A;
          Criterion 1e-2;
          DivisionCoefficient 2;
          NbrMaxIteration 2;
          ChangeOfState { { Type ChangeSign; Quantity U; In R; } }
          Operation { Generate[A]; Solve[A]; }
          OperationEnd {
            SaveSolution[A];
            Print[{$Time, $DTime}, Format "%.12g %.12g", File "times_max.txt"];
            Test[Abs[$Time - 0.475] < 1e-10] { Evaluate[$reduced = 1]; }
          }
        }
      }
      Test[$reduced != 1] {
        Error["OperationEnd not performed at the end of the reduced time step"];
      }
    }
  }
}
