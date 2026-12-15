// The mesh of prism_node_2f.pro: the unit cube, in 4 hexahedra for x < 0.5
// (region 1) and 8 prisms for x > 0.5 (region 2), extruded along z in 2 layers

Point(1) = {0, 0, 0};
Point(2) = {0.5, 0, 0};
Point(3) = {1, 0, 0};
Point(4) = {1, 1, 0};
Point(5) = {0.5, 1, 0};
Point(6) = {0, 1, 0};

Line(1) = {1, 2};
Line(2) = {2, 3};
Line(3) = {3, 4};
Line(4) = {4, 5};
Line(5) = {5, 6};
Line(6) = {6, 1};
Line(7) = {2, 5};

Curve Loop(1) = {1, 7, 5, 6};
Plane Surface(1) = {1};
Curve Loop(2) = {2, 3, 4, -7};
Plane Surface(2) = {2};

Transfinite Curve{1, 2, 4, 5} = 2;
Transfinite Curve{3, 6, 7} = 3;
Transfinite Surface{1, 2};
Recombine Surface{1};

v1[] = Extrude {0, 0, 1} { Surface{1}; Layers{2}; Recombine; };
v2[] = Extrude {0, 0, 1} { Surface{2}; Layers{2}; Recombine; };

Physical Volume(1) = v1[1];
Physical Volume(2) = v2[1];
