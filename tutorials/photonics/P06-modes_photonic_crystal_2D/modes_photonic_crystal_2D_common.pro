// Parameters shared by Gmsh and GetDP (see photonics tutorial P01): geometry,
// Bloch wave, materials, discretization and eigensolver. All lengths are in
// nanometers (see photonics tutorial P01).

// see ONELAB menu and color conventions in P01
pp1 = "1Geometry/";
pp2 = "2Bloch wave/";
pp3 = "3Materials/";
pp5 = "5Discretization/";
pp6 = "6Eigensolver/";

DefineConstant[
  period = {300, Min 10, Max 2000, Step 10,
    Name StrCat[pp1, "0Period of the square lattice [nm]"],
    Highlight "PaleTurquoise"}
  r_rod = {60, Min 1, Max 149, Step 1,
    Name StrCat[pp1, "1Rod radius [nm]"], Highlight "PeachPuff"}

  polarization = {0, Choices{0="E parallel (E = Ez z)", 1="H parallel (H = Hz z)"},
    Name StrCat[pp2, "0Polarization"], Highlight "Khaki"}
  // Components of the Bloch wavevector, normalized by "Pi / period" (the edge
  // of the first Brillouin zone):
  k_bloch_x_norm = {0.5, Min -1, Max 1, Step 0.05,
    Name StrCat[pp2, "1Normalized Bloch wavevector, x component kx a over Pi"],
    Highlight "Khaki"}
  k_bloch_y_norm = {0, Min -1, Max 1, Step 0.05,
    Name StrCat[pp2, "2Normalized Bloch wavevector, y component ky a over Pi"],
    Highlight "Khaki"}

  epsr_bg = {1, Min 1, Max 20, Step 0.1,
    Name StrCat[pp3, "0Background relative permittivity"],
    Highlight "PaleTurquoise"}
  epsr_rod = {8.9, Min 1, Max 20, Step 0.1,
    Name StrCat[pp3, "1Rod relative permittivity"], Highlight "PeachPuff"}

  // The mesh is designed for the highest normalized frequency of interest (see
  // photonics tutorial P02):
  freq_norm_max = {0.8, Min 0.1, Max 10, Step 0.1,
    Name StrCat[pp5, "0Highest normalized frequency of interest omega a over (2 Pi c)"]}
  nb_elem_wl = {10, Min 1, Max 200, Step 1,
    Name StrCat[pp5, "1Number of elements per wavelength (highest frequency)"]}
  // Order of the curved elements, isoparametric up to order 4 (see
  // "modes_photonic_crystal_2D.pro"):
  FE_order = {2, Min 1, Max 8, Step 1,
    Name StrCat[pp5, "2Finite element order"]}
  // Order of the Lagrange elements on which the eigenmodes are exported (see
  // the PostOperation in "modes_photonic_crystal_2D.pro"):
  post_order = {1, Choices{1="1 (values at the vertices)", 2="2", 3="3",
      4="4", 5="5", 6="6", 7="7", 8="8"},
    Name StrCat[pp5, "9Order of the exported modes"]}

  Neig = {8, Min 1, Max 100, Step 1,
    Name StrCat[pp6, "0Number of eigenvalues"]}
  // The target must not be exactly zero (see photonics tutorial P02):
  freq_norm_target = {0.1, Min 0.01, Max 10, Step 0.1,
    Name StrCat[pp6, "1Target normalized frequency omega a over (2 Pi c)"]}
  // Relative tolerance of the eigensolver (see photonics tutorial P02):
  eig_tol = {1e-8, Min 1e-14, Max 1e-4, Step 1e-9,
    Name StrCat[pp6, "2Relative tolerance"]}
];

// Bloch wavevector:
k_bloch_x = k_bloch_x_norm * Pi / period;
k_bloch_y = k_bloch_y_norm * Pi / period;
