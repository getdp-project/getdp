// Photonics tutorial P22: scattering of a plane wave by a sphere, the 3D
// problem of photonics tutorial P17 reduced to a sequence of 2D problems on a
// meridian half-plane, one per azimuthal order m, with a spherical or
// cylindrical PML.
//
// Azimuthal decomposition. The sphere is invariant under rotation about the
// y-axis. In the cylindrical coordinates (rho, psi, y) around that axis, any
// field is a sum of azimuthal Fourier modes,
//
//   E(rho, psi, y) = sum_m E_m(rho, y) exp(i m psi),
//
// where the components of "E_m" are taken in the local basis (e_rho, e_y,
// e_psi), and, since the problem (the permittivity, the PMLs) does not depend
// on psi, the modes do not couple: each one solves a 2D problem on the
// meridian half-plane rho > 0. The axisymmetric Jacobians of GetDP ("VolAxi",
// see GetDP tutorial 4) assume that this half-plane is the half-plane x > 0
// of the plane xy, with the y-axis as the axis of revolution: x is "rho", and
// the direction z, normal to the plane, is "e_psi" (with psi increasing from
// the x-axis towards the z-axis). For an introduction to the finite element
// modeling of such bodies of revolution, see J.-M. Jin, "The Finite Element
// Method in Electromagnetics", 3rd ed., Wiley-IEEE Press (2014).
//
// Formulation. As for the conical incidence of photonics tutorial P15, with the
// invariant direction z replaced by the azimuthal direction: the field of the
// mode m is split into its meridian part "Et" (components along rho and y,
// Form1) and its azimuthal part "El" (along e_psi, Form1P), and the derivative
// along psi, "(1 / rho) d / dpsi", becomes a multiplication by "i m / rho":
//
//   curl E = {d Et} + {d El} + i (m / rho) e_psi /\ Et,
//
// i.e. the formulation of P15 with "k1z" replaced by "m / rho" (the test
// functions are the conjugate modes, "exp(-i m psi)"). With "VolAxi", GetDP
// accounts for the metric of the cylindrical coordinates: the integrals carry
// the factor "rho" (the factor 2 Pi of the integration over psi is left out),
// and "{d Et}" and "{d El}" are the curls of "Et" and "El" in cylindrical
// coordinates. The Form1P basis functions are divided by "rho": the unknown
// is in fact "rho E_psi", which vanishes on the axis.
//
// Conditions on the axis. On the axis rho = 0, the field must be regular: "rho
// E_psi" vanishes for all m (homogeneous Dirichlet condition on "El"), and the
// component along the axis, "E_y", vanishes for m != 0 (a field of the form
// "E_y exp(i m psi)" would be multivalued on the axis). With m != 0, the
// terms in "m / rho" are singular on the axis: the integrals are computed with
// Gauss points, which never lie on the axis. The other regularity conditions,
// "E_rho = E_psi = 0" on the axis for m = 0 and |m| >= 2, and "E_psi = i m
// E_rho" for m = +-1, are not imposed: the discrete field satisfies them
// approximately. Two function spaces, without and with the condition on "E_y",
// are used for m = 0 and m != 0. The Fourier decomposition with edge elements
// and these conditions on the axis are analyzed in P. Lacoste, "Solution of
// Maxwell equation in axisymmetric geometry by Fourier series decomposition
// and by use of H(rot) conforming finite element", Numer. Math. 84, 577
// (2000).
//
// Plane wave. The plane wave of P15 (here in a homogeneous background, with the
// y-axis as the axis of revolution), "E0 exp(i k1 . r)", with "k1 = -k_bg
// (sin(theta_i) sin(phi_i), cos(theta_i), sin(theta_i) cos(phi_i))", is
// expanded on the azimuthal modes with the Jacobi-Anger expansion. With the
// component "k_t = k_bg sin(theta_i)" of "k1" normal to the axis, and its
// azimuth "psi_k" (angle of "(k1x, k1z)" from the x-axis towards z),
//
//   exp(i k1 . r) = exp(i k1y y) sum_n i^n J_n(k_t rho) exp(i n (psi - psi_k)),
//
// and the local components of "E0" add the factors "exp(+- i psi)": with
// "c_n = i^n J_n(k_t rho) exp(-i n psi_k) exp(i k1y y)", the mode m of the
// plane wave is
//
//   E_rho,m = ((E0x - i E0z) c_(m-1) + (E0x + i E0z) c_(m+1)) / 2,
//   E_y,m   = E0y c_m,
//   E_psi,m = ((E0z + i E0x) c_(m-1) + (E0z - i E0x) c_(m+1)) / 2.
//
// Angles, compared with photonics tutorial P17. The angles of the plane wave
// are those of P15 (hence their names "theta_i", "phi_i" and "psi_i", see
// P15): theta_i is measured from the y-axis (the axis of revolution here) and
// phi_i around it, from the z-axis towards x. In the 3D model of P17, the polar
// axis is z: (theta0, phi0) are measured from the z-axis and from the x-axis
// towards y, "k1 = -k_bg (sin(theta0) cos(phi0), sin(theta0) sin(phi0),
// cos(theta0))" and "spol = (sin(phi0), -cos(phi0), 0)". The two conventions
// differ by the cyclic permutation of the axes
//
//   (x, y, z) here = (y, z, x) in P17,
//
// a rotation (of 120 degrees about the direction x + y + z), which maps the
// polar axis z of P17 onto the axis of revolution y, and the vectors k1, spol
// and "E_p" of P17 onto those above: the same values, (theta_i, phi_i, psi_i)
// = (theta0, phi0, psi0), describe the same incidence relative to the polar
// axis, and give the same field, with its components permuted in the same way
// ((E_x, E_y, E_z) in P17 = (E_z, E_x, E_y) here). For the sphere, the
// efficiencies do not depend on the incidence at all; for another body of
// revolution, the 3D model of P17 with the axis of the body along z gives the
// results of this model for the same angles.
//
// Highest azimuthal order. At normal incidence (theta_i = 0 or 180 degrees,
// along the axis), "k_t = 0" and only the modes m = 1 and m = -1 are excited;
// otherwise, all the modes are, and the sum is truncated at |m| <= m_max. Each
// mode is driven by its own source only, supported by the sphere, where it
// involves "J_(m-1)", "J_m" and "J_(m+1)" of "k_t rho <= k_bg r_sph": since
// "J_n(x)" decays faster than exponentially once the order n exceeds x, so do
// the modes beyond "k_bg r_sph". Hence the automatic choice ("m_max_user =
// -1", the default, see the common file): "m_max = 1" at normal incidence,
// and "m_max = Ceil[k_bg r_sph] + 5" otherwise, the 5 extra orders covering
// the transition (the contributions of the modes, written in "modes.txt" and
// drawn by the driver, decrease by about two decades per order beyond "k_bg
// r_sph"). For another body of revolution, "r_sph" in this formula is the
// largest distance of the body to the axis.
//
// PMLs. The spherical PML of P17 is unchanged ("L" is written with the radial
// unit vector in the plane xy, and "I - e_r e_r" includes the azimuthal
// direction). The cylindrical PMLs stretch rho for rho > r_dom, as the
// cylindrical PML of photonics tutorial P05 ("rho -> rho~ = r_dom + s (rho -
// r_dom)"), and y for |y| > r_dom, as the Cartesian PMLs of P05: with "s_rho
// = s" and "s_y = s" in these layers (1 elsewhere), the equivalent materials
// "epsr = epsr_bg L" and "mur = L" have, in the local basis (rho, y, psi),
//
//   L = diag((rho~ / rho) s_y / s_rho, s_rho (rho~ / rho) / s_y,
//            s_rho s_y rho / rho~).
//
// Both give the same results, within the discretization error, once they are
// about a wavelength thick (see the study "pml" of the driver). The
// cylindrical PMLs are the ones to use with a substrate normal to the axis (as
// in photonics tutorial P09).
//
// Cross-sections. The efficiencies of P17 are integrals over the volume of
// products of a field and the conjugate of a field: by orthogonality of the
// "exp(i m psi)" over psi, they are sums over the modes of 2D integrals, with
// the factor "2 Pi". Each mode satisfies the energy balance "C_ext = C_sca +
// C_abs" to round-off, and so does the sum. For the sphere, the results do
// not depend on the incidence and must agree with those of P17 (and with the
// Mie series): this is the reference of the tutorial (see the driver).
//
// Two polarizations, one factorization. For each mode, the two polarizations
// share the matrix, as in P17 ("GenerateRHS" and "SolveAgain"); the matrix
// changes with m.
//
// 3D field. The field at the azimuth psi is the sum of the modes times "exp(i
// m psi)", in the local basis: on the half-plane psi = 0 (the meridian
// half-plane itself, where (e_rho, e_y, e_psi) = (e_x, e_y, e_z)), it is the
// plain sum of the modes; on the half-plane psi = Pi, the sum of the modes
// times "(-1)^m", with (e_rho, e_y, e_psi) = (-e_x, e_y, -e_z); in general,
// at the azimuth psi, e_rho = cos(psi) e_x + sin(psi) e_z and e_psi = -sin(psi)
// e_x + cos(psi) e_z. GetDP does not compute this sum: the modes are solved
// one after the other, each solve replacing the solution of the previous mode
// (and the modes m = 0 and m != 0 have different function spaces), and,
// unlike the efficiencies (scalars, summed on the fly in runtime variables,
// see the Resolution), the fields of the modes are only defined on the
// meridian half-plane, whereas their sum depends on psi. The total field of
// each mode is therefore printed along a line of the meridian half-plane, and
// the driver sums the modes to rebuild the 3D field along the line through
// the axis, to compare it with the Mie series. On demand, the total field of
// each mode is also printed on a grid of the meridian half-plane, from which
// the driver draws the 3D field in three planes (study "maps").
//
// Starting point for other models. Bodies of revolution at a fraction of the
// cost of 3D:
//  - spheroids, cylinders (pillars of metasurfaces), cones and tips
//    (tip-enhanced spectroscopy), core-shell particles, rings: the meridian
//    cross-section in the .geo;
//  - spectra of such particles over many wavelengths (as the gold sphere of the
//    driver);
//  - their resonances (whispering-gallery modes of microspheres and
//    microtoroids, per azimuthal order m): an eigenvalue problem per m instead
//    of the source, as photonics tutorial P08 does in 2D.

