// Photonics tutorial P16: modes of an open waveguide, computed on its 2D
// cross-section with PMLs: the chalcogenide waveguide for infrared sensing of
// G. Demésy and G. Renversez, "Discontinuities in photonic waveguides: rigorous
// Maxwell-based 3D modeling with the finite element method", J. Opt. Soc. Am. A
// 37, 1025 (2020), https://doi.org/10.1364/JOSAA.390480 (arXiv:1907.11540): a
// strip of Se4 glass (14 x 2.2 micrometers) on a spacer of Se2 glass (5.3
// micrometers thick), on a silicon substrate, in air, at lambda0 = 7.7
// micrometers. The modes are leaky: they lose power by tunneling through the
// spacer into the substrate, of higher index, and their propagation constants
// are complex.
//
// Modes. The waveguide is invariant along z; a mode is a solution of
// Maxwell's equations without source of the form
//
//   E(x, y, z) = E(x, y) exp(i beta z),
//
// with the propagation constant "beta" (the effective index "n_eff = beta /
// k0") as the eigenvalue, at a given wavelength. As in photonics tutorial P15,
// the field is split into its transverse part "Et" (Form1) and its
// longitudinal part along z (Form1P), and the curl of the field reads
//
//   curl E = ({d Et} + grad Ez /\ z + i beta z /\ Et) exp(i beta z).
//
// Eigenvalue problem, in two forms ("formulation"). The weak formulation of
// photonics tutorial P11, "- (nu curl E, curl E') + k0^2 (epsr E, E') = 0",
// with the test functions "(Et' + El') exp(-i beta z)", contains terms in
// beta and beta^2. With the longitudinal part "El = Ez z" (Form1P, "{d El} =
// grad Ez /\ z", see photonics tutorial P15), and for the tensors of this
// model (diagonal, see the Formulation), it reads
//
//   - (nu {d Et}, {d Et'}) + k0^2 (epsr Et, Et')
//     - (nu {d El}, {d El'}) + k0^2 (epsr El, El')
//     + i beta [(nu {d El}, z /\ Et') - (nu z /\ Et, {d El'})]
//     + (i beta)^2 (nu z /\ Et, z /\ Et') = 0.
//
//  - Quadratic form ("formulation = 0"): this is a quadratic (polynomial)
//    eigenvalue problem in "beta", solved by SLEPc, as that of photonics
//    tutorial P04 with the Robin condition, with the same conventions: the
//    "Eig" terms of order n are multiplied by "(i beta)^n", and the target is
//    "i beta_target". Its eigenvalues come in pairs "beta" and "- beta" (the
//    modes propagating along +z and -z, "El" changing sign). It is the form
//    of photonics tutorials P15 (where "beta" is "k1z", given), P18 and P22
//    (with "m / rho" instead of "beta").
//  - Linear form ("formulation = 1"): the change of variable "Ez = i beta El"
//    (F. Zolla et al. "Foundations of Photonic Crystal Fibres", Imperial
//    College Press, 2012) removes the odd powers of beta: the equations tested
//    with "Et'" become
//
//      - (nu {d Et}, {d Et'}) + k0^2 (epsr Et, Et')
//        - beta^2 [(nu z /\ Et, z /\ Et') + (nu {d El}, z /\ Et')] = 0,
//
//    and those tested with "El'", divided by "i beta" and multiplied by
//    "beta^2",
//
//      - beta^2 [(nu z /\ Et, {d El'}) + (nu {d El}, {d El'})
//                - k0^2 (epsr El, El')] = 0.
//
//    This is a linear (generalized) eigenvalue problem in "beta^2", as that
//    of photonics tutorial P04 in "k0^2", with the target "beta_target^2".
//    The fields "(Et, El)" with "Et = 0" satisfy it with "beta^2 = 0": as for
//    the gradients of photonics tutorial P13, the spectral target must be
//    closer to the modes of interest than to 0.
// The change of variable is exact for "beta != 0": the two forms give the
// same modes (see the driver, and Figure 5 of the paper).
//
// Leaky modes and PML modes. The PMLs of photonics tutorial P05 surround the
// cross-section (the stretching acts on x and y only). As the QNMs of
// photonics tutorials P04 and P08, the leaky modes do not depend on the PMLs,
// whereas the PML modes (the discretized radiation continuum) do. A leaky
// mode has a complex "beta", whose imaginary part (positive) gives its
// attenuation along z: the power decreases as "exp(-2 Im[beta] z)", i.e. by
// "20 log10(e) Im[beta]" decibels per unit length.
//
// Symmetries. The waveguide is symmetric with respect to the plane x = 0: each
// mode is even or odd (barring degeneracies), and can be computed on the half
// x > 0 of the cross-section (see P08 for the scalar case), with
//  - a Dirichlet condition on the axis x = 0 (tangential electric field "Ey,
//    Ez" vanishing: a PEC wall), for the modes with "Ex" even and "Ey", "Ez"
//    odd, among which the fundamental quasi-TE mode (mostly polarized along
//    x, the width of the core);
//  - a Neumann condition, the natural condition of the weak formulation
//    (tangential magnetic field vanishing: a PMC wall), for the modes with
//    "Ex" odd and "Ey", "Ez" even, among which the fundamental quasi-TM mode
//    (mostly polarized along y).
// The union of the spectra of the two halves is the spectrum of the full
// cross-section (see the study "symmetry" of the driver).
//
// Closed waveguide. With "guide_type = 1", the core alone, surrounded by a
// perfect electric conductor (PEC): a homogeneous Dirichlet condition on its
// boundary, without PMLs. Its modes are known in closed form: for a rectangle
// of sides "a" (along x) and "b" (along y),
//
//   beta^2 = k0^2 n_core^2 - (m Pi / a)^2 - (n Pi / b)^2,
//
// for the TE_mn modes (m, n >= 0, not both zero) and the TM_mn modes (m, n >=
// 1). With the symmetry, the modes with m even have "Ey" and "Ez" odd in x
// (Dirichlet condition on the axis), those with m odd have them even (Neumann
// condition).
//
// References (see the driver): the closed form above for the closed
// waveguide, and, for the open waveguide, Figure 2 of the paper: the six
// modes of smallest attenuation, 54, 86, 259, 376, 377 and 968 dB/cm, three
// in each symmetry class.
//
// Starting point for other models. Waveguides of any cross-section and their
// leaky modes:
//  - integrated photonics (silicon-on-insulator strip, rib and slot waveguides,
//    silicon nitride): effective indices, losses and mode profiles vs the width
//    and the wavelength;
//  - waveguides for sensing: the fraction of the energy in the core and in the
//    cladding (printed by the model);
//  - plasmonic and hybrid plasmonic waveguides: complex permittivities, fine
//    meshes near the metal;
//  - anisotropic waveguides (lithium niobate): tensor permittivities (the
//    materials are already tensors).

