// Photonics tutorial P25: quasi-normal modes (QNMs) of a grating made of a
// frequency-dispersive material (Drude model), in 2D. The permittivity of the
// rods depends on the frequency, which is the unknown of the eigenvalue
// problem: the problem is nonlinear in the eigenvalue. Five finite element
// formulations of this problem are implemented, and compared in the driver,
// as in the paper that this tutorial accompanies:
//
//   G. Demésy, A. Nicolet, B. Gralak, C. Geuzaine, C. Campos and J. E. Roman,
//   "Non-linear eigenvalue problems with GetDP and SLEPc: eigenmode
//   computations of frequency-dispersive photonic open structures", Computer
//   Physics Communications 257, 107509 (2020), arXiv:1802.02363.
//
// See photonics tutorials P02 and P04 for eigenvalue problems in GetDP (the
// "Eig" terms, polynomial eigenvalue problems, SLEPc), P04 and P08 for QNMs and
// PML modes, P06 for the Bloch conditions in 2D, P10 for gratings and their
// PMLs, P03 for the H parallel case, and P11 for the edge elements.
//
// Problem. The grating is periodic along x (period "a"), invariant along z,
// and made of square rods of side "b" (the paper: "b = 0.806 a") in a
// background of permittivity "eps_bg" (vacuum). The rods are made of a Drude
// material:
//
//   eps_1(omega) = eps_inf - omega_d^2 / (omega (omega + i gamma_d)),
//
// with real "eps_inf", "omega_d" (plasma frequency) and "gamma_d" (damping).
// The modes are computed in the H parallel case of photonics tutorial P03 ("H
// = Hz z", the electric field "E = Ex x + Ey y" in the plane), which is the
// one of surface plasmons, and the most representative of the 3D case. They
// are Bloch waves along x (see photonics tutorial P06), "E = E# exp(i alpha
// x)" with "E#" periodic and "alpha" in "[0, Pi / a]", half of the first
// Brillouin zone ("-alpha" gives the same eigenfrequencies, by symmetry); as
// in P06, the unit cell is computed, with a Bloch condition between its left
// and right boundaries. Above and below the grating, the domain is
// truncated by Cartesian PMLs (see photonics tutorial P10), here with a
// constant stretching "s = 1 + i pml_sigma" of the coordinate y: "eps = eps_bg
// L" and "mu = L" with "L = diag(s, 1 / s, s)". As in photonics tutorials P04
// and P08, the eigenfrequencies are complex (exp(-i omega t) convention), and
// the spectrum also contains PML modes, the discretized continuous spectrum,
// which depends on the PMLs (see the driver). The PMLs end with "n /\ E = 0"
// for the electric field (with a natural condition, "dn Hz = 0", for the
// magnetic field).
//
// Eigenvalue. The frequencies are normalized by "eta = 2 Pi c / a": the
// eigenvalue is the normalized frequency "Omega = omega a / (2 Pi c)" (the
// normalized frequency of photonics tutorial P06), and the parameters of the
// Drude model are given in the same units, "Omega_d = omega_d / eta" and
// "Gamma_d = gamma_d / eta" (the paper: "eps_inf = 1", "Omega_d = 1.1" and
// "Gamma_d = 0.05"); the results then do not depend on the period. With
// "l_n = a / (2 Pi)", "k0 = omega / c = Omega / l_n": multiplied by "l_n^2",
// the vector wave equation of photonics tutorial P11, "-curl(nu curl E) + k0^2
// eps E = 0", reads
//
//   - l_n^2 curl(nu curl E) + Omega^2 eps(Omega) E = 0,
//
// where all the coefficients are of order 1 (the polynomials below have
// degrees up to 4, which a scaling with "k0" in nm^-1 would make very badly
// conditioned). As in photonics tutorial P04, GetDP multiplies each "Eig" term
// of order "n" by "lambda^n", with "lambda = i Omega", the eigenvalue of SLEPc,
// and gives back "Omega = lambda / i" (in "$EigenvalueReal" and
// "$EigenvalueImag"). With "lambda", the Drude permittivity is a rational
// function with real coefficients (a real response in the time domain):
//
//   eps_1 = N(lambda) / D(lambda),
//   N(lambda) = - eps_inf lambda^2 + eps_inf Gamma_d lambda - Omega_d^2,
//   D(lambda) = - lambda^2 + Gamma_d lambda = lambda (Gamma_d - lambda).
//
// The four formulations of the electric field below are transformations of the
// same discrete problem (eliminating the auxiliary field of Aux-E, or imposing
// the continuity of Lag-E, gives back the matrices of NEP-E): they give the
// same eigenvalues, up to the tolerance of the eigensolver, although SLEPc
// solves very different systems. The formulation of the magnetic field is
// another discretization, whose eigenvalues converge to the same limits (see
// the driver). With "Omega_1" the rod, "Omega_0" the non-dispersive domains
// (the background and the PMLs, of permittivity "eps_0", which is "eps_bg L"
// in the PMLs) and "Gamma_1" the boundary of the rod, they are:
//
// NEP-E: rational eigenvalue problem for "E" (edge elements). The weak form of
// the wave equation is the sum of three terms, each the product of a matrix
// and of a function of "lambda":
//
//   - l_n^2 (nu curl E, curl E')_Omega + Omega^2 (eps_0 E, E')_Omega_0
//     + Omega^2 eps_1(Omega) (E, E')_Omega_1 = 0,
//
// with "Omega^2 = -lambda^2" and "Omega^2 eps_1 = lambda N / (lambda -
// Gamma_d)". The terms are marked "Rational 1", "Rational 2" and "Rational 3"
// in the Formulation, and the numerators and denominators of their functions
// are given to "EigenSolve" (see the Resolution), which calls the nonlinear
// eigensolver of SLEPc (NEP, with the NLEIGS method, which builds an exact
// rational interpolation of a rational problem). This is the simplest
// formulation to write; with several dispersive materials, there is one term
// per material.
//
// PEP-E: polynomial eigenvalue problem for "E". Multiplying NEP-E by "D /
// lambda = Gamma_d - lambda" (the pole "Omega = 0" of the Drude model gives a
// factor "lambda") makes all the terms polynomial in "lambda":
//
//   - l_n^2 (Gamma_d - lambda) (nu curl E, curl E')_Omega
//     + (lambda^3 - Gamma_d lambda^2) (eps_0 E, E')_Omega_0
//     + (eps_inf lambda^3 - eps_inf Gamma_d lambda^2 + Omega_d^2 lambda)
//       (E, E')_Omega_1 = 0,
//
// a cubic eigenvalue problem, solved by the polynomial eigensolver of SLEPc
// (PEP, with the TOAR method, which does not form the linearized problem of
// size 3 times that of the system). With several dispersive materials, the
// degree is the sum of the degrees of their denominators, plus 2.
//
// Aux-E: auxiliary field. The Drude polarization is described by an additional
// unknown in the rod, "A = - Sqrt[2] J / (eps0 omega_d)", with "J = dP / dt"
// the current density of the free electrons, which satisfies "dJ / dt +
// gamma_d J = eps0 omega_d^2 E" (the Drude model in the time domain), i.e.
// "(Gamma_d - lambda) A + Sqrt[2] Omega_d E = 0". The polarization adds "-
// lambda (Omega_d / Sqrt[2]) A" to the wave equation, which is then quadratic
// (with "eps_inf" as permittivity of the rod, the dispersion-free part of
// eps_1):
//
//   - l_n^2 (nu curl E, curl E')_Omega - lambda^2 (eps_0 E, E')_Omega
//     - lambda (Omega_d / Sqrt[2]) (A, E')_Omega_1 = 0,
//   Gamma_d (A, A')_Omega_1 - lambda (A, A')_Omega_1
//     + Sqrt[2] Omega_d (E, A')_Omega_1 = 0,
//
// a physical linearization (as in Y. Brûlé, B. Gralak and G. Demésy, J. Opt.
// Soc. Am. B 33, 691 (2016), and A. Raman and S. Fan, Phys. Rev. Lett. 104,
// 087401 (2010)), close to the treatment of dispersive media in the time
// domain methods (FDTD): the system is larger (edge elements of the auxiliary
// field in the rod), but remains quadratic with more poles or dispersive
// materials (one auxiliary field per pole).
//
// Lag-E: Lagrange multiplier. Each subdomain is multiplied by the denominator
// of its own permittivity only: the rod by "Gamma_d - lambda", the
// non-dispersive domains by 1. The field is then split into "E_1" in the rod
// and "E_2" outside, and the tangential trace of "l_n^2 nu curl E" on the
// boundary of the rod, "mu = l_n^2 n /\ nu curl E_1" (with "n" the outward
// normal of the rod), which the integrations by parts of the two subdomains
// give with opposite signs, becomes a third unknown on "Gamma_1", a Lagrange
// multiplier; the continuity of the tangential components of the field is
// imposed weakly:
//
//   - l_n^2 (Gamma_d - lambda) (nu curl E_1, curl E_1')_Omega_1
//     + (eps_inf lambda^3 - eps_inf Gamma_d lambda^2 + Omega_d^2 lambda)
//       (E_1, E_1')_Omega_1 - (Gamma_d - lambda) (mu, E_1')_Gamma_1 = 0,
//   - l_n^2 (nu curl E_2, curl E_2')_Omega_0
//     - lambda^2 (eps_0 E_2, E_2')_Omega_0 + (mu, E_2')_Gamma_1 = 0,
//   (E_1 - E_2, mu')_Gamma_1 = 0.
//
// The degree is again 3, but with several dispersive materials it is the
// highest of their degrees (instead of their sum, as in PEP-E), at the cost of
// the unknowns on the boundaries.
//
// PEP-h: polynomial eigenvalue problem for "h = Hz" (nodal elements), the
// scalar equation of photonics tutorial P03 for H parallel, "div(xi grad h) +
// k0^2 mu_zz h = 0", where "xi" is the transpose of the permittivity in the
// plane divided by its determinant: "1 / eps_1" in the rod, "1 / eps_bg" in
// the background, and "diag(s, 1 / s) / eps_bg" in the PMLs, with "mu_zz = s".
// The permittivity of the rod is now in the denominator: multiplying by "N",
//
//   - l_n^2 D (grad h, grad h')_Omega_1 - l_n^2 N (xi grad h, grad h')_Omega_0
//     + Omega^2 N (mu_zz h, h')_Omega = 0,
//
// a quartic eigenvalue problem ("Omega^2 N = - lambda^2 N"). The nodal
// elements are one order higher than the edge elements of the electric field
// (the in-plane electric field is the curl of "Hz z").
//
// Particular frequencies. The spectrum of the grating has three kinds of
// singular points (see the paper):
//  - Where "eps_1" is negative, the rods support surface plasmons, which
//    accumulate where "eps_1 = -1". At the corners of the rods (angle "Pi /
//    2"), the problem is ill-posed when "eps_1" lies in the critical interval
//    [-3, -1/3]: the corner modes, which oscillate faster and faster near
//    the corners, are not of finite energy, and cannot be represented by the
//    finite elements. The electric (edge) and magnetic (nodal) formulations
//    fail in different ways near these frequencies. Moreover, across an
//    interface where the permittivity changes sign, the discretization of the
//    plasmons is unstable unless the mesh is symmetric with respect to the
//    interface (see the .geo file).
//  - Where "eps_1 = 0", the divergence condition "div(eps E) = 0" no longer
//    constrains "E" in the rod: many spurious eigenvalues accumulate there
//    ("Omega" close to "Omega_d / Sqrt[eps_inf]").
//  - At the poles of "eps_1" ("Omega = 0" and "Omega = -i Gamma_d"), the
//    eigenvalues accumulate as well.
// The eigenvalues are therefore searched for in a region of interest of the
// complex plane that excludes the poles (see
// "qnm_dispersive_grating_2D_common.pro").
//
// Reference. The paper studies the convergence of the fundamental mode for
// "alpha = 3 Pi / (4 a)", whose normalized eigenfrequency is about 0.2598 -
// 0.0077 i (the default target), and the dispersion relation of the grating
// (the eigenfrequencies as functions of "alpha"): both are reproduced by the
// driver.
//
// Starting point for other models. Any QNM problem with dispersive materials:
//  - realistic permittivities (several Drude and Lorentz poles, fitted on
//    tabulated data), and several dispersive materials: more terms in NEP-E,
//    more auxiliary fields in Aux-E;
//  - plasmonic and metamaterial gratings and metasurfaces (bands, quality
//    factors of the resonances), photonic crystals made of dispersive
//    materials;
//  - isolated resonators (nanoantennas) with the PMLs of photonics tutorial
//    P08, and the 3D case with the edge elements of photonics tutorial P11.

