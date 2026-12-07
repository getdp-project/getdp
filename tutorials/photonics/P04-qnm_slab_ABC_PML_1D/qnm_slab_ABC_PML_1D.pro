// Photonics tutorial P04: quasi-normal modes (QNMs) of a 1D slab, computed with
// two truncations of the open domain: perfectly matched layers (PMLs), and the
// exact 1D Robin condition of photonics tutorial P01.
//
// QNMs are the solutions of the Helmholtz equation of photonics tutorial P01,
//
//   dx dx u + (omega / c)^2 epsr u = 0,
//
// without any source, that are outgoing on both sides of the slab. Unlike the
// eigenmodes of the closed (periodic) problem of photonics tutorial P02, they
// leak energy to infinity: their eigenfrequencies are complex, with a negative
// imaginary part (exp(-i omega t) time convention), and the field decays in
// time as "exp(-|Im(omega)| t)". The quality factor "Q = Re(omega) / (2
// |Im(omega)|)" measures this decay in number of periods. Since outgoing waves
// that decay in time must have been larger in the past, QNMs grow exponentially
// with the distance to the slab. As in P02, we compute "k0 = omega / c" as the
// eigenvalue.
//
// Reference solution. The QNMs of a slab of thickness L and index n_s, in a
// background of index n_b, are known in closed form (the round trip in the
// slab, with two reflections of coefficient "r = (n_s - n_b) / (n_s + n_b)",
// reproduces the field):
//
//   r^2 exp(2 i k0 n_s L) = 1,  i.e.  k0 n_s L = m Pi + i ln(r),  m integer,
//
// with "ln" the complex logarithm when "r" is negative ("n_s < n_b") or complex
// (lossy slab).
//
// Truncation of the domain. The QNMs radiate to infinity, but the finite
// element domain is bounded. Two truncations are compared:
//
//  - The exact 1D Robin condition "dx u = +/- i k_bg u" on the boundaries (see
//    P01), with "+" on the right boundary and "-" on the left. It is exact for
//    any complex "k0", hence for the QNMs, and depends on the eigenvalue,
//    through "k_bg = k0 n_b": the eigenvalue problem becomes quadratic in "k0"
//    (see the Formulation).
//
//  - PMLs: the background is extended by absorbing layers, defined by a complex
//    stretching of the coordinate, "dx -> dx / s" with "s = 1 + i sigma". An
//    outgoing wave "exp(i k_bg x)" becomes "exp(i k_bg x) exp(-k_bg sigma x)"
//    in the right PML (for a real "k_bg", with "x" measured from its
//    entrance), and is negligible at its outer end, where a homogeneous
//    Dirichlet condition is imposed. With a constant "s", the eigenvalue
//    problem remains linear in "k0^2", as in P02. But the PMLs also create
//    "PML modes". Besides the QNMs, the open problem has a continuous spectrum,
//    which sits on the real line: all real frequencies, for incoming and
//    outgoing waves. The stretching rotates it in the complex plane of
//    frequencies, by the angle "-arctan(sigma)", and the finite thickness of
//    the PMLs and the condition at their outer ends discretize it. Unlike the
//    QNMs, the PML modes depend on "sigma" (see the numerical experiment in
//    the driver).
//
// Both truncations make the discrete problem non-Hermitian. In photonics
// tutorial P02, no energy leaves the unit cell: the matrices of the closed
// problem are Hermitian, and the eigenvalues "k0^2" are real. Here, the energy
// leaks to infinity, and the truncation is what lets it leave the bounded
// domain: the Robin term "i k0 n_b (u, u')" has an imaginary coefficient, and
// the PMLs have complex coefficients ("1 / s" and "epsr_bg s", see the Function
// block). The matrices remain symmetric, but are complex, hence not Hermitian,
// and the eigenvalues are complex, even when all the materials are lossless
// (epsr_slab_im = 0): this reflects the radiative losses (leakage) of the
// resonator, to which the absorption of the default (lossy) slab adds.
//
// Starting point for other models. Layered resonators in 1D and their
// quasi-normal modes:
//  - Fabry–Perot etalons and thin-film resonances: their complex frequencies
//    give the resonance frequencies and the quality factors
//    "Q = Re(omega) / (2 |Im(omega)|)";
//  - 1D microcavities (a layer between two Bragg mirrors, as in vertical-cavity
//    lasers): more layers in the .geo.

