// The unit cube, with 6 N^3 tetrahedra (see ams_boundary.pro)

DefineConstant[ N = 6 ];

Point(1) = {0, 0, 0};
Point(2) = {1, 0, 0};
Line(1) = {1, 2};
Transfinite Curve{1} = N + 1;
s[] = Extrude {0, 1, 0} { Curve{1}; Layers{N}; };
v[] = Extrude {0, 0, 1} { Surface{s[1]}; Layers{N}; };

Physical Volume("Domain", 1) = {v[1]};
Physical Surface("Planes", 2) = {s[1], v[0]};
Physical Surface("Sides", 3) = {v[2], v[3], v[4], v[5]};
