// A unit square in two halves (regions 1 and 2), its boundary (region 10),
// the line between the halves (region 11) and a corner (region 20), for
// print_append.pro
lc = 0.25;
Point(1) = {0,0,0,lc}; Point(2) = {0.5,0,0,lc}; Point(3) = {1,0,0,lc};
Point(4) = {1,1,0,lc}; Point(5) = {0.5,1,0,lc}; Point(6) = {0,1,0,lc};
Line(1) = {1,2}; Line(2) = {2,3}; Line(3) = {3,4}; Line(4) = {4,5};
Line(5) = {5,6}; Line(6) = {6,1}; Line(7) = {2,5};
Curve Loop(1) = {1,7,5,6}; Plane Surface(1) = {1};
Curve Loop(2) = {2,3,4,-7}; Plane Surface(2) = {2};
Physical Surface(1) = {1}; Physical Surface(2) = {2};
Physical Line(10) = {1,2,3,4,5,6};
Physical Line(11) = {7};
Physical Point(20) = {4};
