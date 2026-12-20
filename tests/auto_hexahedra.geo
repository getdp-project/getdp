// Hexahedra and prisms for auto_hexahedra.pro: two unit squares side by side,
// the first one with quadrangles, the second one with triangles, extruded in
// three layers

N = 4;
Point(1) = {0, 0, 0};
Point(2) = {1, 0, 0};
Point(3) = {1, 1, 0};
Point(4) = {0, 1, 0};
Point(5) = {2, 0, 0};
Point(6) = {2, 1, 0};
Line(1) = {1, 2};
Line(2) = {2, 3};
Line(3) = {3, 4};
Line(4) = {4, 1};
Line(5) = {2, 5};
Line(6) = {5, 6};
Line(7) = {6, 3};
Curve Loop(1) = {1, 2, 3, 4};
Plane Surface(1) = {1};
Curve Loop(2) = {5, 6, 7, -2};
Plane Surface(2) = {2};
Transfinite Curve{1:7} = N;
Transfinite Surface{1};
Recombine Surface{1};
e[] = Extrude {0, 0, 1} { Surface{1, 2}; Layers{3}; Recombine; };

Physical Volume("Hexahedra", 1) = {e[1]};
Physical Volume("Prisms", 2) = {e[7]};
Physical Surface("Bottom", 3) = {1, 2};
