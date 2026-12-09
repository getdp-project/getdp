// Photonics tutorial P02: band structure of a 1D photonic crystal.
//
// This tutorial introduces eigenvalue problems (EVP) and Bloch boundary
// conditions: we compute the eigenmodes of a 1D photonic crystal, where the
// dielectric permittivity presents a 1D-periodicity. The permittivity profile
// can be a continuous function (e.g. sinusoidal modulation), or a discontinuous
// one with an alternation of distinct materials. Materials are assumed to be
// non-magnetic in this tutorial. We are looking for non-trivial solutions of
// the Helmholtz equation
//
//   dx dx u + (omega / c)^2 epsr_# u = 0,
//
// where "epsr_#" is a d-periodic function of the position x. We see immediately
// that "omega^2" is an eigenvalue (eigenfrequency) of the operator "-c^2
// epsr_#^{-1} dx dx", with eigenfunction (mode) "u".
//
// In practice, we compute "k0 = omega / c" as the eigenvalue. This is the
// eigenfrequency expressed as an inverse length (in nm^-1), which keeps all the
// lengths in nanometers, as in photonics tutorial P01. Note that "k0" is only a
// name for "omega / c" here: it does not correspond to any wavenumber of the
// physical problem since there is no free space here. The results are
// classically given as normalized frequencies "omega d / (2 Pi c)". The
// normalization by "2 Pi c/d" corresponds to the lowest non-zero eigenfrequency
// of the unit cell filled with vacuum "epsr_# = 1" (a periodic cavity of length
// "d"; a cavity of length "d" closed by mirrors would have half this
// frequency).
//
// The crystal is infinite, so the problem cannot be solved as is on the whole
// real line. The Bloch theorem allows us to restrict the study to a single
// period (the unit cell): since "epsr_#" is d-periodic, the eigenmodes can be
// looked for as Bloch waves
//
//   u(x) = exp(i k_bloch x) u_#(x),  with "u_#" d-periodic,
//
// i.e. plane waves modulated by a d-periodic function. Equivalently, the field
// in a period is the field in the previous period multiplied by a phase factor:
//
//   u(x + d) = exp(i k_bloch d) u(x).
//
// This quasi-periodicity condition links the two boundaries of the unit cell
// (see the Constraint below). On this bounded domain, the eigenfrequencies form
// a discrete sequence "omega_n(k_bloch)", n = 1, 2, ...
//
// The price to pay is a new parameter, the Bloch wavenumber "k_bloch", which
// has to be spanned to obtain all the modes of the crystal. Since "k_bloch" and
// "k_bloch + 2 Pi / d" give the same condition, it is enough to span the first
// Brillouin zone "[-Pi / d, Pi / d]", and even "[0, Pi / d]" here: for a real
// permittivity, "k_bloch" and "-k_bloch" give the same eigenfrequencies. As
// "k_bloch" spans the Brillouin zone, each "omega_n(k_bloch)" describes a band;
// the frequency ranges covered by no band are the band gaps, where no wave can
// propagate in the crystal. The band diagram (the "omega_n" as functions of
// "k_bloch") is computed by the Python driver.
//
// Reference solution. For a periodic medium with two layers of material per
// period (layer "a" of index "n_a = Sqrt[epsr_a]" and thickness "t_a =
// thick_a", layer "b" likewise, "d = t_a + t_b"), the problem has a
// semi-analytical solution: a transcendental equation, equivalent to the
// Kronig-Penney model of solid state physics. In each layer j, with "k_j =
// n_j k0", the field is "u = A cos(k_j x) + B sin(k_j x)", and the vector
// "(u, dx u)" is transported across the layer by the matrix
//
//   T_j = [ cos(k_j t_j)          sin(k_j t_j) / k_j ]
//         [ -k_j sin(k_j t_j)     cos(k_j t_j)       ],
//
// "u" and "dx u" being continuous at the interfaces. Over one period, "(u, dx
// u)" is multiplied by "T = T_b T_a", and the Bloch condition makes "exp(i
// k_bloch d)" an eigenvalue of T. Since "det T = 1", the two eigenvalues are
// inverse to each other and their sum is the trace of T, hence
//
//   cos(k_bloch d) = Tr(T) / 2 = cos(k_a t_a) cos(k_b t_b)
//                    - (1/2) (n_a/n_b + n_b/n_a) sin(k_a t_a) sin(k_b t_b),
//
// with "k_a / k_b = n_a / n_b": the classical dispersion relation of a
// periodic multilayer (P. Yeh, A. Yariv and C.-S. Hong, JOSA 67, 423, 1977;
// P. Yeh, "Optical Waves in Layered Media"), evaluated below as
// "reference_residual". In the band gaps, "|Tr(T)| / 2 > 1": no real
// "k_bloch" satisfies it, and the Bloch waves are evanescent.
//
// Starting point for other models. Any 1D periodic medium, by changing the
// layers of the unit cell:
//  - distributed Bragg reflectors and dielectric mirrors: the band gap moves
//    with the thicknesses and the index contrast;
//  - periods of more than two layers: more regions in the .geo;
//  - defect modes of 1D microcavities (a layer between two mirrors): a
//    supercell of several periods with one modified layer, whose eigenfrequency
//    lies in the gap;
//  - graded-index periods (rugate and holographic notch filters): a
//    permittivity that depends on "X[]" in the Function block;
//  - oblique propagation (omnidirectional mirrors): the in-plane wavenumber
//    adds a term in "k_par^2" to the equation (divided by "epsr" for H
//    parallel, the two polarizations of photonics tutorial P03).

