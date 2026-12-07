// Gmsh script describing the 2D geometry: a rectangular rod of width w_rod and
// height h_rod, lying on a substrate (y < 0), in the superstrate (y > 0), in
// the rectangular domain [-x_dom, x_dom] x [-h_subs, y_top], with "y_top =
// h_rod + h_super", surrounded by Cartesian PMLs (see photonics tutorial P05).
// Each PML continues the medium it is adjacent to: the PMLs along the sides are
// split at y = 0.
//
//   +--------+--------------------+--------+  y_top + pml_thickness_super
//   | corner |       PML y        | corner |
//   +--------+--------------------+--------+  y_top = h_rod + h_super
//   | PML x  |     superstrate    | PML x  |
//   |        |       +-----+      |        |  h_rod
//   |        |       | rod |      |        |
//   +--------+-------+-----+------+--------+  0
//   | PML x  |      substrate     | PML x  |
//   +--------+--------------------+--------+  -h_subs
//   | corner |       PML y        | corner |
//   +--------+--------------------+--------+  -h_subs - pml_thickness_subs
//          -x_dom               x_dom

Include "plane_wave_scattering_substrate_2D_common.pro";

SetFactory("OpenCASCADE");

// Mesh sizes: "nb_elem_wl" elements per wavelength in each medium (see
// photonics tutorial P01), with the real part of the complex index "n =
// Sqrt[epsr]" of the lossy rod (see photonics tutorial P03), the PMLs being
// meshed as the adjacent media (see photonics tutorial P05):
n_rod_re = Sqrt[(Sqrt[epsr_rod_re^2 + epsr_rod_im^2] + epsr_rod_re) / 2];
lc_super = lambda0 / (Sqrt[epsr_super] * nb_elem_wl);
lc_rod   = lambda0 / (n_rod_re * nb_elem_wl);
lc_subs  = lambda0 / (Sqrt[epsr_subs] * nb_elem_wl);

// The domain and the PMLs form a grid of 4 rows (PML, substrate,
// superstrate, PML) and 3 columns (PML, domain, PML), as in photonics tutorial
// P05: the lower left corners of the columns and rows are at "x0[i]" and
// "y0[j]", their widths and heights are "wx[i]" and "wy[j]":
x0[] = {-x_dom - pml_thickness_x, -x_dom, x_dom};
wx[] = {pml_thickness_x, 2 * x_dom, pml_thickness_x};
y0[] = {-h_subs - pml_thickness_subs, -h_subs, 0, y_top};
wy[] = {pml_thickness_subs, h_subs, y_top, pml_thickness_super};
For i In {0 : 2}
  For j In {0 : 3}
    Rectangle(news) = {x0[i], y0[j], 0, wx[i], wy[j]};
  EndFor
EndFor
Rectangle(news) = {-w_rod / 2, 0, 0, w_rod, h_rod};

// Make all the surfaces conformal, and retrieve them with "Closest" (see
// photonics tutorials P03 and P05), from the center of each rectangle (the
// superstrate from a point beside the rod):
Coherence;
s() = Closest {0, h_rod / 2, 0} { Surface{:}; };  rod = s(0);
pml_x_subs() = {}; pml_x_super() = {};
pml_y_subs() = {}; pml_y_super() = {};
pml_xy_subs() = {}; pml_xy_super() = {};
For i In {0 : 2}
  For j In {0 : 3}
    xc = x0[i] + wx[i] / 2;
    yc = y0[j] + wy[j] / 2;
    If(i == 1 && j == 2)
      xc = (w_rod / 2 + x_dom) / 2;
    EndIf
    s() = Closest {xc, yc, 0} { Surface{:}; };
    If(i == 1 && j == 1)
      subs = s(0);
    ElseIf(i == 1 && j == 2)
      super = s(0);
    ElseIf(i == 1 && j == 0)
      pml_y_subs() += s(0);
    ElseIf(i == 1 && j == 3)
      pml_y_super() += s(0);
    ElseIf(j == 1)
      pml_x_subs() += s(0);
    ElseIf(j == 2)
      pml_x_super() += s(0);
    ElseIf(j == 0)
      pml_xy_subs() += s(0);
    Else
      pml_xy_super() += s(0);
    EndIf
  EndFor
EndFor

// Points shared by two domains get the size of the last one (see photonics
// tutorial P03): the size of the substrate is given after that of the
// superstrate, so that the substrate is meshed uniformly up to the interface
// (the superstrate is then refined near the interface):
MeshSize{ PointsOf{ Surface{super, pml_x_super(), pml_y_super(), pml_xy_super()}; } } = lc_super;
MeshSize{ PointsOf{ Surface{subs, pml_x_subs(), pml_y_subs(), pml_xy_subs()}; } } = lc_subs;
MeshSize{ PointsOf{ Surface{rod}; } } = lc_rod;

Physical Surface("Rod", 1) = {rod};
Physical Surface("Superstrate", 2) = {super};
Physical Surface("Substrate", 3) = {subs};
Physical Surface("PML x, superstrate", 4) = {pml_x_super()};
Physical Surface("PML y, superstrate", 5) = {pml_y_super()};
Physical Surface("PML corners, superstrate", 6) = {pml_xy_super()};
Physical Surface("PML x, substrate", 7) = {pml_x_subs()};
Physical Surface("PML y, substrate", 8) = {pml_y_subs()};
Physical Surface("PML corners, substrate", 9) = {pml_xy_subs()};

// Straight (first order) elements: the rod and the interface are straight,
// and straight elements represent them exactly. Set here so that a default
// order saved in the options of Gmsh does not apply: a mesh of order 2 would
// only cost more, the hierarchical functions of the .pro file keeping their
// order on it. Curved elements, for a rounded rod, are easily adapted from
// photonics tutorial P03 (flag FLAG_CURVED: mesh of the order of the
// elements).
Mesh.ElementOrder = 1;

// see geometry color conventions in P01
Recursive Color MediumPurple1 { Physical Surface{4, 5, 6, 7, 8, 9}; }
Recursive Color DarkTurquoise { Physical Surface{2}; }
Recursive Color RoyalBlue1 { Physical Surface{3}; }
Recursive Color LightSalmon { Physical Surface{1}; }
