// Two materials side by side, for helmholtz_oras.pro: the wave number is twice
// as large on the right

DefineConstant[ lc = 0.02, Sheet = 0 ];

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

// a sheet between the materials, on an interface of the 6 partitions, slices of
// the same width (hence the mesh and its partitions are made here)
If(Sheet)
  between() = Abs(Boundary{ Surface{1}; });
  between() -= lo();
  Physical Curve("Sheet", 5) = between();
  Mesh 2;
  Plugin(SimplePartition).NumSlicesX = 6;
  Plugin(SimplePartition).NumSlicesY = 1;
  Plugin(SimplePartition).NumSlicesZ = 1;
  Plugin(SimplePartition).Run;
EndIf