Include "qnm_slab_ABC_PML_1D_common.pro";

Group {
  // Physical regions:
  PmlLeft         = Region[ 1 ];
  BackgroundLeft  = Region[ 2 ];
  Slab            = Region[ 3 ];
  BackgroundRight = Region[ 4 ];
  PmlRight        = Region[ 5 ];
  BndRobin        = Region[ 10 ];
  BndOuter        = Region[ 11 ];
  BndSlabLeft     = Region[ 12 ];

  // Abstract regions:
  //  - "Vol_Wav": overall domain (including the PMLs)
  //  - "Vol_Pml_Wav": PMLs
  //  - "Sur_Robin_Wav": boundaries with the exact Robin condition
  //  - "Sur_Dir_Wav": outer ends of the PMLs (homogeneous Dirichlet condition)
  Vol_Wav       = Region[ {BackgroundLeft, Slab, BackgroundRight} ];
  Vol_Pml_Wav   = Region[ {} ];
  Sur_Robin_Wav = Region[ {} ];
  Sur_Dir_Wav   = Region[ {} ];
  If(truncation == 0)
    Sur_Robin_Wav += Region[ {BndRobin} ];
  Else
    Vol_Pml_Wav += Region[ {PmlLeft, PmlRight} ];
    Vol_Wav     += Region[ {Vol_Pml_Wav} ];
    Sur_Dir_Wav += Region[ {BndOuter} ];
  EndIf
}

Function {
  I[] = Complex[0, 1];

  epsr_slab[] = Complex[epsr_slab_re, epsr_slab_im];
  n_bg = Sqrt[epsr_bg];

  // In the PMLs, the stretching "dx -> dx / s" turns the Helmholtz equation
  // into "dx ((1 / s) dx u) + k0^2 (epsr_bg s) u = 0" (after multiplication by
  // "s"): the PMLs are equivalent to an absorbing material, with coefficients
  // "xi = 1 / s" and "chi = epsr_bg s" in the notations of photonics tutorial
  // P03. With "xi = 1" and "chi = epsr" elsewhere, a single formulation covers
  // the whole domain:
  s_pml[] = Complex[1, pml_sigma];
  xi[ Region[{BackgroundLeft, Slab, BackgroundRight}] ] = 1;
  xi[ Region[{PmlLeft, PmlRight}] ] = 1 / s_pml[];
  chi[ Region[{BackgroundLeft, BackgroundRight}] ] = epsr_bg;
  chi[ Slab ] = epsr_slab[];
  chi[ Region[{PmlLeft, PmlRight}] ] = epsr_bg * s_pml[];

  // Eigenvalue "k0" of the current eigenmode, normalized frequency "omega L /
  // (2 Pi c) = k0 L / (2 Pi)" and quality factor:
  k0_eig[] = Complex[$EigenvalueReal, $EigenvalueImag];
  freq_norm[] = thick_slab / (2 * Pi) * k0_eig[];
  quality[] = $EigenvalueReal / (2 * Fabs[$EigenvalueImag]);

  // Residual of the characteristic equation "r^2 exp(2 i k0 n_s L) = 1" at the
  // eigenvalue of the current eigenmode (reference solution, see above; it also
  // holds for a lossy slab, with complex "n_s" and "r"):
  n_slab[] = Sqrt[epsr_slab[]];
  r_slab[] = (n_slab[] - n_bg) / (n_slab[] + n_bg);
  reference_residual[] =
    r_slab[]^2 * Exp[2 * I[] * k0_eig[] * n_slab[] * thick_slab] - 1;

  // Spectral target. The way GetDP interprets the target depends on the type
  // of eigenvalue problem (these conventions are not documented, and were
  // checked on this model):
  //  - linear problem in "k0^2" (PML truncation, as in P02): the target is
  //    "k0_target^2";
  //  - quadratic problem (Robin truncation): GetDP writes the polynomial in
  //    "i k0" (each "Eig" term of order "n" is multiplied by "(i k0)^n", see
  //    the Formulation), and the target is "i k0_target".
  k0_target = 2 * Pi * freq_norm_target / thick_slab;
  If(truncation == 0)
    target_re = 0;
    target_im = k0_target;
  Else
    target_re = k0_target^2;
    target_im = 0;
  EndIf
}

