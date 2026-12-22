// Distorted hexahedra for coefficient_inverse_jacobian.pro: a trapezoid of
// quadrangles, extruded with a twist, so that the Jacobian of the elements is
// not constant

N = 4;
Point(1) = {0, 0, 0};
Point(2) = {1, 0, 0};
Point(3) = {0.8, 0.7, 0};
Point(4) = {0.1, 1, 0};
Line(1) = {1, 2};
Line(2) = {2, 3};
Line(3) = {3, 4};
Line(4) = {4, 1};
Curve Loop(1) = {1, 2, 3, 4};
Plane Surface(1) = {1};
Transfinite Curve{1:4} = N;
Transfinite Surface{1};
Recombine Surface{1};
e[] = Extrude { {0, 0, 1}, {0, 0, 1}, {0.5, 0.5, 0}, Pi / 4 } {
  Surface{1}; Layers{3}; Recombine;
};

Physical Volume("Omega", 1) = {e[1]};
