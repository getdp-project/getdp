// Gmsh script describing the 3D geometry: a cube standing on a substrate, in a
// box truncated by Cartesian PMLs (see
// "plane_wave_scattering_substrate_3D_common.pro"). Section y = 0:
//
//    z
//    ^  +----+------------------+----+  z_dom + pml_thickness_super
//    |  | xz |        z         | xz |
//    |  +----+------------------+----+  z_dom
//    |  |    |   superstrate    |    |
//    |  | x  |       +--+       | x  |
//    |  |    |       |  | cube  |    |
//    +--+----+-------+--+-------+----+--> x   (z = 0)
//       | x  |    substrate     | x  |
//       +----+------------------+----+  -h_subs
//       | xz |        z         | xz |  bottom PMLs (or none, with a Dirichlet
//       +----+------------------+----+  condition on z = -h_subs)
//
// In each layer, the domain |x|, |y| < x_dom is surrounded by 8 boxes of PMLs
// (along x, along y, and at the corners); the layers of PMLs above and below
// have 9 boxes. The PMLs of the superstrate and those of the substrate are two
// physical regions: the stretching of each box follows from its position, and
// its permittivity from its layer (see the .pro file).

Include "plane_wave_scattering_substrate_3D_common.pro";

SetFactory("OpenCASCADE");

// Cube (volume 1):
Box(1) = {-a_cube / 2, -a_cube / 2, 0, a_cube, a_cube, a_cube};

// Boxes between the planes bx() in x and y, and bz() in z:
bx() = {-x_dom - pml_thickness_x, -x_dom, x_dom, x_dom + pml_thickness_x};
If(FLAG_PML_BOTTOM)
  bz() = {-h_subs - pml_thickness_subs, -h_subs, 0, z_dom,
          z_dom + pml_thickness_super};
Else
  bz() = {-h_subs, 0, z_dom, z_dom + pml_thickness_super};
EndIf
For i In {0 : 2}
  For j In {0 : 2}
    For k In {0 : #bz() - 2}
      Box(news) = {bx(i), bx(j), bz(k), bx(i + 1) - bx(i), bx(j + 1) - bx(j),
                   bz(k + 1) - bz(k)};
    EndFor
  EndFor
EndFor
Coherence;

// Volumes identified by their bounding boxes (see photonics tutorial P17): the
// cube, the superstrate (|x|, |y| < x_dom, 0 < z < z_dom, without the cube),
// the substrate (|x|, |y| < x_dom, -h_subs < z < 0), and the PMLs above and
// below z = 0:
Geometry.OCCBoundsUseStl = 1;
e = a_cube / 100;
cube() = Volume In BoundingBox{-a_cube / 2 - e, -a_cube / 2 - e, -e,
  a_cube / 2 + e, a_cube / 2 + e, a_cube + e};
super() = Volume In BoundingBox{-x_dom - e, -x_dom - e, -e,
  x_dom + e, x_dom + e, z_dom + e};
super() -= cube();
subs() = Volume In BoundingBox{-x_dom - e, -x_dom - e, -h_subs - e,
  x_dom + e, x_dom + e, e};
pml_super() = Volume In BoundingBox{-1e9, -1e9, -e, 1e9, 1e9, 1e9};
pml_super() -= {cube(), super()};
pml_subs() = Volume In BoundingBox{-1e9, -1e9, -1e9, 1e9, 1e9, e};
pml_subs() -= subs();

Physical Volume("Cube", 1) = {cube()};
Physical Volume("Superstrate", 2) = {super()};
Physical Volume("Substrate", 3) = {subs()};
Physical Volume("PMLs of the superstrate", 4) = {pml_super()};
Physical Volume("PMLs of the substrate", 5) = {pml_subs()};

// Bottom of the domain (the Dirichlet condition of a metallic substrate):
z_bot = bz(0);
bottom() = Surface In BoundingBox{-1e9, -1e9, z_bot - e, 1e9, 1e9, z_bot + e};
Physical Surface("Bottom boundary", 10) = {bottom()};

// Mesh sizes: "nb_elem_wl" elements per wavelength in each medium (with the
// modulus of the refractive index for a metal, whose decay length, about 30 nm
// for gold in the visible, is then resolved by about one element of order
// 2), and at least "nb_elem_cube" elements along a side of the cube:
lc_super = lambda0 / (n_super * nb_elem_wl);
lc_subs = Min[lambda0 / (n_subs * nb_elem_wl), lc_super];
lc_cube = Min[lambda0 / (n_cube * nb_elem_wl), a_cube / nb_elem_cube];
MeshSize{ PointsOf{ Volume{super(), pml_super()}; } } = lc_super;
MeshSize{ PointsOf{ Volume{subs(), pml_subs()}; } } = lc_subs;
MeshSize{ PointsOf{ Volume{cube()}; } } = lc_cube;
// In a metal (negative real part of the permittivity), the field decays away
// from the interface: the elements grow linearly with the depth, up to the size
// of the superstrate at the bottom of the domain (in a dielectric, the
// scattered waves propagate down, and the size stays that of the substrate):
If(epsr_subs_re < 0)
  MeshSize{ Point In BoundingBox{-1e9, -1e9, z_bot - e, 1e9, 1e9, z_bot + e} } =
    Max[lc_subs, lc_super];
EndIf
Mesh.MeshSizeMax = lc_super;

// Order of the mesh (see photonics tutorial P13), set here so that a default
// order saved in the options of Gmsh does not apply. The cube is polyhedral:
// curved elements only matter if its edges and corners are rounded (with
// "Fillet", as in photonics tutorial P14), and the optimization of the curved
// mesh then avoids inverted elements near the rounded edges:
Mesh.ElementOrder = geom_order;
Mesh.HighOrderOptimize = (geom_order > 1 ? 1 : 0);

// see geometry color conventions in P01
Recursive Color MediumPurple1 { Physical Volume{4, 5}; }
Recursive Color DarkTurquoise { Physical Volume{2}; }
Recursive Color RoyalBlue1 { Physical Volume{3}; }
Recursive Color LightSalmon { Physical Volume{1}; }
