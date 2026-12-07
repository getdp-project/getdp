// Parameters shared by Gmsh and GetDP (see photonics tutorial P01): geometry
// (with the twist), wavelength, materials, PML, discretization and
// eigensolver. All lengths are in nanometers (see photonics tutorial P01).

// see ONELAB menu and color conventions in P01
pp1 = "1Geometry/";
pp2 = "2Wavelength/";
pp3 = "3Materials/";
pp4 = "4PML/";
pp5 = "5Discretization/";
pp6 = "6Eigensolver/";

DefineConstant[
  // Microstructured fiber of Nicolet et al. (see the .pro file): six air holes
  // around the axis, in silica. The hexagonal "core" is the silica
  // between the holes (a region of the mesh, where the energy of the modes is
  // measured):
  d_hole = {5000, Min 100, Max 6000, Step 100,
    Name StrCat[pp1, "0Hole diameter [nm]"], Highlight "PeachPuff"}
  pitch = {6750, Min 1000, Max 10000, Step 50,
    Name StrCat[pp1, "1Distance between the axis and the hole centers [nm]"],
    Highlight "PeachPuff"}
  r_core = {4000, Min 100, Max 6000, Step 100,
    Name StrCat[pp1, "2Circumradius of the hexagonal core [nm]"],
    Highlight "PaleTurquoise"}
  // Twist rate (angle of rotation of the cross-section per unit length, see
  // the .pro file), in radians per millimeter: by default 50 rad/mm (50 000
  // rad/m, a twist period of 2 Pi / alpha = 126 micrometers), the strong twist
  // of the field map of Fig. 4 of the paper (see the .pro file); the driver
  // studies the weak twists, from 0 to 3 rad/mm (a period of 2.1 mm at 3
  // rad/mm):
  alpha_mm = {50, Min 0, Max 50, Step 0.25,
    Name StrCat[pp1, "3Twist rate alpha [rad per mm]"], Highlight "PeachPuff"}

  lambda0 = {1550, Min 400, Max 2000, Step 10,
    Name StrCat[pp2, "0Wavelength in vacuum [nm]"], Highlight "Khaki"}

  n_silica = {1.444024, Min 1, Max 4, Step 0.001,
    Name StrCat[pp3, "0Silica refractive index"], Highlight "PaleTurquoise"}

  // Silica cladding up to r_pml, then the PML up to r_out. Unlike the other
  // photonics tutorials (one wavelength), the PML is 20 micrometers thick, the
  // leaky modes decaying slowly in the cladding (the paper places it from 30
  // to 40 micrometers, see the .pro file):
  r_pml = {15000, Min 5000, Max 50000, Step 1000,
    Name StrCat[pp4, "1Inner radius of the PML [nm]"], Highlight "Thistle"}
  r_out = {35000, Min 10000, Max 100000, Step 1000,
    Name StrCat[pp4, "2Outer radius of the PML [nm]"], Highlight "Thistle"}

  // Cylindrical PML of photonics tutorial P05, twisted with the fiber (see the
  // .pro file), with the stretching "s = pml_re + i pml_sigma":
  pml_re = {1, Min 0.1, Max 10, Step 0.1,
    Name StrCat[pp4, "3PML stretching (real part)"], Highlight "Thistle"}
  pml_sigma = {2, Min 0.1, Max 10, Step 0.1,
    Name StrCat[pp4, "4PML stretching (imaginary part)"], Highlight "Thistle"}

  // Number of elements per wavelength in silica, in the core and the holes;
  // the elements grow to 2 times this size at r_pml (for the spiral arms
  // radiated into the cladding at strong twist, see the .pro file) and 10
  // times at r_out:
  nb_elem_wl = {4, Min 1, Max 50, Step 1,
    Name StrCat[pp5, "0Number of elements per wavelength (core)"]}
  // Finite elements of photonics tutorial P16:
  FE_order = {3, Choices{1="1 (edge order 0, nodal order 1)",
      2="2 (edge order 1, nodal order 2)", 3="3 (edge order 2, nodal order 3)",
      4="4 (edge order 3, nodal order 4)", 5="5 (edge order 4, nodal order 5)",
      6="6 (edge order 5, nodal order 6)", 7="7 (edge order 6, nodal order 7)",
      8="8 (edge order 7, nodal order 8)"},
    Name StrCat[pp5, "1Finite elements"]}
  // Order of the mesh (see photonics tutorial P13), 1 (straight), 2 or 3
  // (curved, following the holes and the PML), for any order of the elements:
  geom_order = {2, Choices{1="1 (straight)", 2="2 (curved)", 3="3 (curved)"},
    Name StrCat[pp5, "2Order of the mesh"]}
  // Order of the Lagrange elements on which the modes are exported (see the
  // PostOperation in "guided_modes_twisted_waveguide_2p5D.pro"):
  post_order = {1, Choices{1="1 (values at the vertices)", 2="2", 3="3",
      4="4", 5="5", 6="6", 7="7", 8="8"},
    Name StrCat[pp5, "9Order of the exported modes"]}

  Neig = {10, Min 1, Max 200, Step 1,
    Name StrCat[pp6, "0Number of eigenvalues"]}
  // Target of the eigensolver, complex for a leaky mode: the strongly leaky
  // mode of Table 1 and Fig. 4 of the paper at 50 rad/mm (n_eff = 1.43465 +
  // 9.70e-4 i, see the .pro file), which then comes first (with a real
  // target, the modes of the cladding, less leaky, would be closer to it);
  // 1.4388 + 0 i for the weak twists of the driver:
  neff_target_re = {1.43465, Min 1, Max 2, Step 0.0001,
    Name StrCat[pp6, "1Target effective index (real part)"]}
  neff_target_im = {9.7e-4, Min 0, Max 0.01, Step 1e-4,
    Name StrCat[pp6, "2Target effective index (imaginary part)"]}
  // Relative tolerance of the eigensolver (see photonics tutorial P02):
  eig_tol = {1e-8, Min 1e-14, Max 1e-4, Step 1e-9,
    Name StrCat[pp6, "3Relative tolerance"]}
];

// Twist rate in radians per nanometer, and mesh sizes:
alpha = alpha_mm * 1e-6;
lc_core = lambda0 / (n_silica * nb_elem_wl);
lc_pml = 2 * lc_core;
lc_out = 10 * lc_core;
