// The mesh of bf_volume_order2.pro (gmsh -3 -order 2): a line, a triangulated
// rectangle, a rectangle of quadrangles, a box of tetrahedra and one of
// hexahedra, with straight edges

SetFactory("OpenCASCADE");
Mesh.MeshSizeMax = 0.5;

Point(100) = {0, -1, 0}; Point(101) = {3, -1, 0};
Line(100) = {100, 101};
Rectangle(1) = {0, 0, 0, 2, 1};
Rectangle(2) = {3, 0, 0, 1.5, 1};
Box(1) = {0, 0, 2, 1, 1, 2};
Rectangle(20) = {3, 0, 2, 1, 1.5};

Transfinite Surface{2, 20}; Recombine Surface{2, 20};
hex[] = Extrude{0, 0, 1} { Surface{20}; Layers{2}; Recombine; };

Physical Curve(1) = {100};
Physical Surface(2) = {1};
Physical Surface(3) = {2};
Physical Volume(4) = {1};
Physical Volume(5) = {hex[1]};
