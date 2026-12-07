// Photonics tutorial P07: field radiated by a point source near a circular
// cylinder in 2D, for both polarizations, in a domain truncated with the PMLs
// of photonics tutorial P05 (Cartesian or cylindrical), computed with the total
// and the scattered field formulations.
//
// See photonics tutorial P03 for the decoupling of the polarizations and the
// scattered field formulation, and P05 for the PMLs.
//
// Point source and 2D Green function. A point source in 2D corresponds in fact
// to a line source in 3D, parallel to the cylinder. In a homogeneous medium
// (here the background), the field it radiates is the 2D Green function
//
//   G = (i / 4) H0(k_bg r),  solution of  Laplacian G + k_bg^2 G = -delta,
//
// where "H0 = J0 + i Y0" is the Hankel function of the first kind and order 0
// (which is outgoing with the "exp(-i omega t)" convention), "k_bg = k0 n_bg"
// the wavenumber in the background and "r" the distance to the source. "G" is
// singular (logarithmically) at the source: its real part, "-Y0 / 4", tends to
// infinity, whereas its imaginary part, "J0 / 4", tends to 1/4.
//
// Total field formulation. With the equation "div(xi grad u) + k0^2 chi u = -f"
// of P03, the source is "f = xi_bg delta", so that the field radiated in the
// background is exactly "G" (for both polarizations). In the weak formulation,
// "(f, u') = xi_bg u'(x_src)" is a point load at the source node. (A small disk
// of radius about "lambda0 / 50", with a uniform source density, could also
// approximate the delta.) Unlike a plane wave (see P05), "G" is outgoing: the
// PMLs absorb the total field so that a total field formulation is possible.
//
// Scattered field formulation. As in P03 and P05, with "G" as the incident
// field, we compute the scattered field "us = u - G". Its source is a volume
// source supported by the cylinder, where "G" is regular. Restriction: the
// point source must lie outside the cylinder.
//
// Self-consistency. Both formulations compute the same total field "u = G +
// us", and must agree up to the discretization error. The total field
// formulation is the more general one (the source may be anywhere, e.g. in a
// layered background where "G" is not known in closed form), but its unknown is
// singular at the source, which the finite elements cannot represent: the error
// is larger near the source. The unknown of the scattered field formulation is
// smooth everywhere outside the cylinder.
//
// Emitted power. The power emitted by the source depends on its environment:
// relative to the power it would emit in the background alone, it is
//
//   P / P_bg = Im[u(x_src)] / Im[G(0)] = 4 Im[u(x_src)] = 1 + 4 Im[us(x_src)],
//
// where "u = G + us" is the total field at the source (the field acting back on
// the source is the scattered field "us"). In 2D, this ratio is the local
// density of optical states (LDOS) at the source, normalized by that of the
// background. Only the real part of "G" is singular, so that "Im[u(x_src)]" is
// finite. In the total field formulation, the finite element value of "u" at
// the source node is finite: its real part is meaningless, but its imaginary
// part converges. In fact, it equals the power absorbed in the cylinder and in
// the PMLs, exactly, as for the energy balance of photonics tutorial P01: the
// weak formulation with the test function "conj(u)" gives
//
//   xi_bg Im[u(x_src)] = (k0^2 Im[chi] |u|^2 - Im[conj(grad u) . (xi grad u)],
//                        1)_Vol_Wav,
//
// where only the cylinder and the PMLs contribute (the background is
// lossless). With the total field formulation, both sides are computed below,
// and their difference "balance" vanishes to round-off: like the energy
// balance of P03, it checks the consistency of the computation (source, signs,
// normalizations), not its accuracy. With the scattered field formulation, the
// identity does not hold for the discrete solution (the total field in the
// PMLs would require the incident field "G", which is only defined in the
// physical domain), and the balance is not computed.
//
// Fourier-Bessel coefficients. As in photonics tutorial P05, the field outside
// a circle containing the sources is a series of outgoing cylindrical
// harmonics. Here, the circle of radius r_dom contains both the cylinder and
// the point source (see the .geo file), and the total field is outgoing outside
// of it:
//
//   u = sum_n c_n H_n(k_bg r) exp(i n phi),  for "r >= r_dom",
//
// with "phi" the polar angle (centered on the cylinder). As in P05, the
// coefficients follow from an integral of "u" on the circle,
//
//   c_n = 1 / (2 Pi r H_n(k_bg r)) Integral of u exp(-i n phi) on the circle,
//
// computed for "|n| <= n_max" with both formulations ("u" is the unknown of the
// total field formulation, and "us + G" with the scattered field one). Unlike
// the emitted power, a value of the field at the singular point, they are
// integrals of the field computed away from the source. With the scattered
// field formulation, they converge as "h^2p", as in P05; with the total field
// formulation, more slowly, as the singularity of the unknown at the source
// limits the accuracy of the whole solution (see the driver).
//
// The reference solutions are computed by the driver: "G" itself (without the
// cylinder), and the series of cylindrical harmonics of the scattered field,
// obtained from the Mie coefficients of P03 with Graf's addition theorem (M.
// Abramowitz and I. A. Stegun, "Handbook of Mathematical Functions", Dover,
// 1965, eq. 9.1.79), which also gives the reference coefficients "c_n". The
// scattering of a line source by a circular cylinder is treated in
// R. F. Harrington, "Time-Harmonic Electromagnetic Fields", McGraw-Hill, 1961,
// chap. 5.
//
// Starting point for other models. As in photonics tutorial P05, one or several
// scatterers are added by modifying the .geo only:
//  - Purcell effect and local density of states near nanowires, in gaps or in
//    front of a mirror: the position of the source and the scatterers in the
//    .geo;
//  - emission inhibited in a band gap: a finite photonic crystal (rods of
//    photonics tutorial P06) around the source;
//  - 2D antennas: the radiation pattern, from the coefficients of the scattered
//    field (driver);
//  - the 2D Green function of any environment (the field at any point for a
//    source at another), as input to other methods.

