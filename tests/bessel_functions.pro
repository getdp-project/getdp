/* Bessel functions of the first kind at 0, and Bessel functions of a complex
   argument in a real system. On the mesh of time_schemes.geo:

   getdp bessel_functions.pro -msh time_schemes.msh -solve R

   - At 0, JnSph is 1 for the order 0 and 0 for the others, and dJnSph is 1/3
     for the order 1 and 0 for the others; at 1, JnSph[0, 1] = sin(1) and
     dJnSph[0, 1] = cos(1) - sin(1). dJn is 1/2 at 0 for the order 1, and 0
     for the others.
   - In a real system the argument of JnComplex and KnComplex has no imaginary
     part. KnComplex[0, -1.5] is complex, 0.2138 - 5.17 i: only its real part is
     an argument of the other functions.

   getdp stops with an error if a value is wrong. */

Group {
  Omega = Region[{1, 2}];
}

Function {
  Check[] = Fabs[$1 - $2] > 1e-9 || $1 != $1;
  k0[] = 0.2138055626475257; // K0(1.5)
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
      Integral { [ -1, {u} ]; In Omega; Jacobian Vol; Integration Int; }
    }
  }
}

Resolution {
  { Name R;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      Print[{JnSph[0, 0], JnSph[1, 0], JnSph[2, 0]},
        Format "JnSph at 0: %g %g %g",
        File "bessel_functions.txt"];
      Print[{dJnSph[0, 0], dJnSph[1, 0], dJnSph[2, 0]},
        Format "dJnSph at 0: %g %g %g",
        File "bessel_functions.txt"];
      Print[{JnComplex[0, KnComplex[0, -1.5]], Jn[0, k0[]]},
        Format "J0(Re(K0(-1.5))) = %.10g, reference %.10g",
        File "bessel_functions.txt"];
      Print[{KnComplex[0, KnComplex[0, -1.5]], KnComplex[0, k0[]]},
        Format "K0(Re(K0(-1.5))) = %.10g, reference %.10g",
        File "bessel_functions.txt"];
      Test[Check[JnSph[0, 0], 1] || Check[JnSph[1, 0], 0] ||
           Check[JnSph[2, 0], 0] || Check[JnSph[0, 1], Sin[1]]] {
        Error["Wrong JnSph"];
      }
      Test[Check[dJnSph[0, 0], 0] || Check[dJnSph[1, 0], 1/3] ||
           Check[dJnSph[2, 0], 0] || Check[dJnSph[0, 1], Cos[1] - Sin[1]]] {
        Error["Wrong dJnSph"];
      }
      Test[Check[dJn[0, 0], 0] || Check[dJn[1, 0], 1/2] || Check[dJn[2, 0], 0] ||
           Check[dJn[1, 1], Jn[0, 1] - Jn[1, 1]]] {
        Error["Wrong dJn"];
      }
      Test[Check[JnComplex[0, KnComplex[0, -1.5]], Jn[0, k0[]]] ||
           Check[KnComplex[0, KnComplex[0, -1.5]], KnComplex[0, k0[]]]] {
        Error["Wrong JnComplex or KnComplex in a real system"];
      }
    }
  }
}