Include "plane_wave_scattering_axisymmetric_2p5D_common.pro";

Group {
  // Physical regions:
  Sphere     = Region[ 1 ];
  Background = Region[ 2 ];
  Pml        = Region[ 3 ];
  AxisY      = Region[ 20 ];

  // Abstract regions, as in photonics tutorial P17, and the axis:
  Vol_Phys_Wav = Region[ {Sphere, Background} ];
  Vol_Pml_Wav  = Region[ {Pml} ];
  Vol_Wav      = Region[ {Vol_Phys_Wav, Vol_Pml_Wav} ];
  Vol_Scat_Wav = Region[ {Sphere} ];
  Sur_Axis_Wav = Region[ {AxisY} ];
}

Function {
  I[] = Complex[0, 1];
  EZ[] = Vector[0, 0, 1];
  k0 = 2 * Pi / lambda0;
  k_bg = k0 * n_bg;

  // Materials and PMLs (see above):
  epsr[ Sphere ]     = Complex[epsr_sph_re, epsr_sph_im];
  epsr[ Background ] = epsr_bg;
  nu[ Vol_Phys_Wav ] = 1;
  s_pml[] = Complex[1, pml_sigma];
  If(pml_type == SPHERICAL)
    r[] = Norm[XYZ[]];
    P_r[] = SquDyadicProduct[XYZ[] / r[]];
    P_t[] = TensorDiag[1, 1, 1] - P_r[];
    r_t[] = r_dom + s_pml[] * (r[] - r_dom);
    epsr[ Vol_Pml_Wav ] = epsr_bg * (r_t[]^2 / (s_pml[] * r[]^2) * P_r[]
      + s_pml[] * P_t[]);
    nu[ Vol_Pml_Wav ] = s_pml[] * r[]^2 / r_t[]^2 * P_r[] + P_t[] / s_pml[];
  Else
    s_rho[] = (X[] > r_dom) ? s_pml[] : 1;
    rho_t[] = (X[] > r_dom) ? r_dom + s_pml[] * (X[] - r_dom) : X[];
    s_y[] = (Fabs[Y[]] > r_dom) ? s_pml[] : 1;
    L_xx[] = rho_t[] / X[] * s_y[] / s_rho[];
    L_yy[] = s_rho[] * rho_t[] / X[] / s_y[];
    L_zz[] = s_rho[] * s_y[] * X[] / rho_t[];
    epsr[ Vol_Pml_Wav ] = epsr_bg * TensorDiag[L_xx[], L_yy[], L_zz[]];
    nu[ Vol_Pml_Wav ] = TensorDiag[1 / L_xx[], 1 / L_yy[], 1 / L_zz[]];
  EndIf

  // Plane wave of photonics tutorial P15: wave vector, unit vector "spol"
  // normal to the plane of incidence (which contains the axis), and electric
  // field of polarization "$psi0" (0: p, Pi / 2: s):
  k1x = -k_bg * Sin[theta_i] * Sin[phi_i];
  k1y = -k_bg * Cos[theta_i];
  k1z = -k_bg * Sin[theta_i] * Cos[phi_i];
  k1[] = Vector[k1x, k1y, k1z];
  spol[] = Vector[-Cos[phi_i], 0, Sin[phi_i]];
  E_p[] = -(k1[] /\ spol[]) / k_bg;
  E0[] = Cos[$psi0] * E_p[] - Sin[$psi0] * spol[];

  // Mode "$m" of the plane wave (see above), in the local basis (rho, y, psi):
  k_t = k_bg * Sin[theta_i];
  psi_k = Atan2[k1z, k1x];
  phase_y[] = Complex[Cos[k1y * Y[]], Sin[k1y * Y[]]];
  For d In {-1 : 1}
    c~{d+1}[] = Complex[Cos[($m + d) * Pi / 2], Sin[($m + d) * Pi / 2]]
      * Jn[$m + d, k_t * X[]]
      * Complex[Cos[($m + d) * psi_k], -Sin[($m + d) * psi_k]] * phase_y[];
  EndFor
  E_inc[] = Vector[
    ((CompX[E0[]] - I[] * CompZ[E0[]]) * c~{0}[]
     + (CompX[E0[]] + I[] * CompZ[E0[]]) * c~{2}[]) / 2,
    CompY[E0[]] * c~{1}[],
    ((CompZ[E0[]] + I[] * CompX[E0[]]) * c~{0}[]
     + (CompZ[E0[]] - I[] * CompX[E0[]]) * c~{2}[]) / 2];

  // Factor "m / rho" of the curl (see above):
  m_rho[] = $m / X[];

  // Normalization of the efficiencies (see photonics tutorial P17):
  C_geo = Pi * r_sph^2;
}

