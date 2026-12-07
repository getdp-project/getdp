// Photonics tutorial P23: diffraction of a plane wave by a 1D grating, the
// grating of photonics tutorial P10 (a periodic array of rectangular rods on a
// substrate), for both polarizations, computed in one period without PMLs:
// the domain is closed by two modal ports, on which the exact
// Dirichlet-to-Neumann (DtN) maps of the superstrate and of the substrate,
// i.e. their Rayleigh expansions truncated to the orders -n_dtn ... n_dtn, are
// imposed. Diffraction efficiencies and energy balance are computed, as in P10.
//
// See photonics tutorial P03 for the decoupling of the polarizations (the rods
// are invariant along z) and the functions "xi" and "chi", P06 for the Bloch
// conditions, P09 for the plane wave at oblique incidence on a substrate and
// the scattered field formulation relative to the bare substrate, and P10 for
// the grating, the total field formulation and the diffraction efficiencies.
// Only what changes with respect to P10 is explained in detail here.
//
// Plane wave and Bloch condition. As in photonics tutorial P10, the plane wave
// comes from the superstrate (y > 0, medium 1, index "n1"), from the direction
// of angle theta0 measured from the y-axis: its wave vector is
//
//   k1 = (k1x, k1y) = -k0 n1 (sin(theta0), cos(theta0)),
//
// i.e. "ui = exp(i k1 . r)", with the notation of photonics tutorial P03 (for
// theta0 > 0, the wave propagates towards negative x). The structure is
// periodic along x (period "d"), and the incident wave satisfies "ui(x + d, y)
// = exp(i k1x d) ui(x, y)": so does the total field, which is computed in a
// single period with the Bloch condition of photonics tutorial P06, with the
// Bloch wavenumber "k1x" imposed by the incident wave.
//
// Diffraction orders. Above and below the grating, where the medium is
// homogeneous, the field is a quasi-periodic function "u = u_periodic * exp(i
// k1x x)". Its periodic part can be expanded as a Fourier series (aka Rayleigh
// expansion), the diffraction orders:
//
//   u = ui + sum_n r_n exp(i (alpha_n x + beta1_n y))     (superstrate)
//   u =      sum_n t_n exp(i (alpha_n x - beta2_n y))     (substrate)
//
// with the classical notation of gratings (see photonics tutorial P10):
//
//   alpha_n = k1x + 2 Pi n / d
//   beta1_n = Sqrt[k0^2 eps1 - alpha_n^2]
//   beta2_n = Sqrt[k0^2 eps2 - alpha_n^2],
//
// the normal components "beta" being positive (with a positive imaginary part
// for the evanescent orders). The order n propagates in the medium j if
// "|alpha_n| < k0 n_j", and is evanescent otherwise (its amplitude decays as
// "exp(-|beta_n| |y|)" away from the grating). The diffraction efficiencies
// follow from the Rayleigh coefficients "r_n" and "t_n" as in P10:
//
//   R_n = |r_n|^2 Re[beta1_n] / beta1_0
//   T_n = |t_n|^2 Re[xi2 beta2_n] / (xi1 beta1_0),
//
// and the energy balance reads "R + T + A = 1".
//
// Modal ports and DtN maps. The Rayleigh expansion (Fourier series expansion in
// x of the periodic part of the field "u(x,y) exp(-i k1x x)") holds on any
// horizontal line above the rods (y > h_rod) or in the substrate (y < 0): the
// domain is closed there, by the top boundary "y = y_top" and the bottom
// boundary "y = y_bot", the ports, with no PML. On the top port, the field that
// leaves the grating, the outgoing field "u_out" (see below), is a sum of
// upgoing orders:
//
//   u_out(x, y_top) = sum_n c_n exp(i alpha_n x),
//   c_n = 1/d int_period u_out(x, y_top) exp(-i alpha_n x) dx,
//
// and, each order being "exp(i (alpha_n x + beta1_n y))", its normal
// derivative is
//
//   dy u_out(x, y_top) = sum_n i beta1_n c_n exp(i alpha_n x):
//
// each Fourier component of the trace of the field on the port is multiplied by
// "i beta1_n". This relation between the trace of the field (Dirichlet data)
// and its normal derivative (Neumann data) is the Dirichlet-to-Neumann map of
// the superstrate. It is exact, whatever the distance between the rods and the
// port: unlike an absorbing boundary condition (photonics tutorial P03) or a
// PML (P05, P10), it is not an approximation of the radiation condition, but
// its exact expression for a quasi-periodic field in a homogeneous half-space.
// It is also nonlocal: all the points of the port are coupled through the
// coefficients "c_n" which are defined above by an integral on the port. The
// same holds on the bottom port, with "beta2_n": the orders go down, "exp(i
// (alpha_n x - beta2_n y))", and the outward normal is "-y", so that "-dy u_out
// = sum_n i beta2_n c_n exp(i alpha_n x)" there.
//
// In the weak formulation, the DtN maps enter through the boundary terms "(xi
// dn u, u')" of the ports, where "dn u" is replaced by the series above. The
// coefficients "c_n" are additional unknowns, one per order and per port: the
// amplitudes of the modes of the exterior media (here the plane waves of the
// Rayleigh expansions), hence the name of modal ports. Their equations are
// their definitions above, written in weak form, in the same formulation as
// the field (see the Formulation). The solution thus gives the Rayleigh
// coefficients directly: the efficiencies are computed from these unknowns
// ("eff_r.txt", "eff_t.txt"), and, as a check, from the Fourier coefficients
// of the computed field on the ports, as in photonics tutorial P10
// ("eff_r_check.txt", "eff_t_check.txt"; see the PostProcessing).
//
// Truncation of the ports. The orders are truncated at "|n| <= N", with "N =
// Max[n_dtn, N_prop]", where "N_prop" covers all the propagating orders, all
// needed, and the first evanescent one on both sides (see the Function block).
// The orders beyond N have no DtN term: the port acts on them as a
// homogeneous Neumann condition, which reflects them. These evanescent orders
// of the field radiated by the rods decay as "exp(-|beta_n| h)" over the
// distance h between the rods and a port (and again on their way back), so
// that few orders are needed for distant ports. On the port, the finite
// element field is a piecewise polynomial with a finite number "N_b" of
// degrees of freedom per period (the number of elements on the line times
// their order): its Fourier coefficients of high orders, beyond about "N_b /
// 2" (the Nyquist-Shannon limit of this sampling), are not resolved, and
// adding them does not improve the solution. The results reach a plateau as
// functions of n_dtn, at the level of the discretization error (see the
// driver).
//
// Scattered and total field formulations. The DtN maps apply to the field
// that leaves the grating, "u_out":
//  - scattered field formulation ("FLAG_TOTAL = 0", the default), as in
//    photonics tutorial P09: the unknown is the field "us = u - u1" scattered
//    by the rods, where "u1" is the field of the bare substrate (the plane wave
//    and its Fresnel reflection and transmission by the plane interface y = 0,
//    see P09). The source is supported by the rods, and "us" is outgoing above
//    and below: "u_out = us" on both ports, and the ports have no source;
//  - total field formulation ("FLAG_TOTAL = 1"), as in photonics tutorial
//    P10: the unknown is the total field "u". Below, the field that leaves the
//    grating is the transmitted field, "u_out = u", but above, it is the
//    reflected field, "u_out = u - ui": on the top port, "dy u = dy ui +
//    DtN(u - ui)", and the incident wave appears through the term "xi1 dy ui"
//    of the boundary term and the term "-ui" in the definition of the "c_n".
//    The incident wave being the order 0 of the expansion, these two terms
//    combine into "xi1 dy u = xi1 DtN(u) + 2 i k1y xi1 ui": the DtN map of the
//    total field and the current sheet of photonics tutorial P10 (the source
//    "2 i k1y xi1 ui"), here on the port.
// The two formulations share the same matrix and differ by their right-hand
// sides. In both, the "c_n" are the Rayleigh coefficients of the outgoing
// field on the ports (to which the scattered field formulation adds, for the
// order 0, the Fresnel coefficients of the bare substrate); the total field
// is "u = us + u1" or "u". The energy balance "R + T + A = 1" holds to
// round-off in the total field formulation (it follows from the weak
// formulation tested with "Conj[u]"), but only up to the discretization error
// in the scattered field formulation (1e-4 on the default mesh, decreasing as
// h^4): there, R, T and A combine the exact field "u1" of the bare substrate
// with the discrete scattered field, and their cross terms do not cancel
// exactly.
//
// Reference. With a fill factor of 1, the rod spans the whole period: the
// grating becomes a layer of thickness h_rod on the substrate, which does not
// diffract (all the orders n != 0 vanish). The reflection and transmission
// coefficients are then given in closed form by the analytical formulas of
// photonics tutorial P01, at oblique incidence (see the Function block). The
// driver also compares the efficiencies with those of photonics tutorial P10
// (PMLs).
//
// Starting point for other models. Periodic structures where PMLs reach their
// limits, and other modal ports:
//  - gratings near Rayleigh anomalies (grazing orders), and angular or spectral
//    scans across them: the radiation condition is exact at any distance;
//  - small domains for parametric studies and the optimization of gratings:
//    ports close to the rods, and the efficiencies as unknowns of the system;
//  - crossed gratings (photonics tutorial P14), with the Rayleigh expansions
//    of both polarizations in two directions on the ports;
//  - waveguide ports: the same coupling with the modes of a waveguide instead
//    of the Rayleigh orders, for the reflection and transmission of junctions
//    and couplers.