Include "qnm_dispersive_grating_2D_common.pro";

Group {
  // Physical regions:
  Rod        = Region[ 1 ];
  Background = Region[ 2 ];
  PmlAbove   = Region[ 3 ];
  PmlBelow   = Region[ 4 ];
  BndLeft    = Region[ 10 ];
  BndRight   = Region[ 11 ];
  BndTop     = Region[ 12 ];
  BndBottom  = Region[ 13 ];
  BndRod     = Region[ 20 ];
  PtGlobal   = Region[ 100 ];

  // Abstract regions:
  //  - "Vol_Wav", "Vol_Phys_Wav", "Vol_Pml_Wav": as in photonics tutorial P10
  //  - "Vol_Disp_Wav": dispersive domain ("Omega_1", the rod)
  //  - "Vol_NonDisp_Wav": non-dispersive domains ("Omega_0", background and
  //    PMLs)
  //  - "Sur_Bloch_Left_Wav", "Sur_Bloch_Right_Wav": boundaries linked by the
  //    Bloch condition, as in photonics tutorial P06
  //  - "Sur_Dir_Wav": ends of the PMLs, with "n /\ E = 0"
  //  - "Sur_Disp_Wav": boundary of the rod ("Gamma_1", Lag-E)
  Vol_Phys_Wav        = Region[ {Rod, Background} ];
  Vol_Pml_Wav         = Region[ {PmlAbove, PmlBelow} ];
  Vol_Wav             = Region[ {Vol_Phys_Wav, Vol_Pml_Wav} ];
  Vol_Disp_Wav        = Region[ {Rod} ];
  Vol_NonDisp_Wav     = Region[ {Background, Vol_Pml_Wav} ];
  Sur_Bloch_Left_Wav  = Region[ {BndLeft} ];
  Sur_Bloch_Right_Wav = Region[ {BndRight} ];
  Sur_Dir_Wav         = Region[ {BndTop, BndBottom} ];
  Sur_Disp_Wav        = Region[ {BndRod} ];
}

