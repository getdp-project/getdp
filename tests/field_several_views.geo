// The unit segment (4 elements) of field_several_views.pro
Point(1) = {0, 0, 0};
Point(2) = {1, 0, 0};
Line(1) = {1, 2};
Transfinite Curve{1} = 5;

Physical Curve("Domain", 1) = {1};
Physical Point("Left", 2) = {1};
Physical Point("Right", 3) = {2};
