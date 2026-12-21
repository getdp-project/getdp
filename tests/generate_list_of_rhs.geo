// A line in two halves (see generate_list_of_rhs.pro)
Point(1) = {0, 0, 0}; Point(2) = {0.5, 0, 0}; Point(3) = {1, 0, 0};
Line(1) = {1, 2}; Line(2) = {2, 3};
Transfinite Curve{1, 2} = 5;
Physical Curve(1) = {1};
Physical Curve(2) = {2};
