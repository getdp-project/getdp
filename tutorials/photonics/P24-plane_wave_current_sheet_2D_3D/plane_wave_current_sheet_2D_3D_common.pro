// Parameters shared by Gmsh and GetDP (see photonics tutorial P01): geometry,
// plane wave, material, PML, discretization and multipole expansion. All
// lengths are in nanometers (see photonics tutorial P01), the sizes of the
// domain in wavelengths in the background.

// see ONELAB menu and color conventions in P01
pp1 = "1Geometry/";
pp2 = "2Plane wave/";
pp3 = "3Materials/";
pp4 = "4PML/";
pp5 = "5Discretization/";
pp6 = "6Multipole expansion/";

DefineConstant[
  // 3D model, or its 2D counterpart in the plane z = 0 (see the .pro file):
  // a plane wave propagating in the plane with its electric field in the
  // plane (H parallel to z), the unknowns being the components Ex and Ey of
  // the electric field, with the edge elements of photonics tutorial P11 on
  // triangles:
  dim = {2, Choices{2="2D (H parallel, unknowns Ex and Ey)", 3="3D"},
    Name StrCat[pp1, "0Dimension"], Highlight "PaleTurquoise"}

  // A ball (in 2D, a disk) of radius r_dom in the background medium, where
  // the field is the plane wave (and where the scatterer is, if any, see
  // below), surrounded by a spherical (cylindrical) PML; the current sheet
  // that creates the plane wave is the sphere (circle) between them (see
  // "plane_wave_current_sheet_2D_3D.geo"):
  r_dom_wl = {1, Min 0.1, Max 5, Step 0.05,
    Name StrCat[pp1, "1Radius of the domain [wavelengths]"],
    Highlight "PaleTurquoise"}

  // Plane wave of photonics tutorials P12 and P17: direction from which it
  // comes, in spherical coordinates (polar angle from the z-axis, azimuthal
  // angle from the x-axis), and linear polarization. In 2D, the wave vector
  // and the electric field are in the plane z = 0: "theta0 = 90" and "psi0 =
  // 90" degrees (s polarization with respect to the z-axis), and the
  // direction of incidence is set by "phi0" only:
  lambda0 = {400, Min 100, Max 5000, Step 1,
    Name StrCat[pp2, "0Wavelength in vacuum [nm]"], Highlight "Khaki"}
  theta0_deg = {30, Min 0, Max 180, Step 1, Visible (dim == 3),
    Name StrCat[pp2, "1Polar angle theta0 [deg]"], Highlight "Khaki"}
  phi0_deg = {45, Min 0, Max 360, Step 1,
    Name StrCat[pp2, "2Azimuthal angle phi0 [deg]"], Highlight "Khaki"}
  psi0_deg = {0, Min 0, Max 180, Step 1, Visible (dim == 3),
    Name StrCat[pp2, "3Polarization angle psi0 [deg] (0: p, 90: s)"],
    Highlight "Khaki"}

  // Lossless background (vacuum by default):
  epsr_bg = {1, Min 1, Max 20, Step 0.01,
    Name StrCat[pp3, "0Background relative permittivity"],
    Highlight "PaleTurquoise"}

  // Spherical PML of photonics tutorial P17 (in 2D, cylindrical PML of
  // photonics tutorial P05), from the current sheet outward:
  h_pml_wl = {0.5, Min 0.1, Max 5, Step 0.1,
    Name StrCat[pp4, "0PML thickness [wavelengths]"], Highlight "Thistle"}
  pml_sigma = {1, Min 0.1, Max 10, Step 0.1,
    Name StrCat[pp4, "1PML stretching (imaginary part)"], Highlight "Thistle"}

  nb_elem_wl = {6, Min 1, Max 100, Step 1,
    Name StrCat[pp5, "0Number of elements per wavelength"]}
  // Order of the hierarchical edge elements of photonics tutorial P11, with the
  // number of degrees of freedom per tetrahedron (in 2D, per triangle: 3, 6,
  // 12 and 20):
  FE_order = {2, Choices{0="0 (6 DOFs, Whitney)", 1="1 (12 DOFs)",
      2="2 (30 DOFs)", 3="3 (60 DOFs)"},
    Name StrCat[pp5, "2Finite element order"]}
  // Order of the mesh, which follows the spheres (see photonics tutorial
  // P13):
  geom_order = {2, Choices{1="1 (straight)", 2="2 (curved)", 3="3 (curved)"},
    Name StrCat[pp5, "3Order of the mesh"]}

  // Highest order n of the expansion of the plane wave on the vector
  // spherical wave functions (in 2D, on the cylindrical harmonics, orders -n
  // to n), which sets the current sheet (see the .pro file and the check
  // below, which asks for 16 with the default radius of one wavelength):
  n_max = {16, Min 1, Max 40, Step 1,
    Name StrCat[pp6, "0Highest multipole order n_max"]}
];

