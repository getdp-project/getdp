// A straight wire of length 4000 at height 20 above the ground y = 0, and two
// points on the ground (see thin_wire.pro)
h = 20; L = 4000; N = 400;
Point(1) = {0, h, -L/2};
Point(2) = {0, h, L/2};
Line(1) = {1, 2};
Transfinite Curve{1} = N + 1;
Point(3) = {0, 0, 0};
Point(4) = {10, 0, 0};
Physical Curve("Wire", 1) = {1};
Physical Point("Ground points", 2) = {3, 4};
