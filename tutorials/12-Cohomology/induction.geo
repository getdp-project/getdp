// Gmsh script describing the geometry of an induction heating device: a coil
// around a conducting tube, in a box of air. The coil is either a ring or a
// helix with terminals on the boundary of the box: both are pipes (a disk
// extruded along a wire), meshed in layers along the wire. The script also
// provides the cuts needed by the .pro file, drawn by hand for the ring and
// computed by Gmsh in both cases.

SetFactory("OpenCASCADE");

Include "induction_common.pro";

// The tube is created by subtracting the inner cylinder from the outer one:
v1 = newv; Cylinder(v1) = {0, 0, -hTube / 2, 0, 0, hTube, rTubeExt};
v2 = newv; Cylinder(v2) = {0, 0, -hTube / 2, 0, 0, hTube, rTubeInt};
tube = newv;
BooleanDifference(tube) = { Volume{v1}; Delete; }{ Volume{v2}; Delete; };

box = newv; Box(box) = {-wBox / 2, -wBox / 2, -wBox / 2, wBox, wBox, wBox};

If(CoilType == 0)
  // The ring is a pipe: a disk extruded along a circle around the tube. The
  // disk is created at the start of the circle, perpendicular to it. (The wire
  // being closed, the extrusion only returns the volume.)
  c = newc; Circle(c) = {0, 0, 0, rCoil};
  w = newll; Wire(w) = {c};
  s2 = news; Disk(s2) = {rCoil, 0, 0, rWire};
  Rotate {{1, 0, 0}, {rCoil, 0, 0}, Pi / 2} { Surface{s2}; }
  e() = Extrude { Surface{s2}; } Using Wire {w};
  ring = e(0);
  Delete { Curve{c}; }

  // A second cross-section will cut the ring in two halves, each one the sweep
  // of a cross-section to the other, as needed by the extruded mesh (see
  // below):
  s4 = news; Disk(s4) = {-rCoil, 0, 0, rWire};
  Rotate {{1, 0, 0}, {-rCoil, 0, 0}, Pi / 2} { Surface{s4}; }

  // Cuts drawn by hand in the air, for the h-phi formulation: surfaces that
  // every closed path of the air around a conductor has to cross. Subtracting
  // the conductors from the plane "z = 0" gives three pieces, two of which are
  // cuts: the disk that closes the tube, and the surface between the ring and
  // the box.
  s1 = news; Rectangle(s1) = {-wBox / 2, -wBox / 2, 0, wBox, wBox};
  sAir() = BooleanDifference{ Surface{s1}; Delete; }{ Volume{tube, ring}; };

  // Cuts drawn by hand in the conductors, for the a-v formulation: a
  // cross-section of the ring (the disk "s2") and one of the tube (a
  // rectangle), as for the coils of tutorial 10:
  s3 = news;
  Rectangle(s3) = {rTubeInt, -hTube / 2, 0, rTubeExt - rTubeInt, hTube};
  Rotate {{1, 0, 0}, {0, 0, 0}, Pi / 2} { Surface{s3}; }

  // Fragment the volumes with these surfaces to get a conformal geometry:
  BooleanFragments{ Volume{:}; Delete; }{
    Surface{sAir(), s2, s4, s3}; Delete;
  }
Else
  // The helix is a single pipe: a disk extruded along a spline that enters the
  // box on its left side, makes "NumTurns" turns and a half around the tube
  // and leaves on the same side. The wire starts and ends slightly outside the
  // box: intersecting the pipe with the box leaves the terminals exactly on
  // its boundary.
  n = 16; // number of points per turn
  d = 2 * rWire; // length of the wire outside the box
  np = (NumTurns + 0.5) * n;
  p = newp;
  Point(p) = {-wBox / 2 - d, -rCoil, -hCoil / 2};
  Point(p + 1) = {-wBox / 4, -rCoil, -hCoil / 2};
  For i In {0 : np}
    theta = -Pi / 2 + i * 2 * Pi / n;
    Point(p + 2 + i) = {rCoil * Cos(theta), rCoil * Sin(theta),
      -hCoil / 2 + i * hCoil / np};
  EndFor
  Point(p + np + 3) = {-wBox / 4, rCoil, hCoil / 2};
  Point(p + np + 4) = {-wBox / 2 - d, rCoil, hCoil / 2};
  c = newc; Spline(c) = {p : p + np + 4};
  w = newll; Wire(w) = {c};

  // The disk is created at the start of the wire, perpendicular to it:
  s1 = news; Disk(s1) = {-wBox / 2 - d, -rCoil, -hCoil / 2, rWire};
  Rotate {{0, 1, 0}, {-wBox / 2 - d, -rCoil, -hCoil / 2}, Pi / 2} {
    Surface{s1};
  }
  e() = Extrude { Surface{s1}; } Using Wire {w};
  BooleanIntersection{ Volume{e(1)}; Delete; }{ Volume{box}; }
  Delete { Curve{c}; Point{p : p + np + 4}; }

  // Fragment all entities to get a conformal geometry:
  Coherence;
