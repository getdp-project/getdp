// A unit square: a small corner (region 2) and the rest (region 1), with its
// right side (region 10), for separate_dt.pro
lc = 0.1;
Point(1) = {0,0,0,lc}; Point(2) = {1,0,0,lc}; Point(3) = {1,1,0,lc}; Point(4) = {0,1,0,lc};
Point(5) = {0.1,0,0,lc}; Point(6) = {0.1,0.1,0,lc}; Point(7) = {0,0.1,0,lc};
Line(1) = {1,5}; Line(2) = {5,2}; Line(3) = {2,3}; Line(4) = {3,4}; Line(5) = {4,7}; Line(6) = {7,1};
Line(7) = {5,6}; Line(8) = {6,7};
Curve Loop(1) = {1,7,8,6}; Plane Surface(1) = {1};
Curve Loop(2) = {2,3,4,5,-8,-7}; Plane Surface(2) = {2};
Physical Surface(1) = {2}; Physical Surface(2) = {1};
Physical Curve(10) = {3};
