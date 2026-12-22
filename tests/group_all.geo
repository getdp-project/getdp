// The mesh of group_all.pro and element_vol.pro: the trapezoid (0,0), (2,0),
// (1,1), (0,1) (region 1) in 2 x 2 quadrangles, none of which is a
// parallelogram, with its left side (region 10) and its corner (2,0)
// (region 20)

Point(1) = {0, 0, 0}; Point(2) = {2, 0, 0};
Point(3) = {1, 1, 0}; Point(4) = {0, 1, 0};
Line(1) = {1, 2}; Line(2) = {2, 3}; Line(3) = {3, 4}; Line(4) = {4, 1};
Curve Loop(1) = {1, 2, 3, 4}; Plane Surface(1) = {1};
Transfinite Curve{1:4} = 3; Transfinite Surface{1}; Recombine Surface{1};
Physical Surface(1) = {1};
Physical Curve(10) = {4};
Physical Point(20) = {2};
