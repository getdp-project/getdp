// closed square core (2D) with a coil around its left leg, in an air box (see
// dc_bias.pro)
CORE = 1; COIL_POS = 2; COIL_NEG = 3; AIR = 4; OUTER_BND = 11;

SetFactory("OpenCASCADE");

Rectangle(1) = {0, 0, 0, 0.1, 0.1};
Rectangle(2) = {0.02, 0.02, 0, 0.06, 0.06};
BooleanDifference(3) = { Surface{1}; Delete; }{ Surface{2}; Delete; };
Rectangle(4) = {0.022, 0.022, 0, 0.01, 0.056};
Rectangle(5) = {-0.012, 0.022, 0, 0.01, 0.056};
Rectangle(6) = {-0.1, -0.1, 0, 0.3, 0.3};
BooleanFragments{ Surface{6}; Delete; }{ Surface{3, 4, 5}; Delete; }
air() = Surface{:};
air() -= {3, 4, 5};

MeshSize{ PointsOf{ Surface{:}; } } = 0.02;
MeshSize{ PointsOf{ Surface{3, 4, 5}; } } = 0.004;

Physical Surface("Core", CORE) = {3};
Physical Surface("Coil +", COIL_POS) = {4};
Physical Surface("Coil -", COIL_NEG) = {5};
Physical Surface("Air", AIR) = air();
Physical Curve("Boundary", OUTER_BND) = CombinedBoundary{ Surface{:}; };
