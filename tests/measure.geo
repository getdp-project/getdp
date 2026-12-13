// The meshes of measure.pro, of order MeshOrder: a round wire of radius 1 in air
// up to the radius 2 (Shape 0, 2D), or two blocks of volumes 1 and 2 and a
// cylinder of radius 1 and height 1 apart (Shape 1, 3D)

DefineConstant[ Shape = 0, MeshOrder = 2 ];

If(Shape == 0)
  lc = 0.25;
  Point(1) = {0, 0, 0, lc};
  For r In {1 : 2}
    For i In {0 : 3}
      Point(10 * r + i) = {r * Cos[i * Pi / 2], r * Sin[i * Pi / 2], 0, lc};
    EndFor
    For i In {0 : 3}
      Circle(10 * r + i) = {10 * r + i, 1, 10 * r + (i + 1) % 4};
    EndFor
    Curve Loop(r) = {10 * r : 10 * r + 3};
  EndFor
  Plane Surface(1) = {1};
  Plane Surface(2) = {2, 1};
  Physical Surface(1) = {1}; // the wire
  Physical Surface(2) = {2}; // the air
  Physical Curve(3) = {20 : 23}; // the outer circle
Else
  SetFactory("OpenCASCADE");
  Box(1) = {0, 0, 0, 1, 1, 1};
  Box(2) = {1, 0, 0, 2, 1, 1};
  Cylinder(3) = {5, 0, 0, 0, 0, 1, 1};
  BooleanFragments{ Volume{1, 2, 3}; Delete; }{}
  MeshSize{:} = 0.3;
  e = 1e-6;
  Physical Volume(11) = Volume In BoundingBox{-e, -e, -e, 1 + e, 1 + e, 1 + e};
  Physical Volume(12) = Volume In BoundingBox{1 - e, -e, -e, 3 + e, 1 + e, 1 + e};
  Physical Volume(13) = Volume In BoundingBox{4 - e, -1 - e, -e, 6 + e, 1 + e, 1 + e};
  // the boundary of the cylinder, and the faces x = 0 and x = 3 of the blocks
  Physical Surface(21) = Surface In BoundingBox{4 - e, -1 - e, -e, 6 + e, 1 + e, 1 + e};
  Physical Surface(22) = Surface In BoundingBox{-e, -e, -e, e, 1 + e, 1 + e};
  Physical Surface(23) = Surface In BoundingBox{3 - e, -e, -e, 3 + e, 1 + e, 1 + e};
EndIf

Mesh.ElementOrder = MeshOrder;