Include "guided_modes_waveguide_2p5D_common.pro";

Group {
  // Physical regions:
  Core        = Region[ 1 ];
  Superstrate = Region[ 2 ];
  Spacer      = Region[ 3 ];
  Substrate   = Region[ 4 ];
  PmlX        = Region[ 5 ];
  PmlY        = Region[ 6 ];
  PmlXY       = Region[ 7 ];
  AxisY       = Region[ 10 ];
  BndOuter    = Region[ 11 ];
  PtGlobal    = Region[ 100 ];

  // Abstract regions:
  //  - "Vol_Wav": overall domain
  //  - "Vol_Phys_Wav": physical domain (without the PMLs)
  //  - "Vol_Pml_Wav": PMLs (open waveguide)
  //  - "Sur_Dir_Wav": boundaries with a homogeneous Dirichlet condition (the
  //    outer boundary, PEC walls of the closed waveguide or outer boundary of
  //    the PMLs, and the symmetry axis with a Dirichlet condition)
  Vol_Phys_Wav = Region[ {Core, Superstrate, Spacer, Substrate} ];
  Vol_Pml_Wav  = Region[ {PmlX, PmlY, PmlXY} ];
  Vol_Wav      = Region[ {Vol_Phys_Wav, Vol_Pml_Wav} ];
  Sur_Dir_Wav  = Region[ {BndOuter} ];
  If(symmetry == 1 && bc_axis == 0)
    Sur_Dir_Wav += Region[ {AxisY} ];
  EndIf
}

