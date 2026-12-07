// Gmsh script describing the cross-section of the waveguide (the plane xy, the
// waveguide being invariant along z):
//
//  - open waveguide: a core of width w_core and height h_core, on a spacer
//    of thickness h_spacer, on a substrate (a thickness h_subs, then a PML
//    that makes it semi-infinite), in air (a thickness h_super above the
//    core); the domain extends laterally to the distance dist_pml_x from the
//    core, and PMLs surround it:
//
//      y
//      ^   +-----+-----------------------+-----+
//      |   | PML |          PML          | PML |
//      |   +-----+-----------------------+-----+  h_super
//      |   | PML |      superstrate      | PML |
//      |   |     |        +------+       |     |  0
//      |   |     |        | core |       |     |
//      |   +-----+--------+------+-------+-----+  -h_core
//      |   | PML |         spacer        | PML |
//      |   +-----+-----------------------+-----+  -h_core - h_spacer
//      |   | PML |       substrate       | PML |
//      |   +-----+-----------------------+-----+  -h_core - h_spacer - h_subs
//      |   | PML |          PML          | PML |
//      |   +-----+-----------------------+-----+
//      |
//      +--> x  (x = 0: symmetry axis of the core)
//
//  - closed waveguide: the core alone, whose boundary is a perfect conductor.
//
// With "symmetry = 1", only the half x > 0 is meshed.

Include "guided_modes_waveguide_2p5D_common.pro";

SetFactory("OpenCASCADE");

// Mesh sizes: "nb_elem_wl" elements per wavelength in each medium (see
// photonics tutorial P01), the PMLs being meshed as the adjacent media (see
// photonics tutorial P05): the PMLs beside and below the substrate as the
// substrate, etc. At least "nb_elem_core" elements along the height of the
// core:
lc_core  = Min[lambda0 / (n_core * nb_elem_wl), h_core / nb_elem_core];
lc_super = lambda0 / (n_super * nb_elem_wl);
lc_spacer   = lambda0 / (n_spacer * nb_elem_wl);
lc_subs  = lambda0 / (n_subs * nb_elem_wl);

// Left edge of the meshed part: the axis x = 0 for a half cross-section:
x_min_core = (symmetry == 1) ? 0 : -w_core / 2;
x_min_dom = (symmetry == 1) ? 0 : -x_dom - pml_thickness_x;

If(guide_type == 1)
  // Closed waveguide: the core alone:
  Rectangle(1) = {x_min_core, -h_core, 0, w_core / 2 - x_min_core, h_core};
  core = 1;
  MeshSize{ PointsOf{ Surface{core}; } } = lc_core;
  Physical Surface("Core", 1) = {core};
  outer() = Abs(Boundary{ Surface{core}; });
