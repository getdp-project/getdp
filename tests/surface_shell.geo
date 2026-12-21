// Lines in a shell {1, 2} (see surface_shell.pro): a circle of radius 1.5
// and a radial segment (1.2 < y < 1.8) in SurSphShell, a segment along the
// axis (1.2 < x < 1.8, y = 0) and one across it (x = 1.5) in SurRectShell
r = 1.5;
Point(1) = {0, 0, 0}; Point(2) = {r, 0, 0}; Point(3) = {0, r, 0};
Point(4) = {-r, 0, 0}; Point(5) = {0, -r, 0};
Circle(1) = {2, 1, 3}; Circle(2) = {3, 1, 4}; Circle(3) = {4, 1, 5};
Circle(4) = {5, 1, 2};
Point(6) = {0, 1.2, 0}; Point(7) = {0, 1.8, 0}; Line(5) = {6, 7};
Point(8) = {1.2, 0, 0}; Point(9) = {1.8, 0, 0}; Line(6) = {8, 9};
Point(10) = {1.5, -1, 0}; Point(11) = {1.5, 1, 0}; Line(7) = {10, 11};
Transfinite Curve{1:4} = 101;
Transfinite Curve{5:7} = 61;
Physical Curve("Circle", 1) = {1:4};
Physical Curve("Radial", 2) = {5};
Physical Curve("Along", 3) = {6};
Physical Curve("Across", 4) = {7};