Include "green_function_scattering_2D_common.pro";

Group {
  // Physical regions:
  Cylinder   = Region[ 1 ];
  // (with Cartesian PMLs, the background is split by the circle of radius
  // r_dom, see the .geo file)
  BackgroundIn  = Region[ 2 ];
  BackgroundOut = Region[ 7 ];
  PmlX          = Region[ 3 ];
  PmlY          = Region[ 4 ];
  PmlXY         = Region[ 5 ];
  PmlCyl        = Region[ 6 ];
  PtSource      = Region[ 20 ];
  Circle        = Region[ 10 ];
  Background    = Region[ {BackgroundIn, BackgroundOut} ];

  // Abstract regions:
  //  - "Vol_Wav": overall domain (including the PMLs)
  //  - "Vol_Phys_Wav": physical domain (without the PMLs)
  //  - "Vol_Pml_Wav": PMLs (Cartesian or cylindrical, depending on the mesh)
  //  - "Vol_Scat_Wav": cylinder, support of the source of the scattered field
  //  - "Pt_Src_Wav": point source
  //  - "Sur_Flux_Wav": circle of radius r_dom, on which the Fourier-Bessel
  //    coefficients are computed
  Vol_Phys_Wav = Region[ {Cylinder, Background} ];
  Vol_Pml_Wav  = Region[ {PmlX, PmlY, PmlXY, PmlCyl} ];
  Vol_Wav      = Region[ {Vol_Phys_Wav, Vol_Pml_Wav} ];
  Vol_Scat_Wav = Region[ {Cylinder} ];
  Pt_Src_Wav   = Region[ {PtSource} ];
  Sur_Flux_Wav = Region[ {Circle} ];
}

