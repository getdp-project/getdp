// The mesh of link_floquet.pro: the unit square (region 1), periodic along x
// (left side: region 10, right side: region 11) and along y (bottom: region
// 20, top: region 21)

Point(1) = {0, 0, 0, 0.2}; Point(2) = {1, 0, 0, 0.2};
Point(3) = {1, 1, 0, 0.2}; Point(4) = {0, 1, 0, 0.2};
Line(1) = {1, 2}; Line(2) = {2, 3}; Line(3) = {4, 3}; Line(4) = {1, 4};
Curve Loop(1) = {1, 2, -3, -4};
Plane Surface(1) = {1};
Periodic Curve{2} = {4};
Periodic Curve{3} = {1};

Physical Surface(1) = {1};
Physical Curve(10) = {4};
Physical Curve(11) = {2};
Physical Curve(20) = {1};
Physical Curve(21) = {3};
