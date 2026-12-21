// The meshes of pre_empty_group.pro: the unit square in triangles of size lc
DefineConstant[ lc = 0.5 ];
SetFactory("OpenCASCADE");
Rectangle(1) = {0, 0, 0, 1, 1};
Mesh.MeshSizeMin = lc;
Mesh.MeshSizeMax = lc;
Physical Surface(1) = {1};