Constraint {
  { Name Dirichlet;
    Case {
      { Region Sur_Dir_Wav; Value 0; }
    }
  }
}

Group {
  Dom_H1_u_Wav = Region[ {Vol_Wav, Sur_Robin_Wav} ];
}

FunctionSpace {
  // Hierarchical basis functions, as in photonics tutorial P01:
  { Name H1_u_Wav; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_H1Legendre; Order FE_order;
        Support Dom_H1_u_Wav; Entity Auto; }
    }
    Constraint {
      { NameOfCoef un; EntityType Auto; NameOfConstraint Dirichlet; }
    }
  }
}

Formulation {
  // Weak formulation (see photonics tutorials P01 and P02): find "u" and "k0"
  // such that
  //
  //   - (xi dx u, dx u')_Vol_Wav + k0^2 (chi u, u')_Vol_Wav
  //     + i k0 n_b (u, u')_Sur_Robin_Wav = 0
  //
  // for all test functions "u'". The last term is the exact Robin condition of
  // P01, "i k_bg (u, u')", with "k_bg = k0 n_b": it is proportional to "k0", so
  // that the eigenvalue problem is quadratic in "k0" (a polynomial eigenvalue
  // problem "(K + k0 B + k0^2 M) U = 0", with "K", "B" and "M" the matrices of
  // the three terms above and "U" the vector of the degrees of freedom, solved
  // by SLEPc). As in P02, each "Eig" term of order "n" is multiplied by "(i
  // k0)^n": the term of order 2 by "-k0^2" (hence the minus sign), and the term
  // of order 1 by "i k0", which is exactly the Robin term.
  { Name Helmholtz_Eig_omega; Type FemEquation;
    Quantity {
      { Name u; Type Local; NameOfSpace H1_u_Wav; }
    }
    Equation {
      Integral { [ -xi[] * Dof{d u} , {d u} ];
        In Vol_Wav; }
      Integral { Eig[ -chi[] * Dof{u} , {u} ]; Order 2;
        In Vol_Wav; }
      Integral { Eig[ n_bg * Dof{u} , {u} ]; Order 1;
        In Sur_Robin_Wav; }
    }
  }
}

Resolution {
  { Name Wav_Eig;
    System {
      { Name Sys_Wav_Eig; NameOfFormulation Helmholtz_Eig_omega; Type Complex; }
    }
    Operation {
      // Relative tolerance of the eigensolver (see photonics tutorial P02), of
      // the polynomial eigenvalue problem (PEP) with the Robin condition, of
      // the linear one (EPS) with the PMLs:
      If(truncation == 0)
        SetGlobalSolverOptions[ Sprintf("-pep_tol %g", eig_tol) ];
      Else
        SetGlobalSolverOptions[ Sprintf("-eps_tol %g", eig_tol) ];
      EndIf
      GenerateSeparate[Sys_Wav_Eig];
      // All the eigenvalues found near the target are kept, and written to the
      // files of the PostOperation. With the exact Robin condition, they can
      // include "k0 = 0", where the Robin term vanishes and a constant field is
      // a (spurious) solution, and eigenvalues with a negative real part: the
      // QNMs "m <= 0" of the closed form (for a lossless slab, the mirror
      // images "-conj(k0)" of the QNMs, which describe the same physical
      // fields).
      EigenSolve[Sys_Wav_Eig, Neig, target_re, target_im];
      // SaveSolutions[Sys_Wav_Eig];
    }
  }
}

