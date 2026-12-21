// The mesh of gauss_singular.pro: the reference triangle, as a single element
// whose first node is the origin

Point(1) = {0, 0, 0}; Point(2) = {1, 0, 0}; Point(3) = {0, 1, 0};
Line(1) = {1, 2}; Line(2) = {2, 3}; Line(3) = {3, 1};
Transfinite Curve{1:3} = 2;
Curve Loop(1) = {1:3};
Plane Surface(1) = {1};
Physical Surface(1) = {1};
