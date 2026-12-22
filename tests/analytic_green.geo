// Geometry of analytic_green.pro: a source line in the plane z = 0 and a line
// that starts at one of its nodes; a triangle and a quadrangle (one element
// each), a line of evaluation points above them, and a line between the middles
// of two edges of the triangle
Point(1) = {0, 0, 0};
Point(2) = {2, 0, 0};
Point(3) = {2, 1, 0};
Line(1) = {1, 2};
Line(2) = {2, 3};

Point(11) = {0, 2, 0};
Point(12) = {1, 2, 0};
Point(13) = {0.3, 2.8, 0};
Line(11) = {11, 12};
Line(12) = {12, 13};
Line(13) = {13, 11};
Curve Loop(1) = {11, 12, 13};
Plane Surface(1) = {1};

Point(21) = {2, 2, 0};
Point(22) = {3, 2, 0};
Point(23) = {3.2, 3, 0};
Point(24) = {2.2, 3, 0};
Line(21) = {21, 22};
Line(22) = {22, 23};
Line(23) = {23, 24};
Line(24) = {24, 21};
Curve Loop(2) = {21, 22, 23, 24};
Plane Surface(2) = {2};

Point(31) = {0.4, 2.3, 0.5};
Point(32) = {2.6, 2.5, 0.3};
Line(31) = {31, 32};

Point(41) = {0.5, 2, 0};
Point(42) = {0.65, 2.4, 0};
Line(41) = {41, 42};

Transfinite Curve{:} = 2;
Transfinite Surface{1, 2};
Recombine Surface{2};

Physical Curve(1) = {1};
Physical Curve(2) = {2};
Physical Surface(3) = {1};
Physical Surface(4) = {2};
Physical Curve(5) = {31};
Physical Curve(6) = {41};
