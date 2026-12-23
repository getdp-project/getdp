// Two materials side by side in a cube, with the regions of helmholtz_oras.geo,
// for helmholtz_oras.pro in 3D

DefineConstant[ lc = 0.05 ];

SetFactory("OpenCASCADE");
Box(1) = {0, 0, 0, 0.5, 1, 1};
Box(2) = {0.5, 0, 0, 0.5, 1, 1};
Coherence;
Mesh.MeshSizeMax = lc;

l() = Abs(Boundary{ Volume{1}; });
r() = Abs(Boundary{ Volume{2}; });
lo() = l();
lo() -= r();
r() -= l();

Physical Volume("Left", 1) = {1};
Physical Volume("Right", 2) = {2};
Physical Surface("BoundaryLeft", 3) = lo();
Physical Surface("BoundaryRight", 4) = r();
