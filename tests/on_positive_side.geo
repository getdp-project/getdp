// The mesh of on_positive_side.pro (and of print_stored.pro): a square (region
// 1) in a larger one (region 2), whose boundary (region 10) has N1 elements on
// two sides and N2 on the two others

DefineConstant[ N1 = 20, N2 = 2 ];

Point(1) = {0, 0, 0}; Point(2) = {1, 0, 0};
Point(3) = {1, 1, 0}; Point(4) = {0, 1, 0};
Line(1) = {1, 2}; Line(2) = {2, 3}; Line(3) = {3, 4}; Line(4) = {4, 1};
Point(11) = {-1, -1, 0}; Point(12) = {2, -1, 0};
Point(13) = {2, 2, 0}; Point(14) = {-1, 2, 0};
Line(11) = {11, 12}; Line(12) = {12, 13};
Line(13) = {13, 14}; Line(14) = {14, 11};
Curve Loop(1) = {1:4};
Curve Loop(2) = {11:14};
Plane Surface(1) = {1};
Plane Surface(2) = {2, 1};
Transfinite Curve{1, 3} = N1 + 1;
Transfinite Curve{2, 4} = N2 + 1;
Transfinite Curve{11:14} = 7;

Physical Surface(1) = {1};
Physical Surface(2) = {2};
Physical Curve(10) = {1:4};
