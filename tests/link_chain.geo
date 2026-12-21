// The mesh of link_chain.pro: the unit cube (region 1), periodic along x
// (regions 10 and 11), y (20 and 21) and z (30 and 31)

SetFactory("OpenCASCADE");
Box(1) = {0, 0, 0, 1, 1, 1};
MeshSize{:} = 0.35;
e = 1e-3;
Physical Volume(1) = {1};
For i In {0:2}
  dx = (i == 0); dy = (i == 1); dz = (i == 2);
  m() = Surface In BoundingBox{-e, -e, -e,
    1 - dx + e, 1 - dy + e, 1 - dz + e};
  s() = Surface In BoundingBox{dx - e, dy - e, dz - e, 1 + e, 1 + e, 1 + e};
  Periodic Surface{s(0)} = {m(0)} Translate{dx, dy, dz};
  Physical Surface(10 * (i + 1)) = {m(0)};
  Physical Surface(10 * (i + 1) + 1) = {s(0)};
EndFor
