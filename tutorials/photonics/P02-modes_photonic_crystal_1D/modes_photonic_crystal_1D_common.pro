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
  // Thicknesses of the two layers:
  thick_a = {1000, Min 10, Max 2000, Step 10,
    Name StrCat[pp1, "0Thickness of layer A [nm]"], Highlight "PaleTurquoise"}
  thick_b = {700, Min 10, Max 2000, Step 10,
    Name StrCat[pp1, "1Thickness of layer B [nm]"], Highlight "PeachPuff"}

  // Normalized Bloch wavenumber "kB d / Pi" in the first Brillouin zone:
  k_bloch_norm = {0.1, Min 0, Max 1, Step 0.05,
    Name StrCat[pp2, "0Normalized Bloch wavenumber kB d over Pi"], Highlight "Khaki"}

  // Relative permittivities of the two layers:
  epsr_a = {2.25, Min 1, Max 20, Step 0.1,
    Name StrCat[pp3, "0Layer A relative permittivity"],
    Highlight "PaleTurquoise"}
  epsr_b = {4, Min 1, Max 20, Step 0.1,
    Name StrCat[pp3, "1Layer B relative permittivity"], Highlight "PeachPuff"}

  // Discretization and eigensolver parameters:
  freq_norm_max = {3, Min 0.1, Max 10, Step 0.1,
    Name StrCat[pp5, "0Highest normalized frequency of interest omega d over (2 Pi c)"]}
  nb_elem_wl = {10, Min 1, Max 200, Step 1,
    Name StrCat[pp5, "1Number of elements per wavelength (highest frequency)"]}
  FE_order = {2, Min 1, Max 8, Step 1,
    Name StrCat[pp5, "2Finite element order"]}
  // Order of the Lagrange elements on which the eigenmodes are exported (see
  // the PostOperation in "modes_photonic_crystal_1D.pro"):
  post_order = {1, Choices{1="1 (values at the vertices)", 2="2", 3="3",
      4="4", 5="5", 6="6", 7="7", 8="8"},
    Name StrCat[pp5, "9Order of the exported modes"]}

  Neig = {6, Min 1, Max 100, Step 1,
    Name StrCat[pp6, "0Number of eigenvalues"]}
  // The target must not be exactly zero: for "kB = 0", "k0 = 0" is an
  // eigenvalue (constant eigenmode), and the shifted operator would be
  // singular:
  freq_norm_target = {0.1, Min 0.01, Max 10, Step 0.1,
    Name StrCat[pp6, "1Target normalized frequency omega d over (2 Pi c)"]}
  // Relative tolerance of the eigensolver. GetDP sets 1e-6: the eigenvalues
  // closest to the target then converge far beyond it, but the farthest ones
  // of a large set only to about 1e-6, and they differ by as much from one
  // number of MPI ranks to another:
  eig_tol = {1e-8, Min 1e-14, Max 1e-4, Step 1e-9,
    Name StrCat[pp6, "2Relative tolerance"]}
];

// Period of the crystal and Bloch wavenumber
d  = thick_a + thick_b;
k_bloch = k_bloch_norm * Pi / d;