Constraint {
  // Regularity on the axis (see above):
  { Name Axis;
    Case {
      { Region Sur_Axis_Wav; Type Assign; Value 0; }
    }
  }
}

// Supports of the function spaces:
Group {
  Dom_Hcurl_E_Wav = Region[ {Vol_Wav, Sur_Axis_Wav} ];
}

FunctionSpace {
  // Meridian part: edge elements of photonics tutorial P15, without (space 0,
  // for m = 0) or with (space 1, for m != 0) the condition "E_y = 0" on the
  // axis; azimuthal part: Form1P functions of P15, with "rho E_psi = 0" on the
  // axis:
  For s In {0 : 1}
    { Name Hcurl_Et_Wav~{s}; Type Form1;
      BasisFunction {
        { Name se; NameOfCoef ue; Function BF_HcurlLegendre;
          Order FE_order - 1;
          Support Dom_Hcurl_E_Wav; Entity Auto; }
      }
      Constraint {
        If(s == 1)
          { NameOfCoef ue; EntityType Auto; NameOfConstraint Axis; }
        EndIf
      }
    }
    { Name Hcurl_El_Wav~{s}; Type Form1P;
      BasisFunction {
        { Name sn; NameOfCoef un; Function BF_PerpendicularHcurlLegendre;
          Order FE_order;
          Support Dom_Hcurl_E_Wav; Entity Auto; }
      }
      Constraint {
        { NameOfCoef un; EntityType Auto; NameOfConstraint Axis; }
      }
    }
  EndFor
}

