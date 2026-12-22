// The meshes and the files of small_features.pro
h = 0.4; // the height of the third corner of the warped quadrangle

// a unit cube of 2 x 2 x 2 hexahedra
Point(1) = {0, 0, 0};
Point(2) = {1, 0, 0};
Point(3) = {1, 1, 0};
Point(4) = {0, 1, 0};
Line(1) = {1, 2}; Line(2) = {2, 3}; Line(3) = {3, 4}; Line(4) = {4, 1};
Curve Loop(1) = {1, 2, 3, 4};
Plane Surface(1) = {1};
Transfinite Curve{1:4} = 3;
Transfinite Surface{1};
Recombine Surface{1};
e() = Extrude {0, 0, 1} { Surface{1}; Layers{2}; Recombine; };
Physical Volume("Cube", 1) = {e(1)};
Physical Surface("Side", 2) = {e(3)}; // x = 1
Physical Curve("Edge", 6) = {1};

// a unit square of two triangles at z = 3 and a line of two elements at z = 4
Point(101) = {0, 0, 3};
Point(102) = {1, 0, 3};
Point(103) = {1, 1, 3};
Point(104) = {0, 1, 3};
Line(101) = {101, 102}; Line(102) = {102, 103};
Line(103) = {103, 104}; Line(104) = {104, 101};
Curve Loop(101) = {101, 102, 103, 104};
Plane Surface(101) = {101};
Transfinite Curve{101:104} = 2;
Transfinite Surface{101};
Physical Surface("Triangles", 3) = {101};
Point(201) = {0, 0, 4};
Point(202) = {1, 0, 4};
Line(201) = {201, 202};
Transfinite Curve{201} = 3;
Physical Curve("Line", 4) = {201};

// a warped quadrangle: z = 5 + h x y
Point(301) = {0, 0, 5};
Point(302) = {1, 0, 5};
Point(303) = {1, 1, 5 + h};
Point(304) = {0, 1, 5};
Line(301) = {301, 302}; Line(302) = {302, 303};
Line(303) = {303, 304}; Line(304) = {304, 301};
Curve Loop(301) = {301, 302, 303, 304};
Surface(301) = {301};
Transfinite Curve{301:304} = 2;
Transfinite Surface{301};
Recombine Surface{301};
Physical Surface("Warped", 5) = {301};

// a value, and a table of values at the nodes 1 and 2 (the points 1 and 2)
Printf("3.25") > "small_features_value.txt";
Printf("1 10") > "small_features_table_7.txt";
Printf("2 20") >> "small_features_table_7.txt";
