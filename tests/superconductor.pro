/* The functions for superconductors with a power law. On the mesh of
   time_schemes.geo (no field is computed):

   getdp superconductor.pro -msh time_schemes.msh -solve R

   e = rho(j) j, with rho(j) = (Ec / Jc) (|j| / Jc)^(n - 1):

   - RhoPowerLaw: rho, zero for j = 0;
   - DEDJPowerLaw: the tensor de/dj, compared with finite differences of e
     along the three axes, which is rho plus DRhoDJTimesJPowerLaw;
   - DRhoDJTimesJPowerLawTS2D: the same for the value of a current density of
     fixed direction, (n - 1) rho;
   - AnisotropicRhoPowerLaw: rho0 along the normal of the tape, rho in its
     plane; AnisotropicDEDJPowerLaw: de/dj, compared with finite differences
     for a current density in the plane of the tape;
   - Lambda_CurrentSharingHom: the solution lambda of a lambda^n + lambda = 1,
     and 0 without critical current.

   getdp stops with an error if a value is wrong. */

Group {
  Omega = Region[{1, 2}];
}

Function {
  Wrong[] = !(Norm[$1 - $2] < $3 * Norm[$2]); // (also if nan)

  Ec = 1e-4; Jc = 3e8; n = 21; rho0 = 2e-8;
  rho[] = Ec / Jc * (Norm[$1] / Jc)^(n - 1);
  e[] = RhoPowerLaw[Norm[$1], Jc, n]{Ec} * $1;
  dj = 1e-6 * Jc;

  // the tape turned by the angle a about z: its normal and a current density
  // in its plane
  a = 0.4;
  Normal_[] = Vector[Cos[a], -Sin[a], 0];
  Tangent[] = Vector[Sin[a], Cos[a], 0];
  jt[] = 0.9 * Jc * Tangent[] + 0.5 * Jc * Vector[0, 0, 1];
  et[] = AnisotropicRhoPowerLaw[$1, Jc, n, rho0, a]{Ec} * $1;

  // current sharing: thicknesses of the normal conductor and of the
  // superconductor, and resistivity of the normal conductor
  tn = 1e-4; ts = 2e-6; rhon = 2e-10;
  lambda[] = Lambda_CurrentSharingHom[$1, $2, rhon, n]{Ec, 1e-10, 60, tn, ts};
  alpha[] = rho[$1] * ts / (ts + tn) / ts / (rhon / tn);
}

Jacobian {
  { Name J; Case { { Region All; Jacobian Lin; } } }
}

Integration {
  { Name I;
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

// (a resolution needs a system)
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
    System { { Name A; NameOfFormulation F; } }
    Operation {
      Evaluate[ $j = Vector[0.7 * Jc, -0.4 * Jc, 0.6 * Jc] ];
      Test[Wrong[RhoPowerLaw[Norm[$j], Jc, n]{Ec}, rho[$j], 1e-12] ||
           RhoPowerLaw[0, Jc, n]{Ec} != 0] {
        Error["Wrong value of RhoPowerLaw"]; }
      Test[Wrong[DRhoDJTimesJPowerLawTS2D[Norm[$j], Jc, n]{Ec},
                 (n - 1) * rho[$j], 1e-12]] {
        Error["Wrong value of DRhoDJTimesJPowerLawTS2D"]; }

      For i In {1:3}
        Evaluate[ $u = Vector[(i == 1), (i == 2), (i == 3)] ];
        Evaluate[ $de = (e[$j + dj * $u] - e[$j - dj * $u]) / (2 * dj) ];
        Test[Wrong[DEDJPowerLaw[$j, Jc, n]{Ec} * $u, $de, 1e-6]] {
          Error["Wrong value of DEDJPowerLaw"]; }
        Test[Wrong[DRhoDJTimesJPowerLaw[$j, Jc, n]{Ec} * $u + rho[$j] * $u,
                   $de, 1e-6]] {
          Error["Wrong value of DRhoDJTimesJPowerLaw"]; }
      EndFor

      Test[Wrong[et[Normal_[]], rho0 * Normal_[], 1e-12] ||
           Wrong[et[jt[]], rho[jt[]] * jt[], 1e-12]] {
        Error["Wrong value of AnisotropicRhoPowerLaw"]; }
      // (along the normal, the derivative at a current density in the plane is
      // rho0)
      Test[Wrong[AnisotropicDEDJPowerLaw[jt[], Jc, n, rho0, a]{Ec} * Normal_[],
                 rho0 * Normal_[], 1e-12]] {
        Error["Wrong value of AnisotropicDEDJPowerLaw along the normal"]; }
      For i In {1:2}
        Evaluate[ $u = (i == 1) ? Tangent[] : Vector[0, 0, 1] ];
        Test[Wrong[AnisotropicDEDJPowerLaw[jt[], Jc, n, rho0, a]{Ec} * $u,
                   (et[jt[] + dj * $u] - et[jt[] - dj * $u]) / (2 * dj),
                   1e-6]] {
          Error["Wrong value of AnisotropicDEDJPowerLaw in the plane"]; }
      EndFor

      Evaluate[ $lambda = lambda[1.2 * Jc, Jc] ];
      Test[Wrong[alpha[1.2 * Jc] * $lambda^n + $lambda, 1, 1e-7] ||
           lambda[1.2 * Jc, 0] != 0] {
        Error["Wrong value of Lambda_CurrentSharingHom"]; }
      Print[{$lambda, Norm[et[jt[]]]}, Format "%.8g %.8g",
        File "superconductor.txt"];
    }
  }
}