Include "modes_photonic_crystal_1D_common.pro";

Group {
  // Physical regions:
  LayerA   = Region[ 1 ];
  LayerB   = Region[ 2 ];
  BndLeft  = Region[ 10 ];
  BndRight = Region[ 11 ];

  // Abstract regions:
  //  - "Vol_Wav": unit cell
  //  - "Sur_Bloch_Left_Wav", "Sur_Bloch_Right_Wav": boundaries of the unit cell
  //    linked by the Bloch condition
  Vol_Wav             = Region[ {LayerA, LayerB} ];
  Sur_Bloch_Left_Wav  = Region[ {BndLeft} ];
  Sur_Bloch_Right_Wav = Region[ {BndRight} ];
}

Function {
  I[] = Complex[0, 1];

  epsr[ LayerA ] = epsr_a;
  epsr[ LayerB ] = epsr_b;

  // Phase shift of the Bloch wave over one period:
  bloch_phase[] = Exp[I[] * k_bloch * d];

  // Spectral target of the eigensolver (see the Resolution):
  k0_target = 2 * Pi * freq_norm_target / d;

  // Normalized frequency "omega d / (2 Pi c) = k0 d / (2 Pi)" of the
  // current eigenmode, whose eigenvalue is "k0 = omega / c". Note that
  // "$EigenvalueReal" and "$EigenvalueImag" are runtime variables (see
  // photonics tutorial P01) predefined by GetDP, which can be used anywhere in
  // "Function", "Resolution" and "PostProcessing".
  freq_norm[] = d / (2 * Pi) * Complex[$EigenvalueReal, $EigenvalueImag];

  // Dispersion relation of the 1D photonic crystal (derived in the header),
  // written as "reference_residual[] = 0" and evaluated at the eigenvalue "k0"
  // of the current eigenmode:
  n_a = Sqrt[epsr_a];
  n_b = Sqrt[epsr_b];
  reference_residual[] =
    Cos[n_a * $EigenvalueReal * thick_a] * Cos[n_b * $EigenvalueReal * thick_b]
    - 0.5 * (n_a / n_b + n_b / n_a)
      * Sin[n_a * $EigenvalueReal * thick_a] * Sin[n_b * $EigenvalueReal * thick_b]
    - Cos[k_bloch * d];
}

Constraint {
  // The Bloch condition "u(x + d) = exp(i k_bloch d) u(x)" is defined as a
  // Constraint: the values on the right boundary (Sur_Bloch_Right_Wav) are
  // "linked" to those on the left boundary (Sur_Bloch_Left_Wav), translated by
  // one period, up to a complex (LinkCplx) phase factor Exp[I[] * k_bloch * d].
  // This is the "Link" constraint of the periodic condition of GetDP tutorial
  // 2, "LinkCplx" being its version with a complex coefficient.
  { Name Bloch;
    Case {
      { Region Sur_Bloch_Right_Wav; Type LinkCplx; RegionRef Sur_Bloch_Left_Wav;
        Coefficient bloch_phase[]; Function Vector[X[] - d, Y[], Z[]]; }
    }
  }
}

Group {
  Dom_H1_u_Wav = Region[ {Vol_Wav} ];
}