Jacobian {
  // Axisymmetric Jacobian (see GetDP tutorial 4):
  { Name VolAxi;
    Case {
      { Region All; Jacobian VolAxi; }
    }
  }
}

Integration {
  // Gauss rule on straight and curved elements, given explicitly: the
  // automatic rules (see photonics tutorial P01) are chosen for polynomial
  // integrands, whereas the integrands here contain the factors "m / rho" of
  // the derivative along psi, singular on the axis. With the automatic rules,
  // the efficiencies depend on the rule (by 1e-2 to 1e-1, with an energy
  // balance of 1e-2 with the low-order elements), and do not converge as
  // points are added. The rule "GaussLegendre" with "n^2" points (the rule of
  // "n" points along each side of a square, mapped to the triangle) integrates
  // exactly the polynomials of degree "2 n - 2": with "n = FE_order + 2", the
  // products of two functions of order "FE_order" and the factor "rho" of
  // "VolAxi". The rules of type "Gauss" have at most 16 points, too few for
  // the highest orders (with 12 points, the efficiencies are wrong from the
  // order 6 on):
  { Name Int;
    Case {
      { Type GaussLegendre;
        Case {
          { GeoElement Triangle; NumberOfPoints (FE_order + 2)^2; }
          { GeoElement Triangle2; NumberOfPoints (FE_order + 2)^2; }
          { GeoElement Triangle3; NumberOfPoints (FE_order + 2)^2; }
        }
      }
    }
  }
}

