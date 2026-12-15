// Gmsh script describing the unit cell of the 2D photonic crystal: a square of
// side "period" centered on a circular rod of radius r_rod.
//
//        y
//        ^      top (linked to bottom)
//        +-----------------+
//        |                 |
//   left |      (rod)      | right (linked to left)
//        |        +--> x   |
//        |                 |
//        +-----------------+
//              bottom

Include "modes_photonic_crystal_2D_common.pro";

SetFactory("OpenCASCADE");

// Mesh sizes: "nb_elem_wl" elements per wavelength in each medium, at the
// highest normalized frequency of interest (see photonics tutorial P02):
lambda0_min = period / freq_norm_max;
lc_bg  = lambda0_min / (Sqrt[epsr_bg] * nb_elem_wl);
lc_rod = lambda0_min / (Sqrt[epsr_rod] * nb_elem_wl);

Rectangle(1) = {-period / 2, -period / 2, 0, period, period};
Disk(2) = {0, 0, 0, r_rod};

// Make the rod and the square conformal, and retrieve the surfaces and the
// boundaries of the cell (see photonics tutorial P03):
Coherence;
rod() = Closest {0, 0, 0} { Surface{:}; };
bg() = Closest {(r_rod + period / 2) / 2, 0, 0} { Surface{:}; };
left() = Closest {-period / 2, 0, 0} { Curve{:}; };
right() = Closest {period / 2, 0, 0} { Curve{:}; };
bottom() = Closest {0, -period / 2, 0} { Curve{:}; };
top() = Closest {0, period / 2, 0} { Curve{:}; };

// The Bloch conditions link each node of the right (top) boundary to the node
// of the left (bottom) boundary obtained by a translation of one period: the
// meshes of the linked boundaries must be identical, up to this translation.
// "Periodic Curve" asks Gmsh to mesh the right (top) boundary as the
// translated copy of the left (bottom) one:
Periodic Curve{right(0)} = {left(0)} Translate{period, 0, 0};
Periodic Curve{top(0)} = {bottom(0)} Translate{0, period, 0};

// Set characteristic lengths per domain; points shared by two domains get the
// size of the last one:
MeshSize{ PointsOf{ Surface{bg(0)}; } } = lc_bg;
MeshSize{ PointsOf{ Surface{rod(0)}; } } = lc_rod;

// Curved elements, as in photonics tutorial P03 (see
// "modes_photonic_crystal_2D.pro"), isoparametric up to order 4 and of order
// 4 beyond:
Mesh.ElementOrder = Min[FE_order, 4];

Physical Surface("Rod", 1) = {rod(0)};
Physical Surface("Background", 2) = {bg(0)};
Physical Curve("Left boundary", 10) = {left(0)};
Physical Curve("Right boundary", 11) = {right(0)};
Physical Curve("Bottom boundary", 20) = {bottom(0)};
Physical Curve("Top boundary", 21) = {top(0)};
// A corner of the cell, where the global values are evaluated (see photonics
// tutorial P02):
corner() = Closest {-period / 2, -period / 2, 0} { Point{:}; };
Physical Point("Global values", 100) = {corner(0)};

// see geometry color conventions in P01
Recursive Color DarkTurquoise { Physical Surface{2}; }
Recursive Color LightSalmon { Physical Surface{1}; }
