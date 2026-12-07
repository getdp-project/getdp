// Parameters shared by Gmsh and GetDP (see photonics tutorial P01): geometry,
// plane wave, materials, modal ports and discretization. All lengths are in
// nanometers (see photonics tutorial P01).

// see ONELAB menu and color conventions in P01
pp1 = "1Geometry/";
pp2 = "2Plane wave/";
pp3 = "3Materials/";
pp4 = "4Modal ports/";
pp5 = "5Discretization/";

DefineConstant[
  // One period of the grating of photonics tutorial P10: a rectangular rod on
  // a substrate, in the superstrate (see
  // "diffraction_grating_2D_modal_ports.geo"):
  period = {800, Min 10, Max 5000, Step 10,
    Name StrCat[pp1, "0Period [nm]"], Highlight "PaleTurquoise"}
  // With a fill factor of 1, the rod spans the whole period: it becomes a
  // layer, and the grating a slab on a substrate (see the .pro file):
  fill = {0.5, Min 0.05, Max 1, Step 0.05,
    Name StrCat[pp1, "1Fill factor (rod width over period)"],
    Highlight "PeachPuff"}
  h_rod = {200, Min 1, Max 2000, Step 10,
    Name StrCat[pp1, "2Rod height [nm]"], Highlight "PeachPuff"}
  // Distances from the rod to the modal ports, the top and bottom boundaries
  // of the domain (see the .pro file):
  h_super = {300, Min 10, Max 5000, Step 10,
    Name StrCat[pp1, "3Superstrate thickness above the rod [nm]"],
    Highlight "PaleTurquoise"}
  h_subs = {300, Min 10, Max 5000, Step 10,
    Name StrCat[pp1, "4Substrate thickness [nm]"], Highlight "LightSteelBlue1"}

  polarization = {0, Choices{0="E parallel (s, E = Ez z)", 1="H parallel (p, H = Hz z)"},
    Name StrCat[pp2, "0Polarization"], Highlight "Khaki"}
  lambda0 = {600, Min 100, Max 5000, Step 1,
    Name StrCat[pp2, "1Wavelength in vacuum [nm]"], Highlight "Khaki"}
  // Angle of the direction from which the plane wave comes, measured from the
  // y-axis (see the .pro file):
  theta0_deg = {20, Min -89, Max 89, Step 1,
    Name StrCat[pp2, "2Angle of incidence theta0 [deg]"], Highlight "Khaki"}

  epsr_super = {1, Min 1, Max 20, Step 0.1,
    Name StrCat[pp3, "0Superstrate relative permittivity"],
    Highlight "PaleTurquoise"}
  epsr_rod_re = {9, Min 1, Max 50, Step 0.1,
    Name StrCat[pp3, "1Rod relative permittivity (real part)"],
    Highlight "PeachPuff"}
  epsr_rod_im = {1, Min 0, Max 50, Step 0.1,
    Name StrCat[pp3, "2Rod relative permittivity (imaginary part)"],
    Highlight "PeachPuff"}
  epsr_subs = {2.25, Min 1, Max 20, Step 0.1,
    Name StrCat[pp3, "3Substrate relative permittivity"],
    Highlight "LightSteelBlue1"}

  // Unknown field: the field scattered by the rods, relative to the field of
  // the bare substrate (as in photonics tutorial P09), or the total field (as
  // in photonics tutorial P10), see the .pro file:
  FLAG_TOTAL = {0, Choices{0="Scattered field", 1="Total field"},
    Name StrCat[pp4, "0Formulation"]}
  // Highest diffraction order of the Rayleigh expansions of the modal ports:
  // the orders -n_dtn ... n_dtn (at least all the propagating orders and the
  // first evanescent ones, see the .pro file):
  n_dtn = {10, Min 0, Max 200, Step 1,
    Name StrCat[pp4, "1Highest order of the ports n_dtn"]}

  nb_elem_wl = {10, Min 1, Max 200, Step 1,
    Name StrCat[pp5, "0Number of elements per wavelength"]}
  // Order of the finite elements (see the .pro file):
  FE_order = {2, Choices{1="1", 2="2", 3="3"},
    Name StrCat[pp5, "1Finite element order"]}
];

// Angle in radians, width of the rod, and positions of the top and bottom
// ports:
theta0 = theta0_deg * Pi / 180;
w_rod = fill * period;
y_top = h_rod + h_super;
y_bot = -h_subs;
