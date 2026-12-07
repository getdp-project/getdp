// Photonics tutorial P15: diffraction of a 3D plane wave by a 1D grating under
// conical incidence: the grating of photonics tutorial P10 (rectangular rods
// on a substrate), illuminated by a plane wave from any direction.
//
// Frame and angles. As in P10, the cross-section of the grating lies in the
// plane xy: the grating is periodic along x, y is normal to the layers, and the
// rods are invariant along z (see "diffraction_conical_grating_2p5D.geo"). The
// plane wave comes from the superstrate, from the direction of spherical angles
// (theta_i, phi_i): theta_i is measured from the y-axis (normal to the layers)
// and phi_i from the z-axis (along the rods), towards x. Its wave vector is
//
//   k1 = -k0 n1 (sin(theta_i) sin(phi_i), cos(theta_i),
//                sin(theta_i) cos(phi_i))
//      = (k1x, k1y, k1z),
//
// i.e. the angles give the direction from which the wave comes, as in
// photonics tutorials P10, P12 and P14. The plane of incidence contains the
// y-axis and k1; the unit vector perpendicular to it is "spol = (-cos(phi_i),
// 0, sin(phi_i))", and the incident field is "cos(psi_i) Eip - sin(psi_i)
// Eis", with "Eis" along "spol" (s polarization, psi_i = 90 degrees) and "Eip"
// perpendicular to "spol" and k1 (p polarization, psi_i = 0), as in P12 (see
// the Function block).
//
// Names of the angles. In the 3D models (photonics tutorials P12, P14, P17 and
// P21), the polar axis is z, phi is measured from the x-axis, and the angles
// are named theta0, phi0 and psi0. In the 2.5D models with a plane wave (this
// one and the axisymmetric model of photonics tutorial P22, which use the same
// plane wave), the cross-section lies in the plane xy, the polar axis is y
// (normal to the layers here, axis of revolution in P22) and phi is measured
// from the z-axis: the angles are named theta_i, phi_i and psi_i, to recall
// that they are measured from other axes. Compared with the 3D models of P12
// and P14 (see below), they also differ in value: phi_i = phi0 + 90 degrees.
//
// Mapping with the 3D angles of photonics tutorials P12 and P14. There, z is
// normal to the layers and (theta0, phi0) are measured from the z-axis and the
// x-axis; a 1D grating periodic along x then has its rods along y. The frame
// of this model, (X, Y, Z), is deduced from the 3D frame (x, y, z) by the
// rotation of +90 degrees about the x-axis, which takes the y-axis onto the
// z-axis: the Y-axis is the z-axis of the 3D frame (the coordinates transform
// by the opposite rotation, of -90 degrees),
//
//   X = x,  Y = z,  Z = -y,
//
// which maps the normal to the layers (z) onto Y and the rods (y) onto -Z.
// Writing the wave vector and "spol" of P12 in this frame gives the same
// vectors as above, with
//
//   theta_i = theta0,  phi_i = phi0 + 90 degrees,  psi_i = psi0.
//
// For instance:
//  - classical incidence of P10, plane of incidence perpendicular to the rods
//    (phi0 = 0): phi_i = 90 degrees, "k1 = -k0 n1 (sin(theta_i),
//    cos(theta_i), 0)", "k1z = 0", and s is E along the rods (E parallel of
//    P10), p is H along the rods (H parallel of P10);
//  - plane of incidence containing the rods (phi0 = 90 degrees): phi_i = 180
//    degrees, "k1x = 0";
//  - mirroring the incident direction about the plane xy (the structure is
//    invariant along z) changes phi_i into 180 degrees - phi_i (phi0 into
//    -phi0). The mirror keeps the p part of the field and reverses its s
//    part: the efficiencies of an s or p wave do not change, and the
//    efficiencies for psi_i at 180 degrees - phi_i are those for 180 degrees
//    - psi_i at phi_i (a circular polarization changes handedness).
// (The rotation preserves the orientation of space: cross products, hence the
// p vectors and the handedness of the circular polarization, are mapped
// consistently, and psi_i = psi0.)
//
// Conical incidence. For "phi_i = 90 or 270 degrees" ("k1z = 0"), the two
// polarizations decouple, as in P10. Otherwise, the incidence is conical: the
// diffracted waves lie on a cone, and the polarizations are coupled. Since the
// structure is invariant along z, the field has the same dependence on z as
// the incident wave, "E(x, y, z) = E(x, y) exp(i k1z z)", and the problem
// reduces to the cross-section: a 2D problem for the three components of the
// field (sometimes called a 2.5D problem). The field is split into its
// transverse part "Et = (Ex, Ey, 0)", in the plane xy, and its longitudinal
// part "El = (0, 0, Ez)", along the rods:
//
//   E = (Et + El) exp(i k1z z),
//
// with "Et" discretized by edge elements (Form1, as in P11) and "El" by the
// functions "BF_PerpendicularHcurlLegendre" (type Form1P: the hierarchical
// functions "BF_H1Legendre" of photonics tutorial P01, multiplied by the unit
// vector "z", so that the unknown is the vector field "El = Ez z"), whose curl
// "{d El}" is the 2D curl "grad Ez /\ z". The derivative along z becomes a
// multiplication by "i k1z", and the curl of the field reads
//
//   curl E = ({d Et} + {d El} + i k1z z /\ Et) exp(i k1z z),
//
// where "{d Et}" (the 2D curl of Et) is along z, and the two other terms lie in
// the plane xy.
//
// Scattered field formulation, as in photonics tutorial P09: the reference
// field "E1" is the field of the plane interface between the superstrate and
// the substrate (the Fresnel field of P12, here with y normal to the
// interface: incident and reflected waves above, transmitted wave below), and
// the unknown is the field scattered by the rods, "Es = E - E1", whose source
// is supported by the rods (see the Formulation). The PMLs only see the
// scattered field.
//
// Diffraction orders. As in P10, the field above and below the grating is a
// Rayleigh expansion, here of 3D plane waves, written with the notation of
// photonics tutorials P10 and P14 ("alpha", "beta" and "gamma" are the x, y
// and z components of the wave vector of an order): the orders have the
// components "alpha_n = k1x + 2 Pi n / period" along x and "k1z" along the
// rods (the "gamma" of all the orders), and the normal components "beta1_n =
// Sqrt[k0^2 eps1 - alpha_n^2 - k1z^2]" in the superstrate (medium 1) and
// "beta2_n" in the substrate (medium 2), positive (with a positive imaginary
// part for the evanescent orders), the reflected orders going up and the
// transmitted orders down. (The waves of the reference field keep their
// signed wave vectors "k1", "k1r" and "k2", as in P12.) The diffracted field
// is "Es + E1d", with "E1d" the reflected wave of the reference field in the
// superstrate and its transmitted wave in the substrate (see the Function
// block), and the efficiencies follow from formula 1 of photonics tutorial P14
// (the normal component "e_y" from "div E = 0"): for a reflected order,
//
//   R_n = Re[((beta1_n^2 + alpha_n^2) |e_x|^2 + (beta1_n^2 + k1z^2) |e_z|^2
//             + 2 alpha_n k1z Re[e_x conj(e_z)]) / beta1_n]
//         / (k0 n1 cos(theta_i)),
//
// and the same with the substrate for a transmitted order.
//
// Rayleigh coefficients. They are the Fourier coefficients of the components
// x and z of the diffracted field on horizontal lines, evaluated on the
// elements of the lines as in P10: the component z with "El", and the
// component x with "Et", whose edge functions on a line are the tangential
// traces of those of the adjacent triangles.
//
// Reference. With a fill factor of 1, the rod spans the whole period: the
// grating becomes a layer, which does not diffract and does not couple the
// polarizations, whatever "phi_i": the analytical formulas of P10, for the s
// and p parts of the incident field, give the reflectance and the transmittance
// (see the Function block).
//
// Starting point for other models. Any structure invariant along one direction,
// under a 3D plane wave, at the cost of a 2D model:
//  - gratings in conical mounts, and the conversion between the s and p
//    polarizations (their coupling is computed here);
//  - wire-grid polarizers and resonant gratings (guided-mode resonance filters)
//    at any incidence: their angular tolerance;
//  - all the structures of photonics tutorial P10, when the plane of incidence
//    is not normal to the rods.

