// Photonics tutorial P18: modes of a twisted microstructured optical fiber,
// six air holes around a silica core (at lambda0 = 1550 nm), the whole
// cross-section rotating at the rate alpha along the fiber. The configuration
// is that of A. Nicolet, F. Zolla, Y. O. Agha and S. Guenneau, "Leaky modes in
// twisted microstructured optical fibers", Waves in Random and Complex Media
// 17, 559-570 (2007), https://doi.org/10.1080/17455030701481849 ("the paper"
// below).
//
// Helicoidal coordinates. The twisted fiber is not invariant along z, but it
// is invariant along the third coordinate of the helicoidal coordinates
// (xi1, xi2, xi3), which turn with the fiber:
//
//   x = xi1 cos(alpha xi3) + xi2 sin(alpha xi3),
//   y = -xi1 sin(alpha xi3) + xi2 cos(alpha xi3),
//   z = xi3.
//
// In these coordinates, the fiber is a straight fiber whose cross-section (in
// the plane (xi1, xi2), the plane xy of the mesh) does not depend on xi3: its
// modes are of the form "E(xi1, xi2) exp(i beta xi3)", and they are computed
// on the cross-section, as those of the straight waveguide of photonics
// tutorial P16. Below, "x", "y" and "z" denote the helicoidal coordinates,
// those of eq. (4) of the paper. ("-setnumber alpha_mm -50" on the command
// line twists the fiber the other way: the cross-section being symmetric, the
// effective indices are the same, and the fields are mirror images.)
//
// Equivalent materials. Maxwell's equations keep their form in any
// coordinates, provided that the permittivity and the permeability are
// replaced by "epsr T^-1" and "mur T^-1", with "T = J^T J / det(J)" and "J"
// the Jacobian matrix of the change of coordinates. The PMLs of photonics
// tutorial P05 are such a change of coordinates (a complex one). For the
// helicoidal coordinates, "det(J) = 1" and (eqs. (6) and (7) of the paper)
//
//           | 1 + alpha^2 y^2   -alpha^2 x y      -alpha y |
//   T^-1 =  | -alpha^2 x y      1 + alpha^2 x^2    alpha x |,
//           | -alpha y           alpha x           1       |
//
//           | 1          0          alpha y               |
//   T =     | 0          1          -alpha x              |:
//           | alpha y    -alpha x   1 + alpha^2 (x^2 + y^2) |
//
// the silica and the air holes become anisotropic materials, which depend on
// (x, y) but not on z, and which couple the transverse and longitudinal
// components of the field. In the polar basis (e_r, e_theta, z), "T^-1" has
// the components 1 (r r), "1 + alpha^2 r^2" (theta theta), "alpha r" (theta
// z) and 1 (z z): a helical path at the distance r of the axis is longer, by
// "sqrt(1 + alpha^2 r^2)", than its projection along z. The components of the
// field are its covariant components in the helicoidal coordinates; in the
// plane z = 0, the transverse ones are the Cartesian "Ex" and "Ey", and the
// longitudinal one is "Ez + alpha (y Ex - x Ey)".
//
// Twisted PML. The cylindrical PML of P05 ("r -> r~ = r_pml + s (r - r_pml)"
// for r > r_pml) applied in the helicoidal coordinates: the equivalent tensor
// is that of the twist, with r replaced by "r~", combined with the radial
// stretching. In the polar basis,
//
//   L = r~ / (s r) e_r e_r + (1 + alpha^2 r~^2) s r / r~ e_theta e_theta
//       + s r~ / r z z + alpha s r~ (e_theta z + z e_theta),
//
// and "epsr = n_silica^2 L", "mur = L" (for alpha = 0, the cylindrical PML of
// P05 in its 3D form, see photonics tutorial P12); its inverse "nu" has the
// components "s r / r~", "r~ / (s r)", "(1 + alpha^2 r~^2) r / (s r~)" and
// "-alpha r~ / s" (the determinant of the block (theta, z) of "L" is s^2).
// With "r~ = r" and "s = 1", "L" is "T^-1" and its inverse "T". These are
// eqs. (19) and (18) of the paper, with its "rho~" and "s_rho" for "r~" and
// "s".
//
// Quadratic eigenvalue problem. As in P16, the field is split into its
// transverse part "Et" (Form1) and its longitudinal part "El" (Form1P), and
//
//   curl E = ({d Et} + {d El} + i beta z /\ Et) exp(i beta z).
//
// The weak formulation "- (nu curl E, curl E') + k0^2 (epsr E, E') = 0", with
// the test functions "(Et' + El') exp(-i beta z)", reads
//
//   - (nu ({d Et} + {d El}), {d Et'} + {d El'})
//   + k0^2 (epsr (Et + El), Et' + El')
//   + i beta [(nu ({d Et} + {d El}), z /\ Et')
//             - (nu z /\ Et, {d Et'} + {d El'})]
//   + (i beta)^2 (nu z /\ Et, z /\ Et') = 0.
//
// In P16, the tensors did not couple the transverse plane and z, and the change
// of variable of P16 ("Ez = i beta El") could remove the terms in "beta": the
// problem could be made linear in "beta^2" (the linear form of P16). Here,
// "epsr" and "nu" couple "Et" and "El" (the twist has a handedness: the modes
// propagating along +z and -z differ), and the problem is quadratic in
// "beta": the quadratic form of P16, a polynomial eigenvalue problem solved by
// SLEPc, as that of photonics tutorial P04, with the same conventions (the
// "Eig" terms of order n are multiplied by "(i beta)^n", and the target is "i
// beta_target").
//
// Twisted modes. Without twist, the fundamental mode is a degenerate pair: two
// orthogonal polarizations, leaky (the silica outside the six holes has the
// index of the core: the mode tunnels between the holes). The twist splits the
// pair into two circularly polarized modes, of effective indices close to
// "n0 +- alpha / k0" (n0: effective index without twist): for a circular fiber,
// which a twist leaves unchanged, a circularly polarized mode seen in
// coordinates that turn at the rate alpha has exactly this shift. With the
// holes, the shift is not exact, and the losses increase with the twist (the
// helical paths far from the axis being longer, the silica outside the holes
// becomes more attractive). References (see the driver): the straight fiber
// in section 5 of the paper, n_eff = 1.43877448 + 4.325885e-8 i with finite
// elements (1.4387741 + 4.3257457e-8 i with the multipole method), and its
// Table 1, which follows the mode whose effective index decreases with the
// twist ("n0 - alpha / k0"), from 0 to 50 rad/mm (its Fig. 3 shows the other
// one, whose effective index increases, from 0 to 3 rad/mm).
//
// Strong twist. At the default twist rate, 50 rad/mm (a period of 126
// micrometers), the modes of the silica cladding, circularly polarized, have
// effective indices close to "n_silica +- alpha / k0" (1.4564 and 1.4317; with
// the PML, they form lines in the complex plane, whose modes would come first
// around a real target: the default target is complex, at the mode of the
// paper below, which then comes first). The two fundamental modes follow "n0
// +- alpha / k0" at weak twists, then mix with the modes of the cladding: that
// of Table 1 between 10 and 15 rad/mm, the other one beyond about 40 rad/mm.
// At 50 rad/mm, the last line of Table 1 is strongly leaky, n_eff = 1.43465 +
// 9.70e-4 i (instead of about 5e-8 for the imaginary part at 3 rad/mm): this
// model gives 1.43464 + 9.49e-4 i on the default mesh, and within 1e-5 on the
// real part and 2 to 3 % on the imaginary part with finer meshes, or with the
// PML of the paper, from 30 to 40 micrometers. The mode radiates six spiral
// arms into the cladding: Fig. 4 of the paper shows the modulus of its
// Cartesian component "Ez" (see the PostProcessing). (The other fundamental
// mode, at 1.4571 + 9.5e-4 i, is as leaky.)
//
// Following a mode. In general, it is quite difficult to follow a mode along a
// sweep of a parameter (wavelength, geometrical parameter, twist rate...),
// especially when the spectrum is rich: the modes come close to each other,
// cross or mix, and the nearest eigenvalue to the target at the next step is
// not necessarily the same mode. Small steps, a target extrapolated from the
// previous steps, and indicators of the nature of the modes (here the energy
// in the core and the circular polarization, see the PostProcessing) help,
// but do not always suffice: here, beyond 10 to 40 rad/mm, the fundamental
// modes mix with those of the cladding, and "the" fundamental mode is no
// longer well defined. The driver sweeps only the weak twists (0 to 3
// rad/mm), where the indicators sort the modes unambiguously.
//
// Starting point for other models. Fibers and changes of coordinates:
//  - twisted and chiral fibers (helically twisted photonic crystal fibers,
//    orbital angular momentum modes): the twist rate and the cross-section in
//    the .geo;
//  - straight microstructured fibers (twist rate 0): solid-core photonic
//    crystal fibers with more rings of holes, anti-resonant hollow-core fibers
//    (tubes around an air core).