Function {
  I[] = Complex[0, 1];

  k0 = 2 * Pi / lambda0;
  k_bg = k0 * n_bg;

  epsr_scat[] = Complex[epsr_scat_re, epsr_scat_im];
  mur_scat[]  = Complex[mur_scat_re, mur_scat_im];

  // The functions "xi" and "chi" of photonics tutorial P03:
  If(polarization == 0) // E parallel
    xi[ Cylinder ]    = 1 / mur_scat[];
    chi[ Cylinder ]   = epsr_scat[];
    xi_bg = 1;
    chi_bg = epsr_bg;
  Else // H parallel
    xi[ Cylinder ]    = 1 / epsr_scat[];
    chi[ Cylinder ]   = mur_scat[];
    xi_bg = 1 / epsr_bg;
    chi_bg = 1;
  EndIf
  xi[ Background ]  = xi_bg;
  chi[ Background ] = chi_bg;

  // Radius, radial unit vector and polar angle (for the cylindrical PML and the
  // Fourier-Bessel coefficients):
  r[] = Norm[XYZ[]];
  e_r[] = XYZ[] / r[];
  phi[] = Atan2[Y[], X[]];

  // PMLs of photonics tutorial P05:
  s_pml[] = Complex[1, pml_sigma];
  If(pml_type == 0)
    sx[ Region[{PmlX, PmlXY}] ] = s_pml[];
    sx[ PmlY ]                  = 1;
    sy[ Region[{PmlY, PmlXY}] ] = s_pml[];
    sy[ PmlX ]                  = 1;
    xi[ Vol_Pml_Wav ]  = xi_bg * TensorDiag[sy[] / sx[], sx[] / sy[], 1];
    chi[ Vol_Pml_Wav ] = chi_bg * sx[] * sy[];
  Else
    e_phi[] = Vector[-CompY[e_r[]], CompX[e_r[]], 0];
    r_t[] = r_dom + s_pml[] * (r[] - r_dom);
    xi[ Vol_Pml_Wav ] = xi_bg * (r_t[] / (s_pml[] * r[]) * SquDyadicProduct[e_r[]]
      + s_pml[] * r[] / r_t[] * SquDyadicProduct[e_phi[]]);
    chi[ Vol_Pml_Wav ] = chi_bg * s_pml[] * r_t[] / r[];
  EndIf

  // Incident field "G" and its gradient, with "H0' = -H1" ("Jn[n, x]" and
  // "Yn[n, x]" are the built-in Bessel functions of GetDP, for real
  // arguments). They are only evaluated outside the PMLs, where they are not
  // stretched.
  //
  // "G" is infinite at the source itself. It is never evaluated there by the
  // scattered field formulation (only in the cylinder), but it is evaluated at
  // the source node when the incident and total fields are printed: the
  // distance to the source is therefore bounded from below by a tiny length,
  // which keeps the values finite in the views (and avoids "inf" and "nan"
  // values, that Gmsh cannot read):
  r_min = lambda0 / 1000;
  r_src[] = Max[Norm[XYZ[] - Vector[x_src, y_src, 0]], r_min];
  ui[] = I[] / 4 * Complex[Jn[0, k_bg * r_src[]], Yn[0, k_bg * r_src[]]];
  grad_ui[] = -I[] / 4 * k_bg * Complex[Jn[1, k_bg * r_src[]], Yn[1, k_bg * r_src[]]]
    * (XYZ[] - Vector[x_src, y_src, 0]) / r_src[];
}

// The point source and the circle are included in the support of the field,
// so that it can be evaluated on them:
Group {
  Dom_H1_u_Wav = Region[ {Vol_Wav, Pt_Src_Wav, Sur_Flux_Wav} ];
}

FunctionSpace {
  // Straight or curved elements, as in photonics tutorial P03:
  { Name H1_u_Wav; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_H1Legendre; Order FE_order;
        Support Dom_H1_u_Wav; Entity Auto; }
    }
  }
}