Include "diffraction_grating_2D_modal_ports_common.pro";

Group {
  // Physical regions:
  Rod         = Region[ 1 ];
  Superstrate = Region[ 2 ];
  Substrate   = Region[ 3 ];
  BndLeft     = Region[ 10 ];
  BndRight    = Region[ 11 ];
  BndTop      = Region[ 12 ];
  BndBottom   = Region[ 13 ];

  // Abstract regions:
  //  - "Vol_Wav": overall domain (the physical domain: there is no PML)
  //  - "Vol_Scat_Wav": rods, support of the source of the scattered field
  //  - "Vol_Above_Wav", "Vol_Below_Wav": above and below the interface y = 0,
  //    where the field of the bare substrate is "ui + ur" and "ut" (see P09)
  //  - "Sur_Bloch_Left_Wav", "Sur_Bloch_Right_Wav": boundaries linked by the
  //    Bloch condition
  //  - "Sur_DtN_Above_Wav", "Sur_DtN_Below_Wav": top and bottom ports, where
  //    the DtN maps are imposed and the Rayleigh coefficients computed
  Vol_Wav       = Region[ {Rod, Superstrate, Substrate} ];
  Vol_Scat_Wav  = Region[ {Rod} ];
  Vol_Above_Wav = Region[ {Rod, Superstrate} ];
  Vol_Below_Wav = Region[ {Substrate} ];
  Sur_Bloch_Left_Wav  = Region[ {BndLeft} ];
  Sur_Bloch_Right_Wav = Region[ {BndRight} ];
  Sur_DtN_Above_Wav = Region[ {BndTop} ];
  Sur_DtN_Below_Wav = Region[ {BndBottom} ];
}

