// A copper bar from the bottom to the top of a box of air, a coil around it and
// a floating aluminium block (see ams_air.pro)
SetFactory("OpenCASCADE");

DefineConstant[ lc = 2e-3 ];

rBar = 5e-3;
wBox = 60e-3;
hBox = 20e-3;

Cylinder(1) = {0, 0, 0, 0, 0, hBox, rBar};
Cylinder(2) = {0, 0, 6e-3, 0, 0, 8e-3, 18e-3};
Cylinder(3) = {0, 0, 6e-3, 0, 0, 8e-3, 12e-3};
BooleanDifference(4) = { Volume{2}; Delete; }{ Volume{3}; Delete; };
Box(5) = {22e-3, -3e-3, 5e-3, 6e-3, 6e-3, 10e-3};
Box(6) = {-wBox / 2, -wBox / 2, 0, wBox, wBox, hBox};
BooleanFragments{ Volume{6}; Delete; }{ Volume{1, 4, 5}; Delete; }

air() = Volume{:};
air() -= {1, 4, 5};
e = 1e-6;
r = rBar + e;
Physical Volume("Bar", 1) = {1};
Physical Volume("Air", 2) = air();
Physical Volume("Coil", 3) = {4};
Physical Volume("Block", 4) = {5};
Physical Surface("Bottom", 11) = Surface In BoundingBox{-r, -r, -e, r, r, e};
Physical Surface("Top", 12) = Surface In BoundingBox{-r, -r, hBox - e, r, r,
                                                     hBox + e};
Physical Surface("Boundary", 13) = CombinedBoundary{ Volume{:}; };
Physical Surface("Planes", 14) = {
  Surface In BoundingBox{-1, -1, -e, 1, 1, e},
  Surface In BoundingBox{-1, -1, hBox - e, 1, 1, hBox + e}};

MeshSize{ PointsOf{ Volume{:}; } } = 3 * lc;
MeshSize{ PointsOf{ Volume{1, 4, 5}; } } = 1.5 * lc;
MeshSize{ PointsOf{ Volume{1}; } } = lc;