Function {
  I[] = Complex[0, 1];

  // Length normalizing the frequencies ("k0 = Omega / l_n", see above), and
  // parameters of the Drude model in normalized frequencies:
  l_n = period / (2 * Pi);
  Omega_d = freq_norm_d;
  Gamma_d = freq_norm_gamma;

  // PMLs: stretching "s" of the coordinate y, and tensor "L = diag(s, 1 / s,
  // s)" (see photonics tutorials P10 and P15):
  s_pml[] = Complex[1, pml_sigma];
  L_pml[] = TensorDiag[s_pml[], 1 / s_pml[], s_pml[]];

  // Permittivity "eps_0" of the non-dispersive domains, and "eps_inf" in the
  // rod (the dispersion-free part of eps_1, only used by Aux-E):
  epsr_0[ Background ] = epsr_bg * TensorDiag[1, 1, 1];
  epsr_0[ Vol_Pml_Wav ] = epsr_bg * L_pml[];
  epsr_0[ Rod ] = eps_inf * TensorDiag[1, 1, 1];
  // Inverse of the permeability:
  nu[ Vol_Phys_Wav ] = TensorDiag[1, 1, 1];
  nu[ Vol_Pml_Wav ] = TensorDiag[1 / s_pml[], s_pml[], 1 / s_pml[]];
  // PEP-h: "xi" in the non-dispersive domains (in the plane, see above) and
  // "mu_zz":
  xi_0[ Background ] = TensorDiag[1, 1, 1] / epsr_bg;
  xi_0[ Vol_Pml_Wav ] = TensorDiag[s_pml[], 1 / s_pml[], 1] / epsr_bg;
  mu_zz[ Vol_Phys_Wav ] = 1;
  mu_zz[ Vol_Pml_Wav ] = s_pml[];

  // Phase shift of the Bloch wave over one period:
  bloch_phase[] = Exp[I[] * alpha * period];

  // Normalized eigenfrequency "Omega", given back by GetDP:
  freq_norm[] = Complex[$EigenvalueReal, $EigenvalueImag];

  // Target of the eigensolver, "lambda = i Omega" (see the Resolution):
  target_re = -freq_norm_target_im;
  target_im = freq_norm_target_re;

  // NEP-E: numerators and denominators of the three rational functions of
  // "lambda", as lists of real coefficients by decreasing powers of "lambda":
  // 1, "Omega^2 = -lambda^2" and "Omega^2 eps_1 = lambda N / (lambda -
  // Gamma_d)" (see above).
  nep_num_1() = {1};
  nep_den_1() = {1};
  nep_num_2() = {-1, 0, 0};
  nep_den_2() = {1};
  nep_num_3() = {-eps_inf, eps_inf * Gamma_d, -Omega_d^2, 0};
  nep_den_3() = {1, -Gamma_d};
}

