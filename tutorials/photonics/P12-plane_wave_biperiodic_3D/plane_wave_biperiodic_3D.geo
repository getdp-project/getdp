// Gmsh script describing the 3D unit cell: a square prism of side "period",
// made of four layers, from bottom to top: PML, substrate, superstrate, PML.
// The interface between the substrate and the superstrate is the plane z = 0:
//
//   z
//   ^   +---------+  h_super + pml_thickness_super
//   |   |   PML   |
//   |   +---------+  h_super          <- the plane wave source here
//   |   |  super. |
//   |   +---------+  0
//   |   |  subs.  |
//   |   +---------+  -h_subs
//   |   |   PML   |
//   |   +---------+  -h_subs - pml_thickness_subs
//   |
//   +--> x, y in [-period / 2, period / 2]

Include "plane_wave_biperiodic_3D_common.pro";

SetFactory("OpenCASCADE");

// Mesh sizes: "nb_elem_wl" elements per wavelength in each medium (see
// photonics tutorial P01), the PMLs being meshed as the adjacent layers (see
// photonics tutorial P05):
lc_super = lambda0 / (Sqrt[epsr_super] * nb_elem_wl);
lc_subs = lambda0 / (Sqrt[epsr_subs_re] * nb_elem_wl);

// Layers, from bottom to top:
Box(1) = {-period / 2, -period / 2, -h_subs - pml_thickness_subs, period,
          period, pml_thickness_subs};
Box(2) = {-period / 2, -period / 2, -h_subs, period, period, h_subs};
Box(3) = {-period / 2, -period / 2, 0, period, period, h_super};
Box(4) = {-period / 2, -period / 2, h_super, period, period,
          pml_thickness_super};
Coherence;

// Lateral faces of the cell, linked by the Bloch conditions (see photonics
// tutorial P06), and interfaces between the layers and the PMLs, found in thin
// bounding boxes:
e = lc_super / 100;
z_min = -h_subs - pml_thickness_subs - e;
z_max = h_super + pml_thickness_super + e;
x_p() = Surface In BoundingBox{period / 2 - e, -period / 2 - e, z_min,
  period / 2 + e, period / 2 + e, z_max};
x_m() = Surface In BoundingBox{-period / 2 - e, -period / 2 - e, z_min,
  -period / 2 + e, period / 2 + e, z_max};
y_p() = Surface In BoundingBox{-period / 2 - e, period / 2 - e, z_min,
  period / 2 + e, period / 2 + e, z_max};
y_m() = Surface In BoundingBox{-period / 2 - e, -period / 2 - e, z_min,
  period / 2 + e, -period / 2 + e, z_max};
top() = Surface In BoundingBox{-period / 2 - e, -period / 2 - e, h_super - e,
  period / 2 + e, period / 2 + e, h_super + e};
bottom() = Surface In BoundingBox{-period / 2 - e, -period / 2 - e, -h_subs - e,
  period / 2 + e, period / 2 + e, -h_subs + e};

// Periodic meshes on the linked faces (see photonics tutorial P06):
Periodic Surface{x_p()} = {x_m()} Translate{period, 0, 0};
Periodic Surface{y_p()} = {y_m()} Translate{0, period, 0};

// The substrate after the superstrate, so that it is meshed uniformly (see
// photonics tutorial P09):
MeshSize{ PointsOf{ Volume{3, 4}; } } = lc_super;
MeshSize{ PointsOf{ Volume{1, 2}; } } = lc_subs;

Physical Volume("PML below", 1) = {1};
Physical Volume("Substrate", 2) = {2};
Physical Volume("Superstrate", 3) = {3};
Physical Volume("PML above", 4) = {4};
Physical Surface("Face x = -period / 2", 101) = {x_m()};
Physical Surface("Face x = +period / 2", 102) = {x_p()};
Physical Surface("Face y = -period / 2", 201) = {y_m()};
Physical Surface("Face y = +period / 2", 202) = {y_p()};
Physical Surface("Superstrate / PML interface", 301) = {top()};
Physical Surface("Substrate / PML interface", 302) = {bottom()};

// Straight (first order) elements, set here so that a default order saved in
// the options of Gmsh does not apply: the mesh size of the convergence study is
// computed with "ElementVol[]" (see the .pro file), which GetDP only defines on
// straight elements.
Mesh.ElementOrder = 1;

// see geometry color conventions in P01
Recursive Color MediumPurple1 { Physical Volume{1, 4}; }
Recursive Color DarkTurquoise { Physical Volume{3}; }
Recursive Color RoyalBlue1 { Physical Volume{2}; }
