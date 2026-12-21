// Photonics tutorial P19: transition matrix (T-matrix) of an isolated
// scatterer, here an ellipsoid (a sphere for equal radii, the validation case)
// or a cylinder of elliptic cross-section along z (see
// "tmatrix_scattering_3D_common.pro"), computed with finite elements as in
// Demésy, Auger and Stout, "Scattering matrix of arbitrarily shaped objects:
// combining finite elements and vector partial waves", J. Opt. Soc. Am. A 35,
// 1401 (2018), arXiv:1802.00596. Nothing below depends on the shape of the
// scatterer.
//
// The vector spherical wave functions (VSWFs) "M_p" and "N_p" of GetDP, the
// vector spherical harmonics (VSHs) on which they are built, their numbering
// "p = n (n + 1) - m" (that of the paper) and the multipole expansion of a
// scattered field are introduced in photonics tutorial P17, where the
// coefficients of the field scattered by spheres under a plane wave are
// computed and compared with the Mie series.
//
// T-matrix. In a homogeneous background of wavenumber "k = k0 n_bg", any
// incident field that is regular around the scatterer (without source there:
// a plane wave, a beam, the field of a distant dipole) can be expanded on the
// regular VSWFs "RgM_p" and "RgN_p" (see below), and the scattered field,
// outside the smallest sphere centered at the origin that contains the
// scatterer (the circumscribed sphere), on the outgoing VSWFs "M_p" and "N_p"
// (its multipole expansion, see P17):
//
//   E_inc = sum_p (a_p^h RgM_p + a_p^e RgN_p),
//   E_s   = sum_p (f_p^h M_p + f_p^e N_p).
//
// The scattered field depends linearly on the incident field: "f = T a", with
// "a = (a^h, a^e)" and "f = (f^h, f^e)", the coefficients of the "h" (magnetic)
// multipoles first, then those of the "e" (electric) ones. The transition
// matrix "T", of size "2 p_max" (orders "n <= n_max"), only depends on the
// scatterer (shape, materials and orientation), on the wavelength and on the
// origin of the expansions: it is the complete description of the scatterer as
// seen from outside its circumscribed sphere. For a sphere centered at the
// origin, "T" is diagonal, and its entries are the Mie coefficients of P17,
// "-b_n" for the "M" functions and "-a_n" for the "N" functions, the same for
// all m: a sphere does not mix the multipoles. A non-spherical scatterer
// couples them, and "T" has off-diagonal entries: for the ellipsoid and the
// cylinder (both symmetric with respect to the three planes of coordinates), an
// incident VSWF of orders (n, m) also excites the orders n +- 2 and m +- 2 (see
// the driver). Once "T" is known, the response to any incident field (plane
// waves of all directions and polarizations, beams, dipoles) follows from the
// expansion of that field, without any new finite element computation; it is
// also the building block of the multiple scattering codes for clusters of
// particles (e.g. treams, SMUTHI, MSTM), in which the field scattered by each
// particle is the incident field of the others. The column j of "T" is the
// response to the j-th regular VSWF with a unit amplitude: computing "T"
// amounts to solving "2 p_max" scattering problems.
//
// Regular VSWFs as sources. The regular VSWFs, "Mnm[1, n, m, XYZ[], k]" and
// "Nnm[1, n, m, XYZ[], k]" ("RgM_p" and "RgN_p"), have the spherical Bessel
// function "j_n" as radial function. Since "j_n = (h_n + h_n^-) / 2", with
// the outgoing spherical Hankel function "h_n = j_n + i y_n" of the scattered
// fields and the incoming one "h_n^- = j_n - i y_n" (with the time dependence
// exp(-i omega t)), a regular VSWF is a stationary (standing) spherical wave:
// the superposition of a spherical wave converging towards the origin and of
// the same wave diverging from it, with equal amplitudes 1/2. Unlike the
// outgoing VSWFs (singular at the origin, through "y_n", as the field of a
// multipole source located there), the regular VSWFs are finite everywhere,
// and they satisfy the vector wave equation of the background everywhere,
// without any source: exactly as the plane wave of P17 (itself a sum of
// regular VSWFs, see P17), each one is an admissible incident field. Near the
// origin, "j_n(k r)" behaves as "(k r)^n": "RgN_p" of order "n = 1" is an
// almost uniform electric field (the excitation of an electric dipole),
// "RgM_p" of order 1 vanishes at the origin but its curl, the magnetic field,
// is almost uniform (the excitation of a magnetic dipole), and the higher
// orders excite the higher multipoles. As in P17, the incident field is only
// evaluated in the scatterer, where it defines the source of the scattered
// field.
//
// Scattering problems. Each column is computed with the scattered field
// formulation of photonics tutorials P05 and P11: the incident field "E_inc"
// is a regular VSWF ("RgM_p" for the column "j = p", "RgN_p" for the column
// "j = p_max + p"), with a unit amplitude, and the scattered field "E_s"
// satisfies
//
//   - curl(nu curl E_s) + k0^2 epsr E_s + k0^2 (epsr - epsr_bg) E_inc = 0,
//
// the source being supported by the scatterer. The domain is a ball of radius
// "r_pml" around the scatterer, surrounded by the spherical PML of photonics
// tutorial P17.
//
// Projection on a sphere (formula 1). The column j of "T" is the vector of the
// coefficients of the multipole expansion of "E_s", computed by the
// projection on the VSHs of photonics tutorial P17, on the sphere S of radius
// "R = r_pml" (the inner boundary of the PML), which belongs to the mesh, with
// "x = k R":
//
//   f_p^h = 1 / (R^2 h_n(x)) int_S E_s . Conj[X_p] dS,
//   f_p^e = x / (R^2 (x h_n(x))') int_S E_s . Conj[Z_p] dS.
//
// Only the tangential components of "E_s" on the sphere are involved: they
// are continuous with edge elements, and defined on the triangles of the
// sphere (whose edges belong to the support of the function space, as the
// interface of P05). This formula only uses the field outside the scatterer:
// it applies to any scatterer, e.g. a perfect conductor.
//
// Volume integral (formula 2). The scattered field is also the field radiated
// in the background by the polarization currents of the scatterer, "E_s(r) =
// int G(r, r') k0^2 (epsr - epsr_bg) E(r') dr'", where "E = E_inc + E_s" is
// the total field and "G" the dyadic Green function of the background, whose
// expansion on the VSWFs reads, for "|r| > |r'|",
//
//   G(r, r') = i k sum_p (M_p(r) Conj[RgM_p(r')] + N_p(r) Conj[RgN_p(r')]).
//
// (For a real "k", "Conj[RgM_p]" is "RgM_p" with a conjugate angular part.)
// Hence
//
//   f_p^h = i k k0^2 int_Scatterer (epsr - epsr_bg) E . Conj[RgM_p] dV,
//   f_p^e = i k k0^2 int_Scatterer (epsr - epsr_bg) E . Conj[RgN_p] dV.
//
// This is the formula of the volume integral methods, and the counterpart of
// the optical theorem in volume form of photonics tutorial P03: only the field
// in the scatterer is needed.
//
// Average over the radii (formula 3). Formula 1 holds on any sphere of radius
// "r" between the circumscribed sphere (radius "r_circ") and the PML, and
// gives the same coefficients for each: their average over these radii, with
// a weight "g(r)" of integral 1 (an arch of sine), is a volume integral over
// the background (with "dV = dr dS", "dS" the area element of the sphere of
// radius r),
//
//   f_p^h = int_Background g(r) / (r^2 h_n(k r)) E_s . Conj[X_p] dV,
//   f_p^e = int_Background g(r) / (r^2 (x h_n(x))' / x) E_s . Conj[Z_p] dV,
//
// with "x = k r" in the second formula. The weight vanishes inside the
// circumscribed sphere, where the multipole expansion does not hold (between
// the scatterer and that sphere), and in the PML: whatever the shape of the
// scatterer, only the shell between "r_circ" and "r_pml", entirely in the
// background, contributes. The circumscribed sphere need not belong to the
// mesh: "r_circ" is only a number in "g", which vanishes continuously at both
// ends, so that the elements cut by the sphere "r = r_circ" are simply
// weighted at their Gauss points. As formula 1, this formula only uses the
// field outside the scatterer, and applies to any scatterer; it smooths the
// discretization error over the elements of the shell.
//
// The three formulas give the same T-matrix for the exact field; their
// differences reflect the discretization error (see the driver), as for the
// two efficiency formulas of photonics tutorial P14.
//
// One factorization, many right-hand sides. The "2 p_max" problems share the
// same matrix: only the right-hand side (the source) changes. As for the two
// polarizations of photonics tutorial P17, the Resolution assembles and
// factorizes the matrix once ("Generate" and "Solve"), then, for each of the
// other columns, assembles the right-hand side alone ("GenerateRightHandSide")
// and solves with the factorization of the first solve ("SolveAgain"); with
// many columns, the gain is now substantial. The incident VSWF of each solve is
// selected by the runtime variables "$type", "$n" and "$m", read by the source
// term at each assembly. The time of the first solve and the mean time of the
// others are displayed in the GUI.
//
// References. For a sphere, "T" is the diagonal matrix of the Mie coefficients
// (see above). For an ellipsoid, the driver compares "T" with the null-field
// method (extended boundary condition method, EBCM), a semi-analytical method
// based on the same VSWFs, and checks two properties of the T-matrix of any
// scatterer: reciprocity and, without losses, the conservation of energy.
// (Formula 2 is reciprocal to round-off whatever the mesh: the matrix of the
// weak form is symmetric, and the source of a column and the projection of
// formula 2 involve the same functions, "RgM_p" or "RgN_p" up to a conjugation
// of their angular parts. Reciprocity is a check of formulas 1 and 3 only.)
//
// Starting point for other models. T-matrices of single particles, for multiple
// scattering:
//  - particles of any shape (cylinders, cones, helices, clusters): the
//    scatterer in the .geo, its T-matrix then used by multiple-scattering codes
//    (e.g. treams) for arrays, metasurfaces or random media;
//  - orientation-averaged cross-sections of non-spherical particles (aerosols,
//    colloids, ice crystals): from the T-matrix, as in the driver;
//  - chiral particles (helices, twisted particles): circular dichroism from the
//    T-matrix, averaged over orientations.