Include "guided_modes_twisted_waveguide_2p5D_common.pro";

Group {
  // Physical regions:
  Core      = Region[ 1 ];
  Cladding  = Region[ 2 ];
  Holes     = Region[ 3 ];
  Pml       = Region[ 4 ];
  BndOuter  = Region[ 10 ];
  PtGlobal  = Region[ 100 ];

  // Abstract regions (see photonics tutorial P16):
  Vol_Silica_Wav = Region[ {Core, Cladding} ];
  Vol_Phys_Wav   = Region[ {Vol_Silica_Wav, Holes} ];
  Vol_Pml_Wav    = Region[ {Pml} ];
  Vol_Wav        = Region[ {Vol_Phys_Wav, Vol_Pml_Wav} ];
  Sur_Dir_Wav    = Region[ {BndOuter} ];
}

Function {
  I[] = Complex[0, 1];
  k0 = 2 * Pi / lambda0;
  EZ[] = Vector[0, 0, 1];

  // Equivalent tensors of the twist (see above), "T^-1" and "T", in the
  // Cartesian basis:
  T_inv[] = Tensor[1 + alpha^2 * Y[]^2, -alpha^2 * X[] * Y[], -alpha * Y[],
                   -alpha^2 * X[] * Y[], 1 + alpha^2 * X[]^2, alpha * X[],
                   -alpha * Y[], alpha * X[], 1];
  T[] = Tensor[1, 0, alpha * Y[],
               0, 1, -alpha * X[],
               alpha * Y[], -alpha * X[], 1 + alpha^2 * (X[]^2 + Y[]^2)];

  // Twisted PML (see above), written with the projections of photonics
  // tutorial P05 ("SquDyadicProduct[v]" is "v v") and "Q = e_theta z + z
  // e_theta":
  s_pml[] = Complex[pml_re, pml_sigma];
  r[] = Norm[XYZ[]];
  r_t[] = r_pml + s_pml[] * (r[] - r_pml);
  e_r[] = XYZ[] / r[];
  e_t[] = EZ[] /\ e_r[];
  Q[] = Tensor[0, 0, CompX[e_t[]], 0, 0, CompY[e_t[]], CompX[e_t[]], CompY[e_t[]], 0];
  L_pml[] = r_t[] / (s_pml[] * r[]) * SquDyadicProduct[e_r[]]
    + (1 + alpha^2 * r_t[]^2) * s_pml[] * r[] / r_t[] * SquDyadicProduct[e_t[]]
    + s_pml[] * r_t[] / r[] * SquDyadicProduct[EZ[]] + alpha * s_pml[] * r_t[] * Q[];
  nu_pml[] = s_pml[] * r[] / r_t[] * SquDyadicProduct[e_r[]]
    + r_t[] / (s_pml[] * r[]) * SquDyadicProduct[e_t[]]
    + (1 + alpha^2 * r_t[]^2) * r[] / (s_pml[] * r_t[]) * SquDyadicProduct[EZ[]]
    - alpha * r_t[] / s_pml[] * Q[];

  // Materials: air holes, silica, PML in silica:
  epsr[ Holes ]          = T_inv[];
  epsr[ Vol_Silica_Wav ] = n_silica^2 * T_inv[];
  epsr[ Vol_Pml_Wav ]    = n_silica^2 * L_pml[];
  nu[ Vol_Phys_Wav ]     = T[];
  nu[ Vol_Pml_Wav ]      = nu_pml[];

  // Eigenvalue "beta" of the current mode (see photonics tutorial P02 for the
  // runtime variables "$EigenvalueReal" and "$EigenvalueImag"),
  // effective index, and attenuation in decibels per meter (1 m = 1e9 nm):
  beta[] = Complex[$EigenvalueReal, $EigenvalueImag];
  neff[] = beta[] / k0;
  loss_dB_m[] = 20 * Log10[Exp[1]] * $EigenvalueImag * 1e9;

  // Spectral target, "i beta_target" (see above), with the complex "beta_target
  // = k0 (neff_target_re + i neff_target_im)": the eigenvalues closest to it
  // come first, a leaky mode first if the target has its imaginary part:
  target_re = -k0 * neff_target_im;
  target_im = k0 * neff_target_re;
}

