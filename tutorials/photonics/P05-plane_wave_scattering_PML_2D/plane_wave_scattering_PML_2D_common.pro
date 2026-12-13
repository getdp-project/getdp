// Parameters shared by Gmsh and GetDP (see photonics tutorial P01): geometry,
// plane wave, materials, PMLs, discretization and multipole expansion. All
// lengths are in nanometers (see photonics tutorial P01).

// see ONELAB menu and color conventions in P01
pp1 = "1Geometry/";
pp2 = "2Plane wave/";
pp3 = "3Materials/";
pp4 = "4PML/";
pp5 = "5Discretization/";
pp6 = "6Multipole expansion/";

DefineConstant[
  r_scat = {100, Min 10, Max 1000, Step 10,
    Name StrCat[pp1, "0Cylinder radius [nm]"], Highlight "PeachPuff"}
  // Size of the computational domain, centered on the cylinder and surrounded
  // by the PMLs: radius r_dom of the circular domain (cylindrical PML, as in
  // photonics tutorial P03); the square domain of the Cartesian PMLs contains
  // the circle of radius r_dom, at a distance "dist_pml_wl" (in wavelengths in
  // the background) from its sides. This circle is the curve on which the
  // scattered power and the Fourier-Bessel coefficients are computed (see the
  // .pro file):
  r_dom = {400, Min 50, Max 5000, Step 10,
    Name StrCat[pp1, "1Domain radius [nm]"], Highlight "PaleTurquoise"}

  polarization = {0, Choices{0="E parallel (E = Ez z)", 1="H parallel (H = Hz z)"},
    Name StrCat[pp2, "0Polarization"], Highlight "Khaki"}
  lambda0 = {400, Min 100, Max 2000, Step 10,
    Name StrCat[pp2, "1Wavelength in vacuum [nm]"], Highlight "Khaki"}
  // Angle of incidence, as in photonics tutorial P03: the plane wave comes
  // from the direction making the angle theta0 with the y-axis:
  theta0_deg = {0, Min -180, Max 180, Step 5,
    Name StrCat[pp2, "2Angle of incidence theta0 [deg]"], Highlight "Khaki"}

  epsr_bg = {1, Min 1, Max 10, Step 0.1,
    Name StrCat[pp3, "0Background relative permittivity"],
    Highlight "PaleTurquoise"}
  epsr_scat_re = {9, Min -100, Max 32, Step 0.1,
    Name StrCat[pp3, "1Cylinder relative permittivity (real part)"],
    Highlight "PeachPuff"}
  epsr_scat_im = {1, Min 0, Max 100, Step 0.1,
    Name StrCat[pp3, "2Cylinder relative permittivity (imaginary part)"],
    Highlight "PeachPuff"}
  mur_scat_re = {1, Min 1, Max 32, Step 0.1,
    Name StrCat[pp3, "3Cylinder relative permeability (real part)"],
    Highlight "PeachPuff"}
  mur_scat_im = {0, Min 0, Max 100, Step 0.1,
    Name StrCat[pp3, "4Cylinder relative permeability (imaginary part)"],
    Highlight "PeachPuff"}

  pml_type = {0, Choices{0="Cartesian", 1="Cylindrical"},
    Name StrCat[pp4, "0PML type"], Highlight "Thistle"}
  dist_pml_wl = {0.1, Min 0.01, Max 2, Step 0.01, Visible (pml_type == 0),
    Name StrCat[pp4, "1Distance to the PML [wavelengths]"], Highlight "Thistle"}
  // Thickness of the PMLs, in wavelengths in the background, and imaginary part
  // "sigma" of the complex stretching "s = 1 + i sigma" (see photonics tutorial
  // P04):
  h_pml_wl = {1, Min 0.05, Max 5, Step 0.05,
    Name StrCat[pp4, "2PML thickness [wavelengths]"], Highlight "Thistle"}
  pml_sigma = {1, Min 0.1, Max 10, Step 0.1,
    Name StrCat[pp4, "3PML stretching (imaginary part)"], Highlight "Thistle"}

  nb_elem_wl = {10, Min 1, Max 200, Step 1,
    Name StrCat[pp5, "0Number of elements per wavelength"]}
  FE_order = {2, Min 1, Max 8, Step 1,
    Name StrCat[pp5, "1Finite element order"]}
  FLAG_CURVED = {0, Choices{0="Straight",
      1="Curved (isoparametric up to order 4)"},
    Name StrCat[pp5, "2Elements"]}

  // Highest order |n| of the Fourier-Bessel coefficients of the scattered
  // field (see the .pro file):
  n_max = {10, Min 0, Max 50, Step 1,
    Name StrCat[pp6, "0Highest Fourier-Bessel order"]}
];

// Refractive index of the background, and thickness of the PMLs in nanometers:
n_bg = Sqrt[epsr_bg];
pml_thickness = h_pml_wl * lambda0 / n_bg;

// Half-width of the square domain of the Cartesian PMLs (see above):
r_box = r_dom + dist_pml_wl * lambda0 / n_bg;

// Radius of the circle on which the field is exported for the driver (between
// the cylinder and the PMLs, as in photonics tutorial P03):
r_obs = r_scat + 0.75 * (r_dom - r_scat);
