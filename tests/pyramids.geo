// The mesh of pyramids.pro: a unit cube, the lower half in hexahedra, the upper
// half in tetrahedra, with pyramids between the two (in the upper half)

SetFactory("OpenCASCADE");

DefineConstant[ n = 4 ]; // divisions of the side

Rectangle(1) = {0, 0, 0, 1, 1};
Transfinite Curve{:} = n + 1;
Transfinite Surface{1};
Recombine Surface{1};

lower[] = Extrude {0, 0, 0.5} { Surface{1}; Layers{n / 2}; Recombine; };
upper[] = Extrude {0, 0, 0.5} { Surface{lower[0]}; };

Mesh.MeshSizeMin = 1 / n;
Mesh.MeshSizeMax = 1 / n;

Physical Volume(1) = lower[1]; // hexahedra
Physical Volume(2) = upper[1]; // tetrahedra and pyramids
