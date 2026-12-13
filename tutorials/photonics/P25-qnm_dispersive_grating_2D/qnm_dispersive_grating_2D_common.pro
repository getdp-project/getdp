// Parameters shared by Gmsh and GetDP (see photonics tutorial P01): geometry,
// Bloch wave, materials, PMLs, discretization and eigensolver. All lengths are
// in nanometers (see photonics tutorial P01). The frequencies are normalized
// by "2 Pi c / period": "omega period / (2 Pi c)" (see the .pro file).

// see ONELAB menu and color conventions in P01
pp1 = "1Geometry/";
pp2 = "2Bloch wave/";
pp3 = "3Materials/";
pp4 = "4PML/";
pp5 = "5Discretization/";
pp6 = "6Eigensolver/";

DefineConstant[
  // Grating of period "period" along x, made of square rods of side
  // "side_rod", in a background (see "qnm_dispersive_grating_2D.geo"). The
  // values of the paper of the .pro file: "side_rod = 0.806 period".
  period = {300, Min 10, Max 2000, Step 10,
    Name StrCat[pp1, "0Period [nm]"], Highlight "PaleTurquoise"}
  side_rod = {241.8, Min 1, Max 299, Step 1,
    Name StrCat[pp1, "1Side of the square rod [nm]"], Highlight "PeachPuff"}

  // Bloch wavenumber "alpha" along x (see photonics tutorial P06), normalized
  // by "Pi / period" (the edge of the first Brillouin zone); its default is
  // that of the reference eigenvalue of the paper (see the .pro file):
  alpha_norm = {0.75, Min 0, Max 1, Step 0.05,
    Name StrCat[pp2, "0Normalized Bloch wavenumber alpha period over Pi"],
    Highlight "Khaki"}

  epsr_bg = {1, Min 1, Max 20, Step 0.1,
    Name StrCat[pp3, "0Background relative permittivity"],
    Highlight "PaleTurquoise"}
  // Drude permittivity of the rod (see the .pro file), with the normalized
  // frequencies "omega_d period / (2 Pi c)" and "gamma_d period / (2 Pi c)":
  // the values of the paper.
  eps_inf = {1, Min 1, Max 20, Step 0.1,
    Name StrCat[pp3, "1Rod (Drude), permittivity at infinite frequency"],
    Highlight "PeachPuff"}
  freq_norm_d = {1.1, Min 0.01, Max 10, Step 0.01,
    Name StrCat[pp3,
      "2Rod (Drude), plasma frequency omega_d period over (2 Pi c)"],
    Highlight "PeachPuff"}
  freq_norm_gamma = {0.05, Min 0, Max 1, Step 0.01,
    Name StrCat[pp3, "3Rod (Drude), damping gamma_d period over (2 Pi c)"],
    Highlight "PeachPuff"}

  // Cartesian PMLs above and below the grating (see photonics tutorial P10),
  // with a constant stretching "s = 1 + i pml_sigma" along y. Distance to the
  // rod and thickness in periods: one and three periods, as in the paper.
  dist_pml = {1, Min 0.1, Max 5, Step 0.1,
    Name StrCat[pp4, "0Distance from the rod to the PMLs [periods]"],
    Highlight "Thistle"}
  h_pml = {3, Min 0.1, Max 10, Step 0.1,
    Name StrCat[pp4, "1PML thickness [periods]"], Highlight "Thistle"}
  pml_sigma = {1, Min 0.1, Max 10, Step 0.1,
    Name StrCat[pp4, "2PML stretching (imaginary part)"], Highlight "Thistle"}

  // Mesh size "period / nb_elem_period" in the background and the PMLs, and
  // half of it at the boundary of the rod. The permittivity of the rod depends
  // on the eigenvalue: the mesh cannot be designed for a wavelength in the
  // rod, as in the direct problems.
  // (at least 3: the structured mesh of the .geo file needs it)
  nb_elem_period = {6, Min 3, Max 120, Step 1,
    Name StrCat[pp5, "0Number of elements per period"]}
  // Order of the hierarchical finite elements (see the .pro file): edge
  // elements of order 1 or 2 for the electric field, as in photonics tutorial
  // P11, and nodal elements one order higher for the magnetic field:
  FE_order = {2, Choices{1="1 (edge order 1, nodal order 2)",
      2="2 (edge order 2, nodal order 3)"},
    Name StrCat[pp5, "1Finite element order"]}
  // Mesh of the boundary of the rod (see the .geo file): structured and
  // symmetric with respect to it, as required by the change of sign of the
  // permittivity across it, or unstructured:
  FLAG_MESH_STRUCTURED = {1,
    Choices{0="Unstructured", 1="Structured and symmetric"},
    Name StrCat[pp5, "2Mesh at the boundary of the rod"]}
  // Order of the elements on which the eigenmodes are exported (see the
  // PostOperation in "qnm_dispersive_grating_2D.pro"):
  post_order = {1, Choices{1="1 (values at the vertices)", 2="2", 3="3"},
    Name StrCat[pp5, "9Order of the exported modes"]}

  // The five formulations of the paper (see the .pro file):
  formulation = {2, Choices{0="Aux-E (auxiliary field, quadratic)",
      1="PEP-E (polynomial, cubic)", 2="NEP-E (rational)",
      3="Lag-E (Lagrange multiplier, cubic)", 4="PEP-h (H parallel, quartic)"},
    Name StrCat[pp6, "0Formulation"]}
  Neig = {1, Min 1, Max 500, Step 1,
    Name StrCat[pp6, "1Number of eigenvalues"]}
  // The eigenvalues closest to the target are computed, among those of the
  // region of interest of the complex plane, a rectangle of normalized
  // frequencies (see the .pro file). The default target is the reference
  // eigenvalue of the paper:
  freq_norm_target_re = {0.2598, Min 0, Max 10, Step 0.01,
    Name StrCat[pp6, "2Target normalized frequency, real part"]}
  freq_norm_target_im = {-0.0077, Min -10, Max 0, Step 0.01,
    Name StrCat[pp6, "3Target normalized frequency, imaginary part"]}
  freq_norm_min_re = {0.0005, Min 0, Max 10, Step 0.01,
    Name StrCat[pp6, "4Region of interest/0Lowest real part"]}
  freq_norm_max_re = {4, Min 0, Max 10, Step 0.01,
    Name StrCat[pp6, "4Region of interest/1Highest real part"]}
  freq_norm_min_im = {-0.1, Min -10, Max 0, Step 0.01,
    Name StrCat[pp6, "4Region of interest/2Lowest imaginary part"]}
  freq_norm_max_im = {0, Min -10, Max 0, Step 0.01,
    Name StrCat[pp6, "4Region of interest/3Highest imaginary part"]}
  // Relative tolerance of the eigensolver: the convergence study of the driver
  // needs more than the default (1e-6) of GetDP:
  eig_tol = {1e-10, Min 1e-14, Max 1e-4, Step 1e-10,
    Name StrCat[pp6, "5Relative tolerance"]}
  // The eigenmodes can be skipped (in the dispersion relation of the driver,
  // for instance, where only the eigenvalues are needed):
  FLAG_PRINT_MODES = {1, Choices{0, 1},
    Name StrCat[pp6, "6Print the eigenmodes"]}
];

// Coordinate y of the PMLs (the rod is centered at the origin):
y_pml = side_rod / 2 + dist_pml * period;
y_out = y_pml + h_pml * period;

// Bloch wavenumber:
alpha = alpha_norm * Pi / period;
