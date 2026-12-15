// Gmsh script describing the primitive cell of the diamond lattice of spheres
// (see e.g. https://mpb.readthedocs.io, "Diamond Lattice of Spheres"). See
// "modes_photonic_crystal_cubic_3D.geo" for the Bravais lattice, the unit cell
// and the lattice coordinates "u": only what changes from the simple cubic
// lattice is explained here.
//
// Bravais lattice: face-centered cubic (fcc). Its points are those of the
// simple cubic lattice of lattice constant "a_lat", plus the centers of the
// faces of its cubes. The cube of edge "a_lat" (the conventional cell, which
// shows the cubic symmetry) then contains four points of the lattice, and is no
// longer a unit cell: the lattice vectors join a corner of the cube to the
// centers of its three adjacent faces,
//
//   a1 = a_lat (0, 1/2, 1/2),  a2 = a_lat (1/2, 0, 1/2),
//   a3 = a_lat (1/2, 1/2, 0),
//
// which are neither orthogonal nor of length "a_lat". The unit cell (the
// primitive cell) is the parallelepiped they span, a rhombohedron of volume
// "a_lat^3 / 4", centered at the origin as the cube of the simple cubic
// lattice. It is no longer a box: it is made from the unit cube of the lattice
// coordinates "u" (see "Affine" below), and its faces are found by their
// lattice coordinates, which are no longer simply "x / a_lat".
//
// Basis: two spheres per primitive cell, centered at "+(a_lat / 8) (1, 1, 1)"
// and "-(a_lat / 8) (1, 1, 1)": each sphere is surrounded by four spheres of
// the other kind at the vertices of a regular tetrahedron, as the atoms of
// diamond. With the default radius "a_lat / 4", the spheres overlap their
// neighbors (their distance is "sqrt(3) a_lat / 4 < 2 r_sph"), and, unlike the
// sphere of the simple cubic lattice, they cross the faces of the cell: the
// dielectric region in the cell is the union of the spheres and of their
// periodic images, cut by the cell.

Include "modes_photonic_crystal_diamond_3D_common.pro";

SetFactory("OpenCASCADE");

// Mesh sizes, as in "modes_photonic_crystal_cubic_3D.geo" (the default spheres
// are large enough to be meshed without a bound on "lc_sph"):
lc_bg = a_lat / (freq_norm_max * Sqrt[epsr_bg] * nb_elem_wl);
lc_sph = a_lat / (freq_norm_max * Sqrt[epsr_sph] * nb_elem_wl);

// Lattice vectors:
a1() = {0, a_lat / 2, a_lat / 2};
a2() = {a_lat / 2, 0, a_lat / 2};
a3() = {a_lat / 2, a_lat / 2, 0};

// The cell: the unit cube of the lattice coordinates "u", mapped onto the
// parallelepiped by the linear transformation "x = u1 a1 + u2 a2 + u3 a3",
// whose matrix has the lattice vectors as columns ("Affine" takes the first
// three rows of the 4 x 4 matrix of the transformation, by rows: the matrix
// and a zero translation):
Box(1) = {-1/2, -1/2, -1/2, 1, 1, 1};
Affine{ a1(0), a2(0), a3(0), 0,  a1(1), a2(1), a3(1), 0,
        a1(2), a2(2), a3(2), 0 } { Volume{1}; }

// The two spheres and their images by the translations "n1 a1 + n2 a2 + n3
// a3", with n1, n2, n3 in {-1, 0, 1} (those which do not intersect the cell
// disappear below):
spheres() = {};
For n1 In {-1 : 1}
  For n2 In {-1 : 1}
    For n3 In {-1 : 1}
      For sign In {-1 : 1 : 2}
        t = newv;
        Sphere(t) = {sign * a_lat / 8 + n1 * a1(0) + n2 * a2(0) + n3 * a3(0),
                     sign * a_lat / 8 + n1 * a1(1) + n2 * a2(1) + n3 * a3(1),
                     sign * a_lat / 8 + n1 * a1(2) + n2 * a2(2) + n3 * a3(2),
                     r_sph};
        spheres() += t;
      EndFor
    EndFor
  EndFor