Include "tmatrix_scattering_3D_common.pro";

Group {
  // Physical regions:
  Scatterer  = Region[ 1 ]; // the ellipsoid or the cylinder
  Background = Region[ 2 ];
  Pml        = Region[ 3 ];
  SphereProj = Region[ 10 ];

  // Abstract regions:
  //  - "Vol_Wav": overall domain (including the PML)
  //  - "Vol_Phys_Wav": physical domain (without the PML)
  //  - "Vol_Pml_Wav": PML
  //  - "Vol_Scat_Wav": scatterer, support of the source of the scattered
  //    field and of the integrals of formula 2
  //  - "Sur_Proj_Wav": sphere on which the scattered field is projected
  //    (formula 1), the inner boundary of the PML
  Vol_Phys_Wav = Region[ {Scatterer, Background} ];
  Vol_Pml_Wav  = Region[ {Pml} ];
  Vol_Wav      = Region[ {Vol_Phys_Wav, Vol_Pml_Wav} ];
  Vol_Scat_Wav = Region[ {Scatterer} ];
  Sur_Proj_Wav = Region[ {SphereProj} ];
}

Function {
  I[] = Complex[0, 1];
  k0 = 2 * Pi / lambda0;
  k_bg = k0 * n_bg;

  // Materials: scalars in the physical domain (as in photonics tutorial P05),
  // tensors in the PML:
  epsr[ Scatterer ]  = Complex[epsr_scat_re, epsr_scat_im];
  epsr[ Background ] = epsr_bg;
  nu[ Vol_Phys_Wav ] = 1;

  // Spherical PML of photonics tutorial P17, "epsr = epsr_bg L" and "nu =
  // L^-1", with "L = (r~^2 / (s r^2)) e_r e_r + s (I - e_r e_r)" and "r~ =
  // r_pml + s (r - r_pml)", written with the projections "P_r[] = e_r e_r" and
  // "P_t[] = I - e_r e_r":
  r[] = Norm[XYZ[]];
  P_r[] = SquDyadicProduct[XYZ[] / r[]];
  P_t[] = TensorDiag[1, 1, 1] - P_r[];
  s_pml[] = Complex[1, pml_sigma];
  r_t[] = r_pml + s_pml[] * (r[] - r_pml);
  epsr[ Vol_Pml_Wav ] = epsr_bg * (r_t[]^2 / (s_pml[] * r[]^2) * P_r[]
    + s_pml[] * P_t[]);
  nu[ Vol_Pml_Wav ] = s_pml[] * r[]^2 / r_t[]^2 * P_r[] + P_t[] / s_pml[];

  // Incident field of the current solve: the regular VSWF "RgM" ("$type ==
  // 0") or "RgN" ("$type == 1") of indices "($n, $m)", with a unit amplitude.
  // The runtime variables are set in the Resolution before each assembly:
  E_inc[] = ($type == 0) ? Mnm[1, $n, $m, XYZ[], k_bg]
                         : Nnm[1, $n, $m, XYZ[], k_bg];

  // For each index p (see above): the indices "(n, m)", the radial factors of
  // formula 1 at "x = k r_pml", "h_n(x)" and "(x h_n(x))' / x = h_(n-1)(x) - n
  // h_n(x) / x", those of formula 3 at "x = k r", and the conjugate functions
  // of the three formulas:
  x_pml = k_bg * r_pml;
  For p In {1 : p_max}
    n~{p} = Floor[Sqrt[p]];
    m~{p} = n~{p} * (n~{p} + 1) - p;
    h~{p}[] = Complex[JnSph[n~{p}, x_pml], YnSph[n~{p}, x_pml]];
    dh~{p}[] = Complex[JnSph[n~{p} - 1, x_pml], YnSph[n~{p} - 1, x_pml]]
      - n~{p} * h~{p}[] / x_pml;
    Xc~{p}[] = Conj[Xnm[n~{p}, m~{p}, X[], Y[], Z[]]];
    Zc~{p}[] = Conj[Znm[n~{p}, m~{p}, X[], Y[], Z[]]];
    RgMc~{p}[] = Conj[Mnm[1, n~{p}, m~{p}, XYZ[], k_bg]];
    RgNc~{p}[] = Conj[Nnm[1, n~{p}, m~{p}, XYZ[], k_bg]];
    hr~{p}[] = Complex[JnSph[n~{p}, k_bg * r[]], YnSph[n~{p}, k_bg * r[]]];
    dhr~{p}[] = Complex[JnSph[n~{p} - 1, k_bg * r[]],
                        YnSph[n~{p} - 1, k_bg * r[]]]
      - n~{p} * hr~{p}[] / (k_bg * r[]);
  EndFor
  // Weight of formula 3, an arch of sine of integral 1 between "r_circ" and
  // "r_pml":
  g_avg[] = (r[] > r_circ && r[] < r_pml) ?
    Pi / (2 * (r_pml - r_circ)) * Sin[Pi * (r[] - r_circ) / (r_pml - r_circ)] : 0;
}

