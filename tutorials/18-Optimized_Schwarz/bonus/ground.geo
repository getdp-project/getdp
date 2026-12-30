// Gmsh script describing a block of ground made of three layers and a cavity
// (see ground.pro for the problem solved on it): the section of the tutorial,
// 1000 times smaller, extruded along "z".

Include "ground_common.pro";

SetFactory("OpenCASCADE");

Point(1) = {0, 0, 0};
Point(2) = {L, 0, 0};
Point(3) = {L, -H, 0};
Point(4) = {0, -H, 0};

Point(11) = {0, -0.5, 0};
Point(12) = {0.25 * L, -0.42, 0};
Point(13) = {0.5 * L, -0.56, 0};
Point(14) = {0.75 * L, -0.64, 0};
Point(15) = {L, -0.52, 0};

Point(21) = {0, -1.1, 0};
Point(22) = {0.25 * L, -1.25, 0};
Point(23) = {0.5 * L, -1.05, 0};
Point(24) = {0.75 * L, -0.95, 0};
Point(25) = {L, -1.15, 0};

Line(1) = {1, 2};
Line(2) = {2, 15}; Line(3) = {15, 25}; Line(4) = {25, 3};
Line(5) = {3, 4};
Line(6) = {4, 21}; Line(7) = {21, 11}; Line(8) = {11, 1};
Spline(9) = {11, 12, 13, 14, 15};
Spline(10) = {21, 22, 23, 24, 25};
Ellipse(11) = {0.6 * L, -1.55, 0, 0.6, 0.25};

Curve Loop(1) = {1, 2, -9, 8};
Curve Loop(2) = {9, 3, -10, 7};
Curve Loop(3) = {10, 4, 5, 6};
Curve Loop(4) = {11};
Plane Surface(1) = {1}; // the top layer
Plane Surface(2) = {2}; // the middle layer
Plane Surface(3) = {3, 4}; // the bottom layer
Plane Surface(4) = {4}; // the cavity

// The four surfaces are extruded together, into the volumes 1 to 4, which
// share the surfaces between them:
Extrude {0, 0, W} { Surface{1:4}; }

// The outer boundary of each layer is its boundary without the surfaces it
// shares with the other volumes:
b1() = Abs(Boundary{ Volume{1}; });
b2() = Abs(Boundary{ Volume{2}; });
b3() = Abs(Boundary{ Volume{3}; });
b4() = Abs(Boundary{ Volume{4}; });
sides1() = b1(); sides1() -= b2();
sides2() = b2(); sides2() -= {b1(), b3()};
sides3() = b3(); sides3() -= {b2(), b4()};

Physical Volume("Top layer", 1) = {1};
Physical Volume("Middle layer", 2) = {2};
Physical Volume("Bottom layer", 3) = {3};
Physical Volume("Cavity", 4) = {4};
Physical Surface("Boundary of the top layer", 12) = sides1();
Physical Surface("Boundary of the middle layer", 13) = sides2();
Physical Surface("Boundary of the bottom layer", 14) = sides3();

// The mesh has "ElementsPerWavelength" elements per wavelength in each
// material (the default suits the elements of second order of ground.pro).
// The points shared by two materials get the smallest size, set last:
eps() = {epsTop, epsMiddle, epsBottom, epsCavity};
For i In {3:0:-1}
  MeshSize{ PointsOf{ Volume{i + 1}; } } =
    c0 / Sqrt(eps(i)) / (Freq * 1e6) / ElementsPerWavelength;
EndFor
