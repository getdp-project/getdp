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

// Types of PMLs:
CARTESIAN = 0;
SPHERICAL = 1;

DefineConstant[
  // A sphere centered at the origin (the validation case of the Mie series,
  // see the driver; see the .pro file to add other scatterers):
  r_sph = {50, Min 1, Max 1000, Step 1,
    Name StrCat[pp1, "0Sphere radius [nm]"], Highlight "PeachPuff"}

  // Plane wave of photonics tutorials P12 and P14, computed for the two
  // polarizations psi0 = 0 (p) and psi0 = 90 degrees (s) in the same run:
  lambda0 = {600, Min 100, Max 5000, Step 1,
    Name StrCat[pp2, "0Wavelength in vacuum [nm]"], Highlight "Khaki"}
  theta0_deg = {0, Min 0, Max 180, Step 1,
    Name StrCat[pp2, "1Polar angle theta0 [deg]"], Highlight "Khaki"}
  phi0_deg = {0, Min 0, Max 360, Step 1,
    Name StrCat[pp2, "2Azimuthal angle phi0 [deg]"], Highlight "Khaki"}

  // Lossless background (water), possibly lossy sphere; for a dispersive
  // material (e.g. the silicon sphere in air of the study "kerker" of the
  // driver), the driver sets the permittivity at each wavelength:
  epsr_bg = {1.7689, Min 1, Max 20, Step 0.01,
    Name StrCat[pp3, "0Background relative permittivity"],
    Highlight "PaleTurquoise"}
  epsr_sph_re = {9, Min -100, Max 50, Step 0.1,
    Name StrCat[pp3, "1Sphere relative permittivity (real part)"],
    Highlight "PeachPuff"}
  epsr_sph_im = {1, Min 0, Max 50, Step 0.1,
    Name StrCat[pp3, "2Sphere relative permittivity (imaginary part)"],
    Highlight "PeachPuff"}

  // PMLs (see the .pro file) around a cube or a ball of half-side or radius
  // r_dom, at a distance dist_pml_wl (in wavelengths of the background) from
  // the sphere of radius r_circ that contains the scatterers (see below):
  pml_type = {SPHERICAL, Choices{CARTESIAN="Cartesian (cube)",
      SPHERICAL="Spherical (ball)"},
    Name StrCat[pp4, "0PML type"], Highlight "Thistle"}
  dist_pml_wl = {0.25, Min 0.05, Max 3, Step 0.05,
    Name StrCat[pp4, "1Distance to the PML [wavelengths]"], Highlight "Thistle"}
  h_pml_wl = {1, Min 0.1, Max 5, Step 0.1,
    Name StrCat[pp4, "2PML thickness [wavelengths]"], Highlight "Thistle"}
  pml_sigma = {1, Min 0.1, Max 10, Step 0.1,
    Name StrCat[pp4, "3PML stretching (imaginary part)"], Highlight "Thistle"}
  nb_elem_wl = {6, Min 1, Max 100, Step 1,
    Name StrCat[pp5, "0Number of elements per wavelength"]}
  // Minimum number of elements along a diameter of the sphere (for a small
  // sphere, which the wavelength does not resolve):
  nb_elem_sph = {6, Min 1, Max 100, Step 1,
    Name StrCat[pp5, "1Minimum number of elements along a diameter"]}
  FE_order = {2, Choices{0="0 (6 DOFs, Whitney)", 1="1 (12 DOFs)",
      2="2 (30 DOFs)", 3="3 (60 DOFs)"},
    Name StrCat[pp5, "2Finite element order"]}
  // Order of the mesh, 1 (straight) to 3 (curved), a parameter of its own
  // with the edge elements (see photonics tutorial P13). The order 3 is several
  // times slower than the order 2, for a small change of the results:
  geom_order = {2, Choices{1="1 (straight)", 2="2 (curved)", 3="3 (curved)"},
    Name StrCat[pp5, "3Order of the mesh"]}

  // Highest order n of the multipole expansion of the scattered field (see
  // the .pro file):
  n_max = {3, Min 1, Max 10, Step 1,
    Name StrCat[pp6, "0Highest multipole order n_max"]}
];

// Number of vector spherical harmonics up to the order n_max:
p_max = n_max * (n_max + 2);

// Radius of the smallest sphere centered at the origin that contains the
// scatterers, here the sphere itself (see the .pro file for other
// scatterers): the sizes of the domain below follow from it.
r_circ = r_sph;

// Refractive indices, wavelength in the background, and half-side or radius
// of the domain and of its outer boundary:
n_bg = Sqrt[epsr_bg];
n_sph = Sqrt[Fabs[epsr_sph_re]];
lambda_bg = lambda0 / n_bg;
r_dom = r_circ + dist_pml_wl * lambda_bg;
r_out = r_dom + h_pml_wl * lambda_bg;

// Radius of the sphere of the mesh on which the scattered field is projected
// on the multipoles (see the .pro file), halfway between the scatterers and
// the PMLs, and radius of the sphere on which the near fields are given to the
// far-field plugin, halfway in the shell between that sphere and the PMLs
// (see "plane_wave_scattering_3D_far_field.geo"):
r_proj = (r_circ + r_dom) / 2;
r_far = (r_proj + r_dom) / 2;

// Angles in radians:
theta0 = theta0_deg * Pi / 180;
phi0 = phi0_deg * Pi / 180;
