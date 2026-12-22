// The meshes of point_search_embedded.pro: a line along z (Shape 0), or the
// unit square of the plane y = 0 in triangles (Shape 1)

DefineConstant[ Shape = 0 ];

Point(1) = {0, 0, 0}; Point(2) = {0, 0, 1};
Line(1) = {1, 2};
Transfinite Curve{1} = 5;
If(Shape == 0)
  Physical Curve(1) = {1};
Else
  Point(3) = {1, 0, 1}; Point(4) = {1, 0, 0};
  Line(2) = {2, 3}; Line(3) = {3, 4}; Line(4) = {4, 1};
  Transfinite Curve{2:4} = 5;
  Curve Loop(1) = {1, 2, 3, 4}; Plane Surface(1) = {1};
  Transfinite Surface{1};
  Physical Surface(1) = {1};
EndIf
