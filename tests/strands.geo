// Four small strands (disks) in the middle of a large box of air, for the
// tests of strands.pro, with the cut of each strand that Gmsh computes
// (Cohomology): the cut of the complement of a strand, which goes around that
// strand only.

SetFactory("OpenCASCADE");
N = 4;
lc = 0.15;

Rectangle(100) = {-2, -2, 0, 4, 4};
For i In {1:N}
  Disk(i) = {0.3 * Cos(i * Pi / 2 + Pi / 4), 0.3 * Sin(i * Pi / 2 + Pi / 4),
             0, 0.1};
EndFor
BooleanFragments{ Surface{100}; Delete; }{ Surface{1:N}; Delete; }
// (the strands keep their tags, the air is the other surface)
air() = Surface{:};
air() -= {1:N};

For i In {1:N}
  Physical Surface(i) = {i}; // strand i
  Physical Curve(10 + i) = Boundary{ Surface{i}; };
EndFor
Physical Surface(10) = air(); // air
Physical Curve(20) = CombinedBoundary{ Surface{:}; }; // boundary of the box
Mesh.MeshSizeMax = lc;

// the cuts, of the air and the other strands (physical groups 21 to 24: Gmsh
// numbers them in the order of their names, the cut of strand i being 25 - i)
For i In {1:N}
  others() = {1:N};
  others() -= {i};
  Cohomology(1) {{10, others()}, {}};
EndFor
