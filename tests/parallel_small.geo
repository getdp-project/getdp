// Unit square with a small square in a corner, for the test of parallel_small.pro

SetFactory("OpenCASCADE");
Rectangle(1) = {0, 0, 0, 1, 1};
Rectangle(2) = {0, 0, 0, 0.1, 0.1};
BooleanFragments{ Surface{1}; Delete; }{ Surface{2}; Delete; }
Mesh.MeshSizeMax = 0.03;

Physical Surface("Small", 1) = {2};
Physical Surface("Rest", 2) = {3};