Function {
  I[] = Complex[0, 1];
  k0 = 2 * Pi / lambda0;
  EZ[] = Vector[0, 0, 1];

  // Materials, and Cartesian PMLs of photonics tutorial P05 in their 3D form
  // (see photonics tutorial P12): "epsr L" and "mur L", with "L =
  // diag(sy / sx, sx / sy, sx sy)" ("nu" is the inverse of "mur"). In the
  // PMLs, the permittivity is that of the adjacent layer, given by the
  // height y:
  epsr[ Core ]        = n_core^2 * TensorDiag[1, 1, 1];
  epsr[ Superstrate ] = n_super^2 * TensorDiag[1, 1, 1];
  epsr[ Spacer ]      = n_spacer^2 * TensorDiag[1, 1, 1];
  epsr[ Substrate ]   = n_subs^2 * TensorDiag[1, 1, 1];
  nu[ Vol_Phys_Wav ] = TensorDiag[1, 1, 1];
  epsr_bg[] = (Y[] > y_spacer) ? n_super^2 : ((Y[] > y_subs) ? n_spacer^2 : n_subs^2);
  s_pml[] = Complex[1, pml_sigma];
  sx[ Region[{PmlX, PmlXY}] ] = s_pml[];
  sx[ PmlY ]                  = 1;
  sy[ Region[{PmlY, PmlXY}] ] = s_pml[];
  sy[ PmlX ]                  = 1;
  L_pml[] = TensorDiag[sy[] / sx[], sx[] / sy[], sx[] * sy[]];
  epsr[ Vol_Pml_Wav ] = epsr_bg[] * L_pml[];
  nu[ Vol_Pml_Wav ]   = TensorDiag[sx[] / sy[], sy[] / sx[], 1 / (sx[] * sy[])];

  // Eigenvalue "beta" of the current mode (see photonics tutorial P02 for the
  // runtime variables "$EigenvalueReal" and "$EigenvalueImag"), effective
  // index, and attenuation in decibels per centimeter (1 cm = 1e7 nm):
  beta[] = Complex[$EigenvalueReal, $EigenvalueImag];
  neff[] = beta[] / k0;
  loss_dB_cm[] = 20 * Log10[Exp[1]] * $EigenvalueImag * 1e7;

  // Spectral target, "i beta_target" for the quadratic form and
  // "beta_target^2" for the linear form, and factor of "El" in "Ez", 1 and "i
  // beta" (see above):
  beta_target = k0 * neff_target_re;
  If(formulation == 0)
    target_re = 0;
    target_im = beta_target;
    Ez_El[] = 1;
  Else
    target_re = beta_target^2;
    target_im = 0;
    Ez_El[] = I[] * beta[];
  EndIf
}

