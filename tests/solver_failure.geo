// The mesh of solver_failure.pro: the unit segment in two parts (regions 2 and
// 3), with its left end (region 1)
Point(1) = {0, 0, 0};
Point(2) = {0.5, 0, 0};
Point(3) = {1, 0, 0};
Line(1) = {1, 2};
Line(2) = {2, 3};
Transfinite Curve{1, 2} = 3;
Physical Point(1) = {1};
Physical Curve(2) = {1};
Physical Curve(3) = {2};
