// Gmsh script describing the 2D geometry: a circular cylinder of radius r_scat,
// at the center of the computational domain, surrounded by PMLs of thickness
// pml_thickness. Two kinds of PMLs are available:
//
//  - Cartesian PMLs, around a square domain of half-width r_box: four sides
//    and four corners,
//
//      +--------+-------------------+--------+
//      | corner |       PML y       | corner |
//      +--------+-------------------+--------+
//      |        |    /---------.    |        |
//      | PML x  |   ( cylinder  )   | PML x  |
//      |        |    '---------'    |        |
//      +--------+-------------------+--------+
//      | corner |       PML y       | corner |
//      +--------+-------------------+--------+
//
//    the square domain containing the circle of radius r_dom (drawn above),
//    at a distance dist_pml_wl wavelengths from its sides, which splits the
//    background in two parts;
//  - a cylindrical PML, around the circular domain of radius r_dom of
//    photonics tutorial P03: an annulus between the radii r_dom and r_dom +
//    pml_thickness.

Include "plane_wave_scattering_PML_2D_common.pro";

SetFactory("OpenCASCADE");

// Mesh sizes as in photonics tutorial P03, except in the cylinder, where the
// modulus "|n| = |epsr mur|^(1/2)" of the refractive index is used instead of
// its real part: in a metal such as silver (see the driver), "n" is mostly
// imaginary, and the field decays over a length set by "|n|" (the skin
// depth), which the real part would ignore. For a dielectric with small
// losses, both are nearly equal. The PMLs are meshed as the background (see
// the driver for the effect of the stretching on a given mesh):
nn_re = epsr_scat_re * mur_scat_re - epsr_scat_im * mur_scat_im;
nn_im = epsr_scat_re * mur_scat_im + epsr_scat_im * mur_scat_re;
n_scat_abs = (nn_re^2 + nn_im^2)^(1 / 4);
lc_bg   = lambda0 / (n_bg * nb_elem_wl);
lc_scat = lambda0 / (n_scat_abs * nb_elem_wl);

Disk(1) = {0, 0, 0, r_scat};

// Circle of radius r_dom, on which the scattered power and the Fourier-Bessel
// coefficients are computed (see the .pro file), in both cases:
Disk(2) = {0, 0, 0, r_dom};
If(pml_type == 0)
  // The domain and the PMLs form a grid of 3 x 3 rectangles: the lower left
  // corners of the columns and rows are at "x0[i]" and "y0[i]", their widths
  // and heights are "w[i]":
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

// Make all the surfaces conformal (see GetDP tutorial 3), and retrieve them
// after the boolean operation with "Closest" (see photonics tutorial P03):
Coherence;
scat() = Closest {0, 0, 0} { Surface{:}; };
bg() = Closest {(r_scat + r_dom) / 2, 0, 0} { Surface{:}; };
If(pml_type == 0)
  // Part of the background outside the circle, which contains the corners of
  // the square domain:
  bg_out() = Closest {0.99 * r_box, 0.99 * r_box, 0} { Surface{:}; };
Else
  bg_out() = {};
EndIf
If(pml_type == 0)
  // The center of each rectangle of the grid lies in the corresponding
  // surface:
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

// Set characteristic lengths per domain; points shared by two domains get the
// size of the last one:
MeshSize{ PointsOf{ Surface{bg(0), bg_out(), pml()}; } } = lc_bg;
MeshSize{ PointsOf{ Surface{scat(0)}; } } = lc_scat;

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

// Circle of radius r_dom (the interface between the background and the
// cylindrical PML, or a curve inside the background with Cartesian PMLs): the
// curve closest to the point (r_dom, 0, 0), as for the outer boundary in
// photonics tutorial P03:
circ() = Closest {r_dom, 0, 0} { Curve{:}; };
Physical Curve("Circle of radius r_dom", 10) = {circ(0)};

// see geometry color conventions in P01
Recursive Color MediumPurple1 { Physical Surface{3, 4, 5, 6}; }
Recursive Color DarkTurquoise { Physical Surface{2, 7}; }
Recursive Color LightSalmon { Physical Surface{1}; }
