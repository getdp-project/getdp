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
  // Simple cubic lattice of spheres (see
  // "modes_photonic_crystal_cubic_3D.geo"): a cubic cell of edge "a_lat", with
  // one sphere at its center, inside the cell ("r_sph < a_lat / 2"):
  a_lat = {1000, Min 10, Max 10000, Step 10,
    Name StrCat[pp1, "0Lattice constant a (edge of the cubic cell) [nm]"],
    Highlight "PaleTurquoise"}
  r_sph = {300, Min 1, Max 499, Step 1,
    Name StrCat[pp1, "1Sphere radius [nm]"], Highlight "PeachPuff"}

  // Bloch wavevector in the basis of the reciprocal lattice vectors (see
  // "modes_photonic_crystal_cubic_3D.pro"), "k_B = kappa_1 b1 + kappa_2 b2 +
  // kappa_3 b3" (here the point X):
  kappa_1 = {0.5, Min -1, Max 1, Step 0.05,
    Name StrCat[pp2, "0Bloch wavevector, component kappa_1 along b1"],
    Highlight "Khaki"}
  kappa_2 = {0, Min -1, Max 1, Step 0.05,
    Name StrCat[pp2, "1Bloch wavevector, component kappa_2 along b2"],
    Highlight "Khaki"}
  kappa_3 = {0, Min -1, Max 1, Step 0.05,
    Name StrCat[pp2, "2Bloch wavevector, component kappa_3 along b3"],
    Highlight "Khaki"}

  // With "epsr_sph = epsr_bg", the crystal is homogeneous: this is the
  // validation case of the empty lattice (see the .pro file):
  epsr_bg = {1, Min 1, Max 20, Step 0.1,
    Name StrCat[pp3, "0Background relative permittivity"],
    Highlight "PaleTurquoise"}
  epsr_sph = {11.56, Min 1, Max 20, Step 0.1,
    Name StrCat[pp3, "1Sphere relative permittivity"], Highlight "PeachPuff"}

  // The mesh is designed for the highest normalized frequency of interest (see
  // photonics tutorial P06):
  freq_norm_max = {0.7, Min 0.1, Max 10, Step 0.1,
    Name StrCat[pp5, "0Highest normalized frequency of interest omega a over (2 Pi c)"]}
  nb_elem_wl = {4, Min 1, Max 100, Step 1,
    Name StrCat[pp5, "1Number of elements per wavelength (highest frequency)"]}
  // Order of the hierarchical edge elements of photonics tutorial P11:
  FE_order = {2, Choices{0="0 (6 DOFs, Whitney)", 1="1 (12 DOFs)",
      2="2 (30 DOFs)", 3="3 (60 DOFs)"},
    Name StrCat[pp5, "2Finite element order"]}
  // Order of the geometrical elements of the mesh: 1 (straight elements), 2
  // or 3 (curved elements, which follow the sphere). In photonics tutorial
  // P03, the curved mesh simply has the order of the elements (the flag
  // FLAG_CURVED suffices). The hierarchical functions, nodal or edge ones,
  // keep their order on a curved mesh, which only maps them from the
  // reference tetrahedron: the order of the mesh is a parameter of its own,
  // independent of FE_order (see GetDP tutorial 11). The order 3 is slower
  // than the order 2, for frequencies that hardly change:
  geom_order = {2, Choices{1="1 (straight)", 2="2 (curved)", 3="3 (curved)"},
    Name StrCat[pp5, "3Order of the mesh"]}
  // Order of the elements on which the eigenmodes are exported (see the
  // PostOperation in "modes_photonic_crystal_cubic_3D.pro"):
  post_order = {1, Choices{1="1 (values at the vertices)", 2="2", 3="3"},
    Name StrCat[pp5, "9Order of the exported modes"]}

  // Eigensolver (see "modes_photonic_crystal_cubic_3D.pro" for the choice of
  // the target):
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