Function {
  I[] = Complex[0, 1];
  k0 = 2 * Pi / lambda0;

  epsr_rod[] = Complex[epsr_rod_re, epsr_rod_im];
  n1 = Sqrt[epsr_super];
  n2 = Sqrt[epsr_subs];

  // The functions "xi" and "chi" of photonics tutorial P03, with their values
  // "xi1", "chi1" in the superstrate and "xi2", "chi2" in the substrate:
  If(polarization == 0) // E parallel (s)
    xi1 = 1;  chi1 = epsr_super;
    xi2 = 1;  chi2 = epsr_subs;
    xi[ Rod ]  = 1;
    chi[ Rod ] = epsr_rod[];
  Else // H parallel (p)
    xi1 = 1 / epsr_super;  chi1 = 1;
    xi2 = 1 / epsr_subs;   chi2 = 1;
    xi[ Rod ]  = 1 / epsr_rod[];
    chi[ Rod ] = 1;
  EndIf
  xi[ Superstrate ] = xi1;  chi[ Superstrate ] = chi1;
  xi[ Substrate ]   = xi2;  chi[ Substrate ]   = chi2;

  // Incident plane wave (see above), and field of the bare substrate of
  // photonics tutorial P09 ("u1 = ui + ur" above the interface y = 0, "u1 =
  // ut" below, with the Fresnel coefficients "r_dio" and "t_dio") and its
  // gradient, also defined on the ports (for the post-processing):
  k1x = -k0 * n1 * Sin[theta0];
  k1y = -k0 * n1 * Cos[theta0];
  k2y[] = -Sqrt[Complex[k0^2 * epsr_subs - k1x^2, 0]];
  k1[]  = Vector[k1x, k1y, 0];
  k1r[] = Vector[k1x, -k1y, 0];
  k2[]  = Vector[k1x, k2y[], 0];
  ui[] = Exp[I[] * k1[] * XYZ[]];
  r_dio[] = (xi1 * k1y - xi2 * k2y[]) / (xi1 * k1y + xi2 * k2y[]);
  t_dio[] = 2 * xi1 * k1y / (xi1 * k1y + xi2 * k2y[]);
  ur[] = r_dio[] * Exp[I[] * k1r[] * XYZ[]];
  ut[] = t_dio[] * Exp[I[] * k2[] * XYZ[]];
  u1[ Region[{Vol_Above_Wav, Sur_DtN_Above_Wav}] ] = ui[] + ur[];
  u1[ Region[{Vol_Below_Wav, Sur_DtN_Below_Wav}] ] = ut[];
  grad_u1[ Region[{Vol_Above_Wav, Sur_DtN_Above_Wav}] ] =
    I[] * (k1[] * ui[] + k1r[] * ur[]);
  grad_u1[ Region[{Vol_Below_Wav, Sur_DtN_Below_Wav}] ] = I[] * k2[] * ut[];

  // The total field is "{u} + u_ref", with the reference field "u_ref = u1"
  // in the scattered field formulation, 0 in the total field formulation:
  If(FLAG_TOTAL == 0)
    u_ref[] = u1[];
    grad_u_ref[] = grad_u1[];
  Else
    u_ref[] = 0;
    grad_u_ref[] = Vector[0, 0, 0];
  EndIf

  // Bloch phase shift over one period:
  bloch_phase[] = Exp[I[] * k1x * period];

  // Diffraction orders n = -N, ..., N of the ports, numbered by "i = n + N":
  // at least the propagating orders and the first evanescent one on both sides
  // (N_prop, as in photonics tutorial P10), and up to n_dtn:
  N_prop = Floor[(Max[n1, n2] + n1 * Fabs[Sin[theta0]]) * period / lambda0] + 1;
  N = Max[N_prop, n_dtn];
  For i In {0 : 2 * N}
    alpha~{i} = k1x + 2 * Pi * (i - N) / period;
    beta1~{i}[] = Sqrt[Complex[k0^2 * epsr_super - alpha~{i}^2, 0]];
    beta2~{i}[] = Sqrt[Complex[k0^2 * epsr_subs - alpha~{i}^2, 0]];
    // The order on a port, "exp(i alpha_n x)", and the Fourier factor that
    // extracts it from a field on a line, "exp(-i alpha_n x) / d":
    exp_x~{i}[] = Exp[I[] * alpha~{i} * X[]];
    exp_order~{i}[] = Exp[-I[] * alpha~{i} * X[]] / period;
    // Rayleigh coefficients of the bare substrate on the ports, added to the
    // "c_n" in the scattered field formulation: order 0 only, those of "ur"
    // at y_top and of "ut" at y_bot (see above):
    If(FLAG_TOTAL == 0 && i == N)
      r_ref~{i}[] = r_dio[] * Exp[-I[] * k1y * y_top];
      t_ref~{i}[] = t_dio[] * Exp[I[] * k2y[] * y_bot];
    Else
      r_ref~{i}[] = 0;
      t_ref~{i}[] = 0;
    EndIf
    // Efficiencies of the check (see the PostProcessing), from the Fourier
    // coefficients of the field on the ports, stored in runtime variables by
    // the PostOperation ("beta1_0 = -k1y"):
    eff_r_check~{i}[] = SquNorm[$r_check~{i}] * Re[beta1~{i}[]] / (-k1y);
    eff_t_check~{i}[] = SquNorm[$t_check~{i}] * Re[xi2 * beta2~{i}[]]
      / (-xi1 * k1y);
  EndFor

  // Reference: a layer of thickness h_rod and permittivity epsr_rod (fill
  // factor 1) between the superstrate (1) and the substrate (2). The analytical
  // formulas of photonics tutorial P01, at oblique incidence, involve the
  // normal components of the wave vectors of the order 0, "beta_j =
  // Sqrt[k0^2 eps_j - k1x^2]" (with a positive imaginary part in the lossy
  // layer), weighted by "xi_j" ("b_j = xi_j beta_j": the field "u" and "xi dy
  // u" are continuous across the interfaces), and the Fresnel coefficients of
  // the top (superstrate / layer) and bottom (layer / substrate) interfaces:
  beta_layer[] = Sqrt[k0^2 * epsr_rod[] - k1x^2];
  If(polarization == 0)
    xi_layer[] = 1;
  Else
    xi_layer[] = 1 / epsr_rod[];
  EndIf
  b1[] = -xi1 * k1y;
  b_layer[] = xi_layer[] * beta_layer[];
  b2[] = xi2 * Sqrt[Complex[k0^2 * epsr_subs - k1x^2, 0]];
  r_top[] = (b1[] - b_layer[]) / (b1[] + b_layer[]);
  r_bot[] = (b_layer[] - b2[]) / (b_layer[] + b2[]);
  t_top[] = 2 * b1[] / (b1[] + b_layer[]);
  t_bot[] = 2 * b_layer[] / (b_layer[] + b2[]);
  phase_layer[] = Exp[I[] * beta_layer[] * h_rod];
  r_layer[] = (r_top[] + r_bot[] * phase_layer[]^2)
              / (1 + r_top[] * r_bot[] * phase_layer[]^2);
  t_layer[] = t_top[] * t_bot[] * phase_layer[]
              / (1 + r_top[] * r_bot[] * phase_layer[]^2);
  R_layer[] = SquNorm[r_layer[]];
  T_layer[] = SquNorm[t_layer[]] * Re[b2[]] / b1[];
  A_layer[] = 1 - R_layer[] - T_layer[];
}