Formulation {
  // Weak formulation of photonics tutorial P15 with "k1z = m / rho" (see
  // above), and the source of the scattered field formulation of P17 in the
  // sphere; formulation 0 for m = 0, formulation 1 for m != 0:
  For s In {0 : 1}
    { Name Maxwell_E~{s}; Type FemEquation;
      Quantity {
        { Name Et; Type Local; NameOfSpace Hcurl_Et_Wav~{s}; }
        { Name El; Type Local; NameOfSpace Hcurl_El_Wav~{s}; }
      }
      Equation {
        Integral { [ -nu[] * Dof{d Et} , {d Et} ];
          In Vol_Wav; Jacobian VolAxi; Integration Int; }
        Integral { [ -nu[] * Dof{d El} , {d El} ];
          In Vol_Wav; Jacobian VolAxi; Integration Int; }
        If(s == 1)
          Integral { [ I[] * m_rho[] * nu[] * Dof{d El} , EZ[] /\ {Et} ];
            In Vol_Wav; Jacobian VolAxi; Integration Int; }
          Integral { [ -I[] * m_rho[] * nu[] * (EZ[] /\ Dof{Et}) , {d El} ];
            In Vol_Wav; Jacobian VolAxi; Integration Int; }
          Integral { [ -m_rho[]^2 * nu[] * (EZ[] /\ Dof{Et}) , EZ[] /\ {Et} ];
            In Vol_Wav; Jacobian VolAxi; Integration Int; }
        EndIf
        Integral { [ k0^2 * epsr[] * Dof{Et} , {Et} ];
          In Vol_Wav; Jacobian VolAxi; Integration Int; }
        Integral { [ k0^2 * epsr[] * Dof{El} , {El} ];
          In Vol_Wav; Jacobian VolAxi; Integration Int; }
        Integral { [ k0^2 * (epsr[] - epsr_bg) * E_inc[] , {Et} ];
          In Vol_Scat_Wav; Jacobian VolAxi; Integration Int; }
        Integral { [ k0^2 * (epsr[] - epsr_bg) * E_inc[] , {El} ];
          In Vol_Scat_Wav; Jacobian VolAxi; Integration Int; }
      }
    }
  EndFor
}

