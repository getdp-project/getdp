// Gmsh script describing the cavity, the box "[0, a] x [0, b] x [0, c]", with a
// structured mesh: the box is divided into cubes of side "h = a / nb_div",
// each cut into 6 tetrahedra in the same way. Unlike the unstructured meshes
// of the other tutorials, all the elements have the same size and shape, so
// that "h" is exactly the size of the elements, and the convergence rates can
// be measured as functions of "h" (see the driver).

Include "modes_PEC_cavity_3D_common.pro";

SetFactory("OpenCASCADE");

Box(1) = {0, 0, 0, a, b, c};

// Transfinite meshes (see Gmsh tutorial 6): each curve of the box (12 edges,
// along x, y or z) is divided into segments of length "h", which is exact if
// "b" and "c" are multiples of "h" (with the default dimensions, if "nb_div" is
// a multiple of 4); the faces and the volume are then meshed as
// structured grids, the cubes being cut into tetrahedra:
For i In {1 : 12}
  bb() = BoundingBox Curve{i};
  length = Sqrt[(bb(3) - bb(0))^2 + (bb(4) - bb(1))^2 + (bb(5) - bb(2))^2];
  Transfinite Curve{i} = Round[length / h] + 1;
EndFor
Transfinite Surface{:};
Transfinite Volume{1};

Physical Volume("Cavity", 1) = {1};
Physical Surface("Walls", 2) = {1 : 6};

// Straight (first order) elements: the box is polyhedral, and straight
// elements represent it exactly. Set here so that a default order saved in the
// options of Gmsh does not apply. Curved elements, for a rounded cavity, are
// easily adapted from photonics tutorial P13 (parameter "geom_order"; the
// integration takes the curved tetrahedra into account automatically).
Mesh.ElementOrder = 1;

// see geometry color conventions in P01
Recursive Color DarkTurquoise { Physical Volume{1}; }