// The sphere of formula 1 is included in the support of the scattered field,
// so that "E" can be evaluated on its elements (as the interface of photonics
// tutorial P05):
Group {
  Dom_Hcurl_E_Wav = Region[ {Vol_Wav, Sur_Proj_Wav} ];
}

FunctionSpace {
  // Hierarchical edge elements of photonics tutorial P11. On a curved mesh
  // ("geom_order" 2 or 3), these functions, defined on the reference
  // tetrahedron, are mapped by the curved geometrical transformation: the
  // order of the approximation is set by the functions, the curvature by the
  // mesh (see photonics tutorial P13 and GetDP tutorial 11). The curved
  // elements matter here: with straight ones, the errors on the T-matrix of
  // the sphere are about ten to fifty times larger (see the driver).
  { Name Hcurl_E_Wav; Type Form1;
    BasisFunction {
      { Name se; NameOfCoef ue; Function BF_HcurlLegendre; Order FE_order;
        Support Dom_Hcurl_E_Wav; }
    }
  }
}

Formulation {
  // Weak form of the scattered field formulation (see above), as in photonics
  // tutorial P12 with the source of P05; the natural condition of the weak
  // form applies on the outer boundary of the PML (see P05):
  { Name Maxwell_E; Type FemEquation;
    Quantity {
      { Name E; Type Local; NameOfSpace Hcurl_E_Wav; }
    }
    Equation {
      Integral { [ -nu[] * Dof{d E} , {d E} ];
        In Vol_Wav; }
      Integral { [ k0^2 * epsr[] * Dof{E} , {E} ];
        In Vol_Wav; }
      Integral { [ k0^2 * (epsr[] - epsr_bg) * E_inc[] , {E} ];
        In Vol_Scat_Wav; }
    }
  }
}