Formulation {
  // Weak formulation of photonics tutorial P05: find "u" such that
  //
  //   - (xi grad u, grad u')_Vol_Wav + k0^2 (chi u, u')_Vol_Wav
  //     + (f, u')_Vol_Wav = 0
  //
  // for all test functions "u'", with "u" and "f" depending on the
  // formulation (see above).
  { Name Helmholtz_u; Type FemEquation;
    Quantity {
      { Name u; Type Local; NameOfSpace H1_u_Wav; }
    }
    Equation {
      // The coefficients of the cylindrical PMLs vary with "r", and are not
      // counted in the degree of the automatic Gauss rules (see photonics
      // tutorial P01): "2 p - 2" for the first term below, "2 p" for the second
      // one. "Auto{4}" and "Auto{2}" raise both to the degree "2 p + 2" of the
      // integrals of the PostProcessing, as required by the power balance (see
      // photonics tutorial P03):
      Integral { [ -xi[] * Dof{d u} , {d u} ];
        In Vol_Wav; Integration Auto{4}; }
      Integral { [ k0^2 * chi[] * Dof{u} , {u} ];
        In Vol_Wav; Integration Auto{2}; }
      // Total field formulation: the source term "(f, u')" with
      // "f = xi_bg delta" (see above). The integral of "delta" times a function
      // over the point region is the value of the function at the point, so
      // that this "integral" over the point source, with one Gauss point, is
      // simply "xi_bg u'(x_src)": a point load on the test function of the
      // source node. Its sign is "+" because the equation reads "div(xi grad u)
      // + k0^2 chi u = -f": once multiplied by "u'" and integrated (by parts
      // for the first term), "f" is moved to the left-hand side. The factor
      // "xi_bg" makes the field radiated in the background equal to "G" for
      // both polarizations ("xi_bg = 1" or "1 / epsr_bg"):
      If(FLAG_TOTAL)
        Integral { [ xi_bg , {u} ];
          In Pt_Src_Wav; }
      // Scattered field formulation: no point source, "G" is the incident
      // field and the source is the cylinder, where "G" is regular (see above):
      Else
        Integral { [ -(xi[] - xi_bg) * grad_ui[] , {d u} ];
          In Vol_Scat_Wav; }
        Integral { [ k0^2 * (chi[] - chi_bg) * ui[] , {u} ];
          In Vol_Scat_Wav; }
      EndIf
    }
  }
}

Resolution {
  { Name Wav;
    System {
      { Name Sys_Wav; NameOfFormulation Helmholtz_u; Type Complex; }
    }
    Operation {
      Generate[Sys_Wav]; Solve[Sys_Wav]; // SaveSolution[Sys_Wav];
    }
  }
}

PostProcessing {
  { Name Wav; NameOfFormulation Helmholtz_u;
    Quantity {
      // The incident field is only defined in the physical domain, and so is
      // the field obtained from it (scattered or total, depending on the
      // formulation). The normalized emitted power is a global value,
      // evaluated at the source point (see photonics tutorial P06 for global
      // values on a point in 2D):
      If(FLAG_TOTAL)
        { Name u_tot; Value { Term { [ {u} ]; In Vol_Wav; } } }
        { Name u_sca; Value { Term { [ {u} - ui[] ]; In Vol_Phys_Wav; } } }
        { Name power; Value { Integral { [ 4 * Im[{u}] ];
              In Pt_Src_Wav; } } }
      Else
        { Name u_tot; Value { Term { [ {u} + ui[] ]; In Vol_Phys_Wav; } } }
        { Name u_sca; Value { Term { [ {u} ]; In Vol_Wav; } } }
        { Name power; Value { Integral { [ 1 + 4 * Im[{u}] ];
              In Pt_Src_Wav; } } }
      EndIf
      { Name u_inc; Value { Term { [ ui[] ]; In Vol_Phys_Wav; } } }
      // Fourier-Bessel coefficients of the total field on the circle (see
      // above): the total field is "{u}" or "{u} + ui[]", depending on the
      // formulation, and "Jn + i Yn" is the Hankel function "H_n":
      For n In {-n_max : n_max}
        { Name c_n~{n}; Value { Integral {
              [ Exp[-I[] * n * phi[]] * ({u} + (1 - FLAG_TOTAL) * ui[])
                / (2 * Pi * r[] * (Jn[n, k_bg * r[]] + I[] * Yn[n, k_bg * r[]])) ];
              In Sur_Flux_Wav; } } }
      EndFor
      // Power absorbed in the cylinder and in the PMLs, normalized as the
      // emitted power (see above), and residual of the balance, from the
      // runtime variables (see photonics tutorial P03):
      If(FLAG_TOTAL)
        { Name power_abs; Value { Integral {
              [ 4 / xi_bg * (k0^2 * Im[chi[]] * SquNorm[{u}]
                             - Im[Conj[{d u}] * (xi[] * {d u})]) ];
              In Vol_Wav; } } }
        { Name balance; Value { Term { [ $power - $power_abs ];
              In Vol_Wav; } } }
      EndIf
    }
  }
}