Constraint {
  // Bloch condition (see photonics tutorial P06):
  { Name Bloch;
    Case {
      { Region Sur_Bloch_Right_Wav; Type LinkCplx; RegionRef Sur_Bloch_Left_Wav;
        Coefficient bloch_phase[]; Function Vector[X[] - period, Y[], Z[]]; }
    }
  }
  // Ends of the PMLs, "n /\ E = 0" (electric formulations):
  { Name Dirichlet; Type Assign;
    Case {
      { Region Sur_Dir_Wav; Value 0; }
    }
  }
}

// Supports of the function spaces: the whole domain for "E" and "h"; the rod
// for the auxiliary field of Aux-E; the rod and the non-dispersive domains,
// each with the boundary of the rod (on which they are evaluated), and this
// boundary alone for the Lagrange multiplier, for Lag-E:
Group {
  Dom_Hcurl_E_Wav  = Region[ {Vol_Wav} ];
  Dom_H1_u_Wav     = Region[ {Vol_Wav} ];
  Dom_Hcurl_A_Wav  = Region[ {Vol_Disp_Wav} ];
  Dom_Hcurl_E1_Wav = Region[ {Vol_Disp_Wav, Sur_Disp_Wav} ];
  Dom_Hcurl_E2_Wav = Region[ {Vol_NonDisp_Wav, Sur_Disp_Wav} ];
  Dom_Hcurl_mu_Wav = Region[ {Sur_Disp_Wav} ];
}

