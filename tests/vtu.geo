// The unit square (Shape 0) or a unit cube of prisms (Shape 1) of vtu.pro
DefineConstant[ Shape = 0 ];
Point(1) = {0, 0, 0, 0.25}; Point(2) = {1, 0, 0, 0.25};
Point(3) = {1, 1, 0, 0.25}; Point(4) = {0, 1, 0, 0.25};
Line(1) = {1, 2}; Line(2) = {2, 3}; Line(3) = {3, 4}; Line(4) = {4, 1};
Curve Loop(1) = {1, 2, 3, 4}; Plane Surface(1) = {1};
If(Shape == 0)
  Physical Surface(1) = {1};
  Physical Curve(2) = {4};
  Physical Curve(3) = {2};
Else
  MeshSize{:} = 0.4;
  e[] = Extrude {0, 0, 1} { Surface{1}; Layers{3}; Recombine; };
  Physical Volume(1) = {e[1]};
  Physical Surface(2) = {1};
  Physical Surface(3) = {e[0]};
EndIf
