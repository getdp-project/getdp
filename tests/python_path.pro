/* Python[] with a script given by a path relative to the directory of this file
   and by an absolute path. On the mesh of time_schemes.geo:

   getdp ./python_path.pro -msh time_schemes.msh -solve R

   (with ./, so that the directory put before a relative path is not empty)

   The script python_path.py returns 2 x + 1. getdp stops with an error if a
   value is wrong. */

Group {
  Omega = Region[{1, 2}];
}

Function {
  relative[] = Python[$1]{"python_path.py"};
  absolute[] = Python[$1]{AbsolutePath["python_path.py"]};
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
      Print[{relative[3], absolute[4]}, Format "%g %g",
        File "python_path.txt"];
      Test[relative[3] != 7 || absolute[4] != 9] {
        Error["Wrong value of a Python script"];
      }
    }
  }
}
