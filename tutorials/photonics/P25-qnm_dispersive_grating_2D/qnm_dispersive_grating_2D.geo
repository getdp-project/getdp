// Gmsh script describing one period of the grating: a square rod of side
// side_rod centered at the origin, in a background, between two PMLs.
//
//        y
//        ^      top (end of the PML)
//        +-----------------+  y_out
//        |    PML above    |
//        +-----------------+  y_pml
//        |                 |
//   left |     +-----+     | right (linked to left by the Bloch condition)
//        |     | rod |     |
//        |     +-----+     |
//        |                 |
//        +-----------------+ -y_pml
//        |    PML below    |
//        +-----------------+ -y_out
//              bottom

Include "qnm_dispersive_grating_2D_common.pro";

// Mesh sizes (see "qnm_dispersive_grating_2D_common.pro"):
lc_bg = period / nb_elem_period;
lc_rod = lc_bg / 2;

// Lists of the surfaces of the rod and of the background, and of the curves
// of the boundary of the rod (seen from the background, "outer()", and the
// boundary itself, "interface()"):
rod() = {}; bg() = {}; outer() = {}; interface() = {};

// Corners of the rod, counterclockwise from the top right one:
cx() = {1, -1, -1, 1};
cy() = {1, 1, -1, -1};

If(FLAG_MESH_STRUCTURED == 1)
  // Structured symmetric mesh. Across the boundary of the rod, the
  // permittivity changes sign at some (complex) frequencies, and the problem
  // is then not coercive (see the .pro file): the discrete problem behaves well
  // only if the mesh is symmetric with respect to the boundary, as shown in
  // the references of the paper of the .pro file. A band of half-width "e"
  // around the boundary is therefore meshed with one element on each side,
  // the elements outside being the mirror images of those inside:
  //  - around each corner, a square of side "2 e", split into 8 triangles
  //    around the corner (2 in the rod, 6 in the background), symmetric with
  //    respect to the two sides and to the diagonal;
  //  - along each side, between these squares, two bands of thickness "e",
  //    meshed with the same nodes on their three lines (transfinite curves)
  //    and the same arrangement of the triangles (transfinite surfaces).
  // The rest of the rod and of the background is meshed as usual.
  e = lc_rod / 2;
  n_side = Ceil[(side_rod - 2 * e) / lc_rod];

  // Around each corner "k", the corner "pc(k)" and the ring of 8 points
  // "ring(8 k + m)" at the offsets "e (rx(m), ry(m))", counterclockwise from
  // the east; the radial lines "rad()" from the corner to the ring, and the
  // edges "edg()" of the ring, each of a single element:
  rx() = {1, 1, 0, -1, -1, -1, 0, 1};
  ry() = {0, 1, 1, 1, 0, -1, -1, -1};
  For k In {0 : 3}
    xc = cx(k) * side_rod / 2;
    yc = cy(k) * side_rod / 2;
    pc(k) = newp; Point(pc(k)) = {xc, yc, 0, lc_rod};
    For m In {0 : 7}
      ring(8 * k + m) = newp;
      Point(ring(8 * k + m)) = {xc + rx(m) * e, yc + ry(m) * e, 0, lc_rod};
    EndFor
  EndFor
  For k In {0 : 3}
    For m In {0 : 7}
      rad(8 * k + m) = newl; Line(rad(8 * k + m)) = {pc(k), ring(8 * k + m)};
      edg(8 * k + m) = newl;
      Line(edg(8 * k + m)) = {ring(8 * k + m), ring(8 * k + (m + 1) % 8)};
    EndFor
  EndFor
  Transfinite Curve{rad(), edg()} = 2;

  // The 8 triangles around each corner; a triangle is in the rod if its two
  // ring points point toward the center of the rod:
  For k In {0 : 3}
    For m In {0 : 7}
      m1 = (m + 1) % 8;
      cl = newcl;
      Curve Loop(cl) = {rad(8 * k + m), edg(8 * k + m), -rad(8 * k + m1)};
      s = news; Plane Surface(s) = {cl};
      If(rx(m) * cx(k) <= 0 && ry(m) * cy(k) <= 0 &&
         rx(m1) * cx(k) <= 0 && ry(m1) * cy(k) <= 0)
        rod() += s;
      Else
        bg() += s;
      EndIf
    EndFor
  EndFor

  // Along the side "i", from the corner "k0 = i" to the corner "k1 = i + 1"
  // (direction "t", outward normal "n"), three lines: inside the rod (j = 0),
  // on its boundary (j = 1) and outside (j = 2), at the offsets "(j - 1) e n",
  // between the points of the rings of offsets "t + (j - 1) n" at "k0" and
  // "-t + (j - 1) n" at "k1" (their indices are "ms(3 i + j)" and
  // "me(3 i + j)"):
  For i In {0 : 3}
    k0 = i; k1 = (i + 1) % 4;
    tx = (cx(k1) - cx(k0)) / 2; ty = (cy(k1) - cy(k0)) / 2;
    nx = ty; ny = -tx;
    For j In {0 : 2}
      For m In {0 : 7}
        If(rx(m) == tx + (j - 1) * nx && ry(m) == ty + (j - 1) * ny)
          ms(3 * i + j) = m;
        EndIf
        If(rx(m) == -tx + (j - 1) * nx && ry(m) == -ty + (j - 1) * ny)
          me(3 * i + j) = m;
        EndIf
      EndFor
      side(3 * i + j) = newl;
      Line(side(3 * i + j)) = {ring(8 * k0 + ms(3 * i + j)),
                               ring(8 * k1 + me(3 * i + j))};
    EndFor
  EndFor
  Transfinite Curve{side()} = n_side + 1;

  // The two bands of each side, inside (j = 0) and outside (j = 2) the rod,
  // closed at both ends by an edge of the ring, oriented according to the
  // order of its points in the ring. The corners of the transfinite surfaces
  // are given in the same order for both bands (offset line, then boundary),
  // so that their triangles are mirror images:
  For i In {0 : 3}
    k0 = i; k1 = (i + 1) % 4;
    For j In {0 : 2 : 2}
      a = me(3 * i + j); b = me(3 * i + 1);
      If((a + 1) % 8 == b)
        c1 = edg(8 * k1 + a);
      Else
        c1 = -edg(8 * k1 + b);
      EndIf
      a = ms(3 * i + 1); b = ms(3 * i + j);
      If((a + 1) % 8 == b)
        c0 = edg(8 * k0 + a);
      Else
        c0 = -edg(8 * k0 + b);
      EndIf
      cl = newcl;
      Curve Loop(cl) = {side(3 * i + j), c1, -side(3 * i + 1), c0};
      s = news; Plane Surface(s) = {cl};
      Transfinite Surface{s} = {ring(8 * k0 + ms(3 * i + j)),
        ring(8 * k1 + me(3 * i + j)), ring(8 * k1 + me(3 * i + 1)),
        ring(8 * k0 + ms(3 * i + 1))} Alternate;
      If(j == 0)
        rod() += s;
      Else
        bg() += s;
      EndIf
    EndFor
  EndFor

  // The rest of the rod, inside the inner lines:
  cl = newcl; Curve Loop(cl) = {side(0), side(3), side(6), side(9)};
  s = news; Plane Surface(s) = {cl};
  rod() += s;

  // Boundary of the structured band seen from the background: the outer lines
  // and, around each corner, the 4 edges of the ring outside the rod:
  For i In {0 : 3}
    k1 = (i + 1) % 4;
    outer() += side(3 * i + 2);
    For l In {0 : 3}
      outer() += edg(8 * k1 + (me(3 * i + 2) + l) % 8);
    EndFor
  EndFor

  // Boundary of the rod: the lines "j = 1", and around each corner the two
  // radial lines between them:
  For i In {0 : 3}
    k1 = (i + 1) % 4;
    interface() += {side(3 * i + 1), rad(8 * k1 + me(3 * i + 1)),
                    rad(8 * k1 + ms(3 * k1 + 1))};
  EndFor