FunctionSpace {
  // The Bloch boundary condition never appears in the formulation in practice.
  // Instead, the solution is searched in a discrete space "H1_Bloch = {H^1
  // functions that are quasi-periodic with phase factor exp(i k_bloch d)}". To
  // construct this space in GetDP, we just need to add the Bloch Constraint to
  // the hierarchical basis functions used in photonics tutorial P01, whatever
  // their order; the Bloch condition applies to all the degrees of freedom on
  // the linked boundaries (the default "EntityType Auto", see GetDP tutorial
  // 11: the functions of each type of entity of the boundaries). Note that
  // since the boundaries are points, only the functions of the nodes are
  // linked: the edge functions vanish there! Note also that in higher
  // dimensions, this discrete space requires identical meshes on the periodic
  // boundaries. In 1D, each boundary reduces to a single point, and the two
  // points are trivially periodic.
  { Name H1_Bloch_u_Wav; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_H1Legendre; Order FE_order;
        Support Dom_H1_u_Wav; }
    }
    Constraint {
      { NameOfCoef un; NameOfConstraint Bloch; }
    }
  }
}

Formulation {
  // Weak formulation of the Helmholtz equation "dx dx u + k0^2 epsr u = 0" (see
  // photonics tutorial P01), where "omega/c = k0" is now the unknown
  // eigenvalue.
  //
  // Integrating by parts over the unit cell (a, b = a + d) gives, as in P01,
  // the boundary term "[(dx u) u']_a^b". It vanishes, without any boundary
  // condition to write: "u" is quasi-periodic, and so is its derivative, "(dx
  // u)(b) = exp(i k_bloch d) (dx u)(a)", while the test functions satisfy the
  // conjugate condition "u'(b) = exp(-i k_bloch d) u'(a)" (for complex fields,
  // the Galerkin method uses the Hermitian inner product "(u, v) = int u
  // conj(v)", with "v" in the same Bloch space as "u"; GetDP's terms are
  // bilinear, so that the test functions are "u' = conj(v)", which satisfy the
  // conjugate condition. With "LinkCplx", GetDP builds them by combining the
  // equations of the linked degrees of freedom with the conjugate coefficient
  // "exp(-i k_bloch d)"). The product "(dx u) u'" is thus periodic, its values
  // at "a" and "b" cancel, and the weak formulation reads: find "u" in
  // "H1_Bloch_u_Wav" and "k0" such that
  //
  //   - (dx u, dx u')_Vol_Wav + k0^2 (epsr u, u')_Vol_Wav = 0
  //
  // for all test functions "u'". This is the same eigenvalue problem as in the
  // introduction, written in weak form. The operator "-c^2 epsr_#^{-1} dx dx"
  // is not used as such: "epsr" is discontinuous, and testing it with "u'" and
  // integrating by parts would put "epsr^{-1} u'" under the derivative, i.e.
  // involve the derivative of the discontinuous "epsr^{-1}". Instead, "epsr"
  // appears as a weight in the second term, which leads to a *generalized*
  // eigenvalue problem: instead of a standard eigenvalue problem
  // "A v = k0^2 v", we solve
  //
  //   K v = k0^2 M v,
  //
  // with the stiffness matrix "K = [(dx u, dx u')_Vol_Wav]" and the mass matrix
  // "M = [(epsr u, u')_Vol_Wav]". Generalized eigenvalue problems are solved
  // numerically as easily as standard ones by SLEPc. "K" and "M" have to be
  // assembled separately: this is later specified in the Resolution with
  // "GenerateSeparate".
  //
  // The "Eig" keyword marks the terms that are multiplied by a function of the
  // eigenvalue, specified by "Order": a term of Order "n" is multiplied by "(i
  // lambda)^n", where "lambda" is the eigenvalue computed by GetDP (this
  // follows the "exp(+i omega t)" convention of GetDP, where a time derivative
  // becomes a multiplication by "i omega", see photonics tutorial P01). The
  // second term, of order 2, is thus multiplied by "-lambda^2": hence the minus
  // sign in front of "epsr[]", so that the computed eigenvalue is "lambda =
  // k0". We will later generalize this to higher orders (polynomial EVP, see
  // photonics tutorial P04 for a quadratic EVP).

  { Name Helmholtz_Eig_omega; Type FemEquation;
    Quantity {
      { Name u; Type Local; NameOfSpace H1_Bloch_u_Wav; }
    }
    Equation {
      Integral { [ -Dof{d u} , {d u} ];
        In Vol_Wav; }
      Integral { Eig[ - epsr[] * Dof{u} , {u} ]; Order 2;
        In Vol_Wav; }
    }
  }
}

