// three lines along x, the second one in the opposite direction
Point(1) = {0, 0, 0};
Point(2) = {1, 0, 0};
Point(3) = {3, 0, 0};
Point(4) = {6, 0, 0};
Line(1) = {1, 2};
Line(2) = {3, 2};
Line(3) = {3, 4};
Transfinite Curve{1, 2, 3} = 2;
Physical Curve(1) = {1, 2, 3};
