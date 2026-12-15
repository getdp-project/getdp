// Gmsh script describing a 2D electromagnetic actuator: a U-shaped steel yoke,
// with its legs pointing down and a coil around its top, attracts a steel bar
// (the armature) across an air gap. The armature can be shifted horizontally
// and rotated about its center, so that it is pulled sideways and turned as
// well. The setup is invariant along the out-of-plane direction "z": the
// forces are per unit length.

Include "actuator_common.pro";

SetFactory("OpenCASCADE");

g = Gap * mm;

// The yoke is a rectangle from which the window between the legs is removed;
// one coil side is in the window, the other one above the yoke:
Rectangle(1) = {-xYoke, g, 0, 2 * xYoke, dyYoke};
Rectangle(2) = {-xWindow, g, 0, 2 * xWindow, dyWindow};
yoke() = BooleanDifference{ Surface{1}; Delete; }{ Surface{2}; Delete; };
Rectangle(3) = {-xCoil, g + 15 * mm, 0, 2 * xCoil, dyCoil};
Rectangle(4) = {-xCoil, g + dyYoke + 5 * mm, 0, 2 * xCoil, dyCoil};

// The armature, with a short segment in the middle of its bottom side where it
// will be held for the computation of its deformation, both rotated about the
// center of the armature:
Rectangle(5) = {xCenter - xArmature, -dyArmature, 0, 2 * xArmature, dyArmature};
Point(100) = {xCenter - xSupport, -dyArmature, 0};
Point(101) = {xCenter + xSupport, -dyArmature, 0};
Line(100) = {100, 101};
Rotate{ {0, 0, 1}, {xCenter, yCenter, 0}, Angle * deg }{
  Surface{5}; Curve{100};
}

// The air and the infinite shell:
Disk(7) = {0, 0, 0, rInt};
Disk(8) = {0, 0, 0, rExt};

// The fragments of all the pieces make them conformal (see "Coherence" in
// tutorial 3, which only fragments the surfaces): the yoke, the coils and the
// armature are cut out of the air, and the bottom side of the armature is
// split by the support segment
BooleanFragments{ Surface{:}; Delete; }{ Curve{100}; Delete; }

// A point at the offset (ox, oy) from the center of the armature, rotated with
// it:
Macro Rotated
  xr = xCenter + Cos(Angle * deg) * ox - Sin(Angle * deg) * oy;
  yr = yCenter + Sin(Angle * deg) * ox + Cos(Angle * deg) * oy;
Return

yoke() = Closest{xWindow + 15 * mm, g + 20 * mm, 0}{ Surface{:}; };
coilIn() = Closest{0, g + 30 * mm, 0}{ Surface{:}; };
coilOut() = Closest{0, g + dyYoke + 20 * mm, 0}{ Surface{:}; };
armature() = Closest{xCenter, yCenter, 0}{ Surface{:}; };
air() = Closest{0, -150 * mm, 0}{ Surface{:}; };
airInf() = Closest{rInt + 10 * mm, 0, 0}{ Surface{:}; };

Physical Surface("Yoke", 1) = yoke(0);
Physical Surface("Armature", 2) = armature(0);
Physical Surface("CoilIn", 3) = coilIn(0);
Physical Surface("CoilOut", 4) = coilOut(0);
Physical Surface("Air", 5) = air(0);
Physical Surface("AirInf", 6) = airInf(0);

skin() = Abs(Boundary{ Surface{armature(0)}; });
ox = 0; oy = -dyArmature / 2; Call Rotated;
support() = Closest{xr, yr, 0}{ Curve{skin()}; };
Physical Curve("Skin", 10) = skin();
Physical Curve("Support", 11) = support(0);
Physical Curve("Inf", 12) = Abs(CombinedBoundary{ Surface{:}; });

// Mesh sizes: fine in the armature and around it, where the forces are
// computed, and in the yoke
DefineConstant[
  s = {1, Name "Parameters/}Global mesh size factor"}
];
MeshSize{:} = 12.5 * mm * s;
MeshSize{ PointsOf{ Surface{airInf(0)}; } } = 25 * mm * s;
MeshSize{ PointsOf{ Surface{coilIn(0), coilOut(0)}; } } = 5 * mm * s;
MeshSize{ PointsOf{ Surface{yoke(0)}; } } = 2 * mm * s;
MeshSize{ PointsOf{ Surface{armature(0)}; } } = 1 * mm * s;
