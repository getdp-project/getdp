// Gmsh script describing the 3D geometry: the spheres (see
// "green_function_scattering_3D_common.pro"), the domain, PMLs and sphere of
// the far field of photonics tutorial P17, and the dipole: three segments of
// length l_src along x, y and z, centered at the source point, embedded in the
// mesh of the background (see the .pro file).

Include "green_function_scattering_3D_common.pro";

SetFactory("OpenCASCADE");

For i In {0 : nb_sph - 1}
  Sphere(i + 1) = {x_sph(i), y_sph(i), 0, r_sph};
EndFor
If(pml_type == SPHERICAL)
  Sphere(nb_sph + 1) = {0, 0, 0, r_dom};
  Sphere(nb_sph + 2) = {0, 0, 0, r_out};
Else
  b() = {-r_out, -r_dom, r_dom, r_out};
  For i In {0 : 2}
    For j In {0 : 2}
      For k In {0 : 2}
        Box(news) = {b(i), b(j), b(k), b(i + 1) - b(i), b(j + 1) - b(j),
                     b(k + 1) - b(k)};
      EndFor
    EndFor
  EndFor
EndIf
Coherence;

// Volumes identified by their extents, as in photonics tutorial P17:
Geometry.OCCBoundsUseStl = 1;
sph() = {}; bg() = {}; pml() = {};
v() = Volume{:};
For k In {0 : #v() - 1}
  bb() = BoundingBox Volume{v(k)};
  ext = 0;
  For l In {0 : 5}
    ext = Max[ext, Fabs[bb(l)]];
  EndFor
  If(ext < (r_circ + r_dom) / 2)
    sph() += v(k);
  ElseIf(ext < (r_dom + r_out) / 2)
    bg() += v(k);
  Else
    pml() += v(k);
  EndIf
EndFor

// Dipole: three segments along x, y and z, each made of two lines that meet at
// the source point, and embedded in the background (the mesh conforms to
// them):
p0 = newp; Point(p0) = {x_src, y_src, z_src};
src_x() = {}; src_y() = {}; src_z() = {};
For d In {0 : 2}
  For sgn In {-1 : 1 : 2}
    p = newp;
    Point(p) = {x_src + sgn * (d == 0) * l_src / 2,
                y_src + sgn * (d == 1) * l_src / 2,
                z_src + sgn * (d == 2) * l_src / 2};
    l = newl; Line(l) = {p0, p};
    If(d == 0)
      src_x() += l;
    ElseIf(d == 1)
      src_y() += l;
    Else
      src_z() += l;
    EndIf
  EndFor
EndFor
Curve{src_x(), src_y(), src_z()} In Volume{bg(0)};

Physical Volume("Spheres", 1) = {sph()};
Physical Volume("Background", 2) = {bg()};
Physical Volume("PML", 3) = {pml()};
Physical Curve("Current element along x", 21) = {src_x()};
Physical Curve("Current element along y", 22) = {src_y()};
Physical Curve("Current element along z", 23) = {src_z()};

// Sphere of the far field, a surface mesh of its own, independent of the
// volume mesh: the fields are evaluated at its nodes, in the tetrahedra that
// contain them ("OnGrid", see the .pro file):
v_far = newv;
Sphere(v_far) = {0, 0, 0, r_far};
far() = Boundary{ Volume{v_far}; };
Delete { Volume{v_far}; }
Physical Surface("Sphere of the far field", 10) = {far()};

// Mesh sizes of photonics tutorial P17:
lc_bg = lambda0 / (n_bg * nb_elem_wl);
lc_sph = Min[lambda0 / (n_sph * nb_elem_wl), 2 * r_sph / nb_elem_sph];
MeshSize{ PointsOf{ Volume{bg(), pml()}; } } = lc_bg;
MeshSize{ PointsOf{ Volume{sph()}; } } = lc_sph;
MeshSize{ PointsOf{ Surface{far()}; } } = 2 * Pi * r_far / 60;
Mesh.MeshSizeMax = lc_bg;
Mesh.MeshSizeFromCurvature = 12;

// Refinement around the source and of the gaps. Near the source, the field of
// the dipole varies, at a distance R from it, on the scale of R (as "1 / R^3"
// in its near field), and so does the field it induces in nearby spheres: the
// elements around the source have the size "R / nb_elem_src", from "l_src / 2"
// (each segment of the current element is cut into two elements) up to the size
// of the background ("MathEval" field). "Min" takes the smallest of the sizes
// of the fields:
Field[2] = MathEval;
Field[2].F = Sprintf("Max(%g, Min(%g, Sqrt((x - (%g))^2 + (y - (%g))^2 + (z - (%g))^2) / %g))",
  l_src / 2, lc_bg, x_src, y_src, z_src, nb_elem_src);
fields() = {2};
// The gaps: "nb_elem_gap" elements across a gap, within a distance d_gap of
// its center, then a size growing up to that of the background at a distance
// r_sph ("Distance" and "Threshold" fields):
If(cluster != SINGLE)
  pg() = {};
  For i In {1 : nb_sph - 1}
    pg() += newp;
    Point(newp) = {(x_sph(0) + x_sph(i)) / 2, (y_sph(0) + y_sph(i)) / 2, 0};
  EndFor
  Field[3] = Distance;
  Field[3].PointsList = {pg()};
  Field[4] = Threshold;
  Field[4].InField = 3;
  Field[4].SizeMin = d_gap / nb_elem_gap;
  Field[4].SizeMax = lc_bg;
  Field[4].DistMin = d_gap;
  Field[4].DistMax = d_gap + r_sph;
  fields() += 4;
EndIf
Field[5] = Min;
Field[5].FieldsList = {fields()};
Background Field = 5;

// Order of the mesh (see photonics tutorial P13), with an optimization of the
// curved mesh, which may otherwise contain inverted elements near the curved
// boundaries:
Mesh.ElementOrder = geom_order;
Mesh.HighOrderOptimize = (geom_order > 1 ? 1 : 0);

// see geometry color conventions in P01
Recursive Color MediumPurple1 { Physical Volume{3}; }
Recursive Color DarkTurquoise { Physical Volume{2}; }
Recursive Color LightSalmon { Physical Volume{1}; }
