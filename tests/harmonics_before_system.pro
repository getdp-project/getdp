// The number of harmonics before any operation on a system is that of the
// first system of the resolution: the imaginary part of an expression that is
// evaluated at the start of a resolution on a complex system must not be lost.
// Mesh: time_schemes.geo.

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
    System { { Name A; NameOfFormulation F; Type Complex; Frequency 1; } }
    Operation {
      Print[{Im[Complex[1, 2]], Im[Complex[1, 2] * Complex[0, 1]],
             Im[JnComplex[0, Complex[1, 1]]]},
        Format "%.12g %.12g %.12g", File "harmonics_before_system.txt"];
      Test[Fabs[Im[Complex[1, 2]] - 2] > 1e-14 ||
           Fabs[Im[Complex[1, 2] * Complex[0, 1]] - 1] > 1e-14 ||
           Fabs[Im[JnComplex[0, Complex[1, 1]]] + 0.4965299476091221] > 1e-12] {
        Error["Imaginary part lost before the first operation on a system"];
      }
    }
  }
}