Else
  // Unstructured mesh: the square rod, meshed as usual.
  For k In {0 : 3}
    pc(k) = newp;
    Point(pc(k)) = {cx(k) * side_rod / 2, cy(k) * side_rod / 2, 0, lc_rod};
  EndFor
  For k In {0 : 3}
    interface(k) = newl; Line(interface(k)) = {pc(k), pc((k + 1) % 4)};
  EndFor
  cl = newcl; Curve Loop(cl) = {interface()};
  s = news; Plane Surface(s) = {cl};
  rod() += s;
  outer() = interface();
EndIf

// The cell: four points on each lateral boundary, at the ends of the PMLs and
// at their interfaces with the background, and the lines between them:
For l In {0 : 1}
  x = (l - 0.5) * period;
  pl(4 * l + 0) = newp; Point(pl(4 * l + 0)) = {x, -y_out, 0, lc_bg};
  pl(4 * l + 1) = newp; Point(pl(4 * l + 1)) = {x, -y_pml, 0, lc_bg};
  pl(4 * l + 2) = newp; Point(pl(4 * l + 2)) = {x, y_pml, 0, lc_bg};
  pl(4 * l + 3) = newp; Point(pl(4 * l + 3)) = {x, y_out, 0, lc_bg};
  For q In {0 : 2}
    lat(3 * l + q) = newl;
    Line(lat(3 * l + q)) = {pl(4 * l + q), pl(4 * l + q + 1)};
  EndFor
