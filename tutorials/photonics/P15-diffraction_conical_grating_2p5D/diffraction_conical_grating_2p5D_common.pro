// Parameters shared by Gmsh and GetDP (see photonics tutorial P01): geometry,
// plane wave, materials, PMLs and discretization. All lengths are in nanometers
// (see photonics tutorial P01).

// see ONELAB menu and color conventions in P01
pp1 = "1Geometry/";
pp2 = "2Plane wave/";
pp3 = "3Materials/";
pp4 = "4PML/";
pp5 = "5Discretization/";

DefineConstant[
  // One period of the grating of photonics tutorial P10, in the plane xy (y
  // normal to the layers), the rods being invariant along z (see
  // "diffraction_conical_grating_2p5D.geo"):
  period = {800, Min 10, Max 5000, Step 10,
    Name StrCat[pp1, "0Period [nm]"], Highlight "PaleTurquoise"}
  // With a fill factor of 1, the rod spans the whole period: it becomes a
  // layer (see the .pro file):
  fill = {0.5, Min 0.05, Max 1, Step 0.05,
    Name StrCat[pp1, "1Fill factor (rod width over period)"],
    Highlight "PeachPuff"}
  h_rod = {200, Min 1, Max 2000, Step 10,
    Name StrCat[pp1, "2Rod height [nm]"], Highlight "PeachPuff"}
  h_super = {300, Min 10, Max 5000, Step 10,
    Name StrCat[pp1, "3Superstrate thickness above the rod [nm]"],
    Highlight "PaleTurquoise"}
  h_subs = {300, Min 10, Max 5000, Step 10,
    Name StrCat[pp1, "4Substrate thickness [nm]"], Highlight "LightSteelBlue1"}

  // Direction from which the plane wave comes, in the frame of this model:
  // polar angle from the y-axis (normal to the layers) and azimuthal angle
  // from the z-axis (along the rods), and polarization; see the .pro file for
  // the mapping with the 3D angles of photonics tutorials P12 and P14. "phi_i =
  // 90 degrees" is the classical incidence of photonics tutorial P10 (plane of
  // incidence perpendicular to the rods), "phi_i != 90 degrees" the conical
  // incidence:
  lambda0 = {600, Min 100, Max 5000, Step 1,
    Name StrCat[pp2, "0Wavelength in vacuum [nm]"], Highlight "Khaki"}
  theta_i_deg = {20, Min 0, Max 89, Step 1,
    Name StrCat[pp2, "1Polar angle theta_i (from y) [deg]"], Highlight "Khaki"}
  phi_i_deg = {60, Min 0, Max 360, Step 1,
    Name StrCat[pp2, "2Azimuthal angle phi_i (from z) [deg]"],
    Highlight "Khaki"}
  FLAG_CIRCPOL = {0, Choices{0="Linear", 1="Circular"},
    Name StrCat[pp2, "3Polarization"], Highlight "Khaki"}
  psi_i_deg = {90, Min 0, Max 180, Step 1, Visible (FLAG_CIRCPOL == 0),
    Name StrCat[pp2, "4Polarization angle psi_i [deg] (0: p, 90: s)"],
    Highlight "Khaki"}
  FLAG_LEFTPOL = {0, Choices{0="Right-handed", 1="Left-handed"},
    Visible (FLAG_CIRCPOL == 1),
    Name StrCat[pp2, "5Handedness of the circular polarization"],
    Highlight "Khaki"}

  // Lossless superstrate and substrate (the diffraction efficiencies are
  // defined in lossless media), and a possibly lossy rod:
  epsr_super = {1, Min 1, Max 20, Step 0.1,
    Name StrCat[pp3, "0Superstrate relative permittivity"],
    Highlight "PaleTurquoise"}
  epsr_rod_re = {9, Min -100, Max 50, Step 0.1,
    Name StrCat[pp3, "1Rod relative permittivity (real part)"],
    Highlight "PeachPuff"}
  epsr_rod_im = {1, Min 0, Max 50, Step 0.1,
    Name StrCat[pp3, "2Rod relative permittivity (imaginary part)"],
    Highlight "PeachPuff"}
  epsr_subs = {2.25, Min 1, Max 20, Step 0.1,
    Name StrCat[pp3, "3Substrate relative permittivity"],
    Highlight "LightSteelBlue1"}

  // PMLs of photonics tutorial P10 (stretching along y), whose
  // thickness is given in wavelengths of the medium each one continues (see
  // below):
  h_pml_wl = {1, Min 0.1, Max 10, Step 0.1,
    Name StrCat[pp4, "2PML thickness [wavelengths]"], Highlight "Thistle"}
  pml_sigma = {1, Min 0.1, Max 10, Step 0.1,
    Name StrCat[pp4, "3PML stretching (imaginary part)"], Highlight "Thistle"}

  nb_elem_wl = {10, Min 1, Max 200, Step 1,
    Name StrCat[pp5, "0Number of elements per wavelength"]}
  // Finite elements of the transverse and longitudinal parts of the field
  // (see the .pro file):
  FE_order = {3, Choices{1="1 (edge order 0, nodal order 1)",
      2="2 (edge order 1, nodal order 2)", 3="3 (edge order 2, nodal order 3)",
      4="4 (edge order 3, nodal order 4)", 5="5 (edge order 4, nodal order 5)",
      6="6 (edge order 5, nodal order 6)", 7="7 (edge order 6, nodal order 7)",
      8="8 (edge order 7, nodal order 8)"},
    Name StrCat[pp5, "1Finite elements"]}
];

// Angles in radians, width of the rod, thickness of the PMLs ("h_pml_wl"
// wavelengths of the superstrate above, of the substrate below), and position
// of the top of the physical domain:
theta_i = theta_i_deg * Pi / 180;
phi_i = phi_i_deg * Pi / 180;
psi_i = psi_i_deg * Pi / 180;
w_rod = fill * period;
pml_thickness_super = h_pml_wl * lambda0 / Sqrt[epsr_super];
pml_thickness_subs = h_pml_wl * lambda0 / Sqrt[epsr_subs];
y_top = h_rod + h_super;

// Handedness of the circular polarization (see photonics tutorial P12):
FLAG_LRCIRC = (FLAG_LEFTPOL == 0) ? 1 : -1;
