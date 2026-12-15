// The mesh of init_solution_again.pro: a bar of length 1, in 10 elements
Point(1) = {0, 0, 0};
Point(2) = {1, 0, 0};
Line(1) = {1, 2};
Transfinite Curve{1} = 11;
Physical Point(1) = {1, 2}; // the ends
Physical Curve(2) = {1}; // the bar