Include "diffraction_conical_grating_2p5D_common.pro";

Group {
  // Physical regions:
  Rod         = Region[ 1 ];
  Superstrate = Region[ 2 ];
  Substrate   = Region[ 3 ];
  PmlAbove    = Region[ 4 ];
  PmlBelow    = Region[ 5 ];
  BndLeft     = Region[ 10 ];
  BndRight    = Region[ 11 ];
  BndTop      = Region[ 12 ];
  BndBottom   = Region[ 13 ];

  // Abstract regions:
  //  - "Vol_Wav", "Vol_Phys_Wav", "Vol_Pml_Wav", "Sur_Bloch_*_Wav": as in
  //    photonics tutorial P10
  //  - "Vol_Scat_Wav": rods, support of the source of the scattered field
  //  - "Sur_Refl_Wav", "Sur_Trans_Wav": lines where the reflected and
  //    transmitted orders are computed, and "Sur_Orders_Wav" both
  Vol_Phys_Wav = Region[ {Rod, Superstrate, Substrate} ];
  Vol_Pml_Wav  = Region[ {PmlAbove, PmlBelow} ];
  Vol_Wav      = Region[ {Vol_Phys_Wav, Vol_Pml_Wav} ];
  Vol_Scat_Wav = Region[ {Rod} ];
  Sur_Bloch_Left_Wav  = Region[ {BndLeft} ];
  Sur_Bloch_Right_Wav = Region[ {BndRight} ];
  Sur_Refl_Wav   = Region[ {BndTop} ];
  Sur_Trans_Wav  = Region[ {BndBottom} ];
  Sur_Orders_Wav = Region[ {Sur_Refl_Wav, Sur_Trans_Wav} ];
}

