/* Values of functions in a complex system that were wrong. On the mesh of
   time_schemes.geo:

   getdp function_values_complex.pro -msh time_schemes.msh -solve R

   - Sqrt, Log and the power of the opposite of a positive number: Sqrt[-4] is
     2i, Log[-1] is i Pi and (-4)^0.5 is 2i (the zero imaginary part of the
     opposite is -0, which gave the values on the other side of the branch
     cut: -2i, -i Pi, -2i);
   - AcousticFieldSoftCylinder and AcousticFieldHardCylinder with an incidence
     angle a: the field scattered by the cylinder of radius R for the plane
     wave exp(i k (x cos a + y sin a)). On the soft cylinder the sum of both
     is zero, and for both cylinders the field is the one of the angle 0 at
     the point turned by -a (they were the fields of the angle -a);
   - VirtualWork of a complex vector is that of its real part, without
     imaginary part (it kept the imaginary part of its argument). With b =
     (b1, b2, 0), for the node at x = 0.5, whose shape function has the
     gradient (-1/h, 0, 0) in the element from x = 0.5 to 0.5 + h, the
     integral over this element of SquNorm[b] Grad n - 2 (b . Grad n) b is
     (b1^2 - b2^2, 2 b1 b2, 0), i.e. (-3, 4, 0) for the real part (1, 2, 0) of
     b = (1 + 3i, 2 - i, 0), and zero at the other nodes of the region on the
     left: these values, and the integral of the norm of the imaginary part
     (zero), are compared with the reference.

   getdp stops with an error if one of the other values is wrong. */

Group {
  Omega = Region[{1, 2}];
  Left = Region[1];
  Right = Region[2];
}

Function {
  Wrong[] = !(Norm[$1 - $2] < $3); // (also if nan)

  four[] = 4;

  // a cylinder of radius R, the incidence angle a, and points at the angle $1
  // on the cylinder and further
  k = 3; R = 1; a = 0.7;
  angles() = {0.3, 1.2, 2.5};
  p[] = Vector[$2 * Cos[$1], $2 * Sin[$1], 0];
  Incident[] = Complex[Cos[k * $1 * Vector[Cos[a], Sin[a], 0]],
                       Sin[k * $1 * Vector[Cos[a], Sin[a], 0]]];

  b[] = Vector[Complex[1, 3], Complex[2, -1], 0];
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
    System { { Name A; NameOfFormulation F; Type Complex; Frequency 1; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];

      Print[{Im[Sqrt[-4]], Im[Log[-1]], Im[(-4)^0.5], Im[Sqrt[-four[]]]},
        Format "Imaginary parts: %g %g %g %g",
        File "function_values_complex.txt"];
      Test[Wrong[Sqrt[-4], Complex[0, 2], 1e-12] ||
           Wrong[Sqrt[-four[]], Complex[0, 2], 1e-12] ||
           Wrong[Sqrt[-Complex[4, 0]], Complex[0, 2], 1e-12] ||
           Wrong[Log[-1], Complex[0, Pi], 1e-12] ||
           Wrong[Log10[-10], Complex[1, Pi / Log[10]], 1e-12] ||
           Wrong[(-4)^0.5, Complex[0, 2], 1e-12] ||
           Wrong[(-four[])^0.5, Complex[0, 2], 1e-12]] {
        Error["Wrong Sqrt, Log or power of the opposite of a real number"];
      }
      // (below the cut, as before)
      Test[Wrong[Sqrt[Complex[-4, -1e-30]], Complex[0, -2], 1e-12] ||
           Wrong[Sqrt[Conj[Complex[-4, 1e-30]]], Complex[0, -2], 1e-12]] {
        Error["Wrong Sqrt below the branch cut"];
      }

      For i In {0:2}
        t = angles(i);
        Print[{Norm[AcousticFieldSoftCylinder[p[t, R]]{k, R, a} +
                    Incident[p[t, R]]]},
          Format Sprintf("Angle %g: total field on the soft cylinder %%.3g", t)];
        Test[Wrong[AcousticFieldSoftCylinder[p[t, R]]{k, R, a},
                   -Incident[p[t, R]], 1e-6] ||
             Wrong[AcousticFieldSoftCylinder[p[t, 1.3]]{k, R, a},
                   AcousticFieldSoftCylinder[p[t - a, 1.3]]{k, R}, 1e-12]] {
          Error["Wrong incidence angle of AcousticFieldSoftCylinder"];
        }
        Test[Wrong[AcousticFieldHardCylinder[p[t, 1.3]]{k, R, a},
                   AcousticFieldHardCylinder[p[t - a, 1.3]]{k, R}, 1e-12]] {
          Error["Wrong incidence angle of AcousticFieldHardCylinder"];
        }
      EndFor

      PostOperation[P];
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name f; Value { Integral { [ VirtualWork[b[]] ]; In Omega;
            Jacobian Vol; Integration Int; } } }
      { Name imaginary; Value { Integral { [ Norm[Im[VirtualWork[b[]]]] ];
            In Omega; Jacobian Vol; Integration Int; } } }
    }
  }
}

PostOperation {
  { Name P; NameOfPostProcessing P;
    Operation {
      Print[ f[Right], OnRegion NodesOf[Left], Format Table,
        File "virtual_work.txt" ];
      Print[ imaginary[Right], OnRegion NodesOf[Left], Format Table,
        File "virtual_work_imaginary.txt" ];
    }
  }
}
