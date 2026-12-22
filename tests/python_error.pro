/* An exception in the code of Python[] is an error. On the mesh of
   time_schemes.geo:

   getdp python_error.pro -msh time_schemes.msh -solve R
   getdp python_error.pro -msh time_schemes.msh -solve R -setnumber Script 1

   The second call of Python[], whose code (or whose script python_error.py,
   with Script = 1) uses a name that is not defined, must stop getdp with the
   error "Python error in ..." (the exception was ignored: the value was the
   one left in `output' by the first call, 4, and the run went on). */

DefineConstant[ Script = 0 ];

Group {
  Omega = Region[{1, 2}];
}

Function {
  square[] = Python[$1]{"output = input[0]**2"};
  If(Script)
    wrong[] = Python[$1]{"python_error.py"};
  Else
    wrong[] = Python[$1]{"output = undefined_name * input[0]"};
  EndIf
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
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Omega; Jacobian Vol; Integration Int; }
    }
  }
}

Resolution {
  { Name R;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      Print[{square[2]}, Format "Square: %g"];
      Print[{wrong[3]}, Format "Value after the exception: %g"];
    }
  }
}
