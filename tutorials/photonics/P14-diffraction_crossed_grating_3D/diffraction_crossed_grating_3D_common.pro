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
  // The lattice is spanned by the vectors "a1 = period_x (1, 0)" and "a2 =
  // period_y (sin(skew), cos(skew))": a rectangular lattice for "skew = 0", a
  // skewed (oblique) one otherwise, e.g. hexagonal for "period_x = period_y"
  // and "skew = 30 degrees" (see "diffraction_crossed_grating_3D.geo"):
  period_x = {500, Min 10, Max 5000, Step 10,
    Name StrCat[pp1, "0Period along a1 [nm]"], Highlight "PaleTurquoise"}
  period_y = {500, Min 10, Max 5000, Step 10,
    Name StrCat[pp1, "1Period along a2 [nm]"], Highlight "PaleTurquoise"}
  skew_deg = {0, Min -60, Max 60, Step 1,
    Name StrCat[pp1, "2Skew angle of the lattice [deg]"],
    Highlight "PaleTurquoise"}
  // A cube lies on the substrate, at the center of the cell (it must fit in
  // the cell):
  a_cube = {250, Min 1, Max 5000, Step 10,
    Name StrCat[pp1, "3Cube side [nm]"], Highlight "PeachPuff"}
  // Radius of the rounded edges and corners of the cube (0: sharp cube; see
  // "diffraction_crossed_grating_3D.geo" for metallic cubes):
  r_fillet = {0, Min 0, Max 1000, Step 1,
    Name StrCat[pp1, "4Radius of the rounded edges of the cube [nm]"],
    Highlight "PeachPuff"}
  // Thicknesses of the superstrate (from the substrate to the upper PML,
  // larger than the cube) and of the substrate:
  h_super = {500, Min 10, Max 5000, Step 10,
    Name StrCat[pp1, "5Superstrate thickness [nm]"], Highlight "PaleTurquoise"}
  h_subs = {300, Min 10, Max 5000, Step 10,
    Name StrCat[pp1, "6Substrate thickness [nm]"], Highlight "LightSteelBlue1"}

  // Plane wave of photonics tutorial P12:
  lambda0 = {633, Min 100, Max 5000, Step 1,
    Name StrCat[pp2, "0Wavelength in vacuum [nm]"], Highlight "Khaki"}
  theta0_deg = {20, Min 0, Max 89, Step 1,
    Name StrCat[pp2, "1Polar angle theta0 [deg]"], Highlight "Khaki"}
  phi0_deg = {30, Min 0, Max 360, Step 1,
    Name StrCat[pp2, "2Azimuthal angle phi0 [deg]"], Highlight "Khaki"}
  FLAG_CIRCPOL = {0, Choices{0="Linear", 1="Circular"},
    Name StrCat[pp2, "3Polarization"], Highlight "Khaki"}
  psi0_deg = {90, Min 0, Max 180, Step 1, Visible (FLAG_CIRCPOL == 0),
    Name StrCat[pp2, "4Polarization angle psi0 [deg] (0: p, 90: s)"],
    Highlight "Khaki"}
  FLAG_LEFTPOL = {0, Choices{0="Right-handed", 1="Left-handed"},
    Visible (FLAG_CIRCPOL == 1),
    Name StrCat[pp2, "5Handedness of the circular polarization"],
    Highlight "Khaki"}

  // Lossless superstrate and substrate (the diffraction efficiencies are
  // defined in lossless media), and a possibly lossy cube; for a dispersive
  // cube (e.g. a metal), the driver sets the permittivity at each wavelength:
  epsr_super = {1, Min 1, Max 20, Step 0.1,
    Name StrCat[pp3, "0Superstrate relative permittivity"],
    Highlight "PaleTurquoise"}
  epsr_subs = {2.25, Min 1, Max 20, Step 0.1,
    Name StrCat[pp3, "1Substrate relative permittivity"],
    Highlight "LightSteelBlue1"}
  epsr_cube_re = {4, Min -100, Max 50, Step 0.1,
    Name StrCat[pp3, "2Cube relative permittivity (real part)"],
    Highlight "PeachPuff"}
  epsr_cube_im = {0.5, Min 0, Max 50, Step 0.1,
    Name StrCat[pp3, "3Cube relative permittivity (imaginary part)"],
    Highlight "PeachPuff"}

  // PMLs of photonics tutorial P12, whose thickness is given in wavelengths of
  // the medium each one continues (see below):
  h_pml_wl = {1, Min 0.1, Max 5, Step 0.1,
    Name StrCat[pp4, "2PML thickness [wavelengths]"], Highlight "Thistle"}
  pml_sigma = {1, Min 0.1, Max 10, Step 0.1,
    Name StrCat[pp4, "3PML stretching (imaginary part)"], Highlight "Thistle"}

  // Edge elements of photonics tutorial P11:
  nb_elem_wl = {7, Min 1, Max 100, Step 1,
    Name StrCat[pp5, "0Number of elements per wavelength"]}
  // Minimum number of elements along a side of the cube (for a small cube, or
  // a metallic one, whose wavelength is not a relevant length):
  nb_elem_cube = {4, Min 1, Max 100, Step 1,
    Name StrCat[pp5, "1Minimum number of elements along the cube side"]}
  FE_order = {2, Choices{0="0 (6 DOFs, Whitney)", 1="1 (12 DOFs)",
      2="2 (30 DOFs)", 3="3 (60 DOFs)"},
    Name StrCat[pp5, "2Finite element order"]}
  // Order of the geometrical elements of the mesh (see photonics tutorial
  // P13): 1 (straight elements), 2 or 3 (curved elements, which follow the
  // rounded edges and corners of the cube):
  geom_order = {1, Choices{1="1 (straight)", 2="2 (curved)", 3="3 (curved)"},
    Name StrCat[pp5, "3Order of the mesh"]}
];

// Angles in radians, and thicknesses of the PMLs in nanometers ("h_pml_wl"
// wavelengths of the superstrate above, of the substrate below):
skew = skew_deg * Pi / 180;
theta0 = theta0_deg * Pi / 180;
phi0 = phi0_deg * Pi / 180;
psi0 = psi0_deg * Pi / 180;
pml_thickness_super = h_pml_wl * lambda0 / Sqrt[epsr_super];
pml_thickness_subs = h_pml_wl * lambda0 / Sqrt[epsr_subs];

// Height of the cell along y (the distance between the faces linked by a2),
// and area of a horizontal section of the cell:
h_y = period_y * Cos[skew];
area = period_x * h_y;

// Handedness of the circular polarization (see photonics tutorial P12):
FLAG_LRCIRC = (FLAG_LEFTPOL == 0) ? 1 : -1;

// Vacuum permittivity and permeability (see photonics tutorial P12):
nm2m = 1e-9;
ep0 = 8.854187818814e-12 * nm2m;
mu0 = 4 * Pi * 1e-7 * nm2m;
cel = 1 / Sqrt[ep0 * mu0];
