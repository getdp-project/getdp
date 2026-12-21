/* Values of functions of expressions that were wrong. On the mesh of
   time_schemes.geo:

   getdp complex_functions.pro -msh time_schemes.msh -solve R

   In a real system:
   - TanhC2 is 1 for a large argument (it was nan);
   - a value has no imaginary part: Im is 0 and Cart2Pol the absolute value,
     also after a function that computes a complex value (they read what this
     one had left);
   - SetCumulativeVariable of a variable that does not exist gives the value,
     also for a vector (it stopped with an error).

   In a complex system:
   - TanhC2 of a complex number, and Cart2Pol of 0 and of a complex number;
   - DyadGreenHom and CurlDyadGreenHom for both signs s of the time, against
     the closed form, with r the distance to the source, n the unit vector from
     it, g = exp(-s i k r) / (4 Pi r) and z = s i k r:
       G v = g ((1 + (1 + z) / z^2) v - (1 + 3 (1 + z) / z^2) (n . v) n)
       (curl G) v = -g (1 + z) / r n x v
     (they were wrong for s = 1);
   - AcousticFieldHardCylinder of a range of modes: the modes 0 and 1 against
     their expression with Bessel functions, and the sum of the modes, taken
     one by one, against the whole range (the mode 0 read past the end of a
     table, and the first mode of a range was that of the soft cylinder).

   getdp stops with an error if a value is wrong. */

Group {
  Omega = Region[{1, 2}];
}

Function {
  Wrong[] = !(Norm[$1 - $2] < 1e-9); // (also if nan)

  // the source, the point, the wave number and a vector
  xs = 0.1; ys = 0.2; zs = 0.3;
  p[] = Vector[0.7, 0.4, -0.3];
  k = 2;
  v[] = Vector[1, -2, 0.5];
  d[] = p[] - Vector[xs, ys, zs];
  r[] = Norm[d[]];
  n[] = d[] / r[];
  z[] = Complex[0, $1 * k * r[]];
  g[] = Complex[Cos[k * r[]], -$1 * Sin[k * r[]]] / (4 * Pi * r[]);
  a[] = (1 + z[$1]) / (z[$1] * z[$1]);
  G[] = g[$1] * ((1 + a[$1]) * v[] - (1 + 3 * a[$1]) * (n[] * v[]) * n[]);
  CurlG[] = -g[$1] * (1 + z[$1]) / r[] * (n[] /\ v[]);

  // a cylinder of radius R, and the point at the distance rc and angle t
  R = 1; rc = 1.3; t = 0.4;
  pc[] = Vector[rc * Cos[t], rc * Sin[t], 0];
  Mode[] = -$2 * Cos[$1 * t] * dJn[$1, k * R] /
    Complex[dJn[$1, k * R], dYn[$1, k * R]] *
    Complex[Jn[$1, k * rc], Yn[$1, k * rc]];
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
    System {
      { Name A; NameOfFormulation F; }
      { Name B; NameOfFormulation F; Type Complex; Frequency 1; }
    }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      Print[{TanhC2[800], TanhC2[-800], TanhC2[0.5], Im[KnComplex[0, -1.5]],
             Cart2Pol[KnComplex[0, -1.5]], Cart2Pol[-3]},
        Format "Real system: %.10g %.10g %.10g %.10g %.10g %.10g",
        File "complex_functions.txt"];
      Test[Wrong[TanhC2[800], 1] || Wrong[TanhC2[-800], -1] ||
           Wrong[TanhC2[0.5], Tanh[0.5]]] {
        Error["Wrong TanhC2"];
      }
      Test[Wrong[Im[KnComplex[0, -1.5]], 0] ||
           Wrong[Cart2Pol[KnComplex[0, -1.5]], 0.2138055626475257] ||
           Wrong[Cart2Pol[-3], 3]] {
        Error["Wrong Im or Cart2Pol in a real system"];
      }
      Evaluate[SetCumulativeVariable[Vector[1, 2, 3]]{$sum}];
      Evaluate[SetCumulativeVariable[Vector[1, 0, 1]]{$sum}];
      Test[Wrong[$sum, Vector[2, 2, 4]]] {
        Error["Wrong SetCumulativeVariable"];
      }

      Generate[B]; Solve[B]; SaveSolution[B];
      Test[Wrong[TanhC2[Complex[800, 1]], 1] ||
           Wrong[TanhC2[Complex[0.3, 0.4]], Complex[Sinh[0.6], Sin[0.8]] /
                 (Cosh[0.6] + Cos[0.8])]] {
        Error["Wrong TanhC2 of a complex number"];
      }
      Test[Wrong[Cart2Pol[Complex[0, 0]], 0] ||
           Wrong[Cart2Pol[Complex[-3, 4]], Complex[5, Atan2[4, -3]]]] {
        Error["Wrong Cart2Pol of a complex number"];
      }
      For s In {-1:1:2}
        Print[{Norm[DyadGreenHom[xs, ys, zs, p[], k, s] * v[] - G[s]],
               Norm[CurlDyadGreenHom[xs, ys, zs, p[], k, s] * v[] - CurlG[s]]},
          Format Sprintf("Sign %g: errors %%.3g %%.3g", s)];
        Test[Wrong[DyadGreenHom[xs, ys, zs, p[], k, s] * v[], G[s]]] {
          Error[Sprintf("Wrong DyadGreenHom (sign of the time %g)", s)];
        }
        Test[Wrong[CurlDyadGreenHom[xs, ys, zs, p[], k, s] * v[], CurlG[s]]] {
          Error[Sprintf("Wrong CurlDyadGreenHom (sign of the time %g)", s)];
        }
      EndFor
      Print[{Re[AcousticFieldHardCylinder[pc[]]{k, R, 0, 0, 6}],
             Im[AcousticFieldHardCylinder[pc[]]{k, R, 0, 0, 6}]},
        Format "Hard cylinder: %.10g %.10g", File "complex_functions.txt"];
      Test[Wrong[AcousticFieldHardCylinder[pc[]]{k, R, 0, 0, 1}, Mode[0, 1]] ||
           Wrong[AcousticFieldHardCylinder[pc[]]{k, R, 0, 1, 2},
                 Complex[0, 1] * Mode[1, 2]] ||
           Wrong[AcousticFieldHardCylinder[pc[]]{k, R, 0, 0, 1} +
                 AcousticFieldHardCylinder[pc[]]{k, R, 0, 1, 2} +
                 AcousticFieldHardCylinder[pc[]]{k, R, 0, 2, 3} +
                 AcousticFieldHardCylinder[pc[]]{k, R, 0, 3, 4} +
                 AcousticFieldHardCylinder[pc[]]{k, R, 0, 4, 5} +
                 AcousticFieldHardCylinder[pc[]]{k, R, 0, 5, 6},
                 AcousticFieldHardCylinder[pc[]]{k, R, 0, 0, 6}]] {
        Error["Wrong AcousticFieldHardCylinder of a range of modes"];
      }
    }
  }
}
