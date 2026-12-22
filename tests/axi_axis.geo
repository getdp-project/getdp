// The meshes of axi_axis.pro, which touch the axis x = 0: the unit square in
// triangles (region 1) with its side y = 0 (region 10) (Shape 0), or the
// trapezoid (0,0), (1,0), (3,1), (0,1) as a single 8-node quadrangle (Shape 1)

DefineConstant[ Shape = 0 ];

If(Shape == 0)
  Point(1) = {0, 0, 0}; Point(2) = {1, 0, 0};
  Point(3) = {1, 1, 0}; Point(4) = {0, 1, 0};
  n = 3;
Else
  Point(1) = {0, 0, 0}; Point(2) = {1, 0, 0};
  Point(3) = {3, 1, 0}; Point(4) = {0, 1, 0};
  n = 2;
EndIf
Line(1) = {1, 2}; Line(2) = {2, 3}; Line(3) = {3, 4}; Line(4) = {4, 1};
Curve Loop(1) = {1, 2, 3, 4}; Plane Surface(1) = {1};
Transfinite Curve{1:4} = n; Transfinite Surface{1};
If(Shape == 1)
  Recombine Surface{1};
  Mesh.ElementOrder = 2;
  Mesh.SecondOrderIncomplete = 1;
EndIf
Physical Surface(1) = {1};
Physical Curve(10) = {1};
