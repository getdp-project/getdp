// Geometry of a superconducting pellet in air: an axisymmetric model, with the
// axis of revolution along y. Only the half-plane "x >= 0" is meshed.

Include "bulk_common.pro";

SetFactory("OpenCASCADE");
Rectangle(1) = {0, -hBulk / 2, 0, rBulk, hBulk};
Disk(2) = {0, 0, 0, rAir};
Rectangle(3) = {0, -rAir, 0, rAir, 2 * rAir};
BooleanIntersection{ Surface{3}; Delete; }{ Surface{1, 2}; Delete; }

bulk() = Closest{0, 0, 0}{ Surface{:}; };
air() = Closest{rBulk + mm, 0, 0}{ Surface{:}; };
Physical Surface("Bulk", 1) = bulk(0);
Physical Surface("Air", 2) = air(0);

axis() = Curve In BoundingBox{-mm, -2 * rAir, -mm, mm, 2 * rAir, mm};
skin() = Boundary{ Surface{bulk(0)}; };
skin() -= axis();
inf() = CombinedBoundary{ Surface{:}; };
inf() -= axis();
Physical Curve("Skin", 11) = skin();
Physical Curve("Inf", 12) = inf();

// Mesh size constraints: the mesh is fine in the pellet, where the current
// density varies sharply, and grows towards the boundary of the domain.
DefineConstant[
  s = {1, Name "Parameters/}Global mesh size factor"}
];

MeshSize{:} = 12 * mm * s;
MeshSize{ PointsOf{ Surface{bulk(0)}; } } = 0.6 * mm * s;
