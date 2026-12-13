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
  // Diamond lattice of spheres (see "modes_photonic_crystal_diamond_3D.geo"):
  // face-centered cubic (fcc) lattice of lattice constant "a_lat" (the edge of
  // the cubic cell), with two spheres per primitive cell:
  a_lat = {1000, Min 10, Max 10000, Step 10,
    Name StrCat[pp1, "0Lattice constant a (edge of the cubic cell) [nm]"],
    Highlight "PaleTurquoise"}
  r_sph = {250, Min 1, Max 500, Step 1,
    Name StrCat[pp1, "1Sphere radius [nm]"], Highlight "PeachPuff"}

  // Bloch wavevector in the basis of the reciprocal lattice vectors of the fcc
  // lattice (see "modes_photonic_crystal_diamond_3D.pro"), "k_B = kappa_1 b1 +
  // kappa_2 b2 + kappa_3 b3" (here the point X):
  kappa_1 = {0, Min -1, Max 1, Step 0.05,
    Name StrCat[pp2, "0Bloch wavevector, component kappa_1 along b1"],
    Highlight "Khaki"}
  kappa_2 = {0.5, Min -1, Max 1, Step 0.05,
    Name StrCat[pp2, "1Bloch wavevector, component kappa_2 along b2"],
    Highlight "Khaki"}
  kappa_3 = {0.5, Min -1, Max 1, Step 0.05,
    Name StrCat[pp2, "2Bloch wavevector, component kappa_3 along b3"],
    Highlight "Khaki"}

  epsr_bg = {1, Min 1, Max 20, Step 0.1,
    Name StrCat[pp3, "0Background relative permittivity"],
    Highlight "PaleTurquoise"}
  epsr_sph = {11.56, Min 1, Max 20, Step 0.1,
    Name StrCat[pp3, "1Sphere relative permittivity"], Highlight "PeachPuff"}

  // Discretization and eigensolver, as in
  // "modes_photonic_crystal_cubic_3D_common.pro":
  freq_norm_max = {0.7, Min 0.1, Max 10, Step 0.1,
    Name StrCat[pp5, "0Highest normalized frequency of interest omega a over (2 Pi c)"]}
  nb_elem_wl = {4, Min 1, Max 100, Step 1,
    Name StrCat[pp5, "1Number of elements per wavelength (highest frequency)"]}
  FE_order = {2, Choices{0="0 (6 DOFs, Whitney)", 1="1 (12 DOFs)",
      2="2 (30 DOFs)", 3="3 (60 DOFs)"},
    Name StrCat[pp5, "2Finite element order"]}
  geom_order = {2, Choices{1="1 (straight)", 2="2 (curved)", 3="3 (curved)"},
    Name StrCat[pp5, "3Order of the mesh"]}
  // Order of the elements on which the eigenmodes are exported, as in the
  // simple cubic lattice:
  post_order = {1, Choices{1="1 (values at the vertices)", 2="2", 3="3"},
    Name StrCat[pp5, "9Order of the exported modes"]}
  Neig = {20, Min 1, Max 100, Step 1,
    Name StrCat[pp6, "0Number of eigenvalues"]}
  freq_norm_target = {0.3, Min 0.01, Max 10, Step 0.1,
    Name StrCat[pp6, "1Target normalized frequency omega a over (2 Pi c)"]}
  // The eigenvalues of the null space, "k0 = 0", are excluded (see
  // "modes_photonic_crystal_cubic_3D.pro"): only the bands above this
  // normalized frequency are sought, well below the lowest one computed by the
  // driver (about 0.1 next to Gamma):
  freq_norm_min = {1e-3, Min 1e-6, Max 1, Step 1e-3,
    Name StrCat[pp6,
      "2Lowest normalized frequency sought omega a over (2 Pi c)"]}
  // Relative tolerance of the eigensolver (see photonics tutorial P02):
  eig_tol = {1e-8, Min 1e-14, Max 1e-4, Step 1e-9,
    Name StrCat[pp6, "3Relative tolerance"]}
];