Constraint {
  // Bloch condition, as in photonics tutorial P10:
  { Name Bloch;
    Case {
      { Region Sur_Bloch_Right_Wav; Type LinkCplx; RegionRef Sur_Bloch_Left_Wav;
        Coefficient bloch_phase[]; Function Vector[X[] - period, Y[], Z[]]; }
    }
  }
}

Group {
  Dom_H1_u_Wav = Region[ {Vol_Wav, Sur_DtN_Above_Wav, Sur_DtN_Below_Wav} ];
}

FunctionSpace {
  // Hierarchical functions on straight elements, in a Bloch space, as in
  // photonics tutorial P10:
  { Name H1_Bloch_u_Wav; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_H1Legendre; Order FE_order;
        Support Dom_H1_u_Wav; Entity Auto; }
    }
    Constraint {
      { NameOfCoef un; EntityType Auto; NameOfConstraint Bloch; }
    }
  }
  // Coefficients "c_n" of the ports (see above): one unknown per order and per
  // port, a constant on the port ("Type Scalar" with the single basis function
  // "BF_Region", equal to 1 on the region: a global unknown, as the global
  // quantities of GetDP tutorial 6, but without its dual):
  For i In {0 : 2 * N}
    { Name Scalar_c_above_Wav~{i}; Type Scalar;
      BasisFunction {
        { Name sc; NameOfCoef cc; Function BF_Region;
          Support Sur_DtN_Above_Wav; Entity Sur_DtN_Above_Wav; }
      }
    }
    { Name Scalar_c_below_Wav~{i}; Type Scalar;
      BasisFunction {
        { Name sc; NameOfCoef cc; Function BF_Region;
          Support Sur_DtN_Below_Wav; Entity Sur_DtN_Below_Wav; }
      }
    }
  EndFor
}

