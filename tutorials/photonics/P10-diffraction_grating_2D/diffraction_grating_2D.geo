// Gmsh script describing one period of the grating: a rectangular rod of width
// w_rod = fill * period and height h_rod, lying on the substrate (y < 0), in
// the superstrate, with a PML above and below:
//
//   y
//   ^   +---------------------+  y_top + pml_thickness_super
//   |   |         PML         |
//   |   +---------------------+  y_top = h_rod + h_super  <- the plane wave
//   |   |     superstrate     |                              enters here
//   |   |      +-------+      |  h_rod
//   |   |      |  rod  |      |
//   |   +------+-------+------+  0
//   |   |      substrate      |
//   |   +---------------------+  -h_subs
//   |   |         PML         |
//   |   +---------------------+  -h_subs - pml_thickness_subs
//   |
//   +--> x in [-period / 2, period / 2]

Include "diffraction_grating_2D_common.pro";

SetFactory("OpenCASCADE");

// Mesh sizes: "nb_elem_wl" elements per wavelength in each medium (see
// photonics tutorial P01; the real part of the index of the lossy rod is
// computed as in photonics tutorial P03), the PMLs being meshed as the adjacent
// media (see photonics tutorial P05):
n_rod_re = Sqrt[(Sqrt[epsr_rod_re^2 + epsr_rod_im^2] + epsr_rod_re) / 2];
lc_super = lambda0 / (Sqrt[epsr_super] * nb_elem_wl);
lc_rod   = lambda0 / (n_rod_re * nb_elem_wl);
lc_subs  = lambda0 / (Sqrt[epsr_subs] * nb_elem_wl);

// Layers, from bottom to top, and the rod:
Rectangle(1) = {-period / 2, -h_subs - pml_thickness_subs, 0, period,
                pml_thickness_subs};
Rectangle(2) = {-period / 2, -h_subs, 0, period, h_subs};
Rectangle(3) = {-period / 2, 0, 0, period, y_top};
Rectangle(4) = {-period / 2, y_top, 0, period, pml_thickness_super};
Rectangle(5) = {-w_rod / 2, 0, 0, w_rod, h_rod};

// Make all the surfaces conformal, and retrieve them with "Closest" (see
// photonics tutorials P03 and P05):
Coherence;
s() = Closest {0, -h_subs - pml_thickness_subs / 2, 0} { Surface{:}; };
pml_below = s(0);
s() = Closest {0, -h_subs / 2, 0} { Surface{:}; };
subs = s(0);
s() = Closest {0, h_rod / 2, 0} { Surface{:}; };
rod = s(0);
s() = Closest {0, y_top - h_super / 2, 0} { Surface{:}; };
super = s(0);
s() = Closest {0, y_top + pml_thickness_super / 2, 0} { Surface{:}; };
pml_above = s(0);
// The superstrate may contain two more pieces, on both sides of the rod:
super() = Surface{:};
super() -= {pml_below, subs, rod, pml_above};

// Lateral boundaries (several curves on each side) and horizontal interfaces
// with the PMLs, in thin bounding boxes:
e = lc_super / 100;
y_min = -h_subs - pml_thickness_subs - e;
y_max = y_top + pml_thickness_super + e;
left() = Curve In BoundingBox{-period / 2 - e, y_min, -e, -period / 2 + e, y_max, e};
right() = Curve In BoundingBox{period / 2 - e, y_min, -e, period / 2 + e, y_max, e};
top() = Curve In BoundingBox{-period / 2 - e, y_top - e, -e, period / 2 + e, y_top + e, e};
bottom() = Curve In BoundingBox{-period / 2 - e, -h_subs - e, -e, period / 2 + e, -h_subs + e, e};

// Periodic meshes on the lateral boundaries (see photonics tutorial P06): each
// curve on the right is the translated copy of the curve on the left at the
// same height:
Periodic Curve{right()} = {left()} Translate{period, 0, 0};

// The substrate after the superstrate, so that it is meshed uniformly (see
// photonics tutorial P09):
MeshSize{ PointsOf{ Surface{super(), pml_above}; } } = lc_super;
MeshSize{ PointsOf{ Surface{pml_below, subs}; } } = lc_subs;
MeshSize{ PointsOf{ Surface{rod}; } } = lc_rod;

// Straight (first order) elements: the rod and the layers are rectangular,
// and straight elements represent them exactly. A mesh of the order of the
// elements would only cost more, the hierarchical functions of the .pro file
// keeping their order on it (see photonics tutorial P09):
Mesh.ElementOrder = 1;

Physical Surface("Rod", 1) = {rod};
Physical Surface("Superstrate", 2) = {super()};
Physical Surface("Substrate", 3) = {subs};
Physical Surface("PML above", 4) = {pml_above};
Physical Surface("PML below", 5) = {pml_below};
Physical Curve("Left boundary", 10) = {left()};
Physical Curve("Right boundary", 11) = {right()};
Physical Curve("Superstrate / PML interface", 12) = {top()};
Physical Curve("Substrate / PML interface", 13) = {bottom()};

// see geometry color conventions in P01
Recursive Color MediumPurple1 { Physical Surface{4, 5}; }
Recursive Color DarkTurquoise { Physical Surface{2}; }
Recursive Color RoyalBlue1 { Physical Surface{3}; }
Recursive Color LightSalmon { Physical Surface{1}; }
