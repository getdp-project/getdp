// Two materials side by side, for helmholtz_oras.pro: the wave number is twice
// as large on the right

DefineConstant[ lc = 0.02 ];

SetFactory("OpenCASCADE");
Rectangle(1) = {0, 0, 0, 0.5, 1};
Rectangle(2) = {0.5, 0, 0, 0.5, 1};
Coherence;
Mesh.MeshSizeMax = lc;

l() = Abs(Boundary{ Surface{1}; });
r() = Abs(Boundary{ Surface{2}; });
lo() = l();
lo() -= r();
r() -= l();

Physical Surface("Left", 1) = {1};
Physical Surface("Right", 2) = {2};
Physical Curve("BoundaryLeft", 3) = lo();
Physical Curve("BoundaryRight", 4) = r();
