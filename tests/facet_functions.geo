// The mesh of facet_functions.pro: the cube [0, 1]^3 in one hexahedron (region
// 1, z < 0.5) and a pyramid with tetrahedra (region 2), and the box [2, 3] x
// [0, 1] x [0, 0.5] in two prisms (region 3), extruded along z. The regions 4
// to 7 have one facet each: the base of the pyramid (4), the bottom of the
// hexahedron (5), the quadrangle y = 0 of a prism (6) and its triangle z = 0
// (7); the region 8 is an edge of the hexahedron

SetFactory("OpenCASCADE");

e = 1e-6;

Rectangle(1) = {0, 0, 0, 1, 1};
Transfinite Curve{:} = 2;
Transfinite Surface{1};
Recombine Surface{1};
lower[] = Extrude {0, 0, 0.5} { Surface{1}; Layers{1}; Recombine; };
upper[] = Extrude {0, 0, 0.5} { Surface{lower[0]}; };

// two triangles in the plane z = 0, extruded along z
p = 100;
Point(p) = {2, 0, 0};
Point(p + 1) = {3, 0, 0};
Point(p + 2) = {3, 1, 0};
Point(p + 3) = {2, 1, 0};
Line(p) = {p, p + 1};
Line(p + 1) = {p + 1, p + 2};
Line(p + 2) = {p + 2, p + 3};
Line(p + 3) = {p + 3, p};
Line(p + 4) = {p, p + 2};
Curve Loop(p) = {p, p + 1, -(p + 4)};
Plane Surface(p) = {p};
Curve Loop(p + 1) = {p + 4, p + 2, p + 3};
Plane Surface(p + 1) = {p + 1};
Transfinite Curve{p : p + 4} = 2;
prisms[] = Extrude {0, 0, 0.5} { Surface{p, p + 1}; Layers{1}; Recombine; };

Mesh.MeshSizeMin = 1;
Mesh.MeshSizeMax = 1;

Physical Volume(1) = lower[1];
Physical Volume(2) = upper[1];
Physical Volume(3) = Volume In BoundingBox{2 - e, -e, -e, 3 + e, 1 + e, 0.5 + e};
Physical Surface(4) = lower[0];
Physical Surface(5) = 1;
Physical Surface(6) = Surface In BoundingBox{2 - e, -e, -e, 3 + e, e, 0.5 + e};
Physical Surface(7) = p;
Physical Curve(8) = Curve In BoundingBox{-e, -e, -e, 1 + e, e, e};