Resolution {
  { Name Wav_azimuthal_modes;
    System {
      { Name Sys_Wav~{0}; NameOfFormulation Maxwell_E~{0}; Type Complex; }
      { Name Sys_Wav~{1}; NameOfFormulation Maxwell_E~{1}; Type Complex; }
    }
    Operation {
      DeleteFile["modes.txt"];
      DeleteFile["E_line_modes.txt"];
      DeleteFile["E_grid_modes.txt"];
      DeleteFile["E_tot_modes.pos"];
      Evaluate[ $Q_ext_p = 0, $Q_abs_p = 0, $Q_sca_p = 0,
                $Q_ext_s = 0, $Q_abs_s = 0, $Q_sca_s = 0 ];
      // Loop over the azimuthal orders (a loop of the parser, as in photonics
      // tutorial P19); at normal incidence, the mode m = 0 is not excited:
      For m In {-m_max : m_max}
        If(!(m == 0 && (theta_i_deg == 0 || theta_i_deg == 180)))
          // System 0 for m = 0, 1 otherwise ("~{(m != 0)}"):
          Evaluate[ $m = m ];
          // p polarization: assembly, factorization and solve; s
          // polarization: new right-hand side, same factorization:
          Evaluate[ $psi0 = 0 ];
          Generate[Sys_Wav~{(m != 0)}];
          Solve[Sys_Wav~{(m != 0)}];
          PostOperation[Mode~{(m != 0)}];
          Evaluate[ $Q_ext_p = $Q_ext_p + $q_ext, $Q_abs_p = $Q_abs_p + $q_abs,
                    $Q_sca_p = $Q_sca_p + $q_sca ];
          Evaluate[ $psi0 = Pi / 2 ];
          GenerateRHS[Sys_Wav~{(m != 0)}];
          SolveAgain[Sys_Wav~{(m != 0)}];
          PostOperation[Mode~{(m != 0)}];
          Evaluate[ $Q_ext_s = $Q_ext_s + $q_ext, $Q_abs_s = $Q_abs_s + $q_abs,
                    $Q_sca_s = $Q_sca_s + $q_sca ];
        EndIf
      EndFor
      PostOperation[Cross_sections];
    }
  }
}