PostProcessing {
  { Name Wav_Eig; NameOfFormulation Helmholtz_Eig_omega;
    Quantity {
      { Name u; Value { Term { [ {u} ]; In Vol_Wav; } } }
      // Global values, evaluated on the point at x = -thick_slab / 2 (the left
      // face of the slab, present in both truncations; see photonics tutorial
      // P01 for integrals over points):
      { Name freq_norm; Value { Integral { [ freq_norm[] ];
            In BndSlabLeft; } } }
      { Name quality; Value { Integral { [ quality[] ];
            In BndSlabLeft; } } }
      { Name reference_residual; Value { Integral { [ Norm[reference_residual[]] ];
            In BndSlabLeft; } } }
    }
  }
}

PostOperation {
  { Name Modes_and_Eigenvalues; NameOfPostProcessing Wav_Eig;
    Operation {
      // Eigenmodes (two steps per eigenmode in the view, real and imaginary
      // parts, see photonics tutorial P02). "EigenvalueLegend" adds a legend on
      // top of the Gmsh plot, with the (raw) eigenvalue of the displayed
      // eigenmode (here "k0", in nm^-1). Only the "list-based" views of Gmsh
      // (lists of elements given by the coordinates of their nodes) have a
      // legend: this one is list-based. "Order" (see photonics tutorial P02)
      // then divides each element into at least "post_order" intervals along
      // its edges ("Depth" of Print; not at all for "post_order = 1"), and in
      // an MPI run the first process receives the whole view and writes it
      // alone:
      Print[ u, OnElementsOf Vol_Wav, Order post_order, File "modes.pos",
        EigenvalueLegend ];

      // Normalized eigenfrequencies (real and imaginary parts), quality
      // factors, and residual of the characteristic equation, in text files
      // read by the driver, which plots the spectrum (photonics tutorial P08
      // shows how to plot it in the ONELAB GUI):
      Print[ freq_norm[BndSlabLeft], OnGlobal, Format Table, File "freq_norm.txt" ];
      Print[ quality[BndSlabLeft], OnGlobal, Format Table, File "quality.txt" ];
      Print[ reference_residual[BndSlabLeft], OnGlobal, Format Table,
        File "reference_residual.txt" ];

      // Draw the 1D views as curves (see photonics tutorial P01):
      Echo[ Str[
          "For i In {0 : PostProcessing.NbViews - 1}",
          "  View[i].GeneralizedRaiseX = '0';",
          "  View[i].GeneralizedRaiseY = 'v0';",
          "  View[i].GeneralizedRaiseZ = '0';",
          Sprintf("  View[i].GeneralizedRaiseFactor = %g;", 3*thick_slab ),
          "  View[i].UseGeneralizedRaise = 1;",
          "EndFor"], File "qnm_slab_ABC_PML_1D.opt", TimeStep 0 ];

      // Parameters of the run, for the reference solution in the driver (see
      // photonics tutorial P02):
      Echo[ Sprintf("%.16g %.16g %.16g %.16g %.16g %.16g", thick_slab, epsr_bg,
          epsr_slab_re, epsr_slab_im, truncation, pml_sigma),
        Format Table, File "params.txt", TimeStep 0 ];
    }
  }
}

// Use SLEPc as eigensolver when the model is run from the ONELAB GUI (see
// photonics tutorial P02):
DefineConstant[
  C_ = {"-solve -pos -slepc", Name "GetDP/9ComputeCommand", Visible 1}
];

