// Photonics tutorial P08: quasi-normal modes (QNMs) of a 2D open resonator, a
// dielectric circular cylinder of radius r_scat (the cylinder of photonics
// tutorials P03 and P05), computed with perfectly matched layers (PMLs), for
// both polarizations, and with the symmetries of the problem.
//
// See photonics tutorial P04 for QNMs (complex eigenfrequencies, quality
// factor, exponential growth of the field with the distance to the resonator)
// and for the PML modes, P03 for the E and H parallel polarizations, and P05
// for the Cartesian and cylindrical PMLs. As in P04, the eigenvalue is "k0 =
// omega / c", and the frequencies are normalized: "omega r_scat / (2 Pi c)"
// (see "qnm_PML_2D_common.pro").
//
// QNMs of the cylinder. Without any source, the field "u" (Ez or Hz) satisfies
//
//   div(xi grad u) + k0^2 chi u = 0,
//
// with the functions "xi" and "chi" of photonics tutorial P03, and must be
// outgoing at infinity. As in P04, the eigenfrequencies are complex, with a
// negative imaginary part (exp(-i omega t) time convention), and the quality
// factor is "Q = Re(omega) / (2 |Im(omega)|)". The QNMs of a cylinder of radius
// "a" are known in closed form (the "whispering gallery" resonances, which
// leak by radiation): with the angular dependence "exp(i n phi)", the field is
// "J_n(ks r)" in the cylinder and "H_n(k r)" outside ("H_n" is the Hankel
// function of the first kind, outgoing), with "k = k0 n_b" and "ks = k0 n_s".
// The continuity of "u" and of "xi dr u" at "r = a" gives
//
//   xi_b k J_n(ks a) H_n'(k a) - xi_s ks J_n'(ks a) H_n(k a) = 0,
//
// which is the denominator of the Mie coefficients of photonics tutorials P03
// and P05: the QNMs are the complex roots "k0" of this equation, for each
// angular order "n" and each polarization (see the driver). Their fields are
// "J_n(ks r) exp(+- i n phi)": for "n > 0", each root is doubly degenerate
// ("cos(n phi)" and "sin(n phi)").
//
// Truncation of the domain. In 1D, photonics tutorial P04 compares the PMLs
// with an exact outgoing condition. In 2D, no exact condition is available on a
// bounded domain: the Robin conditions of photonics tutorial P03 are only
// approximate, and depend on the eigenvalue, which would make the problem
// nonlinear (see https://arxiv.org/abs/2306.17292). We therefore only use the
// PMLs in this tutorial, which keep the eigenvalue problem linear in "k0^2", as
// in P04. As in 1D, PML modes are also obtained (they correspond to the
// continuous spectrum of the open problem, rotated in the complex plane by the
// stretching), which depend on the parameters of the PMLs (Cartesian or
// cylindrical, thickness, stretching), whereas the QNMs do not: this is how the
// two families (QNMs and PML modes) are told apart (see the driver).
//
// Symmetries. The cylinder is symmetric with respect to the x-axis (y = 0) and
// to the y-axis (x = 0), as are the square domain of the Cartesian PMLs and
// the circular domain of the cylindrical PML. Since the problem is invariant
// under both reflections, each QNM is either even or odd with respect to each
// axis (barring degeneracies, which are lifted by taking combinations): an odd
// mode vanishes on the axis (homogeneous Dirichlet condition), an even mode has
// a vanishing normal derivative (homogeneous Neumann condition). The QNMs of
// the full domain can thus be computed on a part of it:
//  - "Half": the upper half (y > 0), with a Dirichlet condition on the x-axis
//    (odd modes), then with a Neumann condition (even modes): 2 eigenvalue
//    problems, each about half the size of that of the full domain;
//  - "Quarter": the upper right quarter (x > 0, y > 0), with the 4
//    combinations of Dirichlet and Neumann conditions on both axes: 4
//    eigenvalue problems, each about a quarter of the size.
// The union of the spectra of the 2 halves, or of the 4 quarters, is the
// spectrum of the full domain, and each QNM gets a symmetry class (D or N on
// the x-axis, then on the y-axis). For the cylinder, the class follows from the
// angular dependence of the mode: "cos(n phi)" is even in y, and even in x for
// "n" even; "sin(n phi)" is odd in y, and odd in x for "n" even. The degenerate
// pair "cos, sin" of a root with "n > 0" is therefore split between two
// classes, and the mode "n = 0" belongs to the class NN. (For E parallel, a
// Dirichlet condition on an axis is a PEC wall, and a Neumann condition a
// perfect magnetic conductor (PMC) wall; for H parallel, the roles are
// swapped.) See A. Bossavit, "Boundary value problems with symmetry and their
// approximation by finite elements", SIAM J. Appl. Math. 53, 1352–1380 (1993).
//
// These reflections are not the best reduction for a circular cylinder, and are
// only an illustration here. With the cylindrical PML, the problem is invariant
// under all the rotations about the axis of the cylinder, not only under the
// two reflections: the QNMs separate into angular orders, "u(r, phi) = f_n(r)
// exp(i n phi)", and each order "n" gives a 1D eigenvalue problem in "r" alone,
// much smaller than a quarter of the 2D domain (this is how the closed form
// above is obtained, and how photonics tutorial P22 reduces axisymmetric
// problems in 3D to 2D ones). With the Cartesian PMLs, the square domain has
// the 8 symmetries of the square (rotations by multiples of 90 degrees,
// reflections about the axes and the diagonals), and could be reduced to an
// eighth. The reflections about the axes are what remains for a resonator that
// is only symmetric with respect to them (an elliptical or rectangular cross
// section, a dimer of two cylinders on an axis, ...), where no such
// decomposition exists: the cylinder, whose QNMs are known in closed form,
// serves here to validate the method. One consequence of the rotational
// invariance: the two modes "cos(n phi)" and "sin(n phi)" of each order "n > 0"
// fall in two different quarters with the same eigenvalue, "n" odd in DN and
// ND, "n" even in DD and NN (see the driver).
//
// The results are compared with the closed form in the driver: the QNMs of
// the full domain and of the 4 quarters are the roots above, and they do not
// depend on the PMLs.
//
// Starting point for other models. Resonators in 2D and their quasi-normal
// modes:
//  - whispering-gallery modes of microdisks and microrings (2D approximation):
//    larger radii, high azimuthal orders, high quality factors;
//  - coupled resonators (dimers, photonic molecules): mode splitting, the
//    symmetry classes used here separating the modes;
//  - resonators of other shapes (e.g. rectangular rods): just change the shape
//    in the .geo (the "Half" and "Quarter" symmetries only hold for shapes
//    symmetric with respect to the x- and y-axes; otherwise, use the
//    "Full domain").

