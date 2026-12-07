// Gmsh script describing one period of the grating of photonics tutorial P10:
// a rectangular rod of width w_rod = fill * period and height h_rod, lying on
// the substrate (y < 0), in the superstrate, without PMLs: the domain ends
// with the top and bottom modal ports (see the .pro file):
//
//   y
//   ^   +=====================+  y_top = h_rod + h_super  <- top port
//   |   |     superstrate     |
//   |   |      +-------+      |  h_rod
//   |   |      |  rod  |      |
//   |   +------+-------+------+  0
//   |   |      substrate      |
//   |   +=====================+  y_bot = -h_subs  <- bottom port
//   |
//   +--> x in [-period / 2, period / 2]

Include "diffraction_grating_2D_modal_ports_common.pro";

SetFactory("OpenCASCADE");

// Mesh sizes: "nb_elem_wl" elements per wavelength in each medium (see
// photonics tutorial P01; the real part of the index of the lossy rod is
// computed as in photonics tutorial P03):
n_rod_re = Sqrt[(Sqrt[epsr_rod_re^2 + epsr_rod_im^2] + epsr_rod_re) / 2];
lc_super = lambda0 / (Sqrt[epsr_super] * nb_elem_wl);
lc_rod   = lambda0 / (n_rod_re * nb_elem_wl);
lc_subs  = lambda0 / (Sqrt[epsr_subs] * nb_elem_wl);

// Substrate, superstrate and the rod:
Rectangle(1) = {-period / 2, y_bot, 0, period, h_subs};
Rectangle(2) = {-period / 2, 0, 0, period, y_top};
Rectangle(3) = {-w_rod / 2, 0, 0, w_rod, h_rod};

// Make all the surfaces conformal, and retrieve them with "Closest" (see
// photonics tutorials P03 and P05):
Coherence;
s() = Closest {0, y_bot / 2, 0} { Surface{:}; };
subs = s(0);
s() = Closest {0, h_rod / 2, 0} { Surface{:}; };
rod = s(0);
// The superstrate: one or more pieces (above and on both sides of the rod):
super() = Surface{:};
super() -= {subs, rod};

// Lateral boundaries (several curves on each side), and the top and bottom
// boundaries (the ports), in thin bounding boxes:
e = lc_super / 100;
y_min = y_bot - e;
y_max = y_top + e;
left() = Curve In BoundingBox{-period / 2 - e, y_min, -e, -period / 2 + e, y_max, e};
right() = Curve In BoundingBox{period / 2 - e, y_min, -e, period / 2 + e, y_max, e};
top() = Curve In BoundingBox{-period / 2 - e, y_top - e, -e, period / 2 + e, y_top + e, e};
bottom() = Curve In BoundingBox{-period / 2 - e, y_bot - e, -e, period / 2 + e, y_bot + e, e};

// Periodic meshes on the lateral boundaries (see photonics tutorial P06): each
// curve on the right is the translated copy of the curve on the left at the
// same height:
Periodic Curve{right()} = {left()} Translate{period, 0, 0};

// The substrate after the superstrate, so that it is meshed uniformly (see
// photonics tutorial P09):
MeshSize{ PointsOf{ Surface{super()}; } } = lc_super;
MeshSize{ PointsOf{ Surface{subs}; } } = lc_subs;
MeshSize{ PointsOf{ Surface{rod}; } } = lc_rod;

// Straight (first order) elements: the rod and the layers are rectangular,
// and straight elements represent them exactly. A mesh of the order of the
// elements would only cost more, the hierarchical functions of the .pro file
// keeping their order on it (see photonics tutorial P09):
Mesh.ElementOrder = 1;

Physical Surface("Rod", 1) = {rod};
Physical Surface("Superstrate", 2) = {super()};
Physical Surface("Substrate", 3) = {subs};
Physical Curve("Left boundary", 10) = {left()};
Physical Curve("Right boundary", 11) = {right()};
Physical Curve("Top boundary (port)", 12) = {top()};
Physical Curve("Bottom boundary (port)", 13) = {bottom()};

// see geometry color conventions in P01
Recursive Color DarkTurquoise { Physical Surface{2}; }
Recursive Color RoyalBlue1 { Physical Surface{3}; }
Recursive Color LightSalmon { Physical Surface{1}; }
