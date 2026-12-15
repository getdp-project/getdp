// Two curves on the x axis with their own meshes, for trace_moved_mesh.pro:
// Moving, of length 4 (8 elements), moved by GetDP, and Fixed, of length 1
// (3 elements)
Point(1) = {0, 0, 0};
Point(2) = {4, 0, 0};
Line(1) = {1, 2};
Transfinite Curve{1} = 9;

Point(3) = {0, 0, 0};
Point(4) = {1, 0, 0};
Line(2) = {3, 4};
Transfinite Curve{2} = 4;

Physical Curve("Moving", 1) = {1};
Physical Curve("Fixed", 2) = {2};
Physical Point("Moving left", 3) = {1};
Physical Point("Moving right", 4) = {2};
