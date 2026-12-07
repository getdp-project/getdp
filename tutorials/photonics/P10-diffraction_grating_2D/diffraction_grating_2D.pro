// Photonics tutorial P10: diffraction of a plane wave by a 1D grating (a
// periodic array of rectangular rods on a substrate), for both polarizations:
// diffraction efficiencies and energy balance.
//
// See photonics tutorial P03 for the decoupling of the polarizations (the rods
// are invariant along z) and the functions "xi" and "chi", P05 for the PMLs,
// P06 for the Bloch conditions, and P09 for the plane wave at oblique incidence
// on a substrate (the same rod and substrate, isolated, with the same angle
// convention).
//
// Plane wave and Bloch condition. The plane wave comes from the superstrate (y
// > 0, medium 1, index "n1"), from the direction of angle theta0 measured from
// the y-axis: its wave vector is
//
//   k1 = (k1x, k1y) = -k0 n1 (sin(theta0), cos(theta0)),
//
// i.e. "ui = exp(i k1 . r)", with the notation of photonics tutorial P03. It is
// the same as in photonics tutorial P09. The structure is periodic along x
// (period "d"), and the incident wave satisfies "ui(x + d, y) = exp(i k1x d)
// ui(x, y)": so does the total field, which is computed in a single period with
// the Bloch condition of photonics tutorial P06, with the Bloch wavenumber
// "k1x" imposed by the incident wave.
//
// Diffraction orders. The total field is quasi-periodic, "u = u_periodic exp(i
// k1x x)" with "u_periodic" periodic in x, which can be expanded as a Fourier
// series. Above and below the grating, where the medium is homogeneous, each
// term of this series is a plane wave (Rayleigh expansion), a diffraction
// order:
//
//   u = ui + sum_n r_n exp(i (alpha_n x + beta1_n y))     (superstrate)
//   u =      sum_n t_n exp(i (alpha_n x - beta2_n y))     (substrate)
//
// with the classical notation of gratings: "alpha_n" and "beta_n" are the
// tangential (x) and normal (y) components of the wave vector of the order n
// (in 3D, photonics tutorial P14 uses "alpha", "beta" and "gamma" for the x, y
// and z components), here
//
//   alpha_n = k1x + 2 Pi n / d
//   beta1_n = Sqrt[k0^2 eps1 - alpha_n^2]
//   beta2_n = Sqrt[k0^2 eps2 - alpha_n^2],
//
// in the superstrate (medium 1) and the substrate (medium 2). The normal
// components "beta" are positive (with a positive imaginary part for the
// evanescent orders), and the signs in the exponentials give the direction of
// the orders: up for the reflected orders, down for the transmitted ones. In
// particular, "alpha_0 = k1x" and "beta1_0 = -k1y". The order n propagates in
// the medium j if "|alpha_n| < k0 n_j" (real "beta_n"), and is evanescent
// otherwise (imaginary "beta_n": the field decays away from the grating). The
// propagating orders leave the grating in the directions given by the grating
// equation, "n_j sin(theta_n) = n1 sin(theta0) - n lambda0 / d", with the
// angle "theta_n" of the order defined as theta0, "alpha_n = -k0 n_j
// sin(theta_n)" as "k1x = -k0 n1 sin(theta0)" ("n_j" the refractive index of
// the medium j and "n" the order). An order appears or disappears (Rayleigh
// anomaly) when it is grazing, "|alpha_n| = k0 n_j": near an anomaly, the
// grazing order travels almost parallel to the PMLs, or decays very slowly, and
// is poorly absorbed by them (see the driver). The Rayleigh coefficients "r_n"
// and "t_n" are the Fourier coefficients of the reflected field "u - ui" and of
// the transmitted field "u" on horizontal lines in the homogeneous regions,
// here the top of the physical domain and the bottom of the substrate (see the
// PostProcessing), and the diffraction efficiencies, the fractions of the
// incident power carried by the orders, follow from their power fluxes:
//
//   R_n = |r_n|^2 Re[beta1_n] / beta1_0
//   T_n = |t_n|^2 Re[xi2 beta2_n] / (xi1 beta1_0),
//
// with "xi1" and "xi2" the values of "xi" in the superstrate and the substrate
// (they differ for H parallel, see photonics tutorial P03). The evanescent
// orders carry no power. The energy balance reads "R + T + A = 1", with "R" and
// "T" the sums of the efficiencies and "A" the fraction of the incident power
// absorbed in the rod.
//
// Total field formulation. As in photonics tutorial P01, and contrary to the
// scattered field formulation of photonics tutorial P09, the unknown is the
// total field, and the plane wave enters through a surface source on the
// interface between the superstrate and the upper PML (see the Formulation).
// This current sheet needs the periodicity: in one period, with the Bloch
// condition, the line is in effect infinite and radiates the plane wave
// exactly, which a finite line around an isolated rod (P09) would not.
//
// Reference. With a fill factor of 1, the rod spans the whole period: the
// grating becomes a layer of thickness h_rod on the substrate, which does not
// diffract (all the orders n != 0 vanish). The reflection and transmission
// coefficients are then given in closed form by the analytical formulas of
// photonics tutorial P01, at oblique incidence (see the Function block).
//
// Starting point for other models. 1D-periodic structures, at the cost of a 2D
// model:
//  - diffraction gratings of any profile (lamellar, blazed, sinusoidal): the
//    profile in the .geo;
//  - resonant gratings: guided-mode resonance filters (a grating on a thin
//    waveguide layer) and high-contrast grating mirrors;
//  - metallic gratings: wire-grid polarizers, plasmonic gratings and slits
//    (rounded corners, tabulated permittivities);
//  - anti-reflection and light-trapping textures.

