// Parameters shared by Gmsh and GetDP (see photonics tutorial P01): geometry,
// point source, materials, PMLs and discretization. All lengths are in
// nanometers (see photonics tutorial P01).

// see ONELAB menu and color conventions in P01
pp1 = "1Geometry/";
pp2 = "2Point source/";
pp3 = "3Materials/";
pp4 = "4PML/";
pp5 = "5Discretization/";

// Clusters of spheres and types of PMLs:
SINGLE = 0;
DIMER = 1;
TRIMER = 2;
CARTESIAN = 0;
SPHERICAL = 1;

DefineConstant[
  // A single sphere centered at the origin (that of photonics tutorial P17,
  // the validation case, see the driver), or a dimer or an L-shaped trimer of
  // identical spheres separated by gaps of width d_gap, added to the sphere as
  // described in photonics tutorial P17 ("Other scatterers"):
  cluster = {SINGLE, Choices{SINGLE="Single sphere", DIMER="Dimer",
      TRIMER="L-shaped trimer"},
    Name StrCat[pp1, "0Spheres"], Highlight "PeachPuff"}
  r_sph = {50, Min 1, Max 1000, Step 1,
    Name StrCat[pp1, "1Sphere radius [nm]"], Highlight "PeachPuff"}
  // Gap of the dimer and the trimer; the dipole lies at the center of the gap
  // between the first two spheres, i.e. at the distance d_gap / 2 from the
  // surface of the first one (for the single sphere as well):
  d_gap = {20, Min 0.5, Max 1000, Step 0.5,
    Name StrCat[pp1, "2Gap between the spheres [nm]"], Highlight "PeachPuff"}

  lambda0 = {600, Min 100, Max 5000, Step 1,
    Name StrCat[pp2, "0Wavelength in vacuum [nm]"], Highlight "Khaki"}
  FLAG_TOTAL = {1, Choices{0="Scattered field", 1="Total field"},
    Name StrCat[pp2, "1Formulation"]}
  // Length of the current element that represents the dipole in the total
  // field formulation (see the .pro file):
  l_src = {2, Min 0.01, Max 100, Step 0.1, Visible (FLAG_TOTAL == 1),
    Name StrCat[pp2, "2Length of the current element [nm]"], Highlight "Khaki"}

  // Lossless background (water), possibly lossy spheres (or the background
  // itself: free space); for a dispersive material (e.g. gold), the driver
  // sets the permittivity at each wavelength:
  epsr_bg = {1.7689, Min 1, Max 20, Step 0.01,
    Name StrCat[pp3, "0Background relative permittivity"],
    Highlight "PaleTurquoise"}
  FLAG_FREE_SPACE = {0, Choices{0="Spheres", 1="Free space (no spheres)"},
    Name StrCat[pp3, "1Spheres or free space"]}
  epsr_sph_re = {9, Min -100, Max 50, Step 0.1, Visible (FLAG_FREE_SPACE == 0),
    Name StrCat[pp3, "2Spheres relative permittivity (real part)"],
    Highlight "PeachPuff"}
  epsr_sph_im = {1, Min 0, Max 50, Step 0.1, Visible (FLAG_FREE_SPACE == 0),
    Name StrCat[pp3, "3Spheres relative permittivity (imaginary part)"],
    Highlight "PeachPuff"}

  // PMLs and discretization of photonics tutorial P17, and the minimum number
  // of elements across a gap (see the .geo file):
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
  nb_elem_sph = {6, Min 1, Max 100, Step 1,
    Name StrCat[pp5, "1Minimum number of elements along a diameter"]}
  nb_elem_gap = {3, Min 1, Max 100, Step 1,
    Name StrCat[pp5, "2Minimum number of elements across a gap"]}
  // Around the source, the elements at the distance R from it have the size
  // R / nb_elem_src (see the .geo file):
  nb_elem_src = {2, Min 1, Max 20, Step 1,
    Name StrCat[pp5, "3Elements per distance to the source"]}
  FE_order = {2, Choices{0="0 (6 DOFs, Whitney)", 1="1 (12 DOFs)",
      2="2 (30 DOFs)", 3="3 (60 DOFs)"},
    Name StrCat[pp5, "4Finite element order"]}
  // Order of the mesh, 1 (straight) to 3 (curved), a parameter of its own
  // with the edge elements (see photonics tutorial P13). The order 3 is several
  // times slower than the order 2, for a small change of the results:
  geom_order = {2, Choices{1="1 (straight)", 2="2 (curved)", 3="3 (curved)"},
    Name StrCat[pp5, "5Order of the mesh"]}
];

// Centers of the spheres. The dimer lies along x, with the gap at the origin;
// the trimer adds a third sphere above the first one (along y), forming an L:
//
//    trimer:   (2)                dimer:   (0) (1)
//               |
//              (0) -- (1)
//
// Both are centered at the origin:
c = r_sph + d_gap / 2;
If(cluster == SINGLE)
  nb_sph = 1;
  x_sph() = {0}; y_sph() = {0};
ElseIf(cluster == DIMER)
  nb_sph = 2;
  x_sph() = {-c, c}; y_sph() = {0, 0};
Else
  nb_sph = 3;
  x_sph() = {-c, c, -c}; y_sph() = {-c, -c, c};
EndIf

// Position of the dipole, at the distance d_gap / 2 from the first sphere,
// along x (the center of the gap for the dimer and the trimer):
x_src = x_sph(0) + c;
y_src = y_sph(0);
z_src = 0;

// Radius of the smallest sphere centered at the origin that contains the
// spheres and the source:
r_circ = Max[Sqrt[x_sph(0)^2 + y_sph(0)^2] + r_sph,
             Sqrt[x_src^2 + y_src^2] + l_src];

// Refractive indices, wavelength in the background, half-side or radius of
// the domain and of its outer boundary, and radius of the sphere of the far
// field (see photonics tutorial P17):
n_bg = Sqrt[epsr_bg];
n_sph = Sqrt[Fabs[epsr_sph_re]];
lambda_bg = lambda0 / n_bg;
r_dom = r_circ + dist_pml_wl * lambda_bg;
r_out = r_dom + h_pml_wl * lambda_bg;
r_far = (r_circ + r_dom) / 2;

// Radius of the ball around the source left out of the error in free space
// (see the .pro file):
r_ball = lambda_bg / 10;