Else
  // Open waveguide: a grid of rectangles (columns: left PML, domain, right PML;
  // rows: PML below, substrate, spacer, superstrate, PML above), and the
  // core:
  y_row[] = {y_bottom - pml_thickness_subs, y_bottom, y_subs, y_spacer, h_super,
             h_super + pml_thickness_super};
  If(symmetry == 1)
    x_col[] = {0, x_dom, x_dom + pml_thickness_x};
  Else
    x_col[] = {-x_dom - pml_thickness_x, -x_dom, x_dom,
               x_dom + pml_thickness_x};
  EndIf
  For i In {0 : #x_col[] - 2}
    For j In {0 : #y_row[] - 2}
      Rectangle(news) = {x_col[i], y_row[j], 0, x_col[i + 1] - x_col[i],
                         y_row[j + 1] - y_row[j]};
    EndFor
  EndFor
  Rectangle(news) = {x_min_core, -h_core, 0, w_core / 2 - x_min_core, h_core};
  Coherence;

  // Regions, found by the centers of mass of the surfaces: the PMLs are the
  // surfaces outside the rectangle |x| < x_dom, y_bottom < y < h_super ("PML
  // x" beside it, "PML y" above and below it, "PML corners" both), the core
  // is the surface inside |x| < w_core / 2, -h_core < y < 0, and the layers
  // are the remaining surfaces. The PMLs are also sorted by row, for their
  // mesh sizes: those of the rows of the superstrate and above, of the
  // spacer, and of the substrate and below:
  core = 0;
  super() = {}; spacer() = {}; subs() = {};
  pml_x() = {}; pml_y() = {}; pml_xy() = {};
  pml_super() = {}; pml_spacer() = {}; pml_subs() = {};
  s() = Surface{:};
  For k In {0 : #s() - 1}
    c() = CenterOfMass Surface{s(k)};
    out_x = (Fabs[c(0)] > x_dom);
    out_y = (c(1) < y_bottom || c(1) > h_super);
    If(out_x || out_y)
      If(c(1) > y_spacer)
        pml_super() += s(k);
      ElseIf(c(1) > y_subs)
        pml_spacer() += s(k);
      Else
        pml_subs() += s(k);
      EndIf
    EndIf
    If(out_x && out_y)
      pml_xy() += s(k);
    ElseIf(out_x)
      pml_x() += s(k);
    ElseIf(out_y)
      pml_y() += s(k);
    ElseIf(Fabs[c(0)] < w_core / 2 && c(1) < 0 && c(1) > -h_core)
      core = s(k);
    ElseIf(c(1) > y_spacer)
      super() += s(k);
    ElseIf(c(1) > y_subs)
      spacer() += s(k);
    Else
      subs() += s(k);
    EndIf
  EndFor

  // Mesh sizes (points shared by two regions get the size of the last one,
  // see photonics tutorial P03; with the default indices, the interfaces get
  // the size of the higher index, the core and the substrate having no common
  // point):
  MeshSize{ PointsOf{ Surface{super(), pml_super()}; } } = lc_super;
  MeshSize{ PointsOf{ Surface{spacer(), pml_spacer()}; } } = lc_spacer;
  MeshSize{ PointsOf{ Surface{subs(), pml_subs()}; } } = lc_subs;
  MeshSize{ PointsOf{ Surface{core}; } } = lc_core;

  Physical Surface("Core", 1) = {core};
  Physical Surface("Superstrate", 2) = {super()};
  Physical Surface("Spacer", 3) = {spacer()};
  Physical Surface("Substrate", 4) = {subs()};
  Physical Surface("PML x", 5) = {pml_x()};
  Physical Surface("PML y", 6) = {pml_y()};
  Physical Surface("PML corners", 7) = {pml_xy()};
  outer() = Abs(CombinedBoundary{ Surface{:}; });
EndIf

// Symmetry axis (x = 0) and outer boundary (the PEC walls of the closed
// waveguide, the outer boundary of the PMLs of the open waveguide):
e = lc_core / 100;
axis() = Curve In BoundingBox{-e, -1e9, -e, e, 1e9, e};
If(symmetry == 1)
  outer() -= axis();
  Physical Curve("Symmetry axis", 10) = {axis()};
EndIf
Physical Curve("Outer boundary", 11) = {outer()};

// Point where the global values are evaluated (see photonics tutorial P06): a
// corner of the core:
pt() = Point In BoundingBox{w_core / 2 - e, -h_core - e, -e,
  w_core / 2 + e, -h_core + e, e};
Physical Point("Global values", 100) = {pt(0)};

// Straight (first order) elements: the cross-section is polygonal, and
// straight elements represent it exactly. Set here so that a default order
// saved in the options of Gmsh does not apply. Curved elements, for a rounded
// core, are easily adapted from photonics tutorial P18 (parameter
// "geom_order").
Mesh.ElementOrder = 1;

// see geometry color conventions in P01
// (SkyBlue for the spacer, between the superstrate and the substrate)
Recursive Color MediumPurple1 { Physical Surface{5, 6, 7}; }
Recursive Color DarkTurquoise { Physical Surface{2}; }
Recursive Color SkyBlue { Physical Surface{3}; }
Recursive Color RoyalBlue1 { Physical Surface{4}; }
Recursive Color LightSalmon { Physical Surface{1}; }
