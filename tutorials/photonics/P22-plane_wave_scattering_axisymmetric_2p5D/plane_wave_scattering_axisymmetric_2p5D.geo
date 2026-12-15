// Gmsh script describing the meridian half-plane x >= 0 of the sphere of
// photonics tutorial P17, the y-axis being the axis of revolution (see the .pro
// file). The sphere is a half-disk; the domain is a half-disk of radius r_dom
// surrounded by a spherical PML (a half-annulus), or a rectangle 0 < x <
// r_dom, |y| < r_dom surrounded by cylindrical PMLs:
//
//    spherical PML                 cylindrical PMLs
//
//    y                             y
//    ^ .--.                        ^ +--------+----+
//    | |   '.  PML                 | |   y    | xy |
//    | |--.  \                     | +--------+----+
//    | |   \  |                    | |        |    |
//    | |sph | |   background       | |sph  bg | x  |
//    | |   /  |                    | |        |    |
//    | |--'  /                     | +--------+----+
//    | |   .'                      | |   y    | xy |
//    | '--'                        | +--------+----+
//    +------> x                    +------------------> x
//
// The axis x = 0 is part of the boundary (see the .pro file for the
// conditions on it).

Include "plane_wave_scattering_axisymmetric_2p5D_common.pro";

SetFactory("OpenCASCADE");

// Full disks or rectangles, then the half-plane x < 0 is removed:
surf() = {};
surf() += news; Disk(surf(0)) = {0, 0, 0, r_sph};
If(pml_type == SPHERICAL)
  surf() += news; Disk(surf(1)) = {0, 0, 0, r_dom};
  surf() += news; Disk(surf(2)) = {0, 0, 0, r_out};
Else
  b() = {-r_out, -r_dom, r_dom, r_out};
  For j In {0 : 2}
    t = news; Rectangle(t) = {0, b(j), 0, r_dom, b(j + 1) - b(j)}; surf() += t;
    t = news; Rectangle(t) = {r_dom, b(j), 0, r_out - r_dom, b(j + 1) - b(j)};
    surf() += t;
  EndFor
EndIf
left = news;
Rectangle(left) = {-2 * r_out, -2 * r_out, 0, 2 * r_out, 4 * r_out};
BooleanDifference{ Surface{surf()}; Delete; }{ Surface{left}; Delete; }
Coherence;

// Surfaces identified by their extents (see photonics tutorial P17): at most
// r_sph for the sphere, r_dom for the background, r_out for the PMLs:
Geometry.OCCBoundsUseStl = 1;
sph() = {}; bg() = {}; pml() = {};
s() = Surface{:};
For k In {0 : #s() - 1}
  bb() = BoundingBox Surface{s(k)};
  ext = 0;
  For l In {0 : 5}
    ext = Max[ext, Fabs[bb(l)]];
  EndFor
  If(ext < (r_sph + r_dom) / 2)
    sph() += s(k);
  ElseIf(ext < (r_dom + r_out) / 2)
    bg() += s(k);
  Else
    pml() += s(k);
  EndIf
EndFor

// Axis of revolution: the curves on the line x = 0:
e = r_sph / 1000;
axis() = Curve In BoundingBox{-e, -2 * r_out, -e, e, 2 * r_out, e};

Physical Surface("Sphere", 1) = {sph()};
Physical Surface("Background", 2) = {bg()};
Physical Surface("PML", 3) = {pml()};
Physical Curve("Axis of revolution", 20) = {axis()};

// Mesh sizes of photonics tutorial P17:
lc_bg = lambda0 / (n_bg * nb_elem_wl);
lc_sph = Min[lambda0 / (n_sph * nb_elem_wl), 2 * r_sph / nb_elem_sph];
MeshSize{ PointsOf{ Surface{bg(), pml()}; } } = lc_bg;
MeshSize{ PointsOf{ Surface{sph()}; } } = lc_sph;
Mesh.MeshSizeMax = lc_bg;
Mesh.MeshSizeFromCurvature = 24;

// Order of the mesh (see "plane_wave_scattering_axisymmetric_2p5D_common.pro"),
// with an optimization of the curved mesh:
Mesh.ElementOrder = geom_order;
Mesh.HighOrderOptimize = (geom_order > 1 ? 1 : 0);

// see geometry color conventions in P01
Recursive Color MediumPurple1 { Physical Surface{3}; }
Recursive Color DarkTurquoise { Physical Surface{2}; }
Recursive Color LightSalmon { Physical Surface{1}; }