Constraint {
  // Homogeneous Dirichlet condition on the outer boundary of the PML:
  { Name Dirichlet;
    Case {
      { Region Sur_Dir_Wav; Value 0; }
    }
  }
}

Group {
  Dom_Hcurl_E_Wav = Region[ {Vol_Wav, Sur_Dir_Wav} ];
}

FunctionSpace {
  // Transverse and longitudinal parts of photonics tutorial P16:
  { Name Hcurl_Et_Wav; Type Form1;
    BasisFunction {
      { Name se; NameOfCoef ue; Function BF_HcurlLegendre;
        Order FE_order - 1;
        Support Dom_Hcurl_E_Wav; }
    }
    Constraint {
      { NameOfCoef ue; EntityType Auto; NameOfConstraint Dirichlet; }
    }
  }
  { Name Hcurl_El_Wav; Type Form1P;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_PerpendicularHcurlLegendre;
        Order FE_order;
        Support Dom_Hcurl_E_Wav; }
    }
    Constraint {
      { NameOfCoef un; EntityType Auto; NameOfConstraint Dirichlet; }
    }
  }
}

Formulation {
  // Quadratic eigenvalue problem in "beta" (see above). The full tensors "nu"
  // and "epsr" couple "{d Et}" (along z) with "{d El}" (in the plane), and
  // "Et" with "El": all the cross terms are kept. The terms in "i beta" have
  // "Order 1", the term in "(i beta)^2" "Order 2".
  { Name Maxwell_Eig_beta_quad; Type FemEquation;
    Quantity {
      { Name Et; Type Local; NameOfSpace Hcurl_Et_Wav; }
      { Name El; Type Local; NameOfSpace Hcurl_El_Wav; }
    }
    Equation {
      Integral { [ -nu[] * Dof{d Et} , {d Et} ];
        In Vol_Wav; }
      Integral { [ -nu[] * Dof{d Et} , {d El} ];
        In Vol_Wav; }
      Integral { [ -nu[] * Dof{d El} , {d Et} ];
        In Vol_Wav; }
      Integral { [ -nu[] * Dof{d El} , {d El} ];
        In Vol_Wav; }

      Integral { [ k0^2 * epsr[] * Dof{Et} , {Et} ];
        In Vol_Wav; }
      Integral { [ k0^2 * epsr[] * Dof{Et} , {El} ];
        In Vol_Wav; }
      Integral { [ k0^2 * epsr[] * Dof{El} , {Et} ];
        In Vol_Wav; }
      Integral { [ k0^2 * epsr[] * Dof{El} , {El} ];
        In Vol_Wav; }

      Integral { Eig[ nu[] * Dof{d Et} , EZ[] /\ {Et} ]; Order 1;
        In Vol_Wav; }
      Integral { Eig[ nu[] * Dof{d El} , EZ[] /\ {Et} ]; Order 1;
        In Vol_Wav; }
      Integral { Eig[ -nu[] * (EZ[] /\ Dof{Et}) , {d Et} ]; Order 1;
        In Vol_Wav; }
      Integral { Eig[ -nu[] * (EZ[] /\ Dof{Et}) , {d El} ]; Order 1;
        In Vol_Wav; }

      Integral { Eig[ nu[] * (EZ[] /\ Dof{Et}) , EZ[] /\ {Et} ]; Order 2;
        In Vol_Wav; }
    }
  }
}

