// Parameters shared by Gmsh and GetDP (see photonics tutorial P01): geometry,
// plane wave, materials, domain truncation and discretization. All lengths are
// in nanometers (see photonics tutorial P01).

// see ONELAB menu and color conventions in P01
pp1 = "1Geometry/";
pp2 = "2Plane wave/";
pp3 = "3Materials/";
pp4 = "4Domain truncation/";
pp5 = "5Discretization/";

DefineConstant[
  r_scat = {100, Min 10, Max 1000, Step 10,
    Name StrCat[pp1, "0Cylinder radius [nm]"], Highlight "PeachPuff"}
  // Radius of the circular computational domain, on the boundary of which the
  // Robin condition (ABC) is imposed:
  r_dom = {400, Min 50, Max 5000, Step 10,
    Name StrCat[pp1, "1Domain radius [nm]"], Highlight "PaleTurquoise"}

  polarization = {0, Choices{0="E parallel (E = Ez z)", 1="H parallel (H = Hz z)"},
    Name StrCat[pp2, "0Polarization"], Highlight "Khaki"}
  lambda0 = {400, Min 100, Max 2000, Step 10,
    Name StrCat[pp2, "1Wavelength in vacuum [nm]"], Highlight "Khaki"}
  // Angle of incidence: the plane wave comes from the direction making the
  // angle theta0 with the y-axis (see the .pro file):
  theta0_deg = {0, Min -180, Max 180, Step 5,
    Name StrCat[pp2, "2Angle of incidence theta0 [deg]"], Highlight "Khaki"}
  // The background is assumed to be lossless and non-magnetic (epsr real and
  // mur=1). The cylinder relative permittivity and permeability are assumed to
  // be isotropic, so that they are (complex) scalars.
  epsr_bg = {1, Min 1, Max 10, Step 0.1,
    Name StrCat[pp3, "0Background relative permittivity"],
    Highlight "PaleTurquoise"}
  epsr_scat_re = {9, Min 1, Max 32, Step 0.1,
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

  robin_curvature = {0, Choices{0="du/dn = i k u", 1="du/dn = (i k - 1/(2r)) u"},
    Name StrCat[pp4, "0Robin condition"], Highlight "Thistle"}

  nb_elem_wl = {10, Min 1, Max 200, Step 1,
    Name StrCat[pp5, "0Number of elements per wavelength"]}
  FE_order = {2, Min 1, Max 8, Step 1,
    Name StrCat[pp5, "1Finite element order"]}
  FLAG_CURVED = {0, Choices{0="Straight",
      1="Curved (isoparametric up to order 4)"},
    Name StrCat[pp5, "2Elements"]}
];

// Radius of the circle on which the field is exported for the driver (between
// the cylinder and the outer boundary):
r_obs = r_scat + 0.75 * (r_dom - r_scat);
