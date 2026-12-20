// The mesh of global_term_regions.pro: the unit square (region 1) with two
// electrodes, its bottom side (region 10) and its top side (region 11); its
// right side (region 12) is not an electrode

Point(1) = {0, 0, 0, 0.25}; Point(2) = {1, 0, 0, 0.25};
Point(3) = {1, 1, 0, 0.25}; Point(4) = {0, 1, 0, 0.25};
Line(1) = {1, 2}; Line(2) = {2, 3}; Line(3) = {3, 4}; Line(4) = {4, 1};
Curve Loop(1) = {1:4};
Plane Surface(1) = {1};

Physical Surface(1) = {1};
Physical Curve(10) = {1};
Physical Curve(11) = {3};
Physical Curve(12) = {2};