Resolution {
  { Name Wav_T_matrix;
    System {
      { Name Sys_Wav; NameOfFormulation Maxwell_E; Type Complex; }
    }
    Operation {
      // Files written column after column (see the PostOperations):
      DeleteFile["T_matrix_surf.txt"];
      DeleteFile["T_matrix_vol.txt"];
      DeleteFile["T_matrix_vol2.txt"];
      DeleteFile["E_scat.pos"];
      Evaluate[ $time_again = 0 ];

      // Loop over the columns of the T-matrix. This is a loop of the parser,
      // unrolled when the file is read (as the loops of GetDP tutorial 10): the
      // operations below are repeated "2 p_max" times, with "j" replaced by its
      // value.
      For j In {1 : 2 * p_max}
        // Incident VSWF of the column j:
        If(j <= p_max)
          Evaluate[ $type = 0, $n = n~{j}, $m = m~{j} ];
        Else
          Evaluate[ $type = 1, $n = n~{j - p_max}, $m = m~{j - p_max} ];
        EndIf

        // Assembly and factorization of the matrix for the first column; new
        // right-hand side and substitutions for the others:
        Evaluate[ $t0 = GetWallClockTime[] ];
        If(j == 1)
          Generate[Sys_Wav];
          Solve[Sys_Wav];
          Evaluate[ $time_first = GetWallClockTime[] - $t0 ];
        Else
          GenerateRightHandSide[Sys_Wav];
          SolveAgain[Sys_Wav];
          Evaluate[ $time_again = $time_again
            + (GetWallClockTime[] - $t0) / (2 * p_max - 1) ];
        EndIf

        // Column j of the T-matrix (three formulas), written to files, and
        // scattered field:
        PostOperation[Column];
        If(FLAG_FIELDS)
          PostOperation[Field~{j}];
        EndIf
      EndFor

      PostOperation[Solve_times];
    }
  }
}

