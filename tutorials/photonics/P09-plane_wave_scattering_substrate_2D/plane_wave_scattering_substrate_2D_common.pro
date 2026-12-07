// Parameters shared by Gmsh and GetDP (see photonics tutorial P01): geometry,
// plane wave, materials, PMLs and discretization. All lengths are in
// nanometers (see photonics tutorial P01).

// see ONELAB menu and color conventions in P01
pp1 = "1Geometry/";
pp2 = "2Plane wave/";
pp3 = "3Materials/";
pp4 = "4PML/";
pp5 = "5Discretization/";

DefineConstant[
  // A single rectangular rod, lying on the substrate (see
  // "plane_wave_scattering_substrate_2D.geo"):
  w_rod = {400, Min 1, Max 5000, Step 10,
    Name StrCat[pp1, "0Rod width [nm]"], Highlight "PeachPuff"}
  h_rod = {200, Min 1, Max 5000, Step 10,
    Name StrCat[pp1, "1Rod height [nm]"], Highlight "PeachPuff"}
  // The computational domain is the rectangle [-x_dom, x_dom] x [-h_subs,
  // y_top], with "y_top = h_rod + h_super" (as in photonics tutorial P10),
  // surrounded by PMLs:
  x_dom = {500, Min 10, Max 10000, Step 10,
    Name StrCat[pp1, "2Domain half-width [nm]"], Highlight "PaleTurquoise"}
  h_super = {300, Min 10, Max 5000, Step 10,
    Name StrCat[pp1, "3Superstrate thickness above the rod [nm]"],
    Highlight "PaleTurquoise"}
  h_subs = {300, Min 10, Max 10000, Step 10,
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

  // Cartesian PMLs of photonics tutorial P05, whose thickness is given in
  // wavelengths of the medium each one continues (see below):
  h_pml_wl = {1, Min 0.3, Max 5, Step 0.05,
    Name StrCat[pp4, "2PML thickness [wavelengths]"], Highlight "Thistle"}
  pml_sigma = {1, Min 0.1, Max 10, Step 0.1,
    Name StrCat[pp4, "3PML stretching (imaginary part)"], Highlight "Thistle"}

  nb_elem_wl = {10, Min 1, Max 200, Step 1,
    Name StrCat[pp5, "0Number of elements per wavelength"]}
  FE_order = {2, Choices{1="1", 2="2", 3="3"},
    Name StrCat[pp5, "1Finite element order"]}
];

// Angle in radians, and thickness of the PMLs in nanometers: "h_pml_wl"
// wavelengths of the superstrate above, of the substrate below, and of the
// medium of largest wavelength (smallest index) along the sides, where the
// PMLs border both media; position of the top of the physical domain:
theta0 = theta0_deg * Pi / 180;
pml_thickness_super = h_pml_wl * lambda0 / Sqrt[epsr_super];
pml_thickness_subs = h_pml_wl * lambda0 / Sqrt[epsr_subs];
pml_thickness_x = (epsr_super < epsr_subs) ? pml_thickness_super
                                           : pml_thickness_subs;
y_top = h_rod + h_super;