Integration {
  // The Jacobians and the integration rules are automatic (see photonics
  // tutorial P01), except on the ports: the automatic rules only account for
  // the polynomial degree of the basis functions, while the orders of the
  // ports oscillate (up to "n_dtn" periods of "exp(i alpha_n x)" over the
  // period). All the integrals on the ports, in the Formulation and in the
  // PostProcessing, use the same Gauss rule with more points, so that the
  // equations of the "c_n" and their checks below are the same discrete
  // integrals:
  { Name Int_Port;
    Case {
      { Type Gauss;
        Case {
          { GeoElement Line; NumberOfPoints 20; }
          { GeoElement Line2; NumberOfPoints 20; }
          { GeoElement Line3; NumberOfPoints 20; }
        }
      }
    }
  }
}

Formulation {
  // Weak formulation of photonics tutorial P03, with the Bloch condition of P06
  // (the boundary terms on the linked boundaries cancel) and the boundary terms
  // of the ports: find "u" such that
  //
  //   - (xi grad u, grad u')_Vol_Wav + k0^2 (chi u, u')_Vol_Wav
  //     + (xi1 dn u, u')_Sur_DtN_Above_Wav + (xi2 dn u, u')_Sur_DtN_Below_Wav
  //     + (sources) = 0
  //
  // for all test functions "u'", with the DtN maps in the boundary terms. A
  // single formulation holds all the unknowns: the field "u" and the
  // coefficients "c_n" of both ports, one quantity per order and per port.
  { Name Helmholtz_u; Type FemEquation;
    Quantity {
      { Name u; Type Local; NameOfSpace H1_Bloch_u_Wav; }
      For i In {0 : 2 * N}
        { Name c_above~{i}; Type Local; NameOfSpace Scalar_c_above_Wav~{i}; }
        { Name c_below~{i}; Type Local; NameOfSpace Scalar_c_below_Wav~{i}; }
      EndFor
    }
    Equation {
      // Volume terms and sources:
      Integral { [ -xi[] * Dof{d u} , {d u} ];
        In Vol_Wav; }
      Integral { [ k0^2 * chi[] * Dof{u} , {u} ];
        In Vol_Wav; }
      If(FLAG_TOTAL == 0)
        // Scattered field "us = u - u1": source supported by the rods, as in
        // photonics tutorial P09, "- ((xi - xi1) grad u1, grad u')_Rod + k0^2
        // ((chi - chi1) u1, u')_Rod":
        Integral { [ -(xi[] - xi1) * grad_u1[] , {d u} ];
          In Vol_Scat_Wav; }
        Integral { [ k0^2 * (chi[] - chi1) * u1[] , {u} ];
          In Vol_Scat_Wav; }
      Else
        // Total field: the incident part "xi1 dy ui = i k1y xi1 ui" of the
        // boundary term of the top port (see above):
        Integral { [ xi1 * I[] * k1y * ui[] , {u} ];
          In Sur_DtN_Above_Wav; Integration Int_Port; }
      EndIf

      // Top port: the boundary term "(xi1 dn u_out, u')", with "dn u_out =
      // sum_n i beta1_n c_n exp(i alpha_n x)", couples the unknowns "c_n" to
      // "u"; the equation of each "c_n" (its test function "c'" is 1 on the
      // port) is its definition, "(c_n / d - (u - u_inc) exp(-i alpha_n x) / d,
      // c')_port = 0", which couples "u" to "c_n" (u_inc = ui in the total
      // field formulation, 0 in the scattered field formulation):
      For i In {0 : 2 * N}
        Integral { [ xi1 * I[] * beta1~{i}[] * Dof{c_above~{i}} * exp_x~{i}[] ,
            {u} ];
          In Sur_DtN_Above_Wav; Integration Int_Port; }
        Integral { [ Dof{c_above~{i}} / period , {c_above~{i}} ];
          In Sur_DtN_Above_Wav; Integration Int_Port; }
        Integral { [ -Dof{u} * exp_order~{i}[] , {c_above~{i}} ];
          In Sur_DtN_Above_Wav; Integration Int_Port; }
        If(FLAG_TOTAL)
          Integral { [ ui[] * exp_order~{i}[] , {c_above~{i}} ];
            In Sur_DtN_Above_Wav; Integration Int_Port; }
        EndIf
      EndFor

      // Bottom port: the same with "xi2" and "beta2_n", and without source
      // (the field that leaves the grating there is "us" or "u"):
      For i In {0 : 2 * N}
        Integral { [ xi2 * I[] * beta2~{i}[] * Dof{c_below~{i}} * exp_x~{i}[] ,
            {u} ];
          In Sur_DtN_Below_Wav; Integration Int_Port; }
        Integral { [ Dof{c_below~{i}} / period , {c_below~{i}} ];
          In Sur_DtN_Below_Wav; Integration Int_Port; }
        Integral { [ -Dof{u} * exp_order~{i}[] , {c_below~{i}} ];
          In Sur_DtN_Below_Wav; Integration Int_Port; }
      EndFor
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
      // Total field "u = {u} + u_ref" (see the Function block) and incident
      // field:
      { Name u; Value { Term { [ {u} + u_ref[] ];
            In Vol_Wav; } } }
      { Name u_inc; Value { Term { [ ui[] ]; In Vol_Wav; } } }
      // Diffraction efficiencies of the reflected and transmitted orders, in
      // two ways:
      //  - "eff_r_n", "eff_t_n": from the unknowns "c_n" of the ports
      //    themselves, plus, in the scattered field formulation, the Fresnel
      //    coefficients of the bare substrate for the order 0 (see the Function
      //    block). The "c_n" are constants on the port: "|c_n|^2" is a local
      //    expression, integrated over the port and divided by "period" (see
      //    photonics tutorial P10), and the sums R and T over the orders are
      //    single quantities, with one integral per order (a loop "For" in the
      //    Value);
      //  - "eff_r_check_n", "eff_t_check_n": as in photonics tutorial P10, from
      //    the Fourier coefficients of the computed field on the ports, a check
      //    (the equations of the "c_n" are these very integrals, and the two
      //    agree to round-off). The efficiency is then the square of an
      //    integral, which no single integral of a local expression gives: the
      //    coefficient "r_check_n" is computed first and stored in a runtime
      //    variable by the PostOperation, and its efficiency is a function of
      //    that variable (see the Function block).
      // The coefficients are taken at the height of the ports: they differ from
      // the "r_n" and "t_n" of the expansions (see above) by the factors "exp(i
      // beta1_n y_top)" and "exp(-i beta2_n y_bot)", of modulus 1 for the
      // propagating orders, and the efficiencies of the evanescent orders
      // vanish: the efficiencies are unchanged.
      For i In {0 : 2 * N}
        { Name eff_r~{i}; Value { Integral {
              [ SquNorm[{c_above~{i}} + r_ref~{i}[]] * Re[beta1~{i}[]]
                / (-k1y) / period ];
              In Sur_DtN_Above_Wav; Integration Int_Port; } } }
        { Name eff_t~{i}; Value { Integral {
              [ SquNorm[{c_below~{i}} + t_ref~{i}[]] * Re[xi2 * beta2~{i}[]]
                / (-xi1 * k1y) / period ];
              In Sur_DtN_Below_Wav; Integration Int_Port; } } }
        { Name r_check~{i}; Value { Integral {
              [ ({u} + u_ref[] - ui[]) * exp_order~{i}[] ];
              In Sur_DtN_Above_Wav; Integration Int_Port; } } }
        { Name t_check~{i}; Value { Integral {
              [ ({u} + u_ref[]) * exp_order~{i}[] ];
              In Sur_DtN_Below_Wav; Integration Int_Port; } } }
        { Name eff_r_check~{i}; Value { Integral {
              [ eff_r_check~{i}[] / period ];
              In Sur_DtN_Above_Wav; Integration Int_Port; } } }
        { Name eff_t_check~{i}; Value { Integral {
              [ eff_t_check~{i}[] / period ];
              In Sur_DtN_Below_Wav; Integration Int_Port; } } }
      EndFor
      { Name R; Value {
          For i In {0 : 2 * N}
            Integral {
              [ SquNorm[{c_above~{i}} + r_ref~{i}[]] * Re[beta1~{i}[]]
                / (-k1y) / period ];
              In Sur_DtN_Above_Wav; Integration Int_Port; }
          EndFor } }
      { Name T; Value {
          For i In {0 : 2 * N}
            Integral {
              [ SquNorm[{c_below~{i}} + t_ref~{i}[]] * Re[xi2 * beta2~{i}[]]
                / (-xi1 * k1y) / period ];
              In Sur_DtN_Below_Wav; Integration Int_Port; }
          EndFor } }
      // Power absorbed in the rod by the total field, normalized by the
      // incident power through the period, "xi1 beta1_0 d = -xi1 k1y d" (see
      // photonics tutorial P03):
      { Name A; Value { Integral {
            [ (k0^2 * Im[chi[]] * SquNorm[{u} + u_ref[]]
               - Im[xi[]] * SquNorm[{d u} + grad_u_ref[]])
              / (-xi1 * k1y * period) ];
            In Rod; } } }
      { Name sum_RTA; Value { Integral { [ ($R + $T + $Abs) / period ];
            In Sur_DtN_Above_Wav; Integration Int_Port; } } }
      // Reference values for a layer (fill factor 1):
      { Name R_layer; Value { Integral { [ R_layer[] / period ];
            In Sur_DtN_Above_Wav; Integration Int_Port; } } }
      { Name T_layer; Value { Integral { [ T_layer[] / period ];
            In Sur_DtN_Above_Wav; Integration Int_Port; } } }
      { Name A_layer; Value { Integral { [ A_layer[] / period ];
            In Sur_DtN_Above_Wav; Integration Int_Port; } } }
    }
  }
}