Include "qnm_PML_2D_common.pro";

Group {
  // Physical regions:
  Cylinder   = Region[ 1 ];
  Background = Region[ 2 ];
  PmlX       = Region[ 3 ];
  PmlY       = Region[ 4 ];
  PmlXY      = Region[ 5 ];
  PmlCyl     = Region[ 6 ];
  AxisX      = Region[ 13 ];
  AxisY      = Region[ 14 ];
  PtGlobal   = Region[ 100 ];

  // Abstract regions:
  //  - "Vol_Wav": overall domain (cylinder, background and PMLs)
  //  - "Vol_Pml_Wav": PMLs (Cartesian or cylindrical, depending on the mesh)
  //  - "Sur_Dir_Wav": symmetry axes with a homogeneous Dirichlet condition
  Vol_Pml_Wav = Region[ {PmlX, PmlY, PmlXY, PmlCyl} ];
  Vol_Wav     = Region[ {Cylinder, Background, Vol_Pml_Wav} ];
  Sur_Dir_Wav = Region[ {} ];
  If(symmetry >= 1 && bc_axis_x == 0)
    Sur_Dir_Wav += Region[ {AxisX} ];
  EndIf
  If(symmetry == 2 && bc_axis_y == 0)
    Sur_Dir_Wav += Region[ {AxisY} ];
  EndIf
}