EndFor

// Dielectric region: the union of the spheres, intersected with the cell
// (which is kept for the next operation); background: the cell minus the
// union. "BooleanFragments" then makes the two regions conformal (see GetDP
// tutorial 3), keeping their tags:
union() = BooleanUnion{ Volume{spheres(0)}; Delete; }
                      { Volume{spheres({1 : #spheres() - 1})}; Delete; };
dielectric() = BooleanIntersection{ Volume{union()}; }{ Volume{1}; };
background() = BooleanDifference{ Volume{1}; Delete; }{ Volume{union()}; Delete; };
BooleanFragments{ Volume{background()}; Delete; }{ Volume{dielectric()}; Delete; }

// Faces of the cell, found by the lattice coordinates of their centers of mass
// ("CenterOfMass" returns its three coordinates; bounding boxes, as in
// photonics tutorial P12, would not isolate the slanted faces of a skewed
// cell): "u = M^-1 x", with "M^-1 = (1 / a_lat) [[-1, 1, 1], [1, -1, 1], [1,
// 1, -1]]" the inverse of the matrix of "Affine" above.
// Each face is split by the sections of the spheres:
f1m() = {}; f1p() = {}; f2m() = {}; f2p() = {}; f3m() = {}; f3p() = {};
s() = Surface{:};
For k In {0 : #s() - 1}
  c() = CenterOfMass Surface{s(k)};
  u1 = (-c(0) + c(1) + c(2)) / a_lat;
  u2 = (c(0) - c(1) + c(2)) / a_lat;
  u3 = (c(0) + c(1) - c(2)) / a_lat;
  If(Fabs[u1 + 1/2] < 1e-6)
    f1m() += s(k);
  EndIf
  If(Fabs[u1 - 1/2] < 1e-6)
    f1p() += s(k);
  EndIf
  If(Fabs[u2 + 1/2] < 1e-6)
    f2m() += s(k);
  EndIf
  If(Fabs[u2 - 1/2] < 1e-6)
    f2p() += s(k);
  EndIf
  If(Fabs[u3 + 1/2] < 1e-6)
    f3m() += s(k);
  EndIf
  If(Fabs[u3 - 1/2] < 1e-6)
    f3p() += s(k);
  EndIf
EndFor

// Periodic meshes on the linked faces, with the translations a1, a2 and a3, as
// for the cube of the simple cubic lattice:
Periodic Surface{f1p()} = {f1m()} Translate{a1(0), a1(1), a1(2)};
Periodic Surface{f2p()} = {f2m()} Translate{a2(0), a2(1), a2(2)};
Periodic Surface{f3p()} = {f3m()} Translate{a3(0), a3(1), a3(2)};

// Mesh sizes, physical regions and order of the mesh, as in
// "modes_photonic_crystal_cubic_3D.geo":
MeshSize{ PointsOf{ Volume{background()}; } } = lc_bg;
MeshSize{ PointsOf{ Volume{dielectric()}; } } = lc_sph;

Physical Volume("Spheres", 1) = {dielectric()};
Physical Volume("Background", 2) = {background()};
Physical Surface("Face u1 = -1/2", 101) = {f1m()};
Physical Surface("Face u1 = +1/2", 102) = {f1p()};
Physical Surface("Face u2 = -1/2", 201) = {f2m()};
Physical Surface("Face u2 = +1/2", 202) = {f2p()};
Physical Surface("Face u3 = -1/2", 301) = {f3m()};
Physical Surface("Face u3 = +1/2", 302) = {f3p()};

Mesh.ElementOrder = geom_order;
Mesh.HighOrderOptimize = (geom_order > 1 ? 1 : 0);

// see geometry color conventions in P01
Recursive Color DarkTurquoise { Physical Volume{2}; }
Recursive Color LightSalmon { Physical Volume{1}; }
