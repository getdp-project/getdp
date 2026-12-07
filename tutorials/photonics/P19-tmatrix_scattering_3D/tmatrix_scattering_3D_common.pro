// Parameters shared by Gmsh and GetDP (see photonics tutorial P01): geometry,
// incident multipoles, materials, PML and discretization. All lengths are in
// nanometers (see photonics tutorial P01).

// see ONELAB menu and color conventions in P01
pp1 = "1Geometry/";
pp2 = "2Incident multipoles/";
pp3 = "3Materials/";
pp4 = "4PML/";
pp5 = "5Discretization/";

DefineConstant[
  // Scatterer centered at the origin, the center of the multipole expansions
  // (the T-matrix depends on this choice), with its axes along x, y and z:
  //  - an ellipsoid of radii ell_rx, ell_ry and ell_rz; a sphere, the
  //    validation case, for equal radii;
  //  - or a cylinder along z, of elliptic cross-section of radii ell_rx and
  //    ell_ry, and of length 2 ell_rz; a circular cylinder, a scatterer of
  //    revolution, for ell_rx = ell_ry.
  shape = {0, Choices{0="Ellipsoid", 1="Cylinder along z (elliptic section)"},
    Name StrCat[pp1, "0Shape"], Highlight "PeachPuff"}
  ell_rx = {50, Min 1, Max 2000, Step 1,
    Name StrCat[pp1, "1Radius along x [nm]"], Highlight "PeachPuff"}
  ell_ry = {50, Min 1, Max 2000, Step 1,
    Name StrCat[pp1, "2Radius along y [nm]"], Highlight "PeachPuff"}
  ell_rz = {50, Min 1, Max 2000, Step 1,
    Name StrCat[pp1, "3Radius along z (half-length of the cylinder) [nm]"],
    Highlight "PeachPuff"}

  lambda0 = {600, Min 100, Max 5000, Step 1,
    Name StrCat[pp2, "0Wavelength in vacuum [nm]"], Highlight "Khaki"}
  // Highest multipole order: the T-matrix has "2 p_max" rows and columns,
  // with "p_max = n_max (n_max + 2)" (see the .pro file):
  n_max = {1, Min 1, Max 6, Step 1,
    Name StrCat[pp2, "1Highest multipole order n_max"], Highlight "Khaki"}
  // Scattered field of each column on the sphere of the projection (one view
  // per column, see the .pro file):
  FLAG_FIELDS = {1, Choices{0, 1},
    Name StrCat[pp2, "2Save the scattered fields"]}

  // Lossless background (the multipole expansions assume a real wavenumber
  // outside the scatterer), possibly lossy scatterer:
  epsr_bg = {1.7689, Min 1, Max 20, Step 0.01,
    Name StrCat[pp3, "0Background relative permittivity"],
    Highlight "PaleTurquoise"}
  epsr_scat_re = {9, Min -100, Max 50, Step 0.1,
    Name StrCat[pp3, "1Scatterer relative permittivity (real part)"],
    Highlight "PeachPuff"}
  epsr_scat_im = {1, Min 0, Max 50, Step 0.1,
    Name StrCat[pp3, "2Scatterer relative permittivity (imaginary part)"],
    Highlight "PeachPuff"}

  // Distance between the sphere circumscribing the scatterer and the PML, in
  // wavelengths of the background, and spherical PML of photonics tutorial
  // P17:
  dist_pml_wl = {0.25, Min 0.05, Max 3, Step 0.05,
    Name StrCat[pp4, "1Distance to the PML [wavelengths]"], Highlight "Thistle"}
  h_pml_wl = {1, Min 0.1, Max 5, Step 0.1,
    Name StrCat[pp4, "2PML thickness [wavelengths]"], Highlight "Thistle"}
  pml_sigma = {1, Min 0.1, Max 10, Step 0.1,
    Name StrCat[pp4, "3PML stretching (imaginary part)"], Highlight "Thistle"}
  nb_elem_wl = {6, Min 1, Max 100, Step 1,
    Name StrCat[pp5, "0Number of elements per wavelength"]}
  // Minimum number of elements along the smallest dimension of the scatterer
  // (for small scatterers, whose wavelength is not a relevant length):
  nb_elem_scat = {6, Min 1, Max 100, Step 1,
    Name StrCat[pp5, "1Minimum number of elements across the scatterer"]}
  FE_order = {2, Choices{0="0 (6 DOFs, Whitney)", 1="1 (12 DOFs)",
      2="2 (30 DOFs)", 3="3 (60 DOFs)"},
    Name StrCat[pp5, "2Finite element order"]}
  // Order of the mesh, 1 (straight) to 3 (curved), a parameter of its own
  // with the edge elements (see photonics tutorial P13). The order 3 is several
  // times slower than the order 2, for a small change of the results:
  geom_order = {2, Choices{1="1 (straight)", 2="2 (curved)", 3="3 (curved)"},
    Name StrCat[pp5, "3Order of the mesh"]}
];

// Radius of the sphere circumscribing the scatterer (centered at the origin;
// for the cylinder, the distance to the farthest points of its rims), smallest
// dimension of the scatterer (diameter or length), and refractive index of the
// scatterer (used for its mesh size):
If(shape == 0)
  r_circ = Max[ell_rx, Max[ell_ry, ell_rz]];
Else
  r_circ = Sqrt[Max[ell_rx, ell_ry]^2 + ell_rz^2];
EndIf
size_scat = 2 * Min[ell_rx, Min[ell_ry, ell_rz]];
n_scat = Sqrt[Fabs[epsr_scat_re]];
n_bg = Sqrt[epsr_bg];

// Radii of the inner and outer spheres of the PML. The inner one is also the
// sphere on which the scattered field is projected:
lambda_bg = lambda0 / n_bg;
r_pml = r_circ + dist_pml_wl * lambda_bg;
r_out = r_pml + h_pml_wl * lambda_bg;

// Number of vector spherical harmonics up to the order n_max:
p_max = n_max * (n_max + 2);
