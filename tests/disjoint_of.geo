// The mesh of disjoint_of.pro: the unit square (region 1), with its left side
// (region 10)

SetFactory("OpenCASCADE");
Rectangle(1) = {0, 0, 0, 1, 1};
Transfinite Curve{1:4} = 5; Transfinite Surface{1}; Recombine Surface{1};
Physical Surface(1) = {1};
Physical Curve(10) = {4};