FunctionSpace {
  // Hierarchical edge elements of photonics tutorial P11, of order 1 ("FE_order
  // = 1") or 2: the electric field "E" (Bloch condition, and "n /\ E = 0" at
  // the ends of the PMLs; the facet functions, attached to the triangles, need
  // neither), and the field "E_2" of Lag-E outside the rod:
  { Name Hcurl_Bloch_E_Wav; Type Form1;
    BasisFunction {
      { Name se; NameOfCoef ue; Function BF_HcurlLegendre; Order FE_order;
        Support Dom_Hcurl_E_Wav; Entity Auto; }
    }
    Constraint {
      { NameOfCoef ue; EntityType Auto; NameOfConstraint Bloch; }
      { NameOfCoef ue; EntityType Auto; NameOfConstraint Dirichlet; }
    }
  }
  { Name Hcurl_Bloch_E2_Wav; Type Form1;
    BasisFunction {
      { Name se; NameOfCoef ue; Function BF_HcurlLegendre; Order FE_order;
        Support Dom_Hcurl_E2_Wav; Entity Auto; }
    }
    Constraint {
      { NameOfCoef ue; EntityType Auto; NameOfConstraint Bloch; }
      { NameOfCoef ue; EntityType Auto; NameOfConstraint Dirichlet; }
    }
  }
  // The same edge elements in the rod, without constraint: the auxiliary
  // field "A" of Aux-E, and the field "E_1" of Lag-E:
  { Name Hcurl_A_Wav; Type Form1;
    BasisFunction {
      { Name se; NameOfCoef ue; Function BF_HcurlLegendre; Order FE_order;
        Support Dom_Hcurl_A_Wav; Entity Auto; }
    }
  }
  { Name Hcurl_E1_Wav; Type Form1;
    BasisFunction {
      { Name se; NameOfCoef ue; Function BF_HcurlLegendre; Order FE_order;
        Support Dom_Hcurl_E1_Wav; Entity Auto; }
    }
  }
  // Lagrange multiplier of Lag-E, on the lines of the boundary of the rod: the
  // tangential traces of the edge elements (their facet functions have no
  // tangential trace):
  { Name Hcurl_mu_Wav; Type Form1;
    BasisFunction {
      { Name se; NameOfCoef ue; Function BF_HcurlLegendre; Order FE_order;
        Support Dom_Hcurl_mu_Wav; Entity Auto; }
    }
  }
  // Hierarchical nodal elements of order 2 ("FE_order = 1") or 3, as in
  // photonics tutorial P06, for "h" (Bloch condition on the nodes and edges of
  // the linked boundaries; the face function of order 3 needs none):
  { Name H1_Bloch_u_Wav; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_H1Legendre; Order FE_order + 1;
        Support Dom_H1_u_Wav; Entity Auto; }
    }
    Constraint {
      { NameOfCoef un; EntityType Auto; NameOfConstraint Bloch; }
    }
  }
}