EndIf

// Use the "Closest" command to retrieve the regions of interest:
tube() = Closest {(rTubeInt + rTubeExt) / 2, 0, hTube / 4} { Volume{:}; };
If(CoilType == 0)
  // (the two halves of the ring)
  c1() = Closest {0, -rCoil, 0} { Volume{:}; };
  c2() = Closest {0, rCoil, 0} { Volume{:}; };
  coil() = {c1(0), c2(0)};
Else
  c1() = Closest {0, -rCoil, -hCoil / 2} { Volume{:}; };
  coil() = {c1(0)};
EndIf
air() = Volume{:};
air() -= {tube(0), coil()};
bnd() = CombinedBoundary{ Volume{:}; };
skinTube() = Boundary{ Volume{tube(0)}; };
skinCoil() = CombinedBoundary{ Volume{coil()}; };
If(CoilType == 0)
  cutCoilAir() = Closest {(rCoil + rWire + wBox / 2) / 2, 0, 0} { Surface{:}; };
  cutTubeAir() = Closest {0, 0, 0} { Surface{:}; };
  cutCoil() = Closest {rCoil, 0, 0} { Surface{:}; };
  cutTube() = Closest {(rTubeInt + rTubeExt) / 2, 0, hTube / 4} { Surface{:}; };
  pointCoil() = Closest {rCoil, 0, 0} { Point{:}; };
Else
  in() = Closest {-wBox / 2, -rCoil, -hCoil / 2} { Surface{:}; };
  out() = Closest {-wBox / 2, rCoil, hCoil / 2} { Surface{:}; };
  bnd() -= {in(0), out(0)};
  skinCoil() -= {in(0), out(0)};
EndIf
pointTube() = Closest {rTubeExt, 0, hTube / 2} { Point{:}; };
pointBox() = Closest {wBox / 2, wBox / 2, wBox / 2} { Point{:}; };

// Assign mesh sizes:
DefineConstant[
  s = {1, Min 0.1, Max 10, Step 0.1,
    Name "Parameters/}Global mesh size factor"}
];
MeshSize{:} = 80 * mm * s;
MeshSize{ PointsOf{ Volume{tube(0)}; } } = 12 * mm * s;
// (at least four elements around the wire)
MeshSize{ PointsOf{ Volume{coil()}; } } = Min[12 * mm * s, 1.5 * rWire];

// Each volume of the coil is the sweep of one of its surfaces to another (a
// half of the ring from one end to the other, the helix from one terminal to
// the other). An "Extrude" command on volumes leaves the geometry unchanged:
// Gmsh finds how each volume is swept and extrudes the mesh of the source
// surface in the given number of layers, whatever the mesh size of the
// cross-section. (The elements stay tetrahedra; "Recombine" would give
// prisms.)
If(CoilType == 0)
  Extrude { Volume{coil()}; Layers{Ceil[24 / s]}; }
Else
  Extrude { Volume{coil()}; Layers{Ceil[(40 * NumTurns + 40) / s]}; }
EndIf

// Create physical groups:
Physical Volume("Coil", 1) = coil();
Physical Volume("Tube", 2) = tube(0);
Physical Volume("Air", 3) = air();
Physical Surface("SkinCoil", 11) = skinCoil();
Physical Surface("SkinTube", 12) = skinTube();
Physical Surface("Bnd", 13) = bnd();
Physical Point("PointOfTube", 21) = pointTube(0);
If(CoilType == 0)
  Physical Point("PointOfCoil", 22) = pointCoil(0);
  Physical Surface("HandCutCoilAir", 31) = cutCoilAir(0);
  Physical Surface("HandCutTubeAir", 32) = cutTubeAir(0);
  Physical Surface("HandCutCoil", 33) = cutCoil(0);
  Physical Surface("HandCutTube", 34) = cutTube(0);
Else
  Physical Surface("In", 14) = in(0);
  Physical Surface("Out", 15) = out(0);
EndIf
Physical Point("PointOfBox", 100) = pointBox(0);

// Cuts computed by Gmsh: "Cohomology(1)" computes a basis of the cohomology
// space of a domain (first list of physical groups) relative to a subdomain
// (second list). Each cut is saved in the mesh as a new physical group of
// oriented edges, numbered after the largest tag in use (here 100): hence the
// tags 101 to 104 below.
//
// - For the a-v formulation, the cuts of the conductors (for the helix, the
//   cut of the coil is relative to its terminals):
If(CoilType == 0)
  Cohomology(1) {{1}, {}}; // 101
Else
  Cohomology(1) {{1}, {14, 15}}; // 101
EndIf
Cohomology(1) {{2}, {}}; // 102

// - For the h-phi formulation, the cuts of the air. The air around two
//   conductors has two cuts, but Gmsh may return any two independent
//   combinations of them. The cut of the air together with one conductor is
//   the cut of the other conductor alone:
Cohomology(1) {{3, 1}, {}}; // 103
Cohomology(1) {{3, 2}, {}}; // 104
