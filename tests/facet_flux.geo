// The mesh of facet_flux.pro: the unit cube, its lower half (z < 0.5) in 4
// hexahedra (region 1), its upper half in tetrahedra (region 2), with pyramids
// between the two (in the upper half); and the box [2, 3] x [0, 1] x [0, 0.5]
// in 8 prisms (region 3), extruded along y, whose facets on z = 0 are
// quadrangles. Regions 4 and 5: the 4 quadrangles on z = 0 of the hexahedra
// and of the prisms.

SetFactory("OpenCASCADE");

e = 1e-6;

Rectangle(1) = {0, 0, 0, 1, 1};
Transfinite Curve{:} = 3;
Transfinite Surface{1};
Recombine Surface{1};

lower[] = Extrude {0, 0, 0.5} { Surface{1}; Layers{1}; Recombine; };
upper[] = Extrude {0, 0, 0.5} { Surface{lower[0]}; };

// a rectangle in the plane y = 0, in triangles, extruded along y
Rectangle(100) = {2, 0, 0, 1, 0.5};
Rotate {{1, 0, 0}, {2, 0, 0}, Pi/2} { Surface{100}; }
Transfinite Curve{Curve In BoundingBox{2-e, -e, -e, 3+e, e, e}} = 3;
Transfinite Curve{Curve In BoundingBox{2-e, -e, 0.5-e, 3+e, e, 0.5+e}} = 3;
Transfinite Curve{Curve In BoundingBox{2-e, -e, -e, 2+e, e, 0.5+e}} = 2;
Transfinite Curve{Curve In BoundingBox{3-e, -e, -e, 3+e, e, 0.5+e}} = 2;
Transfinite Surface{100};
prisms[] = Extrude {0, 1, 0} { Surface{100}; Layers{2}; Recombine; };

Mesh.MeshSizeMin = 0.5;
Mesh.MeshSizeMax = 0.5;

Physical Volume(1) = lower[1];
Physical Volume(2) = upper[1];
Physical Volume(3) = prisms[1];
Physical Surface(4) = {1};
Physical Surface(5) = Surface In BoundingBox{2-e, -e, -e, 3+e, 1+e, e};