Formulation {
  // The five formulations (see above), with the conventions of photonics
  // tutorials P02 and P04: a term without "Eig" is of order 0, and the term
  // "Eig[...]; Order n" is multiplied by "lambda^n".

  // Aux-E (quadratic):
  { Name Maxwell_Eig_omega_aux; Type FemEquation;
    Quantity {
      { Name E; Type Local; NameOfSpace Hcurl_Bloch_E_Wav; }
      { Name A; Type Local; NameOfSpace Hcurl_A_Wav; }
    }
    Equation {
      Integral { [ -l_n^2 * nu[] * Dof{d E} , {d E} ];
        In Vol_Wav; }
      Integral { Eig[ -epsr_0[] * Dof{E} , {E} ]; Order 2;
        In Vol_Wav; }
      Integral { Eig[ -Omega_d / Sqrt[2] * Dof{A} , {E} ]; Order 1;
        In Vol_Disp_Wav; }
      Integral { [ Gamma_d * Dof{A} , {A} ];
        In Vol_Disp_Wav; }
      Integral { Eig[ -Dof{A} , {A} ]; Order 1;
        In Vol_Disp_Wav; }
      Integral { [ Sqrt[2] * Omega_d * Dof{E} , {A} ];
        In Vol_Disp_Wav; }
    }
  }

  // PEP-E (cubic):
  { Name Maxwell_Eig_omega_pep; Type FemEquation;
    Quantity {
      { Name E; Type Local; NameOfSpace Hcurl_Bloch_E_Wav; }
    }
    Equation {
      Integral { [ -l_n^2 * Gamma_d * nu[] * Dof{d E} , {d E} ];
        In Vol_Wav; }
      Integral { Eig[ l_n^2 * nu[] * Dof{d E} , {d E} ]; Order 1;
        In Vol_Wav; }
      Integral { Eig[ -Gamma_d * epsr_0[] * Dof{E} , {E} ]; Order 2;
        In Vol_NonDisp_Wav; }
      Integral { Eig[ epsr_0[] * Dof{E} , {E} ]; Order 3;
        In Vol_NonDisp_Wav; }
      Integral { Eig[ Omega_d^2 * Dof{E} , {E} ]; Order 1;
        In Vol_Disp_Wav; }
      Integral { Eig[ -eps_inf * Gamma_d * Dof{E} , {E} ]; Order 2;
        In Vol_Disp_Wav; }
      Integral { Eig[ eps_inf * Dof{E} , {E} ]; Order 3;
        In Vol_Disp_Wav; }
    }
  }

  // NEP-E (rational, the functions of the terms are given in the
  // Resolution):
  { Name Maxwell_Eig_omega_nep; Type FemEquation;
    Quantity {
      { Name E; Type Local; NameOfSpace Hcurl_Bloch_E_Wav; }
    }
    Equation {
      Integral { Eig[ -l_n^2 * nu[] * Dof{d E} , {d E} ]; Rational 1;
        In Vol_Wav; }
      Integral { Eig[ epsr_0[] * Dof{E} , {E} ]; Rational 2;
        In Vol_NonDisp_Wav; }
      Integral { Eig[ Dof{E} , {E} ]; Rational 3;
        In Vol_Disp_Wav; }
    }
  }

  // Lag-E (cubic):
  { Name Maxwell_Eig_omega_lag; Type FemEquation;
    Quantity {
      { Name E1; Type Local; NameOfSpace Hcurl_E1_Wav; }
      { Name E2; Type Local; NameOfSpace Hcurl_Bloch_E2_Wav; }
      { Name mu; Type Local; NameOfSpace Hcurl_mu_Wav; }
    }
    Equation {
      // Rod, multiplied by "Gamma_d - lambda":
      Integral { [ -l_n^2 * Gamma_d * nu[] * Dof{d E1} , {d E1} ];
        In Vol_Disp_Wav; }
      Integral { Eig[ l_n^2 * nu[] * Dof{d E1} , {d E1} ]; Order 1;
        In Vol_Disp_Wav; }
      Integral { Eig[ Omega_d^2 * Dof{E1} , {E1} ]; Order 1;
        In Vol_Disp_Wav; }
      Integral { Eig[ -eps_inf * Gamma_d * Dof{E1} , {E1} ]; Order 2;
        In Vol_Disp_Wav; }
      Integral { Eig[ eps_inf * Dof{E1} , {E1} ]; Order 3;
        In Vol_Disp_Wav; }
      Integral { [ -Gamma_d * Dof{mu} , {E1} ];
        In Sur_Disp_Wav; }
      Integral { Eig[ Dof{mu} , {E1} ]; Order 1;
        In Sur_Disp_Wav; }
      // Non-dispersive domains:
      Integral { [ -l_n^2 * nu[] * Dof{d E2} , {d E2} ];
        In Vol_NonDisp_Wav; }
      Integral { Eig[ -epsr_0[] * Dof{E2} , {E2} ]; Order 2;
        In Vol_NonDisp_Wav; }
      Integral { [ Dof{mu} , {E2} ];
        In Sur_Disp_Wav; }
      // Continuity of the tangential components on the boundary of the rod:
      Integral { [ Dof{E1} , {mu} ];
        In Sur_Disp_Wav; }
      Integral { [ -Dof{E2} , {mu} ];
        In Sur_Disp_Wav; }
    }
  }

  // PEP-h (quartic):
  { Name Helmholtz_Eig_omega_pep; Type FemEquation;
    Quantity {
      { Name h; Type Local; NameOfSpace H1_Bloch_u_Wav; }
    }
    Equation {
      // Rod: "- l_n^2 D = l_n^2 lambda^2 - l_n^2 Gamma_d lambda":
      Integral { Eig[ -l_n^2 * Gamma_d * Dof{d h} , {d h} ]; Order 1;
        In Vol_Disp_Wav; }
      Integral { Eig[ l_n^2 * Dof{d h} , {d h} ]; Order 2;
        In Vol_Disp_Wav; }
      // Non-dispersive domains: "- l_n^2 N = l_n^2 (eps_inf lambda^2 -
      // eps_inf Gamma_d lambda + Omega_d^2)":
      Integral { [ l_n^2 * Omega_d^2 * xi_0[] * Dof{d h} , {d h} ];
        In Vol_NonDisp_Wav; }
      Integral { Eig[ -l_n^2 * eps_inf * Gamma_d * xi_0[] * Dof{d h} , {d h} ];
        Order 1; In Vol_NonDisp_Wav; }
      Integral { Eig[ l_n^2 * eps_inf * xi_0[] * Dof{d h} , {d h} ]; Order 2;
        In Vol_NonDisp_Wav; }
      // Whole domain: "Omega^2 N = eps_inf lambda^4 - eps_inf Gamma_d lambda^3
      // + Omega_d^2 lambda^2":
      Integral { Eig[ Omega_d^2 * mu_zz[] * Dof{h} , {h} ]; Order 2;
        In Vol_Wav; }
      Integral { Eig[ -eps_inf * Gamma_d * mu_zz[] * Dof{h} , {h} ]; Order 3;
        In Vol_Wav; }
      Integral { Eig[ eps_inf * mu_zz[] * Dof{h} , {h} ]; Order 4;
        In Vol_Wav; }
    }
  }
}