PostOperation {
  { Name Map_and_Efficiencies; NameOfPostProcessing Wav;
    Operation {
      // Incident and total fields (two steps per view, real and imaginary
      // parts):
      Print[ u_inc, OnElementsOf Vol_Wav, File "u_inc.pos" ];
      Print[ u, OnElementsOf Vol_Wav, File "u.pos" ];

      // Efficiencies of the orders n = -N, ..., N, one line per order: from the
      // unknowns of the ports in "eff_r.txt" and "eff_t.txt", and from the
      // Fourier coefficients of the field, first stored in runtime variables,
      // in "eff_r_check.txt" and "eff_t_check.txt" (the first Print of each
      // file creates it, the next ones append to it with "File >"):
      For i In {0 : 2 * N}
        Print[ r_check~{i}[Sur_DtN_Above_Wav], OnGlobal, Format Table, File "",
          StoreInVariable $r_check~{i} ];
        Print[ t_check~{i}[Sur_DtN_Below_Wav], OnGlobal, Format Table, File "",
          StoreInVariable $t_check~{i} ];
        // At each run, the order i = 0 creates the files anew ("File"), and
        // the next orders append to them ("File >"). Otherwise, when the model
        // is run in a loop over the wavelengths (as by the driver), the
        // efficiencies of all the wavelengths would end up in the same file.
        If(i == 0)
          Print[ eff_r~{i}[Sur_DtN_Above_Wav], OnGlobal, Format Table,
            File "eff_r.txt" ];
          Print[ eff_t~{i}[Sur_DtN_Below_Wav], OnGlobal, Format Table,
            File "eff_t.txt" ];
          Print[ eff_r_check~{i}[Sur_DtN_Above_Wav], OnGlobal, Format Table,
            File "eff_r_check.txt" ];
          Print[ eff_t_check~{i}[Sur_DtN_Below_Wav], OnGlobal, Format Table,
            File "eff_t_check.txt" ];
        Else
          Print[ eff_r~{i}[Sur_DtN_Above_Wav], OnGlobal, Format Table,
            File > "eff_r.txt" ];
          Print[ eff_t~{i}[Sur_DtN_Below_Wav], OnGlobal, Format Table,
            File > "eff_t.txt" ];
          Print[ eff_r_check~{i}[Sur_DtN_Above_Wav], OnGlobal, Format Table,
            File > "eff_r_check.txt" ];
          Print[ eff_t_check~{i}[Sur_DtN_Below_Wav], OnGlobal, Format Table,
            File > "eff_t_check.txt" ];
        EndIf
      EndFor
      Print[ eff_r~{N}[Sur_DtN_Above_Wav], OnGlobal, Format Table, File "",
        SendToServer "7Efficiencies/0Specular reflection R0 (FEM)"{0},
        Color "LightGreen" ];
      Print[ eff_t~{N}[Sur_DtN_Below_Wav], OnGlobal, Format Table, File "",
        SendToServer "7Efficiencies/1Specular transmission T0 (FEM)"{0},
        Color "LightGreen" ];

      // Energy balance (see photonics tutorial P01):
      Print[ R[Sur_DtN_Above_Wav], OnGlobal, Format Table, File "R.txt",
        StoreInVariable $R,
        SendToServer "7Efficiencies/2R, all orders (FEM)"{0}, Color "LightGreen" ];
      Print[ T[Sur_DtN_Below_Wav], OnGlobal, Format Table, File "T.txt",
        StoreInVariable $T,
        SendToServer "7Efficiencies/3T, all orders (FEM)"{0}, Color "LightGreen" ];
      // ("$A", "$B" and "$C" are reserved: they are the parameters of "OnGrid",
      // see photonics tutorial P03)
      Print[ A[Rod], OnGlobal, Format Table, File "A.txt",
        StoreInVariable $Abs,
        SendToServer "7Efficiencies/4A (FEM)"{0}, Color "LightGreen" ];
      Print[ sum_RTA[Sur_DtN_Above_Wav], OnGlobal, Format Table,
        File "sum_RTA.txt",
        SendToServer "7Efficiencies/5R + T + A (FEM)"{0}, Color "MistyRose" ];
      Print[ R_layer[Sur_DtN_Above_Wav], OnGlobal, Format Table,
        File "R_layer.txt",
        SendToServer "8Layer (fill factor 1, analytical)/0R"{0}, Color "Ivory" ];
      Print[ T_layer[Sur_DtN_Above_Wav], OnGlobal, Format Table,
        File "T_layer.txt",
        SendToServer "8Layer (fill factor 1, analytical)/1T"{0}, Color "Ivory" ];
      Print[ A_layer[Sur_DtN_Above_Wav], OnGlobal, Format Table,
        File "A_layer.txt",
        SendToServer "8Layer (fill factor 1, analytical)/2A"{0}, Color "Ivory" ];

      // Parameters of the run, for the driver (see photonics tutorial P02):
      Echo[ Sprintf(StrCat["%.16g %.16g %.16g %.16g %.16g %.16g %.16g %.16g",
          " %.16g %.16g %.16g %.16g %.16g"], period, lambda0, theta0_deg,
          epsr_super, epsr_subs, polarization, fill, N, h_rod, epsr_rod_re,
          epsr_rod_im, FLAG_TOTAL, nb_elem_wl),
        Format Table, File "params.txt" ];
    }
  }
}