Constraint {
  // Homogeneous Dirichlet condition on the tangential components of "Et" (the
  // coefficients of the edge functions) and on "El":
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
  // Transverse part: edge elements of photonics tutorial P11, of order 0 to 7,
  // one less than the nodal functions of the longitudinal part (see photonics
  // tutorial P15):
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
  // Longitudinal part: Form1P functions of photonics tutorial P15, of order 1
  // to 8:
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
  // The two forms of the eigenvalue problem (see above). For the tensors of
  // this model (diagonal), "{d Et}" (along z) and the terms in the plane xy do
  // not interact through "nu", and "epsr" does not couple "Et" and "El". With
  // the convention of "Eig" (see photonics tutorial P04), the terms in "i
  // beta" are written with "Order 1", and those in "beta^2" with the opposite
  // sign and "Order 2".
  { Name Maxwell_Eig_beta_quad; Type FemEquation;
    Quantity {
      { Name Et; Type Local; NameOfSpace Hcurl_Et_Wav; }
      { Name El; Type Local; NameOfSpace Hcurl_El_Wav; }
    }
    Equation {
      Integral { [ -nu[] * Dof{d Et} , {d Et} ];
        In Vol_Wav; }
      Integral { [ k0^2 * epsr[] * Dof{Et} , {Et} ];
        In Vol_Wav; }
      Integral { [ -nu[] * Dof{d El} , {d El} ];
        In Vol_Wav; }
      Integral { [ k0^2 * epsr[] * Dof{El} , {El} ];
        In Vol_Wav; }
      Integral { Eig[ nu[] * Dof{d El} , EZ[] /\ {Et} ]; Order 1;
        In Vol_Wav; }
      Integral { Eig[ -nu[] * (EZ[] /\ Dof{Et}) , {d El} ]; Order 1;
        In Vol_Wav; }
      Integral { Eig[ nu[] * (EZ[] /\ Dof{Et}) , EZ[] /\ {Et} ]; Order 2;
        In Vol_Wav; }
    }
  }
  { Name Maxwell_Eig_beta_lin; Type FemEquation;
    Quantity {
      { Name Et; Type Local; NameOfSpace Hcurl_Et_Wav; }
      { Name El; Type Local; NameOfSpace Hcurl_El_Wav; }
    }
    Equation {
      Integral { [ -nu[] * Dof{d Et} , {d Et} ];
        In Vol_Wav; }
      Integral { [ k0^2 * epsr[] * Dof{Et} , {Et} ];
        In Vol_Wav; }
      Integral { Eig[ nu[] * (EZ[] /\ Dof{Et}) , EZ[] /\ {Et} ]; Order 2;
        In Vol_Wav; }
      Integral { Eig[ nu[] * Dof{d El} , EZ[] /\ {Et} ]; Order 2;
        In Vol_Wav; }
      Integral { Eig[ nu[] * (EZ[] /\ Dof{Et}) , {d El} ]; Order 2;
        In Vol_Wav; }
      Integral { Eig[ nu[] * Dof{d El} , {d El} ]; Order 2;
        In Vol_Wav; }
      Integral { Eig[ -k0^2 * epsr[] * Dof{El} , {El} ]; Order 2;
        In Vol_Wav; }
    }
  }
}

Resolution {
  { Name Wav_Eig_beta;
    System {
      If(formulation == 0)
        { Name Sys_Wav_Eig_beta; NameOfFormulation Maxwell_Eig_beta_quad;
          Type Complex; }
      Else
        { Name Sys_Wav_Eig_beta; NameOfFormulation Maxwell_Eig_beta_lin;
          Type Complex; }
      EndIf
    }
    Operation {
      // Relative tolerance of the eigensolver (see photonics tutorial P02), of
      // the polynomial eigenvalue problem (PEP) of the quadratic form, of the
      // linear one (EPS) of the linear form:
      If(formulation == 0)
        SetGlobalSolverOptions[ Sprintf("-pep_tol %g", eig_tol) ];
      Else
        SetGlobalSolverOptions[ Sprintf("-eps_tol %g", eig_tol) ];
      EndIf
      GenerateSeparate[Sys_Wav_Eig_beta];
      EigenSolve[Sys_Wav_Eig_beta, Neig, target_re, target_im];
      // SaveSolutions[Sys_Wav_Eig_beta];
    }
  }
}

