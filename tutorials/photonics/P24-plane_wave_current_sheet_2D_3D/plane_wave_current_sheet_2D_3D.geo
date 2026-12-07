// Gmsh script describing the 3D geometry: a ball of radius r_dom in the
// background medium, surrounded by a spherical PML of outer radius r_out (see
// "plane_wave_current_sheet_2D_3D_common.pro"); the sphere between them carries
// the current sheet that creates the plane wave (see the .pro file). In 2D
// ("dim = 2"), the same in the plane z = 0: a disk, a cylindrical PML (an
// annulus) and a circle. Optionally, a scatterer, a sphere (in 2D, a disk) of
// radius r_scat, at the center of the ball.
//
//          .-------------.
//        /      PML       \
//       /    .-------.     \
//      |    /   .-.   \     |
//      |   |   ( o )<------- scatterer (optional, r = r_scat)
//      |    \   '-'   /     |
//       \    '-------'  <------ current sheet (sphere or circle r = r_dom)
//        '---------------'

Include "plane_wave_current_sheet_2D_3D_common.pro";

SetFactory("OpenCASCADE");

If(dim == 3)
  Sphere(1) = {0, 0, 0, r_dom};
  Sphere(2) = {0, 0, 0, r_out};
  If(scatterer == 1)
    Sphere(3) = {0, 0, 0, r_scat};
  EndIf
Else
  Disk(1) = {0, 0, 0, r_dom};
  Disk(2) = {0, 0, 0, r_out};
  If(scatterer == 1)
    Disk(3) = {0, 0, 0, r_scat};
  EndIf
EndIf
Coherence;

// After "Coherence", the domains (volumes in 3D, surfaces in 2D) are identified
// by their extents, at most r_scat for the scatterer, r_dom for the ball and
// r_out for the PML, and the current sheet among their boundaries (surfaces in
// 3D, curves in 2D) by its extent r_dom (see photonics tutorial P17). The
// bounding boxes of the OpenCASCADE entities are only guaranteed to contain
// them: they are computed from a triangulation of the entities instead.
Geometry.OCCBoundsUseStl = 1;
scat() = {}; ball() = {}; pml() = {}; sheet() = {};
// Thresholds between the extents (r_scat is 0 without the scatterer):
r_s = (scatterer == 1) ? r_scat : 0;
ext_scat_ball = (r_s + r_dom) / 2;
ext_ball_pml = (r_dom + r_out) / 2;
If(dim == 3)
  v() = Volume{:};
  s() = Surface{:};
Else
  v() = Surface{:};
  s() = Curve{:};
EndIf
For k In {0 : #v() - 1}
  If(dim == 3)
    bb() = BoundingBox Volume{v(k)};
  Else
    bb() = BoundingBox Surface{v(k)};
  EndIf
  ext = 0;
  For l In {0 : 5}
    ext = Max[ext, Fabs[bb(l)]];
  EndFor
  If(ext < ext_scat_ball)
    scat() += v(k);
  ElseIf(ext < ext_ball_pml)
    ball() += v(k);
  Else
    pml() += v(k);
  EndIf
EndFor
For k In {0 : #s() - 1}
  If(dim == 3)
    bb() = BoundingBox Surface{s(k)};
  Else
    bb() = BoundingBox Curve{s(k)};
  EndIf
  ext = 0;
  For l In {0 : 5}
    ext = Max[ext, Fabs[bb(l)]];
  EndFor
  If(ext > ext_scat_ball && ext < ext_ball_pml)
    sheet() += s(k);
  EndIf
EndFor

// The same tags in 2D and 3D, so that the .pro file does not depend on the
// dimension for its regions, and those of photonics tutorials P05 and P17:
// scatterer 1, background 2, PML 3, and 10 for the circle of radius r_dom of
// P05, here the current sheet:
If(dim == 3)
  If(scatterer == 1)
    Physical Volume("Scatterer", 1) = {scat()};
  EndIf
  Physical Volume("Background", 2) = {ball()};
  Physical Volume("PML", 3) = {pml()};
  Physical Surface("Current sheet", 10) = {sheet()};
Else
  If(scatterer == 1)
    Physical Surface("Scatterer", 1) = {scat()};
  EndIf
  Physical Surface("Background", 2) = {ball()};
  Physical Surface("PML", 3) = {pml()};
  Physical Curve("Current sheet", 10) = {sheet()};
EndIf

// Mesh size: "nb_elem_wl" elements per wavelength in the background, in the
// ball and in the PML, also refined according to the curvature of the spheres
// (circles); in the scatterer, "nb_elem_wl" elements per wavelength in its
// material, or "nb_elem_scat" elements along a diameter, whichever is finer
// (as in photonics tutorial P17):
lc_bg = lambda0 / (n_bg * nb_elem_wl);
lc_scat = Min[lambda0 / (n_scat * nb_elem_wl), 2 * r_scat / nb_elem_scat];
If(dim == 3)
  MeshSize{ PointsOf{ Volume{ball(), pml()}; } } = lc_bg;
  If(scatterer == 1)
    MeshSize{ PointsOf{ Volume{scat()}; } } = lc_scat;
  EndIf
Else
  MeshSize{ PointsOf{ Surface{ball(), pml()}; } } = lc_bg;
  If(scatterer == 1)
    MeshSize{ PointsOf{ Surface{scat()}; } } = lc_scat;
  EndIf
EndIf
Mesh.MeshSizeMax = lc_bg;
Mesh.MeshSizeFromCurvature = 12;

// Order of the mesh (see photonics tutorial P13), with an optimization of the
// curved mesh, which may otherwise contain inverted elements near the curved
// boundaries. Gmsh checks the curved mesh before this optimization: its
// warning "worst distortion < 0 (1 elements with jac. < 0)" concerns the mesh
// before the optimization, which then removes the inverted elements (a failure
// of the optimization is an error):
Mesh.ElementOrder = geom_order;
Mesh.HighOrderOptimize = (geom_order > 1 ? 1 : 0);

// see geometry color conventions in P01
If(dim == 3)
  Recursive Color MediumPurple1 { Physical Volume{3}; }
  Recursive Color DarkTurquoise { Physical Volume{2}; }
  If(scatterer == 1)
    Recursive Color LightSalmon { Physical Volume{1}; }
  EndIf
Else
  Recursive Color MediumPurple1 { Physical Surface{3}; }
  Recursive Color DarkTurquoise { Physical Surface{2}; }
  If(scatterer == 1)
    Recursive Color LightSalmon { Physical Surface{1}; }
  EndIf
EndIf
