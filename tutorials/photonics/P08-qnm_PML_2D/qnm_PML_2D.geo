// Gmsh script describing the 2D geometry: a circular cylinder of radius r_scat,
// at the center of the computational domain, surrounded by PMLs of thickness
// pml_thickness, as in photonics tutorial P05 (see the drawing there). Two
// kinds of PMLs are available:
//
//  - Cartesian PMLs, around a square domain of half-width r_dom: four sides and
//    four corners;
//  - a cylindrical PML, around a circular domain of radius r_dom: an annulus
//    between the radii r_dom and r_dom + pml_thickness.
//
// The whole domain, its upper half (y > 0) or its upper right quarter (x > 0,
// y > 0) is meshed, depending on the chosen symmetry (see "qnm_PML_2D.pro").

Include "qnm_PML_2D_common.pro";

SetFactory("OpenCASCADE");

// Mesh sizes as in photonics tutorial P05: "nb_elem_wl" elements per
// wavelength at the highest frequency of interest (see photonics tutorial P02),
// in the background and in the cylinder, where the modulus of the refractive
// index is used (see photonics tutorial P05). The PMLs are meshed as the
// background:
lambda0_min = r_scat / freq_norm_max;
n_scat_abs = (epsr_scat_re^2 + epsr_scat_im^2)^(1 / 4);
lc_bg   = lambda0_min / (n_bg * nb_elem_wl);
lc_scat = lambda0_min / (n_scat_abs * nb_elem_wl);

Disk(1) = {0, 0, 0, r_scat};
If(pml_type == 0)
  // The domain and the PMLs form a grid of 3 x 3 rectangles: the lower left
  // corners of the columns and rows are at "x0[i]" and "y0[i]", their widths
  // and heights are "w[i]":
  x0[] = {-r_dom - pml_thickness, -r_dom, r_dom};
  y0[] = x0[];
  w[] = {pml_thickness, 2 * r_dom, pml_thickness};
  For i In {0 : 2}
    For j In {0 : 2}
      Rectangle(news) = {x0[i], y0[j], 0, w[i], w[j]};
    EndFor
  EndFor
Else
  Disk(2) = {0, 0, 0, r_dom};
  Disk(3) = {0, 0, 0, r_dom + pml_thickness};
EndIf

// Make all the surfaces conformal (see GetDP tutorial 3):
Coherence;

// Symmetry: only the part of the domain in the half-plane y > 0 (half), or in
// the quadrant x > 0, y > 0 (quarter) is kept. Each surface is intersected with
// a rectangle ("big" is larger than the domain), which is kept to cut the
// following surfaces, then deleted with its boundary ("Recursive", otherwise
// its curves and points would remain in the model):
big = 10 * (r_dom + pml_thickness);
If(symmetry >= 1)
  x_min = (symmetry == 2) ? 0 : -big;
  cut = news;
  Rectangle(cut) = {x_min, 0, 0, big - x_min, big};
  surf() = Surface{:};
  For k In {0 : #surf() - 1}
    If(surf(k) != cut)
      BooleanIntersection{ Surface{surf(k)}; Delete; }{ Surface{cut}; }
    EndIf
  EndFor
  Recursive Delete{ Surface{cut}; }
  Coherence;
EndIf

// Retrieve the surfaces with "Closest" (see photonics tutorials P03 and P05),
// from points lying in the upper right quadrant, which is always meshed:
scat() = Closest {r_scat / 2, r_scat / 4, 0} { Surface{:}; };
bg_r = (r_scat + r_dom) / 2;
bg() = Closest {bg_r * Cos[Pi / 6], bg_r * Sin[Pi / 6], 0} { Surface{:}; };
pml_x() = {};
pml_y() = {};
pml_xy() = {};
pml_cyl() = {};
If(pml_type == 0)
  // One point in each rectangle of the grid of the PMLs, kept if it lies in the
  // meshed part of the domain (the lower row and the left column are cut):
  xp[] = {-r_dom - pml_thickness / 2, 0.5 * r_dom, r_dom + pml_thickness / 2};
  yp[] = xp[];
  For i In {0 : 2}
    For j In {0 : 2}
      keep = !(i == 1 && j == 1);
      If(symmetry >= 1 && j == 0)
        keep = 0;
      EndIf
      If(symmetry == 2 && i == 0)
        keep = 0;
      EndIf
      If(keep)
        s() = Closest {xp[i], yp[j], 0} { Surface{:}; };
        If(i != 1 && j != 1)
          pml_xy() += s(0);
        ElseIf(i != 1)
          pml_x() += s(0);
        Else
          pml_y() += s(0);
        EndIf
      EndIf
    EndFor
  EndFor
Else
  rp = r_dom + pml_thickness / 2;
  s() = Closest {rp / Sqrt[2], rp / Sqrt[2], 0} { Surface{:}; };
  pml_cyl() = s(0);
EndIf

// Symmetry axes (in thin boxes around the axes):
e = lc_bg / 100;
axis_x() = Curve In BoundingBox{-big, -e, -e, big, e, e};
axis_y() = Curve In BoundingBox{-e, -big, -e, e, big, e};

// Point where the global values are evaluated (see photonics tutorial P06): any
// point of the mesh will do, here the point (r_scat, 0) of the circle of the
// cylinder, which exists whatever the symmetry:
pt() = Closest {r_scat, 0, 0} { Point{:}; };

MeshSize{ PointsOf{ Surface{bg(0), pml_x(), pml_y(), pml_xy(), pml_cyl()}; } } = lc_bg;
MeshSize{ PointsOf{ Surface{scat(0)}; } } = lc_scat;

// Curved (isoparametric) or straight elements, as in photonics tutorial P03:
Mesh.ElementOrder = (FLAG_CURVED ? Min[FE_order, 4] : 1);

Physical Surface("Cylinder", 1) = {scat(0)};
Physical Surface("Background", 2) = {bg(0)};
If(pml_type == 0)
  Physical Surface("PML x", 3) = {pml_x()};
  Physical Surface("PML y", 4) = {pml_y()};
  Physical Surface("PML corners", 5) = {pml_xy()};
Else
  Physical Surface("Cylindrical PML", 6) = {pml_cyl()};
EndIf
If(symmetry >= 1)
  Physical Curve("x-axis (y = 0)", 13) = {axis_x()};
EndIf
If(symmetry == 2)
  Physical Curve("y-axis (x = 0)", 14) = {axis_y()};
EndIf
Physical Point("Global values", 100) = {pt(0)};

// see geometry color conventions in P01
Recursive Color MediumPurple1 { Physical Surface{3, 4, 5, 6}; }
Recursive Color DarkTurquoise { Physical Surface{2}; }
Recursive Color LightSalmon { Physical Surface{1}; }