DefineConstant[
  // Scatterer at the center of the ball (none by default): a sphere (in 2D, a
  // disk, the cross-section of a cylinder) of radius r_scat and permittivity
  // epsr_scat, inside the current sheet (see the .pro file). The defaults are
  // the sphere of photonics tutorial P17 and the cylinder of photonics
  // tutorial P05; the study "scatterer" of the driver also sets the other
  // parameters of these tutorials (wavelength, background, domain, PML,
  // incidence, mesh):
  scatterer = {0,
    Choices{0="None (background only)", 1="Sphere (2D: cylinder)"},
    Name StrCat[pp1, "2Scatterer"], Highlight "PeachPuff"}
  r_scat = {(dim == 3) ? 50 : 100, Min 1, Max 1000, Step 1,
    Visible (scatterer == 1),
    Name StrCat[pp1, "3Scatterer radius [nm]"], Highlight "PeachPuff"}
  epsr_scat_re = {9, Min -100, Max 50, Step 0.1, Visible (scatterer == 1),
    Name StrCat[pp3, "1Scatterer relative permittivity (real part)"],
    Highlight "PeachPuff"}
  epsr_scat_im = {1, Min 0, Max 50, Step 0.1, Visible (scatterer == 1),
    Name StrCat[pp3, "2Scatterer relative permittivity (imaginary part)"],
    Highlight "PeachPuff"}
  // Mesh of the scatterer, as in photonics tutorial P17: "nb_elem_wl"
  // elements per wavelength in the scatterer, or "nb_elem_scat" elements
  // along a diameter, whichever is finer:
  nb_elem_scat = {6, Min 1, Max 100, Step 1, Visible (scatterer == 1),
    Name StrCat[pp5, "1Minimum number of elements across the scatterer"]}
];

// The scatterer must be inside the current sheet:
If(scatterer == 1 && r_scat >= r_dom_wl * lambda0 / Sqrt[epsr_bg])
  Error(Sprintf("The scatterer (radius %g nm) must be inside the sheet (%g nm)",
    r_scat, r_dom_wl * lambda0 / Sqrt[epsr_bg]));
EndIf

// Refractive index of the scatterer, for its mesh size:
n_scat = Sqrt[Fabs[epsr_scat_re]];

// Number of vector spherical harmonics up to the order n_max (see photonics
// tutorial P17):
p_max = n_max * (n_max + 2);

// Refractive index and wavelength in the background, radius of the domain
// (the current sheet) and of the outer boundary of the PML:
n_bg = Sqrt[epsr_bg];
lambda_bg = lambda0 / n_bg;
r_dom = r_dom_wl * lambda_bg;
r_out = r_dom + h_pml_wl * lambda_bg;

// The expansion of the plane wave is converged in the ball for n_max at least
// "x + 4 x^(1/3) + 2", with "x = k_bg r_dom = 2 Pi r_dom_wl" (see the .pro
// file): a warning is printed otherwise.
x_wiscombe = 2 * Pi * r_dom_wl;
n_wiscombe = Ceil[x_wiscombe + 4 * x_wiscombe^(1 / 3) + 2];
If(n_max < n_wiscombe)
  Printf("Warning: n_max = %g is below %g, for a domain of radius %g wavelengths",
    n_max, n_wiscombe, r_dom_wl);
EndIf

// Angles in radians (in 2D, the wave vector and the electric field are in the
// plane z = 0, see above):
theta0 = theta0_deg * Pi / 180;
phi0 = phi0_deg * Pi / 180;
psi0 = psi0_deg * Pi / 180;
If(dim == 2)
  theta0 = Pi / 2;
  psi0 = Pi / 2;
EndIf

// Vacuum permittivity and permeability, with lengths in nanometers: they are
// only needed to express the magnetic field in SI units (see photonics tutorial
// P01):
nm2m = 1e-9;
ep0 = 8.854187818814e-12 * nm2m;
mu0 = 4 * Pi * 1e-7 * nm2m;
cel = 1 / Sqrt[ep0 * mu0];