Function {
  I[] = Complex[0, 1];
  k0  = 2 * Pi / lambda0;
  EZ[] = Vector[0, 0, 1];

  epsr_rod[] = Complex[epsr_rod_re, epsr_rod_im];
  n1 = Sqrt[epsr_super];
  n2 = Sqrt[epsr_subs];

  // Materials, and PMLs of photonics tutorial P10 (stretching along y) in their
  // 3D form (see photonics tutorial P12), as tensors ("nu" is the inverse of
  // "mur"):
  sy[] = Complex[1, pml_sigma];
  epsr[ Superstrate ] = epsr_super * TensorDiag[1, 1, 1];
  epsr[ Rod ]         = epsr_rod[] * TensorDiag[1, 1, 1];
  epsr[ Substrate ]   = epsr_subs * TensorDiag[1, 1, 1];
  epsr[ PmlAbove ]    = epsr_super * TensorDiag[sy[], 1 / sy[], sy[]];
  epsr[ PmlBelow ]    = epsr_subs * TensorDiag[sy[], 1 / sy[], sy[]];
  nu[ Vol_Phys_Wav ]  = TensorDiag[1, 1, 1];
  nu[ Vol_Pml_Wav ]   = TensorDiag[1 / sy[], sy[], 1 / sy[]];

  // Incident wave vector (see above), and normal component "k2y" of the
  // transmitted wave vector, as in photonics tutorial P12 (here along y). The
  // normal components "k1y" and "k2y" are negative: the waves go down, as
  // "k1z" and "k2z" in P12. The square root of a complex number makes "k2y"
  // negative imaginary beyond the critical angle (total reflection, with an
  // evanescent transmitted wave, as in photonics tutorial P09); "k2y", and
  // hence the Fresnel coefficients, are then functions:
  k1x = -k0 * n1 * Sin[theta_i] * Sin[phi_i];
  k1y = -k0 * n1 * Cos[theta_i];
  k1z = -k0 * n1 * Sin[theta_i] * Cos[phi_i];
  k2y[] = -Sqrt[Complex[k0^2 * epsr_subs - k1x^2 - k1z^2, 0]];
  k1[]  = Vector[k1x, k1y, k1z];
  k1r[] = Vector[k1x, -k1y, k1z];
  k2[]  = Vector[k1x, k2y[], k1z];
  spol[] = Vector[-Cos[phi_i], 0, Sin[phi_i]];

  // Reference field: Fresnel field of the interface y = 0 (see photonics
  // tutorial P12; the mesh lies in the plane z = 0, where the factor "exp(i
  // k1z z)" is 1). s parts (E along "spol") and p parts (H along "spol", E
  // from Ampere's law), with unit incident amplitudes:
  rs[] = (k1y - k2y[]) / (k1y + k2y[]);
  ts[] = 2 * k1y / (k1y + k2y[]);
  rp[] = (k1y * epsr_subs - k2y[] * epsr_super)
       / (k1y * epsr_subs + k2y[] * epsr_super);
  tp[] = 2 * k1y * epsr_subs / (k1y * epsr_subs + k2y[] * epsr_super);
  Eis[] = spol[] * Exp[I[] * k1[] * XYZ[]];
  Ers[] = rs[] * spol[] * Exp[I[] * k1r[] * XYZ[]];
  Ets[] = ts[] * spol[] * Exp[I[] * k2[] * XYZ[]];
  Eip[] = -1 / (k0 * n1) * k1[] /\ (spol[] * Exp[I[] * k1[] * XYZ[]]);
  Erp[] = -1 / (k0 * n1) * k1r[] /\ (rp[] * spol[] * Exp[I[] * k1r[] * XYZ[]]);
  Etp[] = -n1 / (k0 * epsr_subs) * k2[] /\ (tp[] * spol[] * Exp[I[] * k2[] * XYZ[]]);
  // Linear or circular polarization, as in P12 (the sign of the normal
  // component "k1y" plays the role of "Sign[k1z]" in P12):
  Ae = 1;
  If(FLAG_CIRCPOL == 1)
    Ei[] = Ae / Sqrt[2] * (Sign[k1y] * Eip[] + FLAG_LRCIRC * I[] * Eis[]);
    Er[] = Ae / Sqrt[2] * (Sign[k1y] * Erp[] + FLAG_LRCIRC * I[] * Ers[]);
    Et[] = Ae / Sqrt[2] * (Sign[k1y] * Etp[] + FLAG_LRCIRC * I[] * Ets[]);
  Else
    Ei[] = Ae * (Cos[psi_i] * Eip[] - Sin[psi_i] * Eis[]);
    Er[] = Ae * (Cos[psi_i] * Erp[] - Sin[psi_i] * Ers[]);
    Et[] = Ae * (Cos[psi_i] * Etp[] - Sin[psi_i] * Ets[]);
  EndIf
  E1[ Region[{Superstrate, Rod}] ] = Ei[] + Er[];
  E1[ Substrate ] = Et[];
  // Diffracted part of the reference field, on the lines of the orders:
  E1d[ Sur_Refl_Wav ]  = Er[];
  E1d[ Sur_Trans_Wav ] = Et[];

  // Bloch phase shift over one period, along x:
  bloch_phase[] = Exp[I[] * k1x * period];

  // Diffraction orders n = -N, ..., N, numbered by "i = n + N", as in
  // photonics tutorial P10 (N large enough to include all the propagating
  // orders on both sides):
  N = Floor[(Max[n1, n2] + n1 * Sin[theta_i]) * period / lambda0] + 1;
  For i In {0 : 2 * N}
    alpha~{i} = k1x + 2 * Pi * (i - N) / period;
    beta1~{i}[] = Sqrt[Complex[k0^2 * epsr_super - alpha~{i}^2 - k1z^2, 0]];
    beta2~{i}[] = Sqrt[Complex[k0^2 * epsr_subs - alpha~{i}^2 - k1z^2, 0]];
    exp_order~{i}[] = Exp[-I[] * alpha~{i} * X[]] / period;
    // Efficiencies, from the Rayleigh coefficients stored in runtime variables
    // by the PostOperation (see above):
    eff_r~{i}[] = Re[((beta1~{i}[]^2 + alpha~{i}^2) * SquNorm[$rx~{i}]
        + (beta1~{i}[]^2 + k1z^2) * SquNorm[$rz~{i}]
        + 2 * alpha~{i} * k1z * Re[$rx~{i} * Conj[$rz~{i}]])
      / beta1~{i}[]] / (k0 * n1 * Cos[theta_i]);
    eff_t~{i}[] = Re[((beta2~{i}[]^2 + alpha~{i}^2) * SquNorm[$tx~{i}]
        + (beta2~{i}[]^2 + k1z^2) * SquNorm[$tz~{i}]
        + 2 * alpha~{i} * k1z * Re[$tx~{i} * Conj[$tz~{i}]])
      / beta2~{i}[]] / (k0 * n1 * Cos[theta_i]);
  EndFor
  R_sum~{0}[] = eff_r~{0}[];
  T_sum~{0}[] = eff_t~{0}[];
  For i In {1 : 2 * N}
    R_sum~{i}[] = R_sum~{i - 1}[] + eff_r~{i}[];
    T_sum~{i}[] = T_sum~{i - 1}[] + eff_t~{i}[];
  EndFor

  // Reference: a layer of thickness h_rod and permittivity epsr_rod (fill
  // factor 1), with the analytical formulas of photonics tutorial P10 for the
  // s part ("xi = 1") and the p part ("xi = 1 / epsr") of the incident field.
  // They involve the normal components of the order 0 (whatever the direction
  // of its tangential wave vector "(k1x, k1z)"): "beta1_0 = -k1y" in the
  // superstrate, "beta_layer" in the layer and "beta2_0" ("beta2~{N}" in the
  // code) in the substrate, weighted by "xi_j" ("b_j = xi_j beta_j"), and the
  // Fresnel coefficients of the top and bottom interfaces of the layer:
  beta_layer[] = Sqrt[k0^2 * epsr_rod[] - k1x^2 - k1z^2];
  phase_layer[] = Exp[I[] * beta_layer[] * h_rod];
  For pol In {0 : 1}
    If(pol == 0)
      b1~{pol}[] = -k1y;
      b_layer~{pol}[] = beta_layer[];
      b2~{pol}[] = beta2~{N}[];
    Else
      b1~{pol}[] = -k1y / epsr_super;
      b_layer~{pol}[] = beta_layer[] / epsr_rod[];
      b2~{pol}[] = beta2~{N}[] / epsr_subs;
    EndIf
    r_top~{pol}[] = (b1~{pol}[] - b_layer~{pol}[]) / (b1~{pol}[] + b_layer~{pol}[]);
    r_bot~{pol}[] = (b_layer~{pol}[] - b2~{pol}[]) / (b_layer~{pol}[] + b2~{pol}[]);
    t_top~{pol}[] = 2 * b1~{pol}[] / (b1~{pol}[] + b_layer~{pol}[]);
    t_bot~{pol}[] = 2 * b_layer~{pol}[] / (b_layer~{pol}[] + b2~{pol}[]);
    r_l~{pol}[] = (r_top~{pol}[] + r_bot~{pol}[] * phase_layer[]^2)
                / (1 + r_top~{pol}[] * r_bot~{pol}[] * phase_layer[]^2);
    t_l~{pol}[] = t_top~{pol}[] * t_bot~{pol}[] * phase_layer[]
                / (1 + r_top~{pol}[] * r_bot~{pol}[] * phase_layer[]^2);
    R_l~{pol}[] = SquNorm[r_l~{pol}[]];
    T_l~{pol}[] = SquNorm[t_l~{pol}[]] * Re[b2~{pol}[]] / Re[b1~{pol}[]];
  EndFor
  // Powers of the s and p parts of the incident field (they do not interfere
  // in the power, see photonics tutorial P12):
  If(FLAG_CIRCPOL == 1)
    w_s = 1 / 2;
  Else
    w_s = Sin[psi_i]^2;
  EndIf
  R_layer[] = w_s * R_l~{0}[] + (1 - w_s) * R_l~{1}[];
  T_layer[] = w_s * T_l~{0}[] + (1 - w_s) * T_l~{1}[];
  A_layer[] = 1 - R_layer[] - T_layer[];
}