Resolution {
  { Name Wav_Eig;
    System {
      { Name Sys_Wav_Eig; NameOfFormulation Helmholtz_Eig_omega; Type Complex; }
    }
    Operation {
      // Options of SLEPc can also be set in the model, with
      // "SetGlobalSolverOptions", before the eigensolver reads them: here its
      // relative tolerance, "eig_tol" (see the "_common.pro" file), instead of
      // the 1e-6 that GetDP sets. Such an option replaces the same option of
      // the command line: change the tolerance with "-setnumber eig_tol".
      SetGlobalSolverOptions[ Sprintf("-eps_tol %g", eig_tol) ];
      // GenerateSeparate assembles K and M defined in the Formulation
      // separately.
      GenerateSeparate[Sys_Wav_Eig]; // Print[Sys_Wav_Eig];
      // Uncommenting "Print[Sys_Wav_Eig]" writes K and M to disk.

      // Finally, EigenSolve solves the generalized EVP for Neig eigenpairs
      // around the target k0_target^2. GetDP has two eigensolvers, Arpack (the
      // default) and SLEPc, selected with the option "-slepc" (see the end of
      // this file) and used throughout the photonics tutorials: linear EVPs
      // are solved by the EPS module of SLEPc (function "EPSSolve"), with the
      // Krylov-Schur method by default (see below).
      //
      // The SLEPc library is built upon PETSc with the same philosophy. Like
      // PETSc options, SLEPc options other than the number of requested
      // eigenpairs and target can be passed to the solver from the command line
      // (see the end of this file).
      //
      // The FEM matrices can be huge (in 2D and 3D), and we are not interested
      // in all the eigenvalues. In order to compute Neig eigenpairs close to a
      // possibly complex target, GetDP sets up a shift-and-invert spectral
      // transformation in SLEPc ("-eps_view" shows "sinvert"), so that the
      // eigenvalues closest in magnitude to the complex target "target_re + i
      // target_im" (the third and fourth arguments of EigenSolve) are found
      // first during the iterative solve. In this generalized linear EVP with
      // real eigenvalues, the targeted eigenvalue is k0_target^2.
      //
      // Krylov-Schur (G. W. Stewart, 2001) is a restarted Arnoldi method: it
      // applies the shift-and-invert operator "(K - sigma M)^-1 M" ("sigma =
      // k0_target^2") repeatedly to build a small Krylov subspace, and
      // restarts from the best approximate eigenpairs via a Schur
      // decomposition.
      EigenSolve[Sys_Wav_Eig, Neig, k0_target^2, 0];
    }
  }
}

PostProcessing {
  { Name Wav_Eig; NameOfFormulation Helmholtz_Eig_omega;
    Quantity {
      { Name u; Value { Term { [ {u} ]; In Vol_Wav; } } }

      // Global values, as integrals over a single point (see photonics tutorial
      // P01):
      { Name freq_norm; Value { Integral { [ freq_norm[] ];
            In BndLeft; } } }
      { Name reference_residual; Value { Integral { [ reference_residual[] ];
            In BndLeft; } } }
      // Element size in layer B, computed as in photonics tutorial P01:
      { Name nb_elem_b; Value { Integral { [ 1 / ElementVol[] ];
            In LayerB; } } }
      { Name h_b; Value { Integral { [ thick_b / $nb_elem_b ];
            In BndLeft; } } }
    }
  }
}

