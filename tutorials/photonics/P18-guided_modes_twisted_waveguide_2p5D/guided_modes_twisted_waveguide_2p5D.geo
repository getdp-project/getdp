// Gmsh script describing the cross-section of the microstructured fiber (in the
// helicoidal coordinates, where the twisted fiber is invariant, see the .pro
// file). Six air holes at the distance "pitch" from the axis, at the angles 0,
// 60, ..., 300 degrees; between them, the hexagonal core (vertices at the
// angles 30, 90, ..., 330 degrees); the silica cladding up to r_pml; the PML up
// to r_out:
//
//            . - ~ ~ - .            PML (r_pml < r < r_out)
//        .'   .- ~ -.   '.
//      /    /  o   o  \    \       o: holes
//     |    |  o  <>  o |    |      <>: hexagonal core
//      \    \  o   o  /    /       silica cladding (r < r_pml)
//        '.   '- ~ -'   .'
//            ' - ~ ~ - '

Include "guided_modes_twisted_waveguide_2p5D_common.pro";

SetFactory("OpenCASCADE");

// Hexagonal core:
p() = {};
For k In {0 : 5}
  p() += newp;
  Point(p(k)) = {r_core * Cos[(2 * k + 1) * Pi / 6],
                 r_core * Sin[(2 * k + 1) * Pi / 6], 0};
EndFor
l() = {};
For k In {0 : 5}
  l() += newc;
  Line(l(k)) = {p(k), p((k + 1) % 6)};
EndFor
Curve Loop(1) = {l()};
Plane Surface(1) = {1};

// Holes, cladding and PML disks, then fragments (see photonics tutorial P05):
For k In {0 : 5}
  Disk(10 + k) = {pitch * Cos[k * Pi / 3], pitch * Sin[k * Pi / 3], 0, d_hole / 2};
EndFor
Disk(20) = {0, 0, 0, r_pml};
Disk(21) = {0, 0, 0, r_out};
BooleanFragments{ Surface{:}; Delete; }{}

// Surfaces identified by bounding boxes: the core within r_core of the axis,
// each hole within its radius of its center, the cladding within r_pml:
e = lc_core / 100;
core() = Surface In BoundingBox{-r_core - e, -r_core - e, -e,
  r_core + e, r_core + e, e};
holes() = {};
For k In {0 : 5}
  xc = pitch * Cos[k * Pi / 3]; yc = pitch * Sin[k * Pi / 3];
  holes() += Surface In BoundingBox{xc - d_hole / 2 - e, yc - d_hole / 2 - e, -e,
    xc + d_hole / 2 + e, yc + d_hole / 2 + e, e};
EndFor
clad() = Surface In BoundingBox{-r_pml - e, -r_pml - e, -e,
  r_pml + e, r_pml + e, e};
clad() -= {core(), holes()};
pml() = Surface{:};
pml() -= {core(), holes(), clad()};

// Mesh sizes (see "guided_modes_twisted_waveguide_2p5D_common.pro"):
MeshSize{ PointsOf{ Surface{pml()}; } } = lc_out;
MeshSize{ PointsOf{ Surface{clad()}; } } = lc_pml;
MeshSize{ PointsOf{ Surface{core(), holes()}; } } = lc_core;

// Order of the mesh (see "guided_modes_twisted_waveguide_2p5D_common.pro"),
// with an optimization of the curved mesh (see photonics tutorial P13):
Mesh.ElementOrder = geom_order;
Mesh.HighOrderOptimize = (geom_order > 1 ? 1 : 0);

Physical Surface("Core", 1) = {core()};
Physical Surface("Cladding", 2) = {clad()};
Physical Surface("Holes", 3) = {holes()};
Physical Surface("PML", 4) = {pml()};
Physical Curve("Outer boundary", 10) = {Abs(CombinedBoundary{ Surface{:}; })};

// Point where the global values are evaluated (see photonics tutorial P06): a
// vertex of the core (found by its position, the fragments may renumber the
// points):
xv = r_core * Cos[Pi / 6]; yv = r_core * Sin[Pi / 6];
pt() = Point In BoundingBox{xv - e, yv - e, -e, xv + e, yv + e, e};
Physical Point("Global values", 100) = {pt(0)};

// see geometry color conventions in P01
// (the silica of the core and the cladding is the background, the holes
// are the inclusions)
Recursive Color MediumPurple1 { Physical Surface{4}; }
Recursive Color DarkTurquoise { Physical Surface{1, 2}; }
Recursive Color LightSalmon { Physical Surface{3}; }
