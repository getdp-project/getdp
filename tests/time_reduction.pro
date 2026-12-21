/* IterativeTimeReduction: the time step is reduced to locate the change of
   state of a global quantity, here U = sin(2 Pi t) (an equation without
   unknown coupling), on the mesh of time_reduction.geo:

   getdp time_reduction.pro -msh time_reduction.msh -solve R -setnumber Set s

   Set 1: ChangeSign: the steps of 0.1 are reduced around t = 0.5 and t = 1.
   Set 2: ChangeReference to 0.5 (Criterion 0.1), with a Flag: the steps are
   reduced where U crosses 0.5 (1/12 and 5/12), and the flag is switched.
   The times and the flag are printed after each step (times.txt). */

DefineConstant[ Set = 1 ];

Group { R = Region[1]; }

Function {
  Ref[] = 0.5;
  On[] = Constant[0]; // (Flag needs a constant expression)
}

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

If(Set == 1)
Resolution {
  { Name R;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      TimeLoopTheta[0, 0.7, 0.1, 1] {
        IterativeTimeReduction {
          System A;
          Criterion 1e-2;
          DivisionCoefficient 2;
          ChangeOfState { { Type ChangeSign; Quantity U; In R; } }
          Operation { Generate[A]; Solve[A]; }
          OperationEnd {
            SaveSolution[A];
            Print[{$Time, $DTime, On[]}, Format "%.12g %.12g %g",
              File "times.txt"];
          }
        }
      }
    }
  }
}
Else
Resolution {
  { Name R;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      TimeLoopTheta[0, 0.7, 0.1, 1] {
        IterativeTimeReduction {
          System A;
          Criterion 1e-2;
          DivisionCoefficient 2;
          ChangeOfState { { Type ChangeReference; Quantity U; In R; Function Ref[];
            Criterion 0.1; Flag On; } }
          Operation { Generate[A]; Solve[A]; }
          OperationEnd {
            SaveSolution[A];
            Print[{$Time, $DTime, On[]}, Format "%.12g %.12g %g",
              File "times.txt"];
          }
        }
      }
    }
  }
}
EndIf