// Post-processing. The electric field of a mode is "Et + Ez z", with "Ez = El"
// (quadratic form) or "Ez = i beta El" (linear form). Two indicators help to
// sort the modes (see the driver):
//  - the fraction of the energy density "|E|^2" of the physical domain that
//    lies in the core, close to 0 for the PML modes;
//  - the fraction of the transverse field that is polarized along x,
//    "(|Ex|^2, 1) / (|Ex|^2 + |Ey|^2, 1)" in the physical domain, close to 1
//    for a quasi-TE mode and to 0 for a quasi-TM mode.
PostProcessing {
  { Name Wav_Eig;
    If(formulation == 0)
      NameOfFormulation Maxwell_Eig_beta_quad;
    Else
      NameOfFormulation Maxwell_Eig_beta_lin;
    EndIf
    Quantity {
      { Name E; Value { Term { [ {Et} + Ez_El[] * {El} ];
            In Vol_Wav; } } }
      { Name norm_E; Value { Term { [ Norm[{Et} + Ez_El[] * {El}] ];
            In Vol_Wav; } } }
      { Name E2; Value { Integral { [ SquNorm[{Et} + Ez_El[] * {El}] ];
            In Vol_Phys_Wav; } } }
      { Name Ex2; Value { Integral { [ SquNorm[CompX[{Et}]] ];
            In Vol_Phys_Wav; } } }
      { Name Ey2; Value { Integral { [ SquNorm[CompY[{Et}]] ];
            In Vol_Phys_Wav; } } }
      // Global values, evaluated at a point (see photonics tutorial P06):
      { Name neff; Value { Integral { [ neff[] ];
            In PtGlobal; } } }
      { Name loss_dB_cm; Value { Integral { [ loss_dB_cm[] ];
            In PtGlobal; } } }
    }
  }
}

PostOperation {
  { Name Modes_and_Eigenvalues; NameOfPostProcessing Wav_Eig;
    Operation {
      // Electric field of the modes and its norm (two steps per mode in the
      // views, real and imaginary parts), exported on elements of order
      // "post_order" (see photonics tutorial P02 for both):
      Print[ E, OnElementsOf Vol_Wav, Order post_order, File "E_modes.pos",
        EigenvalueLegend ];
      Print[ norm_E, OnElementsOf Vol_Wav, Order post_order,
        File "normE_modes.pos", EigenvalueLegend ];

      // Effective indices, attenuations and indicators, one line per mode in
      // the text files, and in the ONELAB GUI:
      Print[ neff[PtGlobal], OnGlobal, Format Table, File "neff.txt" ];
      Print[ loss_dB_cm[PtGlobal], OnGlobal, Format Table, File "loss_dB_cm.txt" ];
      Print[ E2[Core], OnGlobal, Format Table, File "E2_core.txt" ];
      Print[ E2[Vol_Phys_Wav], OnGlobal, Format Table, File "E2_phys.txt" ];
      Print[ Ex2[Vol_Phys_Wav], OnGlobal, Format Table, File "Ex2.txt" ];
      Print[ Ey2[Vol_Phys_Wav], OnGlobal, Format Table, File "Ey2.txt" ];
      For i In {0 : Neig - 1}
        Print[ neff[PtGlobal], OnGlobal, TimeStep i, Format Table, File "",
          SendToServer Sprintf("7Eigenmodes/Mode %02g/0Effective index, real part",
            i + 1){0}, Color "LightGreen" ];
        Print[ neff[PtGlobal], OnGlobal, TimeStep i, Format Table, File "",
          SendToServer Sprintf("7Eigenmodes/Mode %02g/1Effective index, imaginary part",
            i + 1){1}, Color "LightGreen" ];
        Print[ loss_dB_cm[PtGlobal], OnGlobal, TimeStep i, Format Table, File "",
          SendToServer Sprintf("7Eigenmodes/Mode %02g/2Attenuation [dB per cm]",
            i + 1){0}, Color "LightGreen" ];
      EndFor

      // Parameters of the run, for the driver (see photonics tutorial P02):
      Echo[ Sprintf("%.16g %.16g %.16g %.16g %.16g %.16g %.16g %.16g",
          guide_type, symmetry, bc_axis, lambda0, n_core, w_core, h_core,
          pml_sigma),
        Format Table, File "params.txt", TimeStep 0 ];
    }
  }
}

// Use SLEPc as eigensolver when the model is run from the ONELAB GUI (see
// photonics tutorial P02):
DefineConstant[
  C_ = {"-solve -pos -slepc", Name "GetDP/9ComputeCommand", Visible 1}
];