Resolution {
  { Name Wav_Eig;
    // One system, with the formulation chosen in the menu:
    System {
      If(formulation == 0)
        { Name Sys_Wav_Eig; NameOfFormulation Maxwell_Eig_omega_aux;
          Type Complex; }
      ElseIf(formulation == 1)
        { Name Sys_Wav_Eig; NameOfFormulation Maxwell_Eig_omega_pep;
          Type Complex; }
      ElseIf(formulation == 2)
        { Name Sys_Wav_Eig; NameOfFormulation Maxwell_Eig_omega_nep;
          Type Complex; }
      ElseIf(formulation == 3)
        { Name Sys_Wav_Eig; NameOfFormulation Maxwell_Eig_omega_lag;
          Type Complex; }
      Else
        { Name Sys_Wav_Eig; NameOfFormulation Helmholtz_Eig_omega_pep;
          Type Complex; }
      EndIf
    }
    Operation {
      // Options of SLEPc, set before the eigensolver reads them: the
      // region of interest, a rectangle of the complex plane of "lambda = i
      // Omega" (real part "-Im[Omega]", imaginary part "Re[Omega]"), and the
      // relative tolerance, of the nonlinear eigensolver (NEP) for NEP-E, of
      // the polynomial one (PEP) for the other formulations (see below):
      SetGlobalSolverOptions[ Sprintf(StrCat["-rg_interval_endpoints ",
          "%.10g,%.10g,%.10g,%.10g"], -freq_norm_max_im, -freq_norm_min_im,
          freq_norm_min_re, freq_norm_max_re) ];
      If(formulation == 2)
        SetGlobalSolverOptions[ Sprintf("-nep_tol %g", eig_tol) ];
      Else
        SetGlobalSolverOptions[ Sprintf("-pep_tol %g", eig_tol) ];
      EndIf
      // The matrices of the terms of each order (or of each rational function)
      // are assembled separately (see photonics tutorial P02):
      GenerateSeparate[Sys_Wav_Eig];
      // Eigensolvers. "EigenSolve" calls SLEPc (option "-slepc", see
      // photonics tutorial P02), and chooses its module from the matrices
      // assembled by "GenerateSeparate", one per order of the "Eig" terms (up
      // to 5) or one per "Rational" term:
      //  - terms of orders 0 and 2 only: a linear eigenvalue problem in
      //    "lambda^2" (photonics tutorials P02 and P06), solved by the module
      //    EPS with the Krylov-Schur method;
      //  - terms of order 1, or of orders higher than 2 (Aux-E, PEP-E, Lag-E
      //    and PEP-h): a polynomial eigenvalue problem in "lambda", solved by
      //    the module PEP with the TOAR method, a Krylov method applied to the
      //    linearization of the problem (a linear problem of size "d n", for
      //    the degree "d" and "n" unknowns), whose basis is stored compactly,
      //    with vectors of size "n" only; GetDP also scales "lambda", which
      //    balances the norms of the matrices of the polynomial;
      //  - "Rational" terms (NEP-E): a nonlinear eigenvalue problem, solved by
      //    the module NEP with the NLEIGS method, which interpolates the
      //    problem by a rational function (exactly, for a rational problem),
      //    and solves its linearization with a compact Krylov method, as TOAR.
      // In all cases, the eigenvalues closest to the target are found by a
      // shift-and-invert transformation: the problem at the target is
      // factorized once (LU decomposition, with MUMPS for EPS and PEP, and
      // with the LU of PETSc for NLEIGS), and the Krylov method then converges
      // first to the eigenvalues nearest to the target. Only those inside the
      // region of interest are accepted. GetDP sets these choices and a
      // relative tolerance of 1e-6 (with at most 100 iterations for EPS and
      // PEP), then reads the options of SLEPc, given on the command line or
      // with "SetGlobalSolverOptions" (as above), which can change them (the
      // options "-pep_*" go to the module PEP, "-nep_*" to the module NEP),
      // e.g.: "-pep_view" or "-nep_view" (print the settings in use),
      // "-pep_max_it 500", "-pep_type linear" (explicit linearization, solved
      // by EPS), or "-nep_nleigs_pc_factor_mat_solver_type mumps" (MUMPS in
      // NLEIGS). The eigensolver stops when "Neig" eigenpairs of the region of
      // interest have converged: if the region contains fewer eigenvalues, it
      // never does, and GetDP stops with an error ("SLEPc diverged after ...
      // iterations"), without the eigenvalues found so far.
      //
      // "Neig" eigenvalues closest to the target "lambda = i Omega_target";
      // for NEP-E, the numerators and denominators of the rational functions
      // follow a filter on the eigenvalues (here none: all are kept):
      If(formulation == 2)
        EigenSolve[Sys_Wav_Eig, Neig, target_re, target_im, 1,
          {nep_num_1(), nep_num_2(), nep_num_3()},
          {nep_den_1(), nep_den_2(), nep_den_3()} ];
      Else
        EigenSolve[Sys_Wav_Eig, Neig, target_re, target_im];
      EndIf
    }
  }
}