PostProcessing {
  { Name Wav; NameOfFormulation Maxwell_E;
    Quantity {
      { Name E_scat; Value { Term { [ {E} ];
            In Sur_Proj_Wav; } } }
      // Coefficients of the outgoing VSWFs of index p: formula 1 (projection
      // on the sphere), formula 2 (volume integral over the scatterer) and
      // formula 3 (average over the radii):
      For p In {1 : p_max}
        { Name fh_surf~{p};
          Value { Integral { [ {E} * Xc~{p}[] / (r_pml^2 * h~{p}[]) ];
              In Sur_Proj_Wav; } } }
        { Name fe_surf~{p};
          Value { Integral { [ {E} * Zc~{p}[] / (r_pml^2 * dh~{p}[]) ];
              In Sur_Proj_Wav; } } }
        { Name fh_vol~{p};
          Value { Integral { [ I[] * k_bg * k0^2 * (epsr[] - epsr_bg)
                * ({E} + E_inc[]) * RgMc~{p}[] ];
              In Vol_Scat_Wav; } } }
        { Name fe_vol~{p};
          Value { Integral { [ I[] * k_bg * k0^2 * (epsr[] - epsr_bg)
                * ({E} + E_inc[]) * RgNc~{p}[] ];
              In Vol_Scat_Wav; } } }
        { Name fh_vol2~{p};
          Value { Integral { [ g_avg[] * {E} * Xc~{p}[] / (r[]^2 * hr~{p}[]) ];
              In Background; } } }
        { Name fe_vol2~{p};
          Value { Integral { [ g_avg[] * {E} * Zc~{p}[] / (r[]^2 * dhr~{p}[]) ];
              In Background; } } }
      EndFor
      // Global values from runtime variables (printed "OnPoint", see
      // photonics tutorial P03):
      { Name time_first; Value { Term { Type Global; [ $time_first ];
            In Vol_Wav; } } }
      { Name time_again; Value { Term { Type Global; [ $time_again ];
            In Vol_Wav; } } }
    }
  }
}

