// The curved mesh of auto_degree.pro (resolution Curved): a disk, to be meshed
// with triangles of order 2 (gmsh auto_degree.geo -2 -order 2)

SetFactory("OpenCASCADE");
Disk(1) = {0, 0, 0, 1};
Mesh.MeshSizeMin = 0.5;
Mesh.MeshSizeMax = 0.5;
Physical Surface(1) = {1};