Include "diffraction_grating_2D_common.pro";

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
  //  - "Vol_Wav": overall domain
  //  - "Vol_Phys_Wav": physical domain (without the PMLs)
  //  - "Vol_Pml_Wav": PMLs
  //  - "Sur_Bloch_Left_Wav", "Sur_Bloch_Right_Wav": boundaries linked by the
  //    Bloch condition
  //  - "Sur_Inc_Wav": line through which the incident wave enters, where the
  //    reflected orders are computed
  //  - "Sur_Trans_Wav": line where the transmitted orders are computed
  Vol_Phys_Wav = Region[ {Rod, Superstrate, Substrate} ];
  Vol_Pml_Wav  = Region[ {PmlAbove, PmlBelow} ];
  Vol_Wav      = Region[ {Vol_Phys_Wav, Vol_Pml_Wav} ];
  Sur_Bloch_Left_Wav  = Region[ {BndLeft} ];
  Sur_Bloch_Right_Wav = Region[ {BndRight} ];
  Sur_Inc_Wav   = Region[ {BndTop} ];
  Sur_Trans_Wav = Region[ {BndBottom} ];
}

Function {
  I[] = Complex[0, 1];
  k0 = 2 * Pi / lambda0;

  epsr_rod[] = Complex[epsr_rod_re, epsr_rod_im];
  n1 = Sqrt[epsr_super];
  n2 = Sqrt[epsr_subs];

  // The functions "xi" and "chi" of photonics tutorial P03, with their values
  // "xi1" and "xi2" in the superstrate and the substrate:
  If(polarization == 0) // E parallel (s)
    xi[ Vol_Phys_Wav ] = 1;
    chi[ Superstrate ] = epsr_super;
    chi[ Rod ]         = epsr_rod[];
    chi[ Substrate ]   = epsr_subs;
    xi1 = 1;
    xi2 = 1;
  Else // H parallel (p)
    xi[ Superstrate ]  = 1 / epsr_super;
    xi[ Rod ]          = 1 / epsr_rod[];
    xi[ Substrate ]    = 1 / epsr_subs;
    chi[ Vol_Phys_Wav ] = 1;
    xi1 = 1 / epsr_super;
    xi2 = 1 / epsr_subs;
  EndIf

  // PMLs of photonics tutorial P05, stretching y only ("sx = 1", "sy = s"):
  s_pml[] = Complex[1, pml_sigma];
  xi[ PmlAbove ]  = xi1 * TensorDiag[s_pml[], 1 / s_pml[], 1];
  chi[ PmlAbove ] = (polarization == 0 ? epsr_super : 1) * s_pml[];
  xi[ PmlBelow ]  = xi2 * TensorDiag[s_pml[], 1 / s_pml[], 1];
  chi[ PmlBelow ] = (polarization == 0 ? epsr_subs : 1) * s_pml[];

  // Incident plane wave (see above):
  k1x = -k0 * n1 * Sin[theta0];
  k1y = -k0 * n1 * Cos[theta0];
  k1[] = Vector[k1x, k1y, 0];
  ui[] = Exp[I[] * k1[] * XYZ[]];

  // Surface source of the total field formulation (see the Formulation):
  source_surf[] = 2 * I[] * k1y * xi1 * ui[];

  // Bloch phase shift over one period:
  bloch_phase[] = Exp[I[] * k1x * period];

  // Diffraction orders n = -N, ..., N, numbered by "i = n + N", with N large
  // enough to include all the propagating orders on both sides:
  N = Floor[(Max[n1, n2] + n1 * Fabs[Sin[theta0]]) * period / lambda0] + 1;
  For i In {0 : 2 * N}
    alpha~{i} = k1x + 2 * Pi * (i - N) / period;
    beta1~{i}[] = Sqrt[Complex[k0^2 * epsr_super - alpha~{i}^2, 0]];
    beta2~{i}[] = Sqrt[Complex[k0^2 * epsr_subs - alpha~{i}^2, 0]];
    // Fourier factor that extracts the order n from the field on a line:
    exp_order~{i}[] = Exp[-I[] * alpha~{i} * X[]] / period;
    // Efficiencies, from the Rayleigh coefficients stored in runtime variables
    // by the PostOperation ("beta1_0 = -k1y"):
    eff_r~{i}[] = SquNorm[$r~{i}] * Re[beta1~{i}[]] / (-k1y);
    eff_t~{i}[] = SquNorm[$t~{i}] * Re[xi2 * beta2~{i}[]] / (-xi1 * k1y);
  EndFor
  // Sums of the efficiencies:
  R_sum~{0}[] = eff_r~{0}[];
  T_sum~{0}[] = eff_t~{0}[];
  For i In {1 : 2 * N}
    R_sum~{i}[] = R_sum~{i - 1}[] + eff_r~{i}[];
    T_sum~{i}[] = T_sum~{i - 1}[] + eff_t~{i}[];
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
  // Bloch condition, as in photonics tutorial P02, now on lines (whose meshes
  // are periodic, see the .geo file):
  { Name Bloch;
    Case {
      { Region Sur_Bloch_Right_Wav; Type LinkCplx; RegionRef Sur_Bloch_Left_Wav;
        Coefficient bloch_phase[]; Function Vector[X[] - period, Y[], Z[]]; }
    }
  }
}