Constraint {
  // Bloch condition along x, as in photonics tutorial P10, for both parts of
  // the field:
  { Name Bloch;
    Case {
      { Region Sur_Bloch_Right_Wav; Type LinkCplx; RegionRef Sur_Bloch_Left_Wav;
        Coefficient bloch_phase[]; Function Vector[X[] - period, Y[], Z[]]; }
    }
  }
}

Group {
  // The lines of the orders are included in the supports of "Et" and "El", so
  // that both can be evaluated on them (see "Rayleigh coefficients" above):
  Dom_Hcurl_Et_Wav = Region[ {Vol_Wav, Sur_Orders_Wav} ];
  Dom_Hcurl_El_Wav = Region[ {Vol_Wav, Sur_Orders_Wav} ];
}

FunctionSpace {
  // Transverse part: edge elements of photonics tutorial P11, of order 0 to 7
  // (in 2D, the facet functions are attached to the triangles: only the edge
  // functions are linked by the Bloch condition). The edge elements of order
  // "p" contain the gradients of the nodal functions of order "p + 1" (see
  // P11): those of the longitudinal part (see below), of order 1 to 8, so that
  // the gradients of the 3D field are represented by both parts together.
  // Edge elements of order "p" with nodal functions of order "p" would
  // contain gradients without their longitudinal part, which gives spurious
  // modes:
  { Name Hcurl_Bloch_Et_Wav; Type Form1;
    BasisFunction {
      { Name se; NameOfCoef ue; Function BF_HcurlLegendre;
        Order FE_order - 1;
        Support Dom_Hcurl_Et_Wav; Entity Auto; }
    }
    Constraint {
      { NameOfCoef ue; EntityType Auto; NameOfConstraint Bloch; }
    }
  }
  // Longitudinal part: Form1P functions (see above), of order 1 to 8, those of
  // the nodes and of the edges of the linked boundaries being linked as in
  // photonics tutorial P06:
  { Name Hcurl_Bloch_El_Wav; Type Form1P;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_PerpendicularHcurlLegendre;
        Order FE_order;
        Support Dom_Hcurl_El_Wav; Entity Auto; }
    }
    Constraint {
      { NameOfCoef un; EntityType Auto; NameOfConstraint Bloch; }
    }
  }
}

