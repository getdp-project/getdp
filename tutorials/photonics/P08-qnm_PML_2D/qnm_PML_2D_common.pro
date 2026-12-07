// Parameters shared by Gmsh and GetDP (see photonics tutorial P01): geometry,
// polarization, materials, PMLs, discretization and eigensolver (with the
// symmetry). All lengths are in nanometers (see photonics tutorial P01). The
// eigenvalue is "k0 = omega / c" (see photonics tutorial P04), and the
// frequencies are normalized by the radius of the cylinder: "omega r_scat /
// (2 Pi c) = k0 r_scat / (2 Pi)", i.e. the ratio of the radius to the
// wavelength in vacuum.

// see ONELAB menu and color conventions in P01
pp1 = "1Geometry/";
pp2 = "2Polarization/";
pp3 = "3Materials/";
pp4 = "4PML/";
pp5 = "5Discretization/";
pp6 = "6Eigensolver/";

DefineConstant[
  r_scat = {100, Min 10, Max 1000, Step 10,
    Name StrCat[pp1, "0Cylinder radius [nm]"], Highlight "PeachPuff"}
  // Size of the computational domain, centered on the cylinder and surrounded
  // by the PMLs, as in photonics tutorial P05: half-width of the square domain
  // (Cartesian PMLs) or radius of the circular domain (cylindrical PML). Unlike
  // a scattering problem, the field of a QNM grows with the distance to the
  // cylinder (see photonics tutorial P04): the PMLs are put close to it.
  r_dom = {400, Min 110, Max 5000, Step 10,
    Name StrCat[pp1, "1Half-width (Cartesian PMLs) or radius (cylindrical PML) of the domain [nm]"],
    Highlight "PaleTurquoise"}

  polarization = {0, Choices{0="E parallel (E = Ez z)", 1="H parallel (H = Hz z)"},
    Name StrCat[pp2, "0Polarization"], Highlight "Khaki"}

  epsr_bg = {1, Min 1, Max 10, Step 0.1,
    Name StrCat[pp3, "0Background relative permittivity"],
    Highlight "PaleTurquoise"}
  epsr_scat_re = {9, Min 1, Max 32, Step 0.1,
    Name StrCat[pp3, "1Cylinder relative permittivity (real part)"],
    Highlight "PeachPuff"}
  epsr_scat_im = {1, Min 0, Max 100, Step 0.1,
    Name StrCat[pp3, "2Cylinder relative permittivity (imaginary part)"],
    Highlight "PeachPuff"}

  // PMLs of photonics tutorial P05:
  pml_type = {0, Choices{0="Cartesian", 1="Cylindrical"},
    Name StrCat[pp4, "0PML type"], Highlight "Thistle"}
  // PML thickness, two wavelengths at the target frequency, twice that of the
  // other photonics tutorials, as in photonics tutorial P04: the QNMs below the
  // target frequency see a thinner PML, in their own wavelengths, and their
  // field, which grows exponentially away from the cylinder, is attenuated
  // more slowly in the PML (see photonics tutorial P04). With 10 elements per
  // wavelength and one wavelength of PML, the relative errors on the two
  // lowest QNMs of the quarter NN (normalized frequencies 0.19 and 0.21, for
  // the target 0.3) are 7e-5 and 1.3e-4; with two (and the stretching below),
  // 3e-7 and 3e-6, the error of the mesh (on a much finer one, 2e-10 and
  // 3e-10):
  h_pml_wl = {2, Min 0.05, Max 5, Step 0.05,
    Name StrCat[pp4, "2PML thickness [target wavelengths]"],
    Highlight "Thistle"}
  // Imaginary part "sigma" of the complex stretching "s = 1 + i sigma" (see
  // photonics tutorial P04), twice that of the other photonics tutorials. The
  // thicker PMLs have twice as many PML modes (see photonics tutorial P04):
  // with "sigma = 1", some of them lie close enough to the target for the
  // eigensolver to stall on them in the full domain ("SLEPc diverged"); a
  // stronger stretching rotates them further away from the real axis, hence
  // from the target. It increases the discrete reflection of the PMLs at the
  // higher frequencies (2e-5 on the QNM at 0.37 of the quarter NN, instead of
  // 7e-6 with "sigma = 1", with 10 elements per wavelength), which remains
  // below the error of the thinner PMLs on the lowest QNMs:
  pml_sigma = {2, Min 0.1, Max 10, Step 0.1,
    Name StrCat[pp4, "3PML stretching (imaginary part)"], Highlight "Thistle"}

  // The mesh is designed for the highest frequency of interest (see photonics
  // tutorial P02):
  freq_norm_max = {0.6, Min 0.05, Max 5, Step 0.05,
    Name StrCat[pp5, "0Highest normalized frequency of interest omega r_scat over (2 Pi c)"]}
  nb_elem_wl = {7, Min 1, Max 200, Step 1,
    Name StrCat[pp5, "1Number of elements per wavelength (highest frequency)"]}
  // Order of the elements, curved (isoparametric) or straight, as in
  // photonics tutorial P03 (see "qnm_PML_2D.pro"):
  FE_order = {2, Min 1, Max 8, Step 1,
    Name StrCat[pp5, "2Finite element order"]}
  FLAG_CURVED = {1, Choices{0="Straight",
      1="Curved (isoparametric up to order 4)"},
    Name StrCat[pp5, "3Elements"]}
  // Order of the Lagrange elements on which the eigenmodes are exported (see
  // the PostOperation in "qnm_PML_2D.pro"):
  post_order = {1, Choices{1="1 (values at the vertices)", 2="2", 3="3",
      4="4", 5="5", 6="6", 7="7", 8="8"},
    Name StrCat[pp5, "9Order of the exported modes"]}

  Neig = {50, Min 1, Max 200, Step 1,
    Name StrCat[pp6, "0Number of eigenvalues"]}
  freq_norm_target = {0.3, Min 0.01, Max 5, Step 0.01,
    Name StrCat[pp6, "1Target normalized frequency omega r_scat over (2 Pi c)"]}
  // Part of the domain computed, and conditions on the symmetry axes (see
  // "qnm_PML_2D.pro"):
  symmetry = {0, Choices{0="Full domain", 1="Half (y > 0)",
      2="Quarter (x > 0, y > 0)"},
    Name StrCat[pp6, "2Symmetry"]}
  bc_axis_x = {0, Choices{0="Dirichlet (u odd in y)", 1="Neumann (u even in y)"},
    Visible (symmetry >= 1),
    Name StrCat[pp6, "3Condition on the x-axis (y = 0)"]}
  bc_axis_y = {0, Choices{0="Dirichlet (u odd in x)", 1="Neumann (u even in x)"},
    Visible (symmetry == 2),
    Name StrCat[pp6, "4Condition on the y-axis (x = 0)"]}
  // Relative tolerance of the eigensolver (see photonics tutorial P02):
  eig_tol = {1e-8, Min 1e-14, Max 1e-4, Step 1e-9,
    Name StrCat[pp6, "5Relative tolerance"]}
];

// Refractive index of the background, and thickness of the PMLs in nanometers
// (in wavelengths in the background at the target frequency):
n_bg = Sqrt[epsr_bg];
pml_thickness = h_pml_wl * r_scat / (freq_norm_target * n_bg);
