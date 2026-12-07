// Parameters shared by Gmsh and GetDP (see photonics tutorial P01): geometry,
// plane wave, materials, PMLs and discretization. All lengths are in nanometers
// (see photonics tutorial P01).

// see ONELAB menu and color conventions in P01
pp1 = "1Geometry/";
pp2 = "2Plane wave/";
pp3 = "3Materials/";
pp4 = "4PML/";
pp5 = "5Discretization/";

// Types of PMLs:
CYLINDRICAL = 0;
SPHERICAL = 1;

DefineConstant[
  // Sphere of photonics tutorial P17, centered at the origin; its axis of
  // revolution is the y-axis (see the .pro file):
  r_sph = {50, Min 1, Max 1000, Step 1,
    Name StrCat[pp1, "0Sphere radius [nm]"], Highlight "PeachPuff"}

  // Plane wave of photonics tutorial P15: theta_i is measured from the y-axis
  // (here the axis of revolution) and phi_i around it, from the z-axis towards
  // x; both polarizations, psi_i = 0 (p) and psi_i = 90 degrees (s), are
  // computed in the same run:
  lambda0 = {600, Min 100, Max 5000, Step 1,
    Name StrCat[pp2, "0Wavelength in vacuum [nm]"], Highlight "Khaki"}
  theta_i_deg = {0, Min 0, Max 180, Step 1,
    Name StrCat[pp2, "1Polar angle theta_i (from y) [deg]"], Highlight "Khaki"}
  phi_i_deg = {0, Min 0, Max 360, Step 1,
    Name StrCat[pp2, "2Azimuthal angle phi_i (from z) [deg]"],
    Highlight "Khaki"}
  // Highest azimuthal order |m| (see the .pro file); -1: automatic, i.e. 1 at
  // normal incidence (theta_i = 0 or 180 degrees) and "Ceil[k_bg r_sph] + 5"
  // otherwise:
  m_max_user = {-1, Min -1, Max 50, Step 1,
    Name StrCat[pp2, "3Highest azimuthal order (-1: automatic)"]}

  // Lossless background (water) and possibly lossy sphere, as in photonics
  // tutorial P17:
  epsr_bg = {1.7689, Min 1, Max 20, Step 0.01,
    Name StrCat[pp3, "0Background relative permittivity"],
    Highlight "PaleTurquoise"}
  epsr_sph_re = {9, Min -100, Max 50, Step 0.1,
    Name StrCat[pp3, "1Sphere relative permittivity (real part)"],
    Highlight "PeachPuff"}
  epsr_sph_im = {1, Min 0, Max 50, Step 0.1,
    Name StrCat[pp3, "2Sphere relative permittivity (imaginary part)"],
    Highlight "PeachPuff"}

  // PMLs (see the .pro file) around a half-disk of radius r_dom (spherical
  // PML) or a rectangle 0 < x < r_dom, |y| < r_dom (cylindrical PMLs) of the
  // meridian half-plane, at a distance dist_pml_wl (in wavelengths of the
  // background) from the sphere:
  pml_type = {SPHERICAL, Choices{CYLINDRICAL="Cylindrical (rectangle)",
      SPHERICAL="Spherical (half-disk)"},
    Name StrCat[pp4, "0PML type"], Highlight "Thistle"}
  dist_pml_wl = {0.25, Min 0.05, Max 3, Step 0.05,
    Name StrCat[pp4, "1Distance to the PML [wavelengths]"], Highlight "Thistle"}
  h_pml_wl = {1, Min 0.1, Max 5, Step 0.1,
    Name StrCat[pp4, "2PML thickness [wavelengths]"], Highlight "Thistle"}
  pml_sigma = {1, Min 0.1, Max 10, Step 0.1,
    Name StrCat[pp4, "3PML stretching (imaginary part)"], Highlight "Thistle"}
  nb_elem_wl = {10, Min 1, Max 100, Step 1,
    Name StrCat[pp5, "0Number of elements per wavelength"]}
  nb_elem_sph = {10, Min 1, Max 100, Step 1,
    Name StrCat[pp5, "1Minimum number of elements along a diameter"]}
  // Elements of photonics tutorial P15: edge elements of order 0 to 7 for the
  // components in the meridian plane, nodal elements of order 1 to 8 for the
  // azimuthal component:
  FE_order = {3, Choices{1="1 (edge order 0, nodal order 1)",
      2="2 (edge order 1, nodal order 2)", 3="3 (edge order 2, nodal order 3)",
      4="4 (edge order 3, nodal order 4)", 5="5 (edge order 4, nodal order 5)",
      6="6 (edge order 5, nodal order 6)", 7="7 (edge order 6, nodal order 7)",
      8="8 (edge order 7, nodal order 8)"},
    Name StrCat[pp5, "2Finite elements"]}
  // Order of the mesh (see photonics tutorial P13), 1 (straight), 2 or 3
  // (curved), for any order of the elements:
  geom_order = {2, Choices{1="1 (straight)", 2="2 (curved)", 3="3 (curved)"},
    Name StrCat[pp5, "3Order of the mesh"]}
];

// Refractive indices, wavelength in the background, half-size or radius of the
// domain and of its outer boundary, and angles in radians:
n_bg = Sqrt[epsr_bg];
n_sph = Sqrt[Fabs[epsr_sph_re]];
lambda_bg = lambda0 / n_bg;
r_dom = r_sph + dist_pml_wl * lambda_bg;
r_out = r_dom + h_pml_wl * lambda_bg;
theta_i = theta_i_deg * Pi / 180;
phi_i = phi_i_deg * Pi / 180;

// Highest azimuthal order:
If(m_max_user >= 0)
  m_max = m_max_user;
ElseIf(theta_i_deg == 0 || theta_i_deg == 180)
  m_max = 1;
Else
  m_max = Ceil[2 * Pi * n_bg * r_sph / lambda0] + 5;
EndIf
