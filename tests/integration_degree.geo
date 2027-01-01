// The mesh of integration_degree.pro: a unit cube of tetrahedra (0 < x < 1)
// and a unit cube of hexahedra (2 < x < 3), with their faces z = 1

lc = 0.5;
Point(1) = {0, 0, 0, lc};
l1[] = Extrude {1, 0, 0} { Point{1}; };
s1[] = Extrude {0, 1, 0} { Curve{l1[1]}; };
v1[] = Extrude {0, 0, 1} { Surface{s1[1]}; };

Point(100) = {2, 0, 0, lc};
l2[] = Extrude {1, 0, 0} { Point{100}; Layers{2}; };
s2[] = Extrude {0, 1, 0} { Curve{l2[1]}; Layers{2}; Recombine; };
v2[] = Extrude {0, 0, 1} { Surface{s2[1]}; Layers{2}; Recombine; };

Physical Volume(1) = {v1[1]};
Physical Volume(2) = {v2[1]};
Physical Surface(3) = {v1[0]};
Physical Surface(4) = {v2[0]};