Formulation {
  // Weak formulation of photonics tutorial P12 for the scattered field "Es =
  // (Et + El) exp(i k1z z)", with test functions "E' = (Et' + El') exp(-i
  // k1z z)" (so that the product of a field and a test function does not
  // depend on z): find "Et" and "El" such that
  //
  //   - (nu C, C')_Vol_Wav + k0^2 (epsr (Et + El), Et' + El')_Vol_Wav
  //     + k0^2 ((epsr - epsr_super) E1, Et' + El')_Vol_Scat_Wav = 0
  //
  // for all "Et'" and "El'", with "C = {d Et} + {d El} + i k1z z /\ Et" and
  // "C' = {d Et'} + {d El'} - i k1z z /\ Et'" (see above). The source is that
  // of the scattered field formulation of P09 (the reference field "E1"
  // satisfies the equation with "epsr_super" in the rods). For the tensors of
  // this model (diagonal), "{d Et}" (along z) and the two other terms of "C"
  // (in the plane xy) do not interact through "nu", and "(nu C, C')" splits
  // into the terms below; likewise, "epsr" does not couple "Et" and "El".
  { Name Maxwell_E; Type FemEquation;
    Quantity {
      { Name Et; Type Local; NameOfSpace Hcurl_Bloch_Et_Wav; }
      { Name El; Type Local; NameOfSpace Hcurl_Bloch_El_Wav; }
    }
    Equation {
      Integral { [ -nu[] * Dof{d Et} , {d Et} ];
        In Vol_Wav; }
      Integral { [ -nu[] * Dof{d El} , {d El} ];
        In Vol_Wav; }
      Integral { [ I[] * k1z * nu[] * Dof{d El} , EZ[] /\ {Et} ];
        In Vol_Wav; }
      Integral { [ -I[] * k1z * nu[] * (EZ[] /\ Dof{Et}) , {d El} ];
        In Vol_Wav; }
      Integral { [ -k1z^2 * nu[] * (EZ[] /\ Dof{Et}) , EZ[] /\ {Et} ];
        In Vol_Wav; }
      Integral { [ k0^2 * epsr[] * Dof{Et} , {Et} ];
        In Vol_Wav; }
      Integral { [ k0^2 * epsr[] * Dof{El} , {El} ];
        In Vol_Wav; }
      Integral { [ k0^2 * (epsr[] - epsr_super * TensorDiag[1, 1, 1]) * E1[] , {Et} ];
        In Vol_Scat_Wav; }
      Integral { [ k0^2 * (epsr[] - epsr_super * TensorDiag[1, 1, 1]) * E1[] , {El} ];
        In Vol_Scat_Wav; }
    }
  }
}