EndFor
For q In {0 : 3}
  hor(q) = newl; Line(hor(q)) = {pl(q), pl(4 + q)};
EndFor

// Background (with the hole of the rod) and PMLs:
cl = newcl; Curve Loop(cl) = {hor(1), lat(4), -hor(2), -lat(1)};
cl_rod = newcl; Curve Loop(cl_rod) = {outer()};
s = news; Plane Surface(s) = {cl, cl_rod};
bg() += s;
cl = newcl; Curve Loop(cl) = {hor(0), lat(3), -hor(1), -lat(0)};
pml_below = news; Plane Surface(pml_below) = {cl};
cl = newcl; Curve Loop(cl) = {hor(2), lat(5), -hor(3), -lat(2)};
pml_above = news; Plane Surface(pml_above) = {cl};

// The Bloch condition links each node of the right boundary to the node of the
// left one translated by one period (see photonics tutorial P06):
Periodic Curve{lat(3), lat(4), lat(5)} = {lat(0), lat(1), lat(2)}
  Translate{period, 0, 0};

// Straight elements: the boundary of the rod is made of straight lines.
Mesh.ElementOrder = 1;

Physical Surface("Rod", 1) = {rod()};
Physical Surface("Background", 2) = {bg()};
Physical Surface("PML above", 3) = {pml_above};
Physical Surface("PML below", 4) = {pml_below};
Physical Curve("Left boundary", 10) = {lat(0), lat(1), lat(2)};
Physical Curve("Right boundary", 11) = {lat(3), lat(4), lat(5)};
Physical Curve("Top boundary", 12) = {hor(3)};
Physical Curve("Bottom boundary", 13) = {hor(0)};
Physical Curve("Boundary of the rod", 20) = {interface()};
// A point where the global values are evaluated (see photonics tutorial P02):
Physical Point("Global values", 100) = {pl(1)};

// see geometry color conventions in P01
Recursive Color MediumPurple1 { Physical Surface{3, 4}; }
Recursive Color DarkTurquoise { Physical Surface{2}; }
Recursive Color LightSalmon { Physical Surface{1}; }
