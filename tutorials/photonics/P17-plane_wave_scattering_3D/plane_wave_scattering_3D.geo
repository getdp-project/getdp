// Gmsh script describing the 3D geometry: a sphere in a background domain, a
// cube of half-side r_dom surrounded by Cartesian PMLs, or a ball of radius
// r_dom surrounded by a spherical PML, of outer half-side or radius r_out (see
// "plane_wave_scattering_3D_common.pro"):
//
//    Cartesian PMLs (section z = 0)        spherical PML
//
//    +----+---------------+----+             .-------------.
//    | xy |       y       | xy |           /      PML       \
//    +----+---------------+----+          /    .-------.     \
//    |    |   background  |    |         |    /         \     |
//    | x  |      ( )      | x  |         |   | background|    |
//    |    |               |    |         |    \         /     |
//    +----+---------------+----+          \    '-------'     /
//    | xy |       y       | xy |           '---------------'
//    +----+---------------+----+
//
// The Cartesian PMLs are 26 boxes (6 along the faces of the cube, 12 along
// its edges, 8 at its corners), here in a single physical region: the
// stretching of each box follows from its position (see the .pro file).

Include "plane_wave_scattering_3D_common.pro";

SetFactory("OpenCASCADE");

// The sphere (other scatterers would be created here, in its place or in
// addition, see "Other scatterers" in the .pro file):
Sphere(1) = {0, 0, 0, r_sph};

// Domain and PMLs ("newv" being the next free volume tag):
If(pml_type == SPHERICAL)
  Sphere(newv) = {0, 0, 0, r_dom};
  Sphere(newv) = {0, 0, 0, r_out};
Else
  // 27 boxes, between the planes -r_out, -r_dom, r_dom and r_out in each
  // direction:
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
// Sphere of the projection on the multipoles (see the .pro file), which splits
// the background in two volumes: a ball around the scatterers, and the shell
// between it and the PMLs, where the near fields of the far field are taken
// (see "plane_wave_scattering_3D_far_field.geo"):
Sphere(newv) = {0, 0, 0, r_proj};
Coherence;

// After "Coherence", the volumes are identified by their extents: at most
// r_circ for the scatterers, r_proj for the ball of the background, r_dom for
// its shell, r_out for the PMLs (the thresholds are halfway between these
// values). The bounding boxes of the OpenCASCADE entities are only guaranteed
// to contain them: they are computed from a triangulation of the entities
// instead.
Geometry.OCCBoundsUseStl = 1;
sph() = {}; bg_in() = {}; bg_out() = {}; pml() = {};
v() = Volume{:};
For k In {0 : #v() - 1}
  bb() = BoundingBox Volume{v(k)};
  ext = 0;
  For l In {0 : 5}
    ext = Max[ext, Fabs[bb(l)]];
  EndFor
  If(ext < (r_circ + r_proj) / 2)
    sph() += v(k);
  ElseIf(ext < (r_proj + r_dom) / 2)
    bg_in() += v(k);
  ElseIf(ext < (r_dom + r_out) / 2)
    bg_out() += v(k);
  Else
    pml() += v(k);
  EndIf
EndFor

Physical Volume("Scatterers", 1) = {sph()};
Physical Volume("Background, ball", 2) = {bg_in()};
Physical Volume("PML", 3) = {pml()};
Physical Volume("Background, shell", 4) = {bg_out()};

// Sphere of the projection on the multipoles, found by its extent r_proj among
// the surfaces:
proj() = {};
s() = Surface{:};
For k In {0 : #s() - 1}
  bb() = BoundingBox Surface{s(k)};
  ext = 0;
  For l In {0 : 5}
    ext = Max[ext, Fabs[bb(l)]];
  EndFor
  If(Fabs[ext - r_proj] < (r_dom - r_circ) / 8)
    proj() += s(k);
  EndIf
EndFor
Physical Surface("Sphere of the projection", 11) = {proj()};

// Mesh sizes: "nb_elem_wl" elements per wavelength in the background and the
// PMLs, and in the sphere either "nb_elem_wl" elements per wavelength in the
// sphere or "nb_elem_sph" elements along a diameter, whichever is finer (see
// photonics tutorial P14); the sphere is also refined according to its
// curvature:
lc_bg = lambda0 / (n_bg * nb_elem_wl);
lc_sph = Min[lambda0 / (n_sph * nb_elem_wl), 2 * r_sph / nb_elem_sph];
MeshSize{ PointsOf{ Volume{bg_in(), bg_out(), pml()}; } } = lc_bg;
MeshSize{ PointsOf{ Volume{sph()}; } } = lc_sph;
Mesh.MeshSizeMax = lc_bg;
Mesh.MeshSizeFromCurvature = 12;

// Order of the mesh (see photonics tutorial P13), with an optimization of the
// curved mesh, which may otherwise contain inverted elements near the curved
// boundaries:
Mesh.ElementOrder = geom_order;
Mesh.HighOrderOptimize = (geom_order > 1 ? 1 : 0);

// see geometry color conventions in P01
Recursive Color MediumPurple1 { Physical Volume{3}; }
Recursive Color DarkTurquoise { Physical Volume{2, 4}; }
Recursive Color LightSalmon { Physical Volume{1}; }