Resolution {
  { Name Wav_Eig_beta;
    System {
      { Name Sys_Wav_Eig_beta; NameOfFormulation Maxwell_Eig_beta_quad;
        Type Complex; }
    }
    Operation {
      // Relative tolerance of the eigensolver (see photonics tutorial P02):
      SetGlobalSolverOptions[ Sprintf("-pep_tol %g", eig_tol) ];
      GenerateSeparate[Sys_Wav_Eig_beta];
      EigenSolve[Sys_Wav_Eig_beta, Neig, target_re, target_im];
      // SaveSolutions[Sys_Wav_Eig_beta];
    }
  }
}

// Post-processing. The electric field of a mode is "Et + El" (covariant
// components in the helicoidal coordinates, see above). In the plane z = 0,
// where the helicoidal x and y are the Cartesian ones, its Cartesian
// components are "E_xyz = Et + El + alpha (x, y, 0) /\ Et": "Ex" and "Ey" are
// those of "Et", and "Ez = El + alpha (x Ey - y Ex) = El + alpha r E_theta"
// (E_theta: azimuthal component, see above). At strong twist, the term "alpha
// r E_theta" dominates "El" in the cladding: the map of Fig. 4 of the paper is
// that of the Cartesian "Ez".
// Two indicators help to sort the modes (see the driver):
//  - the fraction of the energy density "|E|^2" of the physical domain that
//    lies in the core, close to 0 for the PML modes (see P16);
//  - the circular polarization of the transverse field in the core, "(2
//    Im[Conj(Ex) Ey], 1) / (|Ex|^2 + |Ey|^2, 1)", +1 or -1 for a circularly
//    polarized field, 0 for a linearly polarized one.
PostProcessing {
  { Name Wav_Eig; NameOfFormulation Maxwell_Eig_beta_quad;
    Quantity {
      { Name E; Value { Term { [ {Et} + {El} ];
            In Vol_Wav; } } }
      { Name E_xyz; Value { Term {
            [ {Et} + {El} + alpha * (XYZ[] /\ {Et}) ];
            In Vol_Wav; } } }
      { Name norm_E_xyz; Value { Term {
            [ Norm[{Et} + {El} + alpha * (XYZ[] /\ {Et})] ];
            In Vol_Wav; } } }
      { Name E2; Value { Integral { [ SquNorm[{Et} + {El}] ];
            In Vol_Phys_Wav; } } }
      { Name Et2; Value { Integral { [ SquNorm[{Et}] ];
            In Vol_Phys_Wav; } } }
      { Name S3; Value { Integral {
            [ 2 * Im[Conj[CompX[{Et}]] * CompY[{Et}]] ];
            In Vol_Phys_Wav; } } }
      // Global values, evaluated at a point (see photonics tutorial P06):
      { Name neff; Value { Integral { [ neff[] ];
            In PtGlobal; } } }
      { Name loss_dB_m; Value { Integral { [ loss_dB_m[] ];
            In PtGlobal; } } }
    }
  }
}

