// Gmsh script describing the 3D geometry: an ellipsoid or a cylinder along z
// (see "tmatrix_scattering_3D_common.pro") centered at the origin, in a ball of
// background of radius r_pml, surrounded by a spherical PML shell of outer
// radius r_out:
//
//        .------------------.
//       /        PML         \       outer boundary, radius r_out
//      /     .----------.     \
//     |     /            \     |     sphere of the projection, radius r_pml
//     |    |  background  |    |     (inner boundary of the PML)
//     |    |     ( )      |    |     scatterer, inside the circumscribed
//      \    \            /    /      sphere of radius r_circ (not meshed)
//       \    '----------'    /
//        '------------------'

Include "tmatrix_scattering_3D_common.pro";

SetFactory("OpenCASCADE");

// The ellipsoid is a unit sphere dilated along the three axes, the cylinder a
// cylinder of unit radius and of length 2 ell_rz along z, dilated along x and
// y:
If(shape == 0)
  Sphere(1) = {0, 0, 0, 1};
  Dilate {{0, 0, 0}, {ell_rx, ell_ry, ell_rz}} { Volume{1}; }
Else
  Cylinder(1) = {0, 0, -ell_rz, 0, 0, 2 * ell_rz, 1};
  Dilate {{0, 0, 0}, {ell_rx, ell_ry, 1}} { Volume{1}; }
EndIf
Sphere(2) = {0, 0, 0, r_pml};
Sphere(3) = {0, 0, 0, r_out};
Coherence;

// After "Coherence", the volumes and surfaces are identified by their extents
// along x: at most r_circ for the scatterer, r_pml for the background and the
// sphere of the projection, r_out for the PML and its outer boundary (the
// thresholds are halfway between these radii). The bounding boxes of the
// OpenCASCADE entities are only guaranteed to contain them, and can be much
// larger (e.g. for the dilated sphere): they are computed from a
// triangulation of the entities instead.
Geometry.OCCBoundsUseStl = 1;
scat() = {}; bg() = {}; pml() = {};
v() = Volume{:};
For k In {0 : #v() - 1}
  bb() = BoundingBox Volume{v(k)};
  ext = Max[Fabs[bb(0)], Fabs[bb(3)]];
  If(ext < (r_circ + r_pml) / 2)
    scat() += v(k);
  ElseIf(ext < (r_pml + r_out) / 2)
    bg() += v(k);
  Else
    pml() += v(k);
  EndIf
EndFor
sphere_proj() = {}; outer() = {};
s() = Surface{:};
For k In {0 : #s() - 1}
  bb() = BoundingBox Surface{s(k)};
  ext = Max[Fabs[bb(0)], Fabs[bb(3)]];
  If(ext > (r_pml + r_out) / 2)
    outer() += s(k);
  ElseIf(ext > (r_circ + r_pml) / 2)
    sphere_proj() += s(k);
  EndIf
EndFor

// Mesh sizes: "nb_elem_wl" elements per wavelength in the background and the
// PML, and in the scatterer either "nb_elem_wl" elements per wavelength in the
// scatterer or "nb_elem_scat" elements across its smallest dimension,
// whichever is finer (see photonics tutorial P14). The spheres are also
// refined according to their curvature:
lc_bg = lambda0 / (n_bg * nb_elem_wl);
lc_scat = Min[lambda0 / (n_scat * nb_elem_wl), size_scat / nb_elem_scat];
MeshSize{ PointsOf{ Volume{bg(), pml()}; } } = lc_bg;
MeshSize{ PointsOf{ Volume{scat()}; } } = lc_scat;
Mesh.MeshSizeMax = lc_bg;
Mesh.MeshSizeFromCurvature = 12;

Physical Volume("Scatterer", 1) = {scat()};
Physical Volume("Background", 2) = {bg()};
Physical Volume("PML", 3) = {pml()};
Physical Surface("Sphere of the projection", 10) = {sphere_proj()};
Physical Surface("Outer boundary", 11) = {outer()};

// Order of the mesh (see photonics tutorial P13), with an optimization of the
// curved mesh, which may otherwise contain inverted elements near the curved
// boundaries:
Mesh.ElementOrder = geom_order;
Mesh.HighOrderOptimize = (geom_order > 1 ? 1 : 0);

// see geometry color conventions in P01
Recursive Color MediumPurple1 { Physical Volume{3}; }
Recursive Color DarkTurquoise { Physical Volume{2}; }
Recursive Color LightSalmon { Physical Volume{1}; }