Group {
  Dom_H1_u_Wav = Region[ {Vol_Wav, Sur_Inc_Wav, Sur_Trans_Wav} ];
}

FunctionSpace {
  // Hierarchical functions of photonics tutorial P01, on straight elements
  // (see the .geo file), in a Bloch space, as in photonics tutorial P06
  // (whose comments explain the Bloch conditions on the coefficients of the
  // nodes and of the edges):
  { Name H1_Bloch_u_Wav; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_H1Legendre; Order FE_order;
        Support Dom_H1_u_Wav; Entity Auto; }
    }
    Constraint {
      { NameOfCoef un; EntityType Auto; NameOfConstraint Bloch; }
    }
  }
}

Formulation {
  // Weak formulation of photonics tutorial P03, with the PMLs of P05 and the
  // Bloch condition of P02 (the boundary terms on the linked boundaries
  // vanish): find "u" such that
  //
  //   - (xi grad u, grad u')_Vol_Wav + k0^2 (chi u, u')_Vol_Wav
  //     + (f, u')_Sur_Inc_Wav = 0
  //
  // for all test functions "u'". The surface source "f = 2 i k1y xi1 ui" is
  // that of photonics tutorial P01 at oblique incidence: across
  // "Sur_Inc_Wav", it creates a jump of "xi dy u" equal to "-f", so that the
  // field radiated by the source is "ui" below the line (going down) and its
  // mirror image above it (going up into the PML): "dy ui = i k1y ui" below,
  // "-i k1y ui" above, and the jump is "-2 i k1y xi1 ui".
  { Name Helmholtz_u; Type FemEquation;
    Quantity {
      { Name u; Type Local; NameOfSpace H1_Bloch_u_Wav; }
    }
    Equation {
      Integral { [ -xi[] * Dof{d u} , {d u} ];
        In Vol_Wav; }
      Integral { [ k0^2 * chi[] * Dof{u} , {u} ];
        In Vol_Wav; }
      Integral { [ source_surf[] , {u} ];
        In Sur_Inc_Wav; }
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
      { Name u; Value { Term { [ {u} ]; In Vol_Wav; } } }
      { Name u_inc; Value { Term { [ ui[] ]; In Vol_Phys_Wav; } } }
      // Rayleigh coefficients: Fourier coefficients of the reflected field
      // "u - ui" on "Sur_Inc_Wav", and of the transmitted field on
      // "Sur_Trans_Wav" (up to the phase factors "exp(i beta1_n y)" and
      // "exp(-i beta2_n y)" of the lines, which do not change their moduli for
      // the propagating orders):
      For i In {0 : 2 * N}
        { Name r~{i}; Value { Integral { [ ({u} - ui[]) * exp_order~{i}[] ];
              In Sur_Inc_Wav; } } }
        { Name t~{i}; Value { Integral { [ {u} * exp_order~{i}[] ];
              In Sur_Trans_Wav; } } }
        // Efficiencies, as integrals of a constant over a line of length
        // "period", divided by "period" (see photonics tutorial P01):
        { Name eff_r~{i}; Value { Integral { [ eff_r~{i}[] / period ];
              In Sur_Inc_Wav; } } }
        { Name eff_t~{i}; Value { Integral { [ eff_t~{i}[] / period ];
              In Sur_Trans_Wav; } } }
      EndFor
      { Name R; Value { Integral { [ R_sum~{2 * N}[] / period ];
            In Sur_Inc_Wav; } } }
      { Name T; Value { Integral { [ T_sum~{2 * N}[] / period ];
            In Sur_Trans_Wav; } } }
      // Power absorbed in the rod, normalized by the incident power through the
      // period, "xi1 beta1_0 d = -xi1 k1y d" (see photonics tutorial P03):
      { Name A; Value { Integral {
            [ (k0^2 * Im[chi[]] * SquNorm[{u}] - Im[xi[]] * SquNorm[{d u}])
              / (-xi1 * k1y * period) ];
            In Rod; } } }
      { Name sum_RTA; Value { Integral { [ ($R + $T + $Abs) / period ];
            In Sur_Inc_Wav; } } }
      // Reference values for a layer (fill factor 1):
      { Name R_layer; Value { Integral { [ R_layer[] / period ];
            In Sur_Inc_Wav; } } }
      { Name T_layer; Value { Integral { [ T_layer[] / period ];
            In Sur_Inc_Wav; } } }
      { Name A_layer; Value { Integral { [ A_layer[] / period ];
            In Sur_Inc_Wav; } } }
    }
  }
}

