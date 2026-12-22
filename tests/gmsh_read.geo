// The unit square of gmsh_read.pro
SetFactory("OpenCASCADE");
Rectangle(1) = {0, 0, 0, 1, 1};
Mesh.MeshSizeMax = 0.1;
Physical Surface("Domain", 1) = {1};