PostOperation {
  // Column of the T-matrix: one line "0 Re Im" per coefficient, "f^h" then
  // "f^e" (p = 1 ... p_max each), appended to the files ("File >"); after the
  // loop, each file holds the "(2 p_max)^2" entries, column after column (see
  // the driver):
  { Name Column; NameOfPostProcessing Wav;
    Operation {
      For p In {1 : p_max}
        Print[ fh_surf~{p}[Sur_Proj_Wav], OnGlobal, Format Table,
          File > "T_matrix_surf.txt" ];
      EndFor
      For p In {1 : p_max}
        Print[ fe_surf~{p}[Sur_Proj_Wav], OnGlobal, Format Table,
          File > "T_matrix_surf.txt" ];
      EndFor
      For p In {1 : p_max}
        Print[ fh_vol~{p}[Vol_Scat_Wav], OnGlobal, Format Table,
          File > "T_matrix_vol.txt" ];
      EndFor
      For p In {1 : p_max}
        Print[ fe_vol~{p}[Vol_Scat_Wav], OnGlobal, Format Table,
          File > "T_matrix_vol.txt" ];
      EndFor
      For p In {1 : p_max}
        Print[ fh_vol2~{p}[Background], OnGlobal, Format Table,
          File > "T_matrix_vol2.txt" ];
      EndFor
      For p In {1 : p_max}
        Print[ fe_vol2~{p}[Background], OnGlobal, Format Table,
          File > "T_matrix_vol2.txt" ];
      EndFor
    }
  }

  // Scattered field of each column on the sphere of formula 1, where its
  // multipolar structure is visible (one view per column, named after the
  // incident VSWF; a section of the volume could be printed with "OnSection",
  // at a higher cost). The names "Field~{j}" give one PostOperation per column
  // (see GetDP tutorial 10), each called once in the loop of the Resolution:
  For j In {1 : 2 * p_max}
    If(j <= p_max)
      name_inc = Sprintf("RgM(n = %g, m = %g)", n~{j}, m~{j});
    Else
      name_inc = Sprintf("RgN(n = %g, m = %g)", n~{j - p_max}, m~{j - p_max});
    EndIf
    { Name Field~{j}; NameOfPostProcessing Wav;
      Operation {
        Print[ E_scat, OnElementsOf Sur_Proj_Wav, File > "E_scat.pos",
          Name StrCat["Scattered field, incident ", name_inc] ];
      }
    }
  EndFor

  // Time of the solves, in text files and in the ONELAB GUI:
  { Name Solve_times; NameOfPostProcessing Wav;
    Operation {
      Print[ time_first, OnPoint {0, 0, 0}, Format ValueOnly,
        File "time_first.txt",
        SendToServer "7Solves/0First (assembly, factorization) [s]"{0} ];
      Print[ time_again, OnPoint {0, 0, 0}, Format ValueOnly,
        File "time_again.txt",
        SendToServer "7Solves/1Others (right-hand side, substitutions) [s]"{0} ];
    }
  }
}

// Options used when the model is run from the ONELAB GUI: "-solve" alone, the
// PostOperations being called in the loop of the Resolution:
DefineConstant[
  C_ = {"-solve", Name "GetDP/9ComputeCommand", Visible 1},
  P_ = {"", Name "GetDP/2PostOperationChoices", Visible 0}
];
