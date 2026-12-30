// Gmsh script describing a section of ground made of three layers and a salt
// body, with a point source below the surface (see ground.pro for the problem
// solved on it). In 3D the section is extruded along "z".

Include "ground_common.pro";

SetFactory("OpenCASCADE");

// The interfaces between the layers are splines through a few points, from the
// left side to the right one:
Point(1) = {0, 0, 0};
Point(2) = {L, 0, 0};
Point(3) = {L, -H, 0};
Point(4) = {0, -H, 0};

Point(11) = {0, -500, 0};
Point(12) = {0.25 * L, -420, 0};
Point(13) = {0.5 * L, -560, 0};
Point(14) = {0.75 * L, -640, 0};
Point(15) = {L, -520, 0};

Point(21) = {0, -1100, 0};
Point(22) = {0.25 * L, -1250, 0};
Point(23) = {0.5 * L, -1050, 0};
Point(24) = {0.75 * L, -950, 0};
Point(25) = {L, -1150, 0};

Line(1) = {1, 2}; // the surface
Line(2) = {2, 15}; Line(3) = {15, 25}; Line(4) = {25, 3}; // the right side
Line(5) = {3, 4}; // the bottom
Line(6) = {4, 21}; Line(7) = {21, 11}; Line(8) = {11, 1}; // the left side
Spline(9) = {11, 12, 13, 14, 15};
Spline(10) = {21, 22, 23, 24, 25};

// The salt body, an ellipse in the deepest layer:
Ellipse(11) = {0.6 * L, -1550, 0, 600, 250};

Curve Loop(1) = {1, 2, -9, 8};
Curve Loop(2) = {9, 3, -10, 7};
Curve Loop(3) = {10, 4, 5, 6};
Curve Loop(4) = {11};
Plane Surface(1) = {1}; // the top layer
Plane Surface(2) = {2}; // the middle layer
Plane Surface(3) = {3, 4}; // the bottom layer
Plane Surface(4) = {4}; // the salt

// The source is a node of the mesh:
Point(30) = {xSource, ySource, zSource};

If(Dim == 2)
  Point{30} In Surface{1};

  Physical Surface("Top layer", 1) = {1};
  Physical Surface("Middle layer", 2) = {2};
  Physical Surface("Bottom layer", 3) = {3};
  Physical Surface("Salt", 4) = {4};
  Physical Curve("Sides of the top layer", 12) = {2, 8};
  Physical Curve("Sides of the middle layer", 13) = {3, 7};
  Physical Curve("Sides and bottom of the bottom layer", 14) = {4, 5, 6};

  layers() = Surface{:};
Else
  // The four surfaces are extruded together, into the volumes 1 to 4, which
  // share the surfaces between them:
  Extrude {0, 0, W} { Surface{1:4}; }
  Point{30} In Volume{1};

  // The outer boundary of each layer is its boundary without the surfaces it
  // shares with the other volumes (and without the surface of the ground, the
  // top face, for the top layer):
  b1() = Abs(Boundary{ Volume{1}; });
  b2() = Abs(Boundary{ Volume{2}; });
  b3() = Abs(Boundary{ Volume{3}; });
  b4() = Abs(Boundary{ Volume{4}; });
  top() = Surface In BoundingBox{-1, -1, -1, L + 1, 1, W + 1};
  sides1() = b1(); sides1() -= {b2(), top()};
  sides2() = b2(); sides2() -= {b1(), b3()};
  sides3() = b3(); sides3() -= {b2(), b4()};

  Physical Volume("Top layer", 1) = {1};
  Physical Volume("Middle layer", 2) = {2};
  Physical Volume("Bottom layer", 3) = {3};
  Physical Volume("Salt", 4) = {4};
  Physical Surface("Sides of the top layer", 12) = sides1();
  Physical Surface("Sides of the middle layer", 13) = sides2();
  Physical Surface("Sides and bottom of the bottom layer", 14) = sides3();

  layers() = Volume{:};
EndIf
Physical Point("Source", 20) = {30};

// The mesh has "ElementsPerWavelength" elements per wavelength in each
// material, and thus follows the frequency (the default suits the elements of
// second order of ground.pro). The points shared by two materials get the
// smallest size, set last:
c() = {cTop, cMiddle, cBottom, cSalt};
For i In {3:0:-1}
  If(Dim == 2)
    MeshSize{ PointsOf{ Surface{layers(i)}; } } =
      c(i) / Freq / ElementsPerWavelength;
  Else
    MeshSize{ PointsOf{ Volume{layers(i)}; } } =
      c(i) / Freq / ElementsPerWavelength;
  EndIf
EndFor
MeshSize{30} = cTop / Freq / ElementsPerWavelength;