Resolution {
  { Name Wav;
    System {
      { Name Sys_Wav; NameOfFormulation Maxwell_E; Type Complex; }
    }
    Operation {
      Generate[Sys_Wav]; Solve[Sys_Wav]; // SaveSolution[Sys_Wav];
    }
  }
}

// Absorption in the rod: the power absorbed per unit length along z,
// normalized by the incident power through one period, "k0 n1 cos(theta_i)
// period / (2 omega mu0)" (see photonics tutorial P14):
//
//   A = k0 / (n1 cos(theta_i) period) (Im[epsr] |E|^2, 1)_Rod,
//
// with the total field "E = Es + E1".
PostProcessing {
  { Name Wav; NameOfFormulation Maxwell_E;
    Quantity {
      { Name E; Value {
          Term { [ {Et} + {El} + E1[] ]; In Vol_Phys_Wav; }
          Term { [ {Et} + {El} ]; In Vol_Pml_Wav; } } }
      { Name E_sca; Value { Term { [ {Et} + {El} ]; In Vol_Wav; } } }
      // Rayleigh coefficients: Fourier coefficients of the components x and z
      // of the diffracted field "Es + E1d" on the lines, as in photonics
      // tutorial P10:
      For i In {0 : 2 * N}
        { Name rx~{i}; Value { Integral { [ CompX[{Et} + E1d[]] * exp_order~{i}[] ];
              In Sur_Refl_Wav; } } }
        { Name rz~{i}; Value { Integral { [ CompZ[{El} + E1d[]] * exp_order~{i}[] ];
              In Sur_Refl_Wav; } } }
        { Name tx~{i}; Value { Integral { [ CompX[{Et} + E1d[]] * exp_order~{i}[] ];
              In Sur_Trans_Wav; } } }
        { Name tz~{i}; Value { Integral { [ CompZ[{El} + E1d[]] * exp_order~{i}[] ];
              In Sur_Trans_Wav; } } }
        { Name eff_r~{i}; Value { Integral { [ eff_r~{i}[] / period ];
              In Sur_Refl_Wav; } } }
        { Name eff_t~{i}; Value { Integral { [ eff_t~{i}[] / period ];
              In Sur_Trans_Wav; } } }
      EndFor
      { Name R; Value { Integral { [ R_sum~{2 * N}[] / period ];
            In Sur_Refl_Wav; } } }
      { Name T; Value { Integral { [ T_sum~{2 * N}[] / period ];
            In Sur_Trans_Wav; } } }
      { Name A; Value { Integral {
            [ k0 / (n1 * Cos[theta_i] * period) * Im[CompXX[epsr[]]]
              * SquNorm[{Et} + {El} + E1[]] ];
            In Rod; } } }
      { Name sum_RTA; Value { Integral { [ ($R + $T + $Abs) / period ];
            In Sur_Refl_Wav; } } }
      { Name R_layer; Value { Integral { [ R_layer[] / period ];
            In Sur_Refl_Wav; } } }
      { Name T_layer; Value { Integral { [ T_layer[] / period ];
            In Sur_Refl_Wav; } } }
      { Name A_layer; Value { Integral { [ A_layer[] / period ];
            In Sur_Refl_Wav; } } }
    }
  }
}

