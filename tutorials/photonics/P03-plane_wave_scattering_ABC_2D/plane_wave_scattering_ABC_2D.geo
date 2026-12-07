// Gmsh script describing the 2D geometry: a circular cylinder of radius r_scat,
// in a circular computational domain of radius r_dom.

Include "plane_wave_scattering_ABC_2D_common.pro";

SetFactory("OpenCASCADE");

// Mesh sizes: "nb_elem_wl" elements per wavelength in each medium (see
// photonics tutorial P01). The refractive index of the cylinder is
// "n = Sqrt[epsr mur]", whose real part is computed from the real and imaginary
// parts of "epsr mur":
n_bg = Sqrt[epsr_bg];
nn_re = epsr_scat_re * mur_scat_re - epsr_scat_im * mur_scat_im;
nn_im = epsr_scat_re * mur_scat_im + epsr_scat_im * mur_scat_re;
n_scat_re = Sqrt[(Sqrt[nn_re^2 + nn_im^2] + nn_re) / 2];
lc_bg   = lambda0 / (n_bg * nb_elem_wl);
lc_scat = lambda0 / (n_scat_re * nb_elem_wl);

Disk(1) = {0, 0, 0, r_scat};
Disk(2) = {0, 0, 0, r_dom};

// Make the two disks conformal (see GetDP tutorial 3)
Coherence;

// The boolean operation hidden behind "Coherence" may change the tags of the
// geometrical entities: the "Closest" command retrieves the cylinder, the
// background and the outer boundary from a point. It returns the tags of all
// the given entities (here "Surface{:}", all the surfaces), ordered by their
// distance to the point, so that its first element, "(0)" below, is the entity
// that contains the point, or the closest one:
scat() = Closest {0, 0, 0} { Surface{:}; };
bg() = Closest {(r_scat + r_dom) / 2, 0, 0} { Surface{:}; };
bnd() = Closest {r_dom, 0, 0} { Curve{:}; };

// Set characteristic lengths per domain, from the coarse mesh size to the small
// one (points shared by two domains get the size of the last one):
MeshSize{ PointsOf{ Surface{bg(0)}; } } = lc_bg;
MeshSize{ PointsOf{ Surface{scat(0)}; } } = lc_scat;

// Curved elements: the mesh order is the finite element order (isoparametric
// elements, see the FunctionSpace in "plane_wave_scattering_ABC_2D.pro"), up
// to order 4, the highest order of the meshes that GetDP reads; straight
// (first-order) elements otherwise:
Mesh.ElementOrder = (FLAG_CURVED ? Min[FE_order, 4] : 1);

Physical Surface("Cylinder", 1) = {scat(0)};
Physical Surface("Background", 2) = {bg(0)};
Physical Curve("Outer boundary", 10) = {bnd(0)};

// see geometry color conventions in P01
Recursive Color DarkTurquoise { Physical Surface{2}; }
Recursive Color LightSalmon { Physical Surface{1};}