Function {
  I[] = Complex[0, 1];

  // The functions "xi" and "chi" of photonics tutorial P03, with their values
  // "xi_bg", "chi_bg" in the background:
  epsr_scat[] = Complex[epsr_scat_re, epsr_scat_im];
  If(polarization == 0) // E parallel
    xi_bg = 1;  chi_bg = epsr_bg;
    xi[ Cylinder ] = 1;  chi[ Cylinder ] = epsr_scat[];
  Else // H parallel
    xi_bg = 1 / epsr_bg;  chi_bg = 1;
    xi[ Cylinder ] = 1 / epsr_scat[];  chi[ Cylinder ] = 1;
  EndIf
  xi[ Background ]  = xi_bg;
  chi[ Background ] = chi_bg;

  // PMLs of photonics tutorial P05, with the stretching "s = 1 + i sigma" of
  // photonics tutorial P04:
  s_pml[] = Complex[1, pml_sigma];
  If(pml_type == 0)
    sx[ Region[{PmlX, PmlXY}] ] = s_pml[];
    sx[ PmlY ]                  = 1;
    sy[ Region[{PmlY, PmlXY}] ] = s_pml[];
    sy[ PmlX ]                  = 1;
    xi[ Vol_Pml_Wav ]  = xi_bg * TensorDiag[sy[] / sx[], sx[] / sy[], 1];
    chi[ Vol_Pml_Wav ] = chi_bg * sx[] * sy[];
  Else
    r[] = Norm[XYZ[]];
    e_r[] = XYZ[] / r[];
    e_phi[] = Vector[-CompY[e_r[]], CompX[e_r[]], 0];
    r_t[] = r_dom + s_pml[] * (r[] - r_dom);
    xi[ Vol_Pml_Wav ] = xi_bg * (r_t[] / (s_pml[] * r[]) * SquDyadicProduct[e_r[]]
      + s_pml[] * r[] / r_t[] * SquDyadicProduct[e_phi[]]);
    chi[ Vol_Pml_Wav ] = chi_bg * s_pml[] * r_t[] / r[];
  EndIf

  // Eigenvalue "k0" of the current eigenmode, normalized frequency "omega
  // r_scat / (2 Pi c) = k0 r_scat / (2 Pi)" and quality factor (see photonics
  // tutorial P04):
  k0_eig[] = Complex[$EigenvalueReal, $EigenvalueImag];
  freq_norm[] = k0_eig[] * r_scat / (2 * Pi);
  quality[] = $EigenvalueReal / (2 * Fabs[$EigenvalueImag]);

  // Spectral target: linear eigenvalue problem in "k0^2", as with the PMLs of
  // photonics tutorial P04:
  k0_target = 2 * Pi * freq_norm_target / r_scat;
}

Constraint {
  { Name Dirichlet;
    Case {
      { Region Sur_Dir_Wav; Value 0; }
    }
  }
}

Group {
  Dom_H1_u_Wav = Region[ {Vol_Wav, Sur_Dir_Wav} ];
}

FunctionSpace {
  // Elements of photonics tutorial P03: curved (isoparametric, the default),
  // which follow the circle, on a mesh of the order of the elements (at most
  // 4); or straight. The Dirichlet condition applies to all the coefficients of
  // "Sur_Dir_Wav" (the default "EntityType Auto"): those of its nodes and of
  // its edges.
  { Name H1_u_Wav; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_H1Legendre; Order FE_order;
        Support Dom_H1_u_Wav; }
    }
    Constraint {
      { NameOfCoef un; NameOfConstraint Dirichlet; }
    }
  }
}