PostOperation {
  { Name Map_and_Efficiencies; NameOfPostProcessing Wav;
    Operation {
      // Total field in the physical domain (scattered field in the PMLs) and
      // scattered field (two steps per view, real and imaginary parts):
      Print[ E, OnElementsOf Vol_Wav, File "E.pos" ];
      Print[ E_sca, OnElementsOf Vol_Wav, File "E_sca.pos" ];

      // Rayleigh coefficients and efficiencies, as in photonics tutorial P10:
      For i In {0 : 2 * N}
        Print[ rx~{i}[Sur_Refl_Wav], OnGlobal, Format Table, File "",
          StoreInVariable $rx~{i} ];
        Print[ rz~{i}[Sur_Refl_Wav], OnGlobal, Format Table, File "",
          StoreInVariable $rz~{i} ];
        Print[ tx~{i}[Sur_Trans_Wav], OnGlobal, Format Table, File "",
          StoreInVariable $tx~{i} ];
        Print[ tz~{i}[Sur_Trans_Wav], OnGlobal, Format Table, File "",
          StoreInVariable $tz~{i} ];
        If(i == 0)
          Print[ eff_r~{i}[Sur_Refl_Wav], OnGlobal, Format Table, File "eff_r.txt" ];
          Print[ eff_t~{i}[Sur_Trans_Wav], OnGlobal, Format Table, File "eff_t.txt" ];
        Else
          Print[ eff_r~{i}[Sur_Refl_Wav], OnGlobal, Format Table, File > "eff_r.txt" ];
          Print[ eff_t~{i}[Sur_Trans_Wav], OnGlobal, Format Table, File > "eff_t.txt" ];
        EndIf
      EndFor
      Print[ eff_r~{N}[Sur_Refl_Wav], OnGlobal, Format Table, File "",
        SendToServer "7Efficiencies/0Specular reflection R0 (FEM)"{0},
        Color "LightGreen" ];
      Print[ eff_t~{N}[Sur_Trans_Wav], OnGlobal, Format Table, File "",
        SendToServer "7Efficiencies/1Specular transmission T0 (FEM)"{0},
        Color "LightGreen" ];

      // Energy balance (see photonics tutorial P10):
      Print[ R[Sur_Refl_Wav], OnGlobal, Format Table, File "R.txt",
        StoreInVariable $R,
        SendToServer "7Efficiencies/2R, all orders (FEM)"{0}, Color "LightGreen" ];
      Print[ T[Sur_Trans_Wav], OnGlobal, Format Table, File "T.txt",
        StoreInVariable $T,
        SendToServer "7Efficiencies/3T, all orders (FEM)"{0}, Color "LightGreen" ];
      // ("$A", "$B" and "$C" are reserved: they are the parameters of "OnGrid",
      // see photonics tutorial P03)
      Print[ A[Rod], OnGlobal, Format Table, File "A.txt",
        StoreInVariable $Abs,
        SendToServer "7Efficiencies/4A (FEM)"{0}, Color "LightGreen" ];
      Print[ sum_RTA[Sur_Refl_Wav], OnGlobal, Format Table, File "sum_RTA.txt",
        SendToServer "7Efficiencies/5R + T + A (FEM)"{0}, Color "MistyRose" ];
      Print[ R_layer[Sur_Refl_Wav], OnGlobal, Format Table, File "R_layer.txt",
        SendToServer "8Layer (fill factor 1, analytical)/0R"{0}, Color "Ivory" ];
      Print[ T_layer[Sur_Refl_Wav], OnGlobal, Format Table, File "T_layer.txt",
        SendToServer "8Layer (fill factor 1, analytical)/1T"{0}, Color "Ivory" ];
      Print[ A_layer[Sur_Refl_Wav], OnGlobal, Format Table, File "A_layer.txt",
        SendToServer "8Layer (fill factor 1, analytical)/2A"{0}, Color "Ivory" ];

      // Parameters of the run, for the driver (see photonics tutorial P02):
      Echo[ Sprintf(StrCat["%.16g %.16g %.16g %.16g %.16g %.16g %.16g %.16g",
          " %.16g %.16g %.16g %.16g %.16g %.16g"], period, lambda0, theta_i_deg,
          phi_i_deg, psi_i_deg, FLAG_CIRCPOL, epsr_super, epsr_subs, fill, N,
          h_rod, epsr_rod_re, epsr_rod_im, h_super),
        Format Table, File "params.txt" ];
    }
  }
}
