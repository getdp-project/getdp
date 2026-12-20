// The mesh of facet_link.pro: the unit cube (region 1), periodic along x,
// with the faces x = 0 (region 10, master) and x = 1 (region 11, slave)

SetFactory("OpenCASCADE");
Box(1) = {0, 0, 0, 1, 1, 1};
MeshSize{:} = 0.35;
e = 1e-3;
left() = Surface In BoundingBox{-e, -e, -e, e, 1 + e, 1 + e};
right() = Surface In BoundingBox{1 - e, -e, -e, 1 + e, 1 + e, 1 + e};
Periodic Surface{right(0)} = {left(0)} Translate{1, 0, 0};

Physical Volume(1) = {1};
Physical Surface(10) = {left(0)};
Physical Surface(11) = {right(0)};
