// Gmsh script describing the steel plate of tutorial 13, crossed by copper
// rods, under a circular coil, in a box of air (see plate.pro).

Include "plate_common.pro";

SetFactory("OpenCASCADE");

Box(1) = {-xPlate, -yPlate, -zPlate, 2 * xPlate, 2 * yPlate, 2 * zPlate};
rods() = {};
For i In {1:NbRods}
  y = (i - (NbRods + 1) / 2) * dyRods;
  rods() += newv;
  Cylinder(newv) = {-xPlate, y, 0, 2 * xPlate, 0, 0, rRod};
EndFor
Cylinder(100) = {0, 0, zCoil, 0, 0, dzCoil, rCoilExt};
Cylinder(101) = {0, 0, zCoil, 0, 0, dzCoil, rCoilInt};
coil() = BooleanDifference{ Volume{100}; Delete; }{ Volume{101}; Delete; };
Box(200) = {-xyzBox, -xyzBox, -xyzBox, 2 * xyzBox, 2 * xyzBox, 2 * xyzBox};

// The fragments make all the volumes conformal (see "Coherence" in tutorial
// 3): the rods are cut out of the plate, the plate, the rods and the coil out
// of the air
Coherence;

// The volumes, found by their position after the fragments:
plate() = Volume In BoundingBox{-xPlate - mm, -yPlate - mm, -zPlate - mm,
                                xPlate + mm, yPlate + mm, zPlate + mm};
rods() = {};
For i In {1:NbRods}
  y = (i - (NbRods + 1) / 2) * dyRods;
  rods() += Volume In BoundingBox{-xPlate - mm, y - rRod - mm, -rRod - mm,
                                  xPlate + mm, y + rRod + mm, rRod + mm};
EndFor
plate() -= rods();
coil() = Volume In BoundingBox{-rCoilExt - mm, -rCoilExt - mm, zCoil - mm,
                               rCoilExt + mm, rCoilExt + mm,
                               zCoil + dzCoil + mm};
air() = Volume{:};
air() -= {plate(), rods(), coil()};

Physical Volume("Plate", 1) = plate();
Physical Volume("Rods", 2) = rods();
Physical Volume("Coil", 3) = coil();
Physical Volume("Air", 4) = air();

// The boundary of the box:
Physical Surface("Boundary", 12) = CombinedBoundary{ Volume{:}; };

// Mesh sizes, refined everywhere with the factor "s":
DefineConstant[
  s = {1, Name "Parameters/}Global mesh size factor"}
];
MeshSize{:} = 50 * mm * s;
MeshSize{ PointsOf{ Volume{coil()}; } } = 8 * mm * s;
MeshSize{ PointsOf{ Volume{plate()}; } } = 6 * mm * s;
MeshSize{ PointsOf{ Volume{rods()}; } } = 3 * mm * s;
