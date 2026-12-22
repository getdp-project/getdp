// Operands that used to crash GetDP or to give undefined results:
// - StrSub with a start outside the string (an empty string beyond the end)
//   and with a negative length (the rest of the string);
// - dJn and dYn with a negative order (J_-n = (-1)^n J_n, Y_-n = (-1)^n Y_n);
// - with -setnumber Which 1 to 6, what must stop with an error: a numeric
//   constant used as a list of strings (1), a modulo by zero in a constant
//   expression (2) and at run time, where both operands are truncated to
//   integers (3), a time derivative without any solution (4), and an overflow
//   of JnComplex, in a complex system (5), and of KnComplex (6).
// Mesh: time_schemes.geo.

DefineConstant[ Which = 0 ];

s1 = StrSub["abc", 5];
s2 = StrSub["abc", -1];
s3 = StrSub["abcdef", 2, -1];
s4 = StrSub["abcdef", 1, 2];
If(StrCmp[s1, ""] || StrCmp[s2, "abc"] || StrCmp[s3, "cdef"] ||
   StrCmp[s4, "bc"])
  Error["Wrong StrSub"];
EndIf

If(7 % 2 != 1 || -7 % 3 != -1)
  Error["Wrong modulo in a constant expression"];
EndIf

If(Which == 1)
  n = 3;
  t = StrCat[n()];
EndIf
If(Which == 2)
  zero = 0;
  m = 5 % zero;
EndIf

Group { Omega = Region[{1, 2}]; }
Jacobian { { Name J; Case { { Region All; Jacobian Vol; } } } }
Integration { { Name I; Case { { Type Gauss; Case {
  { GeoElement Line; NumberOfPoints 2; } } } } } }
FunctionSpace {
  { Name H; Type Form0;
    BasisFunction { { Name sn; NameOfCoef un; Function BF_Node; Support Omega;
        Entity NodesOf[All]; } }
  }
}
Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Omega; Jacobian J; Integration I; }
    }
  }
}
Resolution {
  { Name R;
    System {
      { Name A; NameOfFormulation F;
        If(Which == 5)
          Type Complex; Frequency 1;
        EndIf
      }
    }
    Operation {
      // (scipy.special.jvp and yvp at 3.7)
      Print[{dJn[-1, 3.7], dJn[-2, 3.7], dYn[-1, 3.7], dYn[-3, 3.7],
             dJn[-1, 0]},
        Format "%.12g %.12g %.12g %.12g %.12g", File "bad_operands.txt"];
      Test[Fabs[dJn[-1, 3.7] - 0.41377992978888345] > 1e-12 ||
           Fabs[dJn[-2, 3.7] + 0.17769555614998464] > 1e-12 ||
           Fabs[dYn[-1, 3.7] - 0.006540379999593893] > 1e-12 ||
           Fabs[dYn[-3, 3.7] + 0.35255351454202255] > 1e-12 ||
           Fabs[dJn[-1, 0] + 0.5] > 1e-14] {
        Error["Wrong dJn or dYn with a negative order"];
      }
      Test[(7.9 % 2.5) != 1 || (-7 % 3) != -1] {
        Error["Wrong modulo at run time"];
      }
      If(Which == 3)
        Print[{5 % 0.5}];
      EndIf
      If(Which == 4)
        Print[{Dt[$Time^2]}];
      EndIf
      If(Which == 5)
        Print[{JnComplex[0, Complex[1, 800]]}];
      EndIf
      If(Which == 6)
        Print[{KnComplex[0, -800]}];
      EndIf
    }
  }
}