PostProcessing {
  For s In {0 : 1}
    { Name Wav~{s}; NameOfFormulation Maxwell_E~{s};
      Quantity {
        // Scattered and total fields of the mode, in the local basis (rho, y,
        // psi):
        { Name E_sca; Value { Local { [ {Et} + {El} ];
              In Vol_Wav; Jacobian VolAxi; } } }
        { Name E_tot; Value { Local { [ {Et} + {El} + E_inc[] ];
              In Vol_Phys_Wav; Jacobian VolAxi; } } }
        // Contributions of the mode to the efficiencies of photonics tutorial
        // P17, with the factor 2 Pi of the integration over psi:
        { Name q_ext; Value { Integral {
              [ 2 * Pi * k0^2 / k_bg * Im[(epsr[] - epsr_bg)
                  * ({Et} + {El} + E_inc[]) * Conj[E_inc[]]] / C_geo ];
              In Vol_Scat_Wav; Jacobian VolAxi; Integration Int; } } }
        { Name q_abs; Value { Integral {
              [ 2 * Pi * k0^2 / k_bg * Im[epsr[]]
                  * SquNorm[{Et} + {El} + E_inc[]] / C_geo ];
              In Vol_Scat_Wav; Jacobian VolAxi; Integration Int; } } }
        { Name q_sca; Value { Integral {
              [ 2 * Pi / k_bg * (k0^2 * Im[Conj[{Et} + {El}] * (epsr[] * ({Et} + {El}))]
                - Im[Conj[{d Et} + {d El} + I[] * m_rho[] * (EZ[] /\ {Et})]
                  * (nu[] * ({d Et} + {d El} + I[] * m_rho[] * (EZ[] /\ {Et})))])
                / C_geo ];
              In Vol_Pml_Wav; Jacobian VolAxi; Integration Int; } } }
      }
    }
  EndFor
  // Sums over the modes (see the Resolution):
  { Name Wav_sums; NameOfFormulation Maxwell_E~{1};
    Quantity {
      For pol In {0 : 1}
        If(pol == 0)
          name_pol = "p";
        Else
          name_pol = "s";
        EndIf
        { Name Q_ext~{pol}; Value { Term { Type Global;
              [ (pol == 0) ? $Q_ext_p : $Q_ext_s ]; In Vol_Wav; Jacobian VolAxi; } } }
        { Name Q_abs~{pol}; Value { Term { Type Global;
              [ (pol == 0) ? $Q_abs_p : $Q_abs_s ]; In Vol_Wav; Jacobian VolAxi; } } }
        { Name Q_sca~{pol}; Value { Term { Type Global;
              [ (pol == 0) ? $Q_sca_p : $Q_sca_s ]; In Vol_Wav; Jacobian VolAxi; } } }
        { Name balance~{pol}; Value { Term { Type Global;
              [ (pol == 0) ? $Q_sca_p + $Q_abs_p - $Q_ext_p
                           : $Q_sca_s + $Q_abs_s - $Q_ext_s ];
              In Vol_Wav; Jacobian VolAxi; } } }
      EndFor
    }
  }
}

// Line of the meridian half-plane for the comparison with the Mie series (see
// above), from near the axis to halfway between the sphere and the PML, at
// the height of the line of photonics tutorial P17:
rho_line = (r_sph + r_dom) / 2;
y_line = 0.2 * r_sph;

// Regular grid of the meridian half-plane, for the maps of the 3D field drawn
// by the driver (study "maps"): "n_grid" points along rho (from half a step off
// the axis) and "2 n_grid + 1" along y, in the rectangle 0 < rho < r_dom, |y| <
// r_dom, which contains the physical domain (the points in the PMLs, where the
// total field is not defined, are discarded by the driver). The total field of
// each mode is printed on it only when the driver asks for it ("-setnumber
// FLAG_GRID 1"), since the file is large. ("DefineConstant" without the list
// notation defines a constant that can be overridden on the command line, but
// not a parameter of the ONELAB menus.)
DefineConstant[ FLAG_GRID = 0, n_grid = 60 ];