PostOperation {
  { Name Modes_and_Eigenvalues; NameOfPostProcessing Wav_Eig;
    Operation {
      // All eigenmodes can be stored at once, with two Gmsh "steps" per
      // eigenmode in the view: Mode 1 real part, Mode 1 imag part, Mode 2 real
      // part, etc.
      //
      // The view is a mesh file of Gmsh (MSH format) that gives the values of
      // the field on its elements (a "mesh-based" view): in an MPI run, all the
      // processes write it at once, each one its part of the mesh. "Order"
      // gives the order of the Lagrange elements on which the field is
      // exported: the field is evaluated at their nodes, and Gmsh interpolates
      // it between them. The order of the finite elements ("FE_order") exports
      // it exactly, but the cost of the export grows with the number of nodes,
      // for every eigenmode: with many eigenmodes on a fine mesh, it becomes a
      // large part of the run (see photonics tutorial P08). The default
      // "post_order = 1" (the values at the vertices of the mesh, linear on
      // each element) is the cheapest, and shows the modes well on meshes
      // resolving the wavelength; a higher order shows them better on coarse
      // meshes (with "Adapt visualization grid" in Gmsh, see photonics
      // tutorial P01). EigenvalueLegend displays the eigenvalue of each mode in 
      // the Gmsh GUI.
      Print[ u, OnElementsOf Vol_Wav, Order post_order, File "modes.pos",
        EigenvalueLegend ];
      // Normalized frequencies of the eigenmodes (FEM), and residual of the
      // dispersion relation at these frequencies (analytical), for all the
      // eigenmodes:
      Print[ freq_norm[BndLeft], OnGlobal, Format Table, File "freq_norm.txt" ];
      Print[ reference_residual[BndLeft], OnGlobal, Format Table,
        File "reference_residual.txt" ];

      // This optional For loop shows how one can manipulate eigenpairs
      // separately. Since the EVP framework is built on top of the
      // "time-domain" studies in GetDP, it inherits most of the corresponding
      // keywords: "TimeStep i" selects "Eigenvalue i". As a demo, we send here
      // the first 3 eigenvalues found by SLEPc to the GUI, as well as their
      // corresponding residual when plugged into the transcendental equation.
      // The For/EndFor GetDP structure can be used to loop over TimeStep: "For
      // i In {0 : 2} ... EndFor" is a loop of the parser (see GetDP tutorial
      // 10), unrolled when the file is read, its content being repeated for
      // each value of "i":
      For i In {0 : 2}
        Print[ freq_norm[BndLeft], OnGlobal, TimeStep i, Format Table,
          File "",
          SendToServer Sprintf("7Eigenmodes/Mode %02g/0Normalized frequency (FEM)",
            i + 1){0}, Color "LightGreen" ];
        Print[ reference_residual[BndLeft], OnGlobal, TimeStep i, Format Table,
          File "",
          SendToServer Sprintf("7Eigenmodes/Mode %02g/1Residual of the dispersion relation",
            i + 1){0}, Color "MistyRose" ];
      EndFor

      // Element size in layer B (for convergence studies):
      Print[ nb_elem_b[LayerB], OnGlobal, Format Table, TimeStep 0,
        File "nb_elem_b.txt", StoreInVariable $nb_elem_b ];
      Print[ h_b[BndLeft], OnGlobal, Format Table, TimeStep 0, File "h_b.txt" ];

      // Draw the 1D views as curves (see photonics tutorial P01):
      Echo[ Str[
          "For i In {0 : PostProcessing.NbViews - 1}",
          "  View[i].GeneralizedRaiseX = '0';",
          "  View[i].GeneralizedRaiseY = 'v0';",
          "  View[i].GeneralizedRaiseZ = '0';",
          Sprintf("  View[i].GeneralizedRaiseFactor = %g;", d / 5),
          "  View[i].UseGeneralizedRaise = 1;",
          "EndFor"], File "modes_photonic_crystal_1D.opt", TimeStep 0 ];

      // Parameters of the run, for the analytical reference in the driver
      // ("Format Table" writes a plain text file, which Gmsh does not try to
      // merge when the model is run from the ONELAB GUI):
      Echo[ Sprintf("%.16g %.16g %.16g %.16g %.16g", thick_a, thick_b, epsr_a,
          epsr_b, k_bloch_norm), Format Table, File "params.txt", TimeStep 0 ];
    }
  }
}

// Command-line options used when the model is run from the ONELAB GUI. The
// reserved name "GetDP/9ComputeCommand" overrides the default options ("-solve
// -pos"); "-slepc" selects SLEPc as eigensolver, instead of Arpack (the
// default). On the command line, "-slepc" must be given explicitly to use SLEPc
// solvers. We could append the SLEPc option "-eps_view" to print all the info
// about the SLEPc internal resolution - or any option available here:
// https://slepc.upv.es/release/manualpages/EPS/EPSSolve.html
DefineConstant[
  C_ = {"-solve -pos -slepc", Name "GetDP/9ComputeCommand", Visible 1}
];
