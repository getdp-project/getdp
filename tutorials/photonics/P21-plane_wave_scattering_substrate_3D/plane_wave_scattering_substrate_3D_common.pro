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
  // Cube of side a_cube standing on the substrate (the plane z = 0), and
  // thickness of the substrate in the computational domain (above the bottom
  // PML, or down to the Dirichlet condition, see the .pro file):
  a_cube = {50, Min 1, Max 1000, Step 1,
    Name StrCat[pp1, "0Cube side [nm]"], Highlight "PeachPuff"}
  h_subs = {150, Min 10, Max 2000, Step 10,
    Name StrCat[pp1, "1Substrate thickness [nm]"], Highlight "LightSteelBlue1"}

  // Plane wave of photonics tutorial P12, coming from the superstrate,
  // computed for the two polarizations psi0 = 0 (p) and psi0 = 90 degrees (s)
  // in the same run (as in photonics tutorial P17):
  lambda0 = {600, Min 100, Max 5000, Step 1,
    Name StrCat[pp2, "0Wavelength in vacuum [nm]"], Highlight "Khaki"}
  theta0_deg = {0, Min 0, Max 89, Step 1,
    Name StrCat[pp2, "1Polar angle theta0 [deg]"], Highlight "Khaki"}
  phi0_deg = {0, Min 0, Max 360, Step 1,
    Name StrCat[pp2, "2Azimuthal angle phi0 [deg]"], Highlight "Khaki"}

  // Lossless superstrate (air), lossy cube, and substrate: gold by default
  // (Johnson and Christy, at 600 nm), e.g. "2.25, 0" for glass (with
  // "FLAG_PML_BOTTOM = 1", see the .pro file):
  epsr_super = {1, Min 1, Max 20, Step 0.01,
    Name StrCat[pp3, "0Superstrate relative permittivity"],
    Highlight "PaleTurquoise"}
  epsr_cube_re = {9, Min -100, Max 50, Step 0.1,
    Name StrCat[pp3, "1Cube relative permittivity (real part)"],
    Highlight "PeachPuff"}
  epsr_cube_im = {1, Min 0, Max 50, Step 0.1,
    Name StrCat[pp3, "2Cube relative permittivity (imaginary part)"],
    Highlight "PeachPuff"}
  epsr_subs_re = {-9.39, Min -100, Max 50, Step 0.1,
    Name StrCat[pp3, "3Substrate relative permittivity (real part)"],
    Highlight "LightSteelBlue1"}
  epsr_subs_im = {1.53, Min 0, Max 50, Step 0.1,
    Name StrCat[pp3, "4Substrate relative permittivity (imaginary part)"],
    Highlight "LightSteelBlue1"}

  // Cartesian PMLs (see the .pro file) around the box |x|, |y| < x_dom, 0 < z
  // < z_dom of the superstrate, and around the substrate laterally; below the
  // substrate, either PMLs (a dielectric substrate) or a Dirichlet condition (a
  // metallic substrate, thick enough for the field to decay). Their thickness
  // is given in wavelengths of the medium each one continues (see below):
  FLAG_PML_BOTTOM = {0, Choices{0="Dirichlet (metallic substrate)",
      1="PMLs (dielectric substrate)"},
    Name StrCat[pp4, "0Truncation of the substrate below"], Highlight "Thistle"}
  dist_pml_wl = {0.25, Min 0.05, Max 3, Step 0.05,
    Name StrCat[pp4, "1Distance to the PML [wavelengths]"], Highlight "Thistle"}
  h_pml_wl = {1, Min 0.1, Max 5, Step 0.1,
    Name StrCat[pp4, "2PML thickness [wavelengths]"], Highlight "Thistle"}
  pml_sigma = {1, Min 0.1, Max 10, Step 0.1,
    Name StrCat[pp4, "3PML stretching (imaginary part)"], Highlight "Thistle"}

  // Mesh sizes: "nb_elem_wl" elements per wavelength in each medium, and at
  // least "nb_elem_cube" elements along a side of the cube:
  nb_elem_wl = {6, Min 1, Max 100, Step 1,
    Name StrCat[pp5, "0Number of elements per wavelength"]}
  nb_elem_cube = {6, Min 1, Max 100, Step 1,
    Name StrCat[pp5, "1Minimum number of elements along the cube side"]}
  // Edge elements of photonics tutorial P11:
  FE_order = {2, Choices{0="0 (6 DOFs, Whitney)", 1="1 (12 DOFs)",
      2="2 (30 DOFs)", 3="3 (60 DOFs)"},
    Name StrCat[pp5, "2Finite element order"]}
  // Order of the geometrical elements of the mesh (see photonics tutorial
  // P13): 1 (straight elements), 2 or 3 (curved elements). The cube is
  // polyhedral, and straight elements represent it exactly; curved elements
  // only matter if its edges and corners are rounded (with "Fillet", as in
  // photonics tutorial P14):
  geom_order = {1, Choices{1="1 (straight)", 2="2 (curved)", 3="3 (curved)"},
    Name StrCat[pp5, "3Order of the mesh"]}
];

// Refractive indices (moduli, for the mesh sizes), wavelength in the
// superstrate, extents of the domain, thicknesses of the PMLs ("h_pml_wl"
// wavelengths of the superstrate above, of the substrate below, and of the
// medium of largest wavelength along the sides, where the PMLs border both
// media), and angles in radians:
n_super = Sqrt[epsr_super];
n_cube = Sqrt[Sqrt[epsr_cube_re^2 + epsr_cube_im^2]];
n_subs = Sqrt[Sqrt[epsr_subs_re^2 + epsr_subs_im^2]];
lambda_super = lambda0 / n_super;
x_dom = a_cube / 2 + dist_pml_wl * lambda_super;
z_dom = a_cube + dist_pml_wl * lambda_super;
pml_thickness_super = h_pml_wl * lambda_super;
pml_thickness_subs = h_pml_wl * lambda0 / n_subs;
pml_thickness_x = (n_super < n_subs) ? pml_thickness_super : pml_thickness_subs;
theta0 = theta0_deg * Pi / 180;
phi0 = phi0_deg * Pi / 180;
