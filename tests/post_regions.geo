// A unit square conductor (region 1), with two electrodes of length 1 on its
// left (region 2) and bottom (region 4) sides, and its right side grounded
// (region 3), for post_regions.pro
Point(1) = {0, 0, 0, 0.1}; Point(2) = {1, 0, 0, 0.1};
Point(3) = {1, 1, 0, 0.1}; Point(4) = {0, 1, 0, 0.1};
Line(1) = {1, 2}; Line(2) = {2, 3}; Line(3) = {3, 4}; Line(4) = {4, 1};
Curve Loop(1) = {1, 2, 3, 4}; Plane Surface(1) = {1};
Physical Surface(1) = {1};
Physical Curve(2) = {4};
Physical Curve(4) = {1};
Physical Curve(3) = {2};
