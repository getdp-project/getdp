// a circular coil of rectangular section (radii 0.8 and 1.2, height 0.4) in a
// box of air, see biot_savart_coil.pro (after the example of #241)
SetFactory("OpenCASCADE");
Cylinder(1) = {0, 0, -0.2, 0, 0, 0.4, 1.2};
Cylinder(2) = {0, 0, -0.2, 0, 0, 0.4, 0.8};
BooleanDifference(3) = { Volume{1}; Delete; }{ Volume{2}; Delete; };
Box(4) = {-3, -3, -3, 6, 6, 6};
BooleanFragments{ Volume{4}; Delete; }{ Volume{3}; Delete; }
MeshSize{ PointsOf{ Volume{:}; } } = 1.5;
MeshSize{ PointsOf{ Volume{3}; } } = 0.4;
Physical Volume(1) = {3};
Physical Volume(2) = {4};