PostOperation {
  { Name Map_and_Efficiencies; NameOfPostProcessing Wav;
    Operation {
      // Incident and total fields (two steps per view, real and imaginary
      // parts):
      Print[ u_inc, OnElementsOf Vol_Phys_Wav, File "u_inc.pos" ];
      Print[ u, OnElementsOf Vol_Wav, File "u.pos" ];

      // Rayleigh coefficients, stored in runtime variables, and efficiencies of
      // the orders n = -N, ..., N, one line per order in "eff_r.txt" and
      // "eff_t.txt" (the first Print of each file creates it, the next ones
      // append to it with "File >"):
      For i In {0 : 2 * N}
        Print[ r~{i}[Sur_Inc_Wav], OnGlobal, Format Table, File "",
          StoreInVariable $r~{i} ];
        Print[ t~{i}[Sur_Trans_Wav], OnGlobal, Format Table, File "",
          StoreInVariable $t~{i} ];
        // (the files of a previous run, e.g. at another wavelength in a loop
        // of the driver, are thus replaced, not appended to)
        If(i == 0)
          Print[ eff_r~{i}[Sur_Inc_Wav], OnGlobal, Format Table, File "eff_r.txt" ];
          Print[ eff_t~{i}[Sur_Trans_Wav], OnGlobal, Format Table, File "eff_t.txt" ];
        Else
          Print[ eff_r~{i}[Sur_Inc_Wav], OnGlobal, Format Table, File > "eff_r.txt" ];
          Print[ eff_t~{i}[Sur_Trans_Wav], OnGlobal, Format Table, File > "eff_t.txt" ];
        EndIf
      EndFor
      Print[ eff_r~{N}[Sur_Inc_Wav], OnGlobal, Format Table, File "",
        SendToServer "7Efficiencies/0Specular reflection R0 (FEM)"{0},
        Color "LightGreen" ];
      Print[ eff_t~{N}[Sur_Trans_Wav], OnGlobal, Format Table, File "",
        SendToServer "7Efficiencies/1Specular transmission T0 (FEM)"{0},
        Color "LightGreen" ];

      // Energy balance (see photonics tutorial P01):
      Print[ R[Sur_Inc_Wav], OnGlobal, Format Table, File "R.txt",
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
      Print[ sum_RTA[Sur_Inc_Wav], OnGlobal, Format Table, File "sum_RTA.txt",
        SendToServer "7Efficiencies/5R + T + A (FEM)"{0}, Color "MistyRose" ];
      Print[ R_layer[Sur_Inc_Wav], OnGlobal, Format Table, File "R_layer.txt",
        SendToServer "8Layer (fill factor 1, analytical)/0R"{0}, Color "Ivory" ];
      Print[ T_layer[Sur_Inc_Wav], OnGlobal, Format Table, File "T_layer.txt",
        SendToServer "8Layer (fill factor 1, analytical)/1T"{0}, Color "Ivory" ];
      Print[ A_layer[Sur_Inc_Wav], OnGlobal, Format Table, File "A_layer.txt",
        SendToServer "8Layer (fill factor 1, analytical)/2A"{0}, Color "Ivory" ];

      // Parameters of the run, for the driver (see photonics tutorial P02):
      Echo[ Sprintf(StrCat["%.16g %.16g %.16g %.16g %.16g %.16g %.16g %.16g",
          " %.16g %.16g %.16g"], period, lambda0, theta0_deg, epsr_super,
          epsr_subs, polarization, fill, N, h_rod, epsr_rod_re, epsr_rod_im),
        Format Table, File "params.txt" ];
    }
  }
}
