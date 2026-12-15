// Gmsh script describing the 2D geometry of photonics tutorial P05 (a circular
// cylinder of radius r_scat, at the center of a square or circular domain
// surrounded by Cartesian or cylindrical PMLs, with the circle of radius r_dom
// in both cases), with a point source in the background, inside the circle.

Include "green_function_scattering_2D_common.pro";

SetFactory("OpenCASCADE");

// Mesh sizes as in photonics tutorial P05:
nn_re = epsr_scat_re * mur_scat_re - epsr_scat_im * mur_scat_im;
nn_im = epsr_scat_re * mur_scat_im + epsr_scat_im * mur_scat_re;
n_scat_abs = (nn_re^2 + nn_im^2)^(1 / 4);
lc_bg   = lambda0 / (n_bg * nb_elem_wl);
lc_scat = lambda0 / (n_scat_abs * nb_elem_wl);

Disk(1) = {0, 0, 0, r_scat};

// Circle of radius r_dom, domain and PMLs, as in photonics tutorial P05:
Disk(2) = {0, 0, 0, r_dom};
If(pml_type == 0)
  x0[] = {-r_box - pml_thickness, -r_box, r_box};
  y0[] = x0[];
  w[] = {pml_thickness, 2 * r_box, pml_thickness};
  For i In {0 : 2}
    For j In {0 : 2}
      Rectangle(news) = {x0[i], y0[j], 0, w[i], w[j]};
    EndFor
  EndFor
Else
  Disk(3) = {0, 0, 0, r_dom + pml_thickness};
EndIf

// Make all the surfaces conformal and retrieve them, as in photonics tutorial
// P05:
Coherence;
scat() = Closest {0, 0, 0} { Surface{:}; };
bg() = Closest {(r_scat + r_dom) / 2, 0, 0} { Surface{:}; };
If(pml_type == 0)
  bg_out() = Closest {0.99 * r_box, 0.99 * r_box, 0} { Surface{:}; };
Else
  bg_out() = {};
EndIf
If(pml_type == 0)
  pml_x() = {};
  pml_y() = {};
  pml_xy() = {};
  For i In {0 : 2}
    For j In {0 : 2}
      s() = Closest {x0[i] + w[i] / 2, y0[j] + w[j] / 2, 0} { Surface{:}; };
      If(i != 1 && j != 1)
        pml_xy() += s(0);
      ElseIf(i != 1)
        pml_x() += s(0);
      ElseIf(j != 1)
        pml_y() += s(0);
      EndIf
    EndFor
  EndFor
  pml() = {pml_x(), pml_y(), pml_xy()};
Else
  s() = Closest {r_dom + pml_thickness / 2, 0, 0} { Surface{:}; };
  pml() = s(0);
EndIf

// The point source is a point of the mesh (a node), embedded in the background
// inside the circle:
src = newp;
Point(src) = {x_src, y_src, 0};
Point{src} In Surface{bg(0)};

// Set characteristic lengths per domain; points shared by two domains get the
// size of the last one:
MeshSize{ PointsOf{ Surface{bg(0), bg_out(), pml()}; } } = lc_bg;
MeshSize{ PointsOf{ Surface{scat(0)}; } } = lc_scat;
MeshSize{ src } = lc_bg;

// Curved or straight elements, as in photonics tutorial P03:
Mesh.ElementOrder = (FLAG_CURVED ? Min[FE_order, 4] : 1);

Physical Surface("Cylinder", 1) = {scat(0)};
Physical Surface("Background", 2) = {bg(0)};
If(pml_type == 0)
  Physical Surface("Background outside the circle", 7) = {bg_out(0)};
  Physical Surface("PML x", 3) = {pml_x()};
  Physical Surface("PML y", 4) = {pml_y()};
  Physical Surface("PML corners", 5) = {pml_xy()};
Else
  Physical Surface("Cylindrical PML", 6) = {pml()};
EndIf
Physical Point("Point source", 20) = {src};

// Circle of radius r_dom, as in photonics tutorial P05:
circ() = Closest {r_dom, 0, 0} { Curve{:}; };
Physical Curve("Circle of radius r_dom", 10) = {circ(0)};

// see geometry color conventions in P01
Recursive Color MediumPurple1 { Physical Surface{3, 4, 5, 6}; }
Recursive Color DarkTurquoise { Physical Surface{2, 7}; }
Recursive Color LightSalmon { Physical Surface{1}; }
