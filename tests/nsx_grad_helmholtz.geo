// Sources for nsx_grad_helmholtz.pro: the triangle (0,0,0), (1,0,0), (0,1,0)
// (normal +z) and the line (0,0)-(1,0) (normal -y), and observation points
Point(1) = {0, 0, 0}; Point(2) = {1, 0, 0}; Point(3) = {0, 1, 0};
Line(1) = {1, 2}; Line(2) = {2, 3}; Line(3) = {3, 1};
Curve Loop(1) = {1, 2, 3}; Plane Surface(1) = {1};
Transfinite Curve{1:3} = 2; Transfinite Surface{1};
Point(4) = {0.3, 0.2, 0.4}; Point(5) = {1.5, 1, 0.8};
Point(6) = {0.4, 0.5, 0}; Point(7) = {2, 1, 0};
Physical Surface("Triangle", 1) = {1};
Physical Curve("Line", 2) = {1};
Physical Point("P1", 11) = {4}; Physical Point("P2", 12) = {5};
Physical Point("P3", 21) = {6}; Physical Point("P4", 22) = {7};
