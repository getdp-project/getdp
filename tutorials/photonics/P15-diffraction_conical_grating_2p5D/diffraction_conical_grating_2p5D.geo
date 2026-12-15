// Gmsh script describing one period of the grating of photonics tutorial P10,
// in the plane xy: a rectangular rod of width w_rod = fill * period and height
// h_rod, invariant along z, lying on the substrate (y < 0), in the
// superstrate, with a PML above and below. The geometry, the mesh sizes, the
// physical regions and the mesh itself, of straight elements (see
// "Mesh.ElementOrder" below), are those of P10.
//
//   y
//   ^   +---------------------+  y_top + pml_thickness_super
//   |   |         PML         |
//   |   +---------------------+  y_top = h_rod + h_super
//   |   |     superstrate     |
//   |   |      +-------+      |  h_rod
//   |   |      |  rod  |      |
//   |   +------+-------+------+  0
//   |   |      substrate      |
//   |   +---------------------+  -h_subs
//   |   |         PML         |
//   |   +---------------------+  -h_subs - pml_thickness_subs
//   |
//   +--> x in [-period / 2, period / 2]   (z: along the rods)

Include "diffraction_conical_grating_2p5D_common.pro";

SetFactory("OpenCASCADE");

// Mesh sizes, as in photonics tutorial P10:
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
// photonics tutorial P10):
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

// Periodic meshes on the lateral boundaries, as in photonics tutorial P10:
Periodic Curve{right()} = {left()} Translate{period, 0, 0};

// The substrate after the superstrate, so that it is meshed uniformly (see
// photonics tutorial P09):
MeshSize{ PointsOf{ Surface{super(), pml_above}; } } = lc_super;
MeshSize{ PointsOf{ Surface{pml_below, subs}; } } = lc_subs;
MeshSize{ PointsOf{ Surface{rod}; } } = lc_rod;

Physical Surface("Rod", 1) = {rod};
Physical Surface("Superstrate", 2) = {super()};
Physical Surface("Substrate", 3) = {subs};
Physical Surface("PML above", 4) = {pml_above};
Physical Surface("PML below", 5) = {pml_below};
Physical Curve("Left boundary", 10) = {left()};
Physical Curve("Right boundary", 11) = {right()};
Physical Curve("Superstrate / PML interface", 12) = {top()};
Physical Curve("Substrate / PML interface", 13) = {bottom()};

// Straight (first order) elements: the rods and the interface are straight,
// and straight elements represent them exactly. Set here so that a default
// order saved in the options of Gmsh does not apply. Curved elements, for
// rounded rods, are easily adapted from photonics tutorial P18 (parameter
// "geom_order").
Mesh.ElementOrder = 1;

// see geometry color conventions in P01
Recursive Color MediumPurple1 { Physical Surface{4, 5}; }
Recursive Color DarkTurquoise { Physical Surface{2}; }
Recursive Color RoyalBlue1 { Physical Surface{3}; }
Recursive Color LightSalmon { Physical Surface{1}; }