Formulation {
  // Weak formulation of photonics tutorial P04, with the tensor "xi" of the
  // PMLs of P05: find "u" and "k0" such that
  //
  //   - (xi grad u, grad u')_Vol_Wav + k0^2 (chi u, u')_Vol_Wav = 0
  //
  // for all test functions "u'" (vanishing on "Sur_Dir_Wav"). The boundary
  // terms vanish on the Dirichlet boundaries (where "u' = 0") and on the
  // Neumann boundaries (where "dn u = 0"): the symmetry axes with a Neumann
  // condition, and the outer boundary of the PMLs (see P05).
  { Name Helmholtz_Eig_omega; Type FemEquation;
    Quantity {
      { Name u; Type Local; NameOfSpace H1_u_Wav; }
    }
    Equation {
      Integral { [ -xi[] * Dof{d u} , {d u} ];
        In Vol_Wav; }
      Integral { Eig[ -chi[] * Dof{u} , {u} ]; Order 2;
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
      // Relative tolerance of the eigensolver (see photonics tutorial P02):
      SetSolverOptions[ Sprintf("-eps_tol %g", eig_tol) ];
      GenerateSeparate[Sys_Wav_Eig];
      EigenSolve[Sys_Wav_Eig, Neig, k0_target^2, 0];
      // SaveSolutions[Sys_Wav_Eig];
    }
  }
}

PostProcessing {
  { Name Wav_Eig; NameOfFormulation Helmholtz_Eig_omega;
    Quantity {
      { Name u; Value { Term { [ {u} ]; In Vol_Wav; } } }
      // Global values, evaluated at a point (see photonics tutorial P06):
      { Name freq_norm; Value { Integral { [ freq_norm[] ];
            In PtGlobal; } } }
      { Name quality; Value { Integral { [ quality[] ];
            In PtGlobal; } } }
    }
  }
}

PostOperation {
  { Name Modes_and_Eigenvalues; NameOfPostProcessing Wav_Eig;
    Operation {
      // Eigenmodes (two steps per eigenmode in the view, real and imaginary
      // parts), exported on elements of order "post_order" (see photonics
      // tutorial P02 for both). With many eigenmodes, the order of the export
      // matters: for the 50 eigenmodes of a mesh of order 3 with about 10^6
      // unknowns, the export takes 84 s at order 1 (the default) and 269 s at
      // order 3, the order of the field, on one core (the eigensolver: 373 s);
      // 2.8 s and 8.7 s on 48 MPI processes:
      Print[ u, OnElementsOf Vol_Wav, Order post_order, File "modes.pos",
        EigenvalueLegend ];

      // Normalized frequencies and quality factors, in text files read by the
      // driver:
      Print[ freq_norm[PtGlobal], OnGlobal, Format Table, File "freq_norm.txt" ];
      Print[ quality[PtGlobal], OnGlobal, Format Table, File "quality.txt" ];

      // OPTIONAL:
      // We can plot the eigenvalues in the complex frequency plane in ONELAB,
      // rather than show one entry per eigenmode (as in photonics tutorial
      // P02): the real and imaginary parts of the normalized frequencies are
      // sent, one eigenmode after the other, to two parameters, which collect
      // them in lists; these lists are plotted against each other in a graph of
      // the GUI (see the "Graph" attributes at the end of the file). The values
      // of each eigenmode are in the files above.
      //
      // Double-clicking on a point of the graph shows the corresponding
      // eigenmode. Gmsh then parses the command of its option
      // "PostProcessing.DoubleClickedGraphPointCommand", with the coordinates
      // of the point in "PostProcessing.DoubleClickedGraphPointX" and "...Y".
      // The option file written below gives Gmsh this command, and the
      // eigenvalues in two lists, "eig_re()" and "eig_im()", in the order of
      // the eigenmodes (each is also stored in the runtime variable "$f", and
      // appended to the file by a "Print" of expressions, formatted as Gmsh
      // commands). GetDP asks Gmsh to merge every file it writes in the Gmsh
      // format, at the end of each operation; "SendToServer "No"" prevents it,
      // and the file is merged once, when complete ("SendMergeFileRequest").
      Echo[ "eig_re() = {}; eig_im() = {};", File "qnm_PML_2D.opt",
        TimeStep 0, SendToServer "No" ];
      For i In {0 : Neig - 1}
        Print[ freq_norm[PtGlobal], OnGlobal, TimeStep i, Format Table, File "",
          SendToServer "7Eigenmodes/0Spectrum/0Normalized frequency, real part"{0},
          Color "LightGreen", StoreInVariable $f ];
        Print[ freq_norm[PtGlobal], OnGlobal, TimeStep i, Format Table, File "",
          SendToServer "7Eigenmodes/0Spectrum/1Normalized frequency, imaginary part"{1},
          Color "LightGreen" ];
        Print[ { Re[$f], Im[$f] }, Format "eig_re() += %.16g; eig_im() += %.16g;",
          File >> "qnm_PML_2D.opt", TimeStep 0, SendToServer "No" ];
      EndFor

      // Draw the points of the graph of the spectrum (see the end of the file)
      // as black spheres (colormap 0) of 12 pixels in diameter, better seen
      // than the default points.  The graph is a view created by Gmsh from the
      // check of the model, before the computation (see the end of the file),
      // and only updated afterwards: this option file, merged during the
      // computation, finds it by its name, the short name of the parameter of
      // its ordinate (without its path and leading digits). It also finds the
      // view of the eigenmodes, named "u" after the printed quantity ("view_u",
      // the last one if several runs left several), whose time step the
      // double-click command sets: "2 j" for the eigenmode "j" closest to the
      // point (two time steps per eigenmode, real and imaginary parts).
      Echo[ Str[
          "For i In {0 : PostProcessing.NbViews - 1}",
          "  If(!StrCmp(View[i].Name, 'Normalized frequency, imaginary part'))",
          "    View[i].PointType = 'sphere';",
          "    View[i].PointSize = 12;",
          "    View[i].ColormapNumber = 0;",
          "  EndIf",
          "  If(!StrCmp(View[i].Name, 'u'))",
          "    view_u = i;",
          "  EndIf",
          "EndFor",
          "PostProcessing.DoubleClickedGraphPointCommand = '",
          "  x_click = PostProcessing.DoubleClickedGraphPointX;",
          "  y_click = PostProcessing.DoubleClickedGraphPointY;",
          "  j_mode = 0;",
          "  For j In {1 : #eig_re() - 1}",
          "    If((eig_re(j) - x_click)^2 + (eig_im(j) - y_click)^2 <",
          "       (eig_re(j_mode) - x_click)^2 + (eig_im(j_mode) - y_click)^2)",
          "      j_mode = j;",
          "    EndIf",
          "  EndFor",
          "  View[view_u].TimeStep = 2 * j_mode;",
          "  View[view_u].Visible = 1;",
          "  Draw;';"],
        File >> "qnm_PML_2D.opt", TimeStep 0, SendToServer "No" ];
      SendMergeFileRequest[ "qnm_PML_2D.opt" ];
      // End of "OPTIONAL"

      // Parameters of the run, for the driver (see photonics tutorial P02):
      Echo[ Sprintf("%.16g %.16g %.16g %.16g %.16g %.16g %.16g %.16g %.16g %.16g",
          r_scat, epsr_bg, epsr_scat_re, epsr_scat_im, polarization, pml_type,
          symmetry, bc_axis_x, bc_axis_y, pml_sigma),
        Format Table, File "params.txt", TimeStep 0 ];
    }
  }
}

// Use SLEPc as eigensolver when the model is run from the ONELAB GUI (see
// photonics tutorial P02):
DefineConstant[
  C_ = {"-solve -pos -slepc", Name "GetDP/9ComputeCommand", Visible 1}
];

// OPTIONAL AGAIN:
// Graph of the spectrum in the ONELAB GUI, drawn from the two parameters below.
// In the PostOperation, GetDP sends them the real and imaginary parts of the
// normalized frequencies, one eigenmode after the other, and appends each value
// to the list of values of the parameter (its "choices").
//
// The "Graph" attribute places a parameter in the graphs of the GUI. It is a
// string of digits, two per graph: a digit other than "0" in position 2 n
// (counting from 0) puts the parameter on the abscissa of the graph n, and in
// position 2 n + 1 on its ordinate, with a style set by the digit ("1": points
// only, "2" or "3": a line through the points, "4": points labeled with their
// values). Here, "10" and "01" put the real part on the abscissa and the
// imaginary part on the ordinate of the graph 0, in the top left corner of the
// window. The graph button next to each parameter in the GUI changes these
// settings.
//
// The ONELAB parameters, with their lists of values, are kept from one run to
// the next, and "DefineConstant" does not change the list of a parameter that
// already exists: "UndefineConstant" first deletes the two parameters, so that
// the graph shows the spectrum of the last run only. (Without it, the graph
// accumulates the spectra of the successive runs, which shows, e.g., that the
// QNMs do not move when the PML changes, whereas the PML modes do.)
//
// Why "Min 0, Max 0, Step 1": Gmsh updates the graphs after each run of GetDP
// (the check of the model, then the computation), not during a run. It plots
// the list of values of a parameter or, if the list is empty, the values from
// "Min" to "Max" by "Step", and it deletes a graph with no values at all.
// Without this range, the lists emptied by "UndefineConstant" would delete the
// graph at the check; the option file merged during the computation (see the
// PostOperation) would not find it, and Gmsh would create it again after the
// computation, with its default options (the points would not be drawn as
// black spheres). The range gives each parameter the single value 0: the graph
// (one point at the origin) survives the check, the option file sets its
// options, and after the computation Gmsh only replaces its values, with the
// lists sent by GetDP (the point at the origin is then no longer plotted).
UndefineConstant[ "7Eigenmodes/0Spectrum/0Normalized frequency, real part",
  "7Eigenmodes/0Spectrum/1Normalized frequency, imaginary part" ];
DefineConstant[
  re_freq_ = {0, Name "7Eigenmodes/0Spectrum/0Normalized frequency, real part",
    ReadOnly 1, Min 0, Max 0, Step 1, Graph "10", Highlight "LightGreen"},
  im_freq_ = {0, Name "7Eigenmodes/0Spectrum/1Normalized frequency, imaginary part",
    ReadOnly 1, Min 0, Max 0, Step 1, Graph "01", Highlight "LightGreen"}
];
