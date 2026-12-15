// The mesh of self_link.pro: the upper half of the disk of unit radius (region
// 1), with the same mesh on the two halves of the cut y = 0 (regions 3 for
// x > 0 and 4 for x < 0), whose common end is the center (region 5); region 2:
// the arc

DefineConstant[ Size = 0.1 ];

Point(1) = {0, 0, 0, Size};
Point(2) = {1, 0, 0, Size};
Point(3) = {0, 1, 0, Size};
Point(4) = {-1, 0, 0, Size};
Line(1) = {1, 2};
Circle(2) = {2, 1, 3};
Circle(3) = {3, 1, 4};
Line(4) = {1, 4};
Curve Loop(1) = {1, 2, 3, -4};
Plane Surface(1) = {1};
Periodic Curve{4} = {1} Rotate{{0, 0, 1}, {0, 0, 0}, Pi};

Physical Surface(1) = {1};
Physical Curve(2) = {2, 3};
Physical Curve(3) = {1};
Physical Curve(4) = {4};
Physical Point(5) = {1};