PostOperation {
  // Mode of the current solve: contributions to the efficiencies (stored in
  // runtime variables, and written in "modes.txt": m, polarization, Q_ext,
  // Q_abs, Q_sca), total field of the mode along the line (appended to
  // "E_line_modes.txt", in the order of "modes.txt": one line per point,
  // coordinates, then real and imaginary parts of the three components; and,
  // on demand, on the grid above, in "E_grid_modes.txt") and in the meridian
  // half-plane (one view per mode and polarization, in "E_tot_modes.pos";
  // since the file grows with each solve, it is sent to Gmsh only once, at
  // the end, see "Cross_sections"):
  For s In {0 : 1}
    { Name Mode~{s}; NameOfPostProcessing Wav~{s};
      Operation {
        Print[ q_ext[Vol_Scat_Wav], OnGlobal, Format Table, File "",
          StoreInVariable $q_ext ];
        Print[ q_abs[Vol_Scat_Wav], OnGlobal, Format Table, File "",
          StoreInVariable $q_abs ];
        Print[ q_sca[Vol_Pml_Wav], OnGlobal, Format Table, File "",
          StoreInVariable $q_sca ];
        // (the format string does not change the format of the file, which
        // remains that of Gmsh by default: without "SendToServer "No"", GetDP
        // would ask Gmsh to merge "modes.txt", which is not a Gmsh file)
        Print[ {$m, $psi0, $q_ext, $q_abs, $q_sca},
          Format "%g %g %.16g %.16g %.16g", File > "modes.txt",
          SendToServer "No" ];
        Print[ E_tot, OnLine {{0.01 * r_sph, y_line, 0} {rho_line, y_line, 0}}
          {100}, Format Table, File > "E_line_modes.txt" ];
        If(FLAG_GRID)
          Print[ E_tot, OnGrid {$A, $B, 0} {r_dom / (2 * n_grid) : r_dom :
              r_dom / n_grid, -r_dom : r_dom : r_dom / n_grid, 0}, Format Table,
            File > "E_grid_modes.txt" ];
        EndIf
        Print[ E_tot, OnElementsOf Vol_Phys_Wav, File > "E_tot_modes.pos",
          Name "Total field of the mode (see modes.txt for m, psi0)",
          SendToServer "No" ];
      }
    }
  EndFor

  // Efficiencies, sums over the modes, in text files and in the ONELAB GUI:
  { Name Cross_sections; NameOfPostProcessing Wav_sums;
    Operation {
      For pol In {0 : 1}
        If(pol == 0)
          name_pol = "p";
        Else
          name_pol = "s";
        EndIf
        Print[ Q_ext~{pol}, OnPoint {1.5 * r_sph, 0, 0}, Format ValueOnly,
          File StrCat["Q_ext_", name_pol, ".txt"],
          SendToServer StrCat["7Efficiencies/", name_pol, " polarization/0Q_ext"]{0},
          Color "LightGreen" ];
        Print[ Q_abs~{pol}, OnPoint {1.5 * r_sph, 0, 0}, Format ValueOnly,
          File StrCat["Q_abs_", name_pol, ".txt"],
          SendToServer StrCat["7Efficiencies/", name_pol, " polarization/1Q_abs"]{0},
          Color "LightGreen" ];
        Print[ Q_sca~{pol}, OnPoint {1.5 * r_sph, 0, 0}, Format ValueOnly,
          File StrCat["Q_sca_", name_pol, ".txt"],
          SendToServer StrCat["7Efficiencies/", name_pol, " polarization/2Q_sca"]{0},
          Color "LightGreen" ];
        Print[ balance~{pol}, OnPoint {1.5 * r_sph, 0, 0}, Format ValueOnly,
          File StrCat["balance_", name_pol, ".txt"],
          SendToServer StrCat["7Efficiencies/", name_pol,
            " polarization/3Q_sca + Q_abs - Q_ext"]{0}, Color "MistyRose" ];
      EndFor
      SendMergeFileRequest[ "E_tot_modes.pos" ];
    }
  }
}

// Options used when the model is run from the ONELAB GUI: "-solve" alone, the
// PostOperations being called by the Resolution:
DefineConstant[
  C_ = {"-solve", Name "GetDP/9ComputeCommand", Visible 1},
  P_ = {"", Name "GetDP/2PostOperationChoices", Visible 0}
];