PostOperation {
  { Name Map_and_LDOS; NameOfPostProcessing Wav;
    Operation {
      // Fields. The unknown field is also printed in the PMLs, where it is
      // damped. The incident and total fields are singular at the source: their
      // values at the source node are finite but meaningless, and may dominate
      // the color scale of the views:
      Print[ u_inc, OnElementsOf Vol_Phys_Wav, Order FE_order,
        File "u_inc.pos" ];
      If(FLAG_TOTAL)
        Print[ u_sca, OnElementsOf Vol_Phys_Wav, Order FE_order,
          File "u_sca.pos" ];
        Print[ u_tot, OnElementsOf Vol_Wav, Order FE_order, File "u_tot.pos" ];
      Else
        Print[ u_sca, OnElementsOf Vol_Wav, Order FE_order, File "u_sca.pos" ];
        Print[ u_tot, OnElementsOf Vol_Phys_Wav, Order FE_order,
          File "u_tot.pos" ];
      EndIf

      // Fourier-Bessel coefficients, in the files "c_n_<n + n_max>.txt", for
      // the driver:
      For n In {-n_max : n_max}
        Print[ c_n~{n}[Sur_Flux_Wav], OnGlobal, Format Table,
          File Sprintf["c_n_%g.txt", n_max + n] ];
      EndFor

      // Normalized emitted power, written to a text file and sent to the ONELAB
      // GUI:
      Print[ power[Pt_Src_Wav], OnGlobal, Format Table, File "power.txt",
        StoreInVariable $power,
        SendToServer "7Emitted power/0Normalized emitted power (FEM)"{0},
        Color "LightGreen" ];
      // Power balance (total field formulation only, see above):
      If(FLAG_TOTAL)
        Print[ power_abs[Vol_Wav], OnGlobal, Format Table, File "power_abs.txt",
          StoreInVariable $power_abs,
          SendToServer "7Emitted power/1Normalized absorbed power (FEM)"{0},
          Color "LightGreen" ];
        Print[ balance, OnPoint {0, 0, 0}, Format ValueOnly, File "balance.txt",
          SendToServer "7Emitted power/2Emitted - absorbed power"{0},
          Color "MistyRose" ];
      EndIf

      // Parameters of the run, for the reference solutions in the driver (see
      // photonics tutorial P02):
      Echo[ Sprintf(StrCat["%.16g %.16g %.16g %.16g %.16g %.16g %.16g %.16g",
          " %.16g %.16g %.16g %.16g %.16g %.16g"], r_scat, r_dom, lambda0,
          epsr_bg, epsr_scat_re, epsr_scat_im, mur_scat_re, mur_scat_im,
          polarization, x_src, y_src, FLAG_TOTAL, pml_type, n_max),
        Format Table, File "params.txt" ];
    }
  }
}