PostOperation {
  { Name Modes_and_Eigenvalues; NameOfPostProcessing Wav_Eig;
    Operation {
      // Electric field of the modes, Cartesian components in the plane z = 0
      // (see above), and its norm (two steps per mode in the views, real and
      // imaginary parts), exported on elements of order "post_order" (see
      // photonics tutorial P02 for both). Fig. 4 of the paper is the modulus
      // of the z component of the first mode (that of effective index
      // 1.43464 + 9.49e-4 i, at the default target):
      Print[ E_xyz, OnElementsOf Vol_Wav, Order post_order,
        File "E_modes.pos", EigenvalueLegend ];
      Print[ norm_E_xyz, OnElementsOf Vol_Wav, Order post_order,
        File "normE_modes.pos", EigenvalueLegend ];

      // Effective indices, attenuations and indicators, one line per mode in
      // the text files, and in the ONELAB GUI:
      Print[ neff[PtGlobal], OnGlobal, Format Table, File "neff.txt" ];
      Print[ loss_dB_m[PtGlobal], OnGlobal, Format Table, File "loss_dB_m.txt" ];
      Print[ E2[Core], OnGlobal, Format Table, File "E2_core.txt" ];
      Print[ E2[Vol_Phys_Wav], OnGlobal, Format Table, File "E2_phys.txt" ];
      Print[ Et2[Core], OnGlobal, Format Table, File "Et2_core.txt" ];
      Print[ S3[Core], OnGlobal, Format Table, File "S3_core.txt" ];
      For i In {0 : Neig - 1}
        Print[ neff[PtGlobal], OnGlobal, TimeStep i, Format Table, File "",
          SendToServer Sprintf("7Eigenmodes/Mode %02g/0Effective index, real part",
            i + 1){0}, Color "LightGreen" ];
        Print[ neff[PtGlobal], OnGlobal, TimeStep i, Format Table, File "",
          SendToServer Sprintf("7Eigenmodes/Mode %02g/1Effective index, imaginary part",
            i + 1){1}, Color "LightGreen" ];
        Print[ loss_dB_m[PtGlobal], OnGlobal, TimeStep i, Format Table, File "",
          SendToServer Sprintf("7Eigenmodes/Mode %02g/2Attenuation [dB per m]",
            i + 1){0}, Color "LightGreen" ];
      EndFor
    }
  }
}

// Use SLEPc as eigensolver when the model is run from the ONELAB GUI (see
// photonics tutorial P02):
DefineConstant[
  C_ = {"-solve -pos -slepc", Name "GetDP/9ComputeCommand", Visible 1}
];
