// Gmsh script describing the unit cell of the simple cubic lattice of spheres.
//
// Bravais lattice. A crystal is invariant by the translations of its Bravais
// lattice, the set of points
//
//   R = n1 a1 + n2 a2 + n3 a3,  with n1, n2, n3 integers,
//
// where the three lattice vectors (or primitive vectors) a1, a2 and a3 are
// linearly independent, and such that any translation which leaves the crystal
// unchanged is one of the vectors "R". A unit cell is a region whose
// translations by all the vectors "R" fill space without overlapping: the
// crystal is the content of one cell (its basis, or motif) repeated at each
// point of the lattice. The usual cell is the parallelepiped spanned by a1, a2
// and a3, here centered at the origin: the points "u1 a1 + u2 a2 + u3 a3" with
// "-1/2 <= u1, u2, u3 <= 1/2", where "u" are the coordinates in the lattice
// basis (the lattice coordinates). Its opposite faces "uj = -1/2" and "uj =
// +1/2" are the images of each other by the translation aj: the Bloch
// conditions link them (see "modes_photonic_crystal_cubic_3D.pro").
//
// Simple cubic lattice. The three lattice vectors are orthogonal, and their
// length is the lattice constant "a_lat":
//
//   a1 = a_lat (1, 0, 0),  a2 = a_lat (0, 1, 0),  a3 = a_lat (0, 0, 1).
//
// The lattice coordinates are simply "u = x / a_lat", and the cell is the cube
// [-a_lat / 2, a_lat / 2]^3, made directly with "Box". The basis is a single
// sphere of radius "r_sph" at the center of the cube. The sphere lies inside
// the cell ("r_sph < a_lat / 2"): the six faces of the cell are plain squares,
// in the background.

Include "modes_photonic_crystal_cubic_3D_common.pro";

SetFactory("OpenCASCADE");

// Mesh sizes: "nb_elem_wl" elements per wavelength in each medium, at the
// highest normalized frequency of interest, i.e. for the wavelength in vacuum
// "a_lat / freq_norm_max" (see photonics tutorial P06), and at least 5
// elements along a diameter of the sphere, which Gmsh needs to mesh it (with
// the empty lattice of the .pro file, the sphere would otherwise be meshed as
// coarsely as the background):
lc_bg = a_lat / (freq_norm_max * Sqrt[epsr_bg] * nb_elem_wl);
lc_sph = Min[a_lat / (freq_norm_max * Sqrt[epsr_sph] * nb_elem_wl),
             2 * r_sph / 5];

Box(1) = {-a_lat / 2, -a_lat / 2, -a_lat / 2, a_lat, a_lat, a_lat};
Sphere(2) = {0, 0, 0, r_sph};

// Make the sphere and the rest of the cell conformal (see GetDP tutorial 3),
// and retrieve the volumes and the faces of the cell with "Closest" (see
// photonics tutorial P03), from the center of the sphere, a corner of the cell
// and the centers of the faces:
Coherence;
s() = Closest {0, 0, 0} { Volume{:}; };
sphere = s(0);
s() = Closest {a_lat / 2, a_lat / 2, a_lat / 2} { Volume{:}; };
background = s(0);
s() = Closest {-a_lat / 2, 0, 0} { Surface{:}; };
f1m = s(0);
s() = Closest {a_lat / 2, 0, 0} { Surface{:}; };
f1p = s(0);
s() = Closest {0, -a_lat / 2, 0} { Surface{:}; };
f2m = s(0);
s() = Closest {0, a_lat / 2, 0} { Surface{:}; };
f2p = s(0);
s() = Closest {0, 0, -a_lat / 2} { Surface{:}; };
f3m = s(0);
s() = Closest {0, 0, a_lat / 2} { Surface{:}; };
f3p = s(0);

// Periodic meshes on the linked faces (see photonics tutorial P06), with the
// translations a1, a2 and a3:
Periodic Surface{f1p} = {f1m} Translate{a_lat, 0, 0};
Periodic Surface{f2p} = {f2m} Translate{0, a_lat, 0};
Periodic Surface{f3p} = {f3m} Translate{0, 0, a_lat};

// Mesh sizes (points shared by the two regions get the size of the last one):
MeshSize{ PointsOf{ Volume{background}; } } = lc_bg;
MeshSize{ PointsOf{ Volume{sphere}; } } = lc_sph;

Physical Volume("Sphere", 1) = {sphere};
Physical Volume("Background", 2) = {background};
Physical Surface("Face x = -a/2", 101) = {f1m};
Physical Surface("Face x = +a/2", 102) = {f1p};
Physical Surface("Face y = -a/2", 201) = {f2m};
Physical Surface("Face y = +a/2", 202) = {f2p};
Physical Surface("Face z = -a/2", 301) = {f3m};
Physical Surface("Face z = +a/2", 302) = {f3p};

// Order of the mesh (see "modes_photonic_crystal_cubic_3D_common.pro"), with
// an optimization of the curved mesh, which may otherwise contain inverted
// elements near the sphere:
Mesh.ElementOrder = geom_order;
Mesh.HighOrderOptimize = (geom_order > 1 ? 1 : 0);

// see geometry color conventions in P01
Recursive Color DarkTurquoise { Physical Volume{2}; }
Recursive Color LightSalmon { Physical Volume{1}; }