PostProcessing {
  { Name Wav_Eig;
    If(formulation == 0)
      NameOfFormulation Maxwell_Eig_omega_aux;
    ElseIf(formulation == 1)
      NameOfFormulation Maxwell_Eig_omega_pep;
    ElseIf(formulation == 2)
      NameOfFormulation Maxwell_Eig_omega_nep;
    ElseIf(formulation == 3)
      NameOfFormulation Maxwell_Eig_omega_lag;
    Else
      NameOfFormulation Helmholtz_Eig_omega_pep;
    EndIf
    Quantity {
      // Eigenmode: "E" (electric formulations, "E_1" and "E_2" for Lag-E) or
      // "Hz" (PEP-h), and the integrals of its norm in the physical domain and
      // in the PMLs, which tell the QNMs from the PML modes (see the driver):
      If(formulation <= 2)
        { Name E; Value { Term { [ {E} ]; In Vol_Wav; } } }
        { Name norm_phys; Value { Integral { [ Norm[{E}] ];
              In Vol_Phys_Wav; } } }
        { Name norm_pml; Value { Integral { [ Norm[{E}] ];
              In Vol_Pml_Wav; } } }
      ElseIf(formulation == 3)
        { Name E; Value {
            Term { [ {E1} ]; In Vol_Disp_Wav; }
            Term { [ {E2} ]; In Vol_NonDisp_Wav; } } }
        { Name norm_phys; Value {
            Integral { [ Norm[{E1}] ];
              In Vol_Disp_Wav; }
            Integral { [ Norm[{E2}] ];
              In Background; } } }
        { Name norm_pml; Value { Integral { [ Norm[{E2}] ];
              In Vol_Pml_Wav; } } }
      Else
        { Name Hz; Value { Term { [ {h} ]; In Vol_Wav; } } }
        { Name norm_phys; Value { Integral { [ Norm[{h}] ];
              In Vol_Phys_Wav; } } }
        { Name norm_pml; Value { Integral { [ Norm[{h}] ];
              In Vol_Pml_Wav; } } }
      EndIf
      // Global value, evaluated at a point (see photonics tutorial P02):
      { Name freq_norm; Value { Integral { [ freq_norm[] ];
            In PtGlobal; } } }
    }
  }
}

PostOperation {
  { Name Modes_and_Eigenvalues; NameOfPostProcessing Wav_Eig;
    Operation {
      // Eigenmodes (two steps per eigenmode in the view, real and imaginary
      // parts, see photonics tutorial P02), with the normalized eigenfrequency
      // as legend, exported at the order "post_order" (see photonics tutorial
      // P02, and P04 for the view with a legend):
      If(FLAG_PRINT_MODES)
        If(formulation <= 3)
          Print[ E, OnElementsOf Vol_Wav, Order post_order, File "modes.pos",
            EigenvalueLegend ];
        Else
          Print[ Hz, OnElementsOf Vol_Wav, Order post_order, File "modes.pos",
            EigenvalueLegend ];
        EndIf
      EndIf

      // Normalized eigenfrequencies and integrals of the norm of the
      // eigenmodes, in text files, and the eigenfrequencies in the ONELAB GUI
      // (one entry per eigenmode, see photonics tutorial P06):
      Print[ freq_norm[PtGlobal], OnGlobal, Format Table,
        File "freq_norm.txt" ];
      Print[ norm_phys[Vol_Phys_Wav], OnGlobal, Format Table,
        File "norm_phys.txt" ];
      Print[ norm_pml[Vol_Pml_Wav], OnGlobal, Format Table,
        File "norm_pml.txt" ];
      For i In {0 : Neig - 1}
        Print[ freq_norm[PtGlobal], OnGlobal, TimeStep i, Format Table, File "",
          SendToServer Sprintf("7Eigenmodes/Mode %02g/0Normalized frequency",
            i + 1){0}, Color "LightGreen" ];
      EndFor
    }
  }
}

// Use SLEPc as eigensolver when the model is run from the ONELAB GUI (see
// photonics tutorial P02):
DefineConstant[
  C_ = {"-solve -pos -slepc", Name "GetDP/9ComputeCommand",
    Visible 1}
];
