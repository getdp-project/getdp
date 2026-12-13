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
  // The cell is a square prism of side "period" (along x and y), made of a
  // layer of superstrate on top of a layer of substrate, with a PML above and
  // below (see "plane_wave_biperiodic_3D.geo"):
  period = {75, Min 10, Max 2000, Step 5,
    Name StrCat[pp1, "0Period along x and y [nm]"], Highlight "PaleTurquoise"}
  h_super = {300, Min 10, Max 5000, Step 10,
    Name StrCat[pp1, "1Superstrate thickness [nm]"], Highlight "PaleTurquoise"}
  h_subs = {300, Min 10, Max 5000, Step 10,
    Name StrCat[pp1, "2Substrate thickness [nm]"], Highlight "LightSteelBlue1"}

  lambda0 = {633, Min 100, Max 5000, Step 1,
    Name StrCat[pp2, "0Wavelength in vacuum [nm]"], Highlight "Khaki"}
  // Direction from which the plane wave comes, in spherical coordinates (see
  // "plane_wave_biperiodic_3D.pro"): polar angle from the z-axis, and azimuthal
  // angle from the x-axis:
  theta0_deg = {30, Min 0, Max 89, Step 1,
    Name StrCat[pp2, "1Polar angle theta0 [deg]"], Highlight "Khaki"}
  phi0_deg = {45, Min 0, Max 360, Step 1,
    Name StrCat[pp2, "2Azimuthal angle phi0 [deg]"], Highlight "Khaki"}
  FLAG_CIRCPOL = {1, Choices{0="Linear", 1="Circular"},
    Name StrCat[pp2, "3Polarization"], Highlight "Khaki"}
  psi0_deg = {90, Min 0, Max 180, Step 1, Visible (FLAG_CIRCPOL == 0),
    Name StrCat[pp2, "4Polarization angle psi0 [deg] (0: p, 90: s)"],
    Highlight "Khaki"}
  FLAG_LEFTPOL = {0, Choices{0="Right-handed", 1="Left-handed"},
    Visible (FLAG_CIRCPOL == 1),
    Name StrCat[pp2, "5Handedness of the circular polarization"],
    Highlight "Khaki"}

  // Lossless superstrate (where the plane wave comes from), and possibly lossy
  // substrate:
  epsr_super = {1, Min 1, Max 20, Step 0.1,
    Name StrCat[pp3, "0Superstrate relative permittivity"],
    Highlight "PaleTurquoise"}
  epsr_subs_re = {5, Min 1, Max 20, Step 0.1,
    Name StrCat[pp3, "1Substrate relative permittivity (real part)"],
    Highlight "LightSteelBlue1"}
  epsr_subs_im = {0, Min 0, Max 20, Step 0.1,
    Name StrCat[pp3, "2Substrate relative permittivity (imaginary part)"],
    Highlight "LightSteelBlue1"}

  // PMLs of photonics tutorial P05 (stretching along z only), whose thickness
  // is given in wavelengths of the medium each one continues (see below):
  h_pml_wl = {1, Min 0.1, Max 5, Step 0.1,
    Name StrCat[pp4, "2PML thickness [wavelengths]"], Highlight "Thistle"}
  pml_sigma = {1, Min 0.1, Max 10, Step 0.1,
    Name StrCat[pp4, "3PML stretching (imaginary part)"], Highlight "Thistle"}

  nb_elem_wl = {7, Min 1, Max 100, Step 1,
    Name StrCat[pp5, "0Number of elements per wavelength"]}
  // Order of the hierarchical edge elements (see
  // "plane_wave_biperiodic_3D.pro"), with the number of degrees of freedom per
  // tetrahedron:
  FE_order = {2, Choices{0="0 (6 DOFs, Whitney)", 1="1 (12 DOFs)",
      2="2 (30 DOFs)", 3="3 (60 DOFs)"},
    Name StrCat[pp5, "1Finite element order"]}
];

// Angles in radians, and thicknesses of the PMLs in nanometers ("h_pml_wl"
// wavelengths of the superstrate above, of the substrate below):
theta0 = theta0_deg * Pi / 180;
phi0 = phi0_deg * Pi / 180;
psi0 = psi0_deg * Pi / 180;
pml_thickness_super = h_pml_wl * lambda0 / Sqrt[epsr_super];
pml_thickness_subs = h_pml_wl * lambda0
  / Sqrt[Sqrt[epsr_subs_re^2 + epsr_subs_im^2]];

// Handedness of the circular polarization (see "plane_wave_biperiodic_3D.pro"):
FLAG_LRCIRC = (FLAG_LEFTPOL == 0) ? 1 : -1;

// Vacuum permittivity and permeability, with lengths in nanometers: they are
// only needed to express the magnetic field in SI units (see photonics tutorial
// P01):
nm2m = 1e-9;
ep0 = 8.854187818814e-12 * nm2m;
mu0 = 4 * Pi * 1e-7 * nm2m;
cel = 1 / Sqrt[ep0 * mu0];
