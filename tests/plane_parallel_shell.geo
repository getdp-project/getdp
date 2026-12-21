// The strip 1 < x < 1.5, 0 < y < 1 (see plane_parallel_shell.pro)
Point(1) = {1, 0, 0, 0.05}; Point(2) = {1.5, 0, 0, 0.05};
Point(3) = {1.5, 1, 0, 0.05}; Point(4) = {1, 1, 0, 0.05};
Line(1) = {1, 2}; Line(2) = {2, 3}; Line(3) = {3, 4}; Line(4) = {4, 1};
Curve Loop(1) = {1, 2, 3, 4}; Plane Surface(1) = {1};
Physical Surface("Strip", 1) = {1};
