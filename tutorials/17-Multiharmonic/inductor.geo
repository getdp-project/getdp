// Three-phase inductor: an iron core with three limbs, each carrying the
// winding of one phase. Only the upper half is modelled: the plane y = 0 is a
// plane of symmetry.

Include "inductor_common.pro";

SetFactory("OpenCASCADE");

// The core, without its two windows:
xCore = dLimb + wLimb / 2;
Rectangle(1) = {-xCore, 0, 0, 2 * xCore, hWindow + hYoke};
Rectangle(2) = {-dLimb + wLimb / 2, 0, 0, dLimb - wLimb, hWindow};
Rectangle(3) = {wLimb / 2, 0, 0, dLimb - wLimb, hWindow};
BooleanDifference(4) = { Surface{1}; Delete; }{ Surface{2, 3}; Delete; };

// The two coil sides of each phase k = 1, 2, 3, on the left (side 1) and on
// the right (side 2) of limb k:
For k In {1:3}
  x = (k - 2) * dLimb;
  Rectangle(10 * k + 1) = {x - wLimb / 2 - wCoil, 0, 0, wCoil, hCoil};
  Rectangle(10 * k + 2) = {x + wLimb / 2, 0, 0, wCoil, hCoil};
EndFor

// The box of air, which the fragments split into the air, the core and the
// coils:
Rectangle(5) = {-wBox / 2, 0, 0, wBox, hBox};
BooleanFragments{ Surface{5}; Delete; }{ Surface{4, 11, 12, 21, 22, 31, 32}; Delete; }

// (the fragments keep the tags of the core and of the coil sides, which are
// not cut)
Physical Surface("Core", 1) = {4};
Physical Surface("Air", 2) = Surface{:};
Physical Surface("Air", 2) -= {4, 11, 12, 21, 22, 31, 32};
For k In {1:3}
  Physical Surface(Sprintf("Coil %g, side 1", k), 10 * k + 1) = {10 * k + 1};
  Physical Surface(Sprintf("Coil %g, side 2", k), 10 * k + 2) = {10 * k + 2};
EndFor

// The boundary of the box, except the plane of symmetry y = 0:
eps = 1e-6;
sym() = Curve In BoundingBox{-wBox, -eps, -eps, wBox, eps, eps};
bnd() = CombinedBoundary{ Surface{:}; };
bnd() -= sym();
Physical Curve("Boundary", 100) = bnd();

// Mesh size: finer in the core and the coils, and at the corners of the
// windows, where the flux density is the largest
DefineConstant[
  s = {1, Name "Parameters/}Global mesh size factor"}
];
MeshSize{:} = 25 * mm * s;
MeshSize{ PointsOf{ Surface{4, 11, 12, 21, 22, 31, 32}; } } = 8 * mm * s;
MeshSize{ Point In BoundingBox{-dLimb, hWindow - eps, -eps,
    dLimb, hWindow + eps, eps} } = 3 * mm * s;
