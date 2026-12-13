// Parameters shared by Gmsh and GetDP (see photonics tutorial P01): geometry,
// wavelength, materials, PMLs, discretization and eigensolver (with the
// symmetry). All lengths are in nanometers (see photonics tutorial P01).

// see ONELAB menu and color conventions in P01
pp1 = "1Geometry/";
pp2 = "2Wavelength/";
pp3 = "3Materials/";
pp4 = "4PML/";
pp5 = "5Discretization/";
pp6 = "6Eigensolver/";

DefineConstant[
  // Open waveguide (see "guided_modes_waveguide_2p5D.geo"), the chalcogenide
  // waveguide of Demésy and Renversez (see the .pro file): a rectangular core
  // of Se4 glass on a spacer of Se2 glass, on a silicon substrate, in air, at
  // the wavelength 7.7 micrometers (the relative permittivities 7.1824, 6.2001
  // and 11.69024481 of the paper are the squares of the indices below); or
  // closed waveguide: the core alone, with perfectly conducting (PEC) walls:
  guide_type = {0, Choices{0="Open (strip on a spacer on a substrate, PMLs)",
      1="Closed (rectangular, PEC walls)"},
    Name StrCat[pp1, "0Waveguide"]}
  w_core = {14000, Min 10, Max 50000, Step 10,
    Name StrCat[pp1, "1Core width [nm]"], Highlight "PeachPuff"}
  h_core = {2200, Min 10, Max 20000, Step 10,
    Name StrCat[pp1, "2Core height [nm]"], Highlight "PeachPuff"}
  h_spacer = {5300, Min 10, Max 20000, Step 10, Visible (guide_type == 0),
    Name StrCat[pp1, "3Spacer thickness [nm]"], Highlight "LightBlue1"}
  h_subs = {1000, Min 10, Max 20000, Step 10, Visible (guide_type == 0),
    Name StrCat[pp1, "4Substrate thickness (above the PML) [nm]"],
    Highlight "LightSteelBlue1"}
  h_super = {3000, Min 10, Max 20000, Step 10, Visible (guide_type == 0),
    Name StrCat[pp1, "5Superstrate thickness above the core [nm]"],
    Highlight "PaleTurquoise"}

  lambda0 = {7700, Min 100, Max 20000, Step 10,
    Name StrCat[pp2, "0Wavelength in vacuum [nm]"], Highlight "Khaki"}

  n_core = {2.68, Min 1, Max 5, Step 0.01,
    Name StrCat[pp3, "0Core refractive index"], Highlight "PeachPuff"}
  n_spacer = {2.49, Min 1, Max 5, Step 0.01, Visible (guide_type == 0),
    Name StrCat[pp3, "1Spacer refractive index"], Highlight "LightBlue1"}
  n_subs = {3.4191, Min 1, Max 5, Step 0.01, Visible (guide_type == 0),
    Name StrCat[pp3, "2Substrate refractive index"],
    Highlight "LightSteelBlue1"}
  n_super = {1, Min 1, Max 5, Step 0.01, Visible (guide_type == 0),
    Name StrCat[pp3, "3Superstrate refractive index"],
    Highlight "PaleTurquoise"}

  // Cartesian PMLs of photonics tutorial P05 around the cross-section, whose
  // thickness is given in wavelengths of the medium each one continues (see
  // below):
  dist_pml_x = {5000, Min 10, Max 20000, Step 10, Visible (guide_type == 0),
    Name StrCat[pp4, "1Distance between the core and the lateral PMLs [nm]"],
    Highlight "Thistle"}
  h_pml_wl = {1, Min 0.1, Max 10, Step 0.1, Visible (guide_type == 0),
    Name StrCat[pp4, "2PML thickness [wavelengths]"], Highlight "Thistle"}
  pml_sigma = {1, Min 0.1, Max 10, Step 0.1, Visible (guide_type == 0),
    Name StrCat[pp4, "3PML stretching (imaginary part)"], Highlight "Thistle"}

  nb_elem_wl = {10, Min 1, Max 200, Step 1,
    Name StrCat[pp5, "0Number of elements per wavelength"]}
  // Minimum number of elements along the height of the core (thin cores):
  nb_elem_core = {6, Min 1, Max 100, Step 1,
    Name StrCat[pp5, "1Minimum number of elements along the core height"]}
  // Finite elements of the transverse and longitudinal parts of the field
  // (see the .pro file):
  FE_order = {3, Choices{1="1 (edge order 0, nodal order 1)",
      2="2 (edge order 1, nodal order 2)", 3="3 (edge order 2, nodal order 3)",
      4="4 (edge order 3, nodal order 4)", 5="5 (edge order 4, nodal order 5)",
      6="6 (edge order 5, nodal order 6)", 7="7 (edge order 6, nodal order 7)",
      8="8 (edge order 7, nodal order 8)"},
    Name StrCat[pp5, "2Finite elements"]}
  // Order of the Lagrange elements on which the modes are exported (see the
  // PostOperation in "guided_modes_waveguide_2p5D.pro"):
  post_order = {1, Choices{1="1 (values at the vertices)", 2="2", 3="3",
      4="4", 5="5", 6="6", 7="7", 8="8"},
    Name StrCat[pp5, "9Order of the exported modes"]}

  Neig = {10, Min 1, Max 200, Step 1,
    Name StrCat[pp6, "0Number of eigenvalues"]}
  neff_target_re = {2.6, Min 0.01, Max 5, Step 0.01,
    Name StrCat[pp6, "1Target effective index"]}
  // The two forms of the eigenvalue problem (see the .pro file):
  formulation = {1, Choices{0="Quadratic in beta", 1="Linear in beta^2"},
    Name StrCat[pp6, "2Eigenvalue problem"]}
  // Part of the cross-section in the computational domain, and condition on
  // the symmetry axis x = 0 (see "guided_modes_waveguide_2p5D.pro"):
  symmetry = {1, Choices{0="Full cross-section", 1="Half (x > 0)"},
    Name StrCat[pp6, "3Symmetry"]}
  bc_axis = {0, Choices{0="Dirichlet (PEC wall: Ex even, Ey and Ez odd)",
      1="Neumann (PMC wall: Ex odd, Ey and Ez even)"},
    Visible (symmetry == 1),
    Name StrCat[pp6, "4Condition on the axis x = 0"]}
  // Relative tolerance of the eigensolver (see photonics tutorial P02):
  eig_tol = {1e-8, Min 1e-14, Max 1e-4, Step 1e-9,
    Name StrCat[pp6, "5Relative tolerance"]}
];

// Thickness of the PMLs ("h_pml_wl" wavelengths of the superstrate above, of
// the substrate below, and of the medium of largest wavelength along the sides,
// where the PMLs border all the layers), and positions of the layers (the top
// of the core is the line y = 0, see "guided_modes_waveguide_2p5D.geo"):
pml_thickness_super = h_pml_wl * lambda0 / n_super;
pml_thickness_subs = h_pml_wl * lambda0 / n_subs;
n_min = (n_super < n_spacer) ? n_super : n_spacer;
n_min = (n_subs < n_min) ? n_subs : n_min;
pml_thickness_x = h_pml_wl * lambda0 / n_min;
y_spacer = -h_core;
y_subs = -h_core - h_spacer;
y_bottom = -h_core - h_spacer - h_subs;
x_dom = w_core / 2 + dist_pml_x;
