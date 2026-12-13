// Gmsh script for the unit cube, meshed with tetrahedra or with a structured
// mesh of hexahedra.

SetFactory("OpenCASCADE");

Include "gauge_common.pro";

// A coarse mesh: the accuracy comes from the order of the basis functions.
DefineConstant[
  res = {0.25, Min 0.05, Max 1, Step 0.05,
    Name "Parameters/Mesh size"}
];

Box(1) = {0, 0, 0, 1, 1, 1};

MeshSize{:} = res;

If(shape == 1)
  // Structured mesh of hexahedra:
  Transfinite Curve{:} = Ceil[1 / res] + 1;
  Transfinite Surface{:};
  Recombine Surface{:};
  Transfinite Volume{:};
EndIf

Physical Volume("Box", 1) = {1};
Physical Surface("Boundary", 2) = CombinedBoundary{ Volume{1}; };
