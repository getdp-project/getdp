// Two materials side by side, for helmholtz_ddm.pro: the wave number is twice
// as large on the right

DefineConstant[ lc = 0.02, Sheet = 0, PeriodicY = 0, Boxes = 0, BoxesY = 0 ];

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

// PeriodicY = 1 links the top of the domain to its bottom (see the Link
// constraint in helmholtz_ddm.pro), which are then not in its boundary
If(PeriodicY)
  e = 1e-6;
  bl() = Curve In BoundingBox{-e, -e, -e, 0.5 + e, e, e};
  br() = Curve In BoundingBox{0.5 - e, -e, -e, 1 + e, e, e};
  tl() = Curve In BoundingBox{-e, 1 - e, -e, 0.5 + e, 1 + e, e};
  tr() = Curve In BoundingBox{0.5 - e, 1 - e, -e, 1 + e, 1 + e, e};
  Periodic Curve {tl(0)} = {bl(0)} Translate {0, 1, 0};
  Periodic Curve {tr(0)} = {br(0)} Translate {0, 1, 0};
  lo() -= {bl(0), tl(0)};
  r() -= {br(0), tr(0)};
  Physical Curve("Bottom", 6) = {bl(0), br(0)};
  Physical Curve("Top", 7) = {tl(0), tr(0)};
EndIf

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

// Boxes > 0 partitions a structured mesh in Boxes slices along x times BoxesY
// slices along y (Boxes if not given), whose sides are lines of the mesh (the
// numbers of slices must divide those of its cells, 0.5 / lc and 1 / lc): the
// boundaries of the subdomains are then made of straight parts along which x or
// y is constant, also with an overlap (-overlap on the command line), with
// corners between them (Corners = 1 in helmholtz_ddm.pro)
If(Boxes)
  c() = Curve{:};
  For j In {0:#c() - 1}
    bb() = BoundingBox Curve{c(j)};
    Transfinite Curve{c(j)} =
      Round(Hypot(bb(3) - bb(0), bb(4) - bb(1)) / lc) + 1;
  EndFor
  Transfinite Surface{1, 2};
  Mesh 2;
  Plugin(SimplePartition).NumSlicesX = Boxes;
  Plugin(SimplePartition).NumSlicesY = BoxesY ? BoxesY : Boxes;
  Plugin(SimplePartition).NumSlicesZ = 1;
  Plugin(SimplePartition).Run;
EndIf
