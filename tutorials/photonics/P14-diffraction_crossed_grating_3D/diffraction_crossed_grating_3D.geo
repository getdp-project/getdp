// Gmsh script describing the 3D unit cell of the crossed grating: the layered
// cell of photonics tutorial P12 (PML, substrate, superstrate, PML, from bottom
// to top), with a cube of side "a_cube" lying on the substrate at the
// center of the cell. The interface between the substrate and the superstrate
// is the plane z = 0:
//
//   z
//   ^   +---------------+  h_super + pml_thickness_super
//   |   |      PML      |
//   |   +---------------+  h_super      <- the plane wave enters here
//   |   |  superstrate  |
//   |   |    +-----+    |  a_cube
//   |   |    | cube|    |
//   |   +----+-----+----+  0
//   |   |   substrate   |
//   |   +---------------+  -h_subs
//   |   |      PML      |
//   |   +---------------+  -h_subs - pml_thickness_subs
//   |
//   +--> x, y
//
// Seen from above, the cell is the parallelogram spanned by the lattice
// vectors "a1 = period_x (1, 0)" and "a2 = period_y (sin(skew), cos(skew))",
// centered at the origin (a rectangle for "skew = 0"):
//
//   y
//   ^       +------------------+       h_y / 2
//   |      /                  /
//   |     /        o         /         (o: center of the cube)
//   |    /                  /
//   |   +------------------+           -h_y / 2
//   +--------------------------> x
//
// with "h_y = period_y cos(skew)".

Include "diffraction_crossed_grating_3D_common.pro";

SetFactory("OpenCASCADE");

// Mesh sizes: "nb_elem_wl" elements per wavelength in each medium (see
// photonics tutorial P01), the PMLs being meshed as the adjacent layers, and at
// least 4 elements per period: near the cube, the field also contains the
// evanescent orders, which vary over the period, possibly much shorter than the
// wavelength. In the cube, the wavelength is that of its refractive index
// "n_cube"; its modulus "|n_cube| = |epsr_cube|^(1/2)" also gives a size for a
// metal, whose index is mostly imaginary; at least "nb_elem_cube" elements span
// a side of the cube:
lc_super = Min[lambda0 / (Sqrt[epsr_super] * nb_elem_wl), Min[period_x, h_y] / 4];
lc_subs = Min[lambda0 / (Sqrt[epsr_subs] * nb_elem_wl), Min[period_x, h_y] / 4];
n_cube = Sqrt[Sqrt[epsr_cube_re^2 + epsr_cube_im^2]];
lc_cube = Min[lambda0 / (n_cube * nb_elem_wl), a_cube / nb_elem_cube];

// Layers, from bottom to top, built in the rectangular cell [-period_x / 2,
// period_x / 2] x [-h_y / 2, h_y / 2], then sheared by the affine
// transformation "x -> x + tan(skew) y", which maps the rectangle onto the
// parallelogram (the 12 numbers are the first three rows of the 4 x 4 matrix
// of the transformation, by rows):
Box(1) = {-period_x / 2, -h_y / 2, -h_subs - pml_thickness_subs, period_x, h_y,
          pml_thickness_subs};
Box(2) = {-period_x / 2, -h_y / 2, -h_subs, period_x, h_y, h_subs};
Box(3) = {-period_x / 2, -h_y / 2, 0, period_x, h_y, h_super};
Box(4) = {-period_x / 2, -h_y / 2, h_super, period_x, h_y, pml_thickness_super};
Affine{ 1, Tan[skew], 0, 0,  0, 1, 0, 0,  0, 0, 1, 0 } { Volume{1 : 4}; }

// The cube, which is not sheared, with its 12 edges (found in its bounding
// box) possibly rounded with the radius "r_fillet" ("Fillet" also rounds the
// corners, and returns the new volume). Sharp edges and corners are fine for a
// dielectric cube, but not for a metallic one: the field of a surface plasmon
// is singular there, the more so as the ratio of the permittivities of the
// metal and of the surrounding medium approaches a "critical interval" of
// negative values (about -3 to -1/3 for a right-angled edge, wider at the
// corners of a cube), where the problem is no longer well posed. The finite
// element results then fail to converge as the mesh is refined. Real
// nanocubes have rounded edges, and their surface plasmons need a fine mesh
// (a few nanometers for silver, see the driver):
Box(5) = {-a_cube / 2, -a_cube / 2, 0, a_cube, a_cube, a_cube};
If(r_fillet > 0)
  e = a_cube / 1000;
  edges() = Curve In BoundingBox{-a_cube / 2 - e, -a_cube / 2 - e, -e,
    a_cube / 2 + e, a_cube / 2 + e, a_cube + e};
  rounded() = Fillet{5}{edges()}{r_fillet};
EndIf

// Conformal assembly of all the volumes (see GetDP tutorial 3):
Coherence;

// Volumes, retrieved after the boolean operation with "Closest" (see photonics
// tutorial P03), from a point inside each one, on the z-axis (which the shear
// leaves unchanged): at mid-height of each layer, at the center of the cube,
// and, for the superstrate, above the cube ("a_cube < h_super"):
pml_below() = Closest {0, 0, -h_subs - pml_thickness_subs / 2} { Volume{:}; };
subs() = Closest {0, 0, -h_subs / 2} { Volume{:}; };
cube() = Closest {0, 0, a_cube / 2} { Volume{:}; };
super() = Closest {0, 0, (a_cube + h_super) / 2} { Volume{:}; };
pml_above() = Closest {0, 0, h_super + pml_thickness_super / 2} { Volume{:}; };

// Surfaces, found by their centers of mass ("CenterOfMass" returns its three
// coordinates): the lateral faces of the cell lie on the planes "x - tan(skew)
// y = -period_x / 2 or +period_x / 2" (linked by a1) and "y = -h_y / 2 or +h_y
// / 2" (linked by a2); the interfaces with the PMLs on the planes z = h_super
// and z = -h_subs. Bounding boxes, as in photonics tutorial P12, would not
// isolate the slanted faces of a skewed cell:
e = lc_cube / 100;
x_m() = {}; x_p() = {}; y_m() = {}; y_p() = {}; top() = {}; bottom() = {};
s() = Surface{:};
For k In {0 : #s() - 1}
  c() = CenterOfMass Surface{s(k)};
  u = c(0) - Tan[skew] * c(1);
  If(Fabs[u + period_x / 2] < e)
    x_m() += s(k);
  EndIf
  If(Fabs[u - period_x / 2] < e)
    x_p() += s(k);
  EndIf
  If(Fabs[c(1) + h_y / 2] < e)
    y_m() += s(k);
  EndIf
  If(Fabs[c(1) - h_y / 2] < e)
    y_p() += s(k);
  EndIf
  If(Fabs[c(2) - h_super] < e)
    top() += s(k);
  EndIf
  If(Fabs[c(2) + h_subs] < e)
    bottom() += s(k);
  EndIf
EndFor

// Periodic meshes on the linked faces (see photonics tutorial P06), with the
// translations a1 and a2:
Periodic Surface{x_p()} = {x_m()} Translate{period_x, 0, 0};
Periodic Surface{y_p()} = {y_m()} Translate{period_y * Sin[skew], h_y, 0};

// Mesh sizes (points shared by two volumes get the size of the last one; the
// substrate after the superstrate, so that it is meshed uniformly, see
// photonics tutorial P09):
MeshSize{ PointsOf{ Volume{super(0), pml_above(0)}; } } = lc_super;
MeshSize{ PointsOf{ Volume{pml_below(0), subs(0)}; } } = lc_subs;
MeshSize{ PointsOf{ Volume{cube(0)}; } } = lc_cube;

Physical Volume("PML below", 1) = {pml_below(0)};
Physical Volume("Substrate", 2) = {subs(0)};
Physical Volume("Superstrate", 3) = {super(0)};
Physical Volume("PML above", 4) = {pml_above(0)};
Physical Volume("Cube", 5) = {cube(0)};
Physical Surface("Face linked by a1, -", 101) = {x_m()};
Physical Surface("Face linked by a1, +", 102) = {x_p()};
Physical Surface("Face linked by a2, -", 201) = {y_m()};
Physical Surface("Face linked by a2, +", 202) = {y_p()};
Physical Surface("Superstrate / PML interface", 301) = {top()};
Physical Surface("Substrate / PML interface", 302) = {bottom()};

// Order of the mesh (see photonics tutorial P13), set here so that a default
// order saved in the options of Gmsh does not apply, with an optimization of
// the curved mesh, which may otherwise contain inverted elements near the
// rounded edges and corners of the cube:
Mesh.ElementOrder = geom_order;
Mesh.HighOrderOptimize = (geom_order > 1 ? 1 : 0);

// see geometry color conventions in P01
Recursive Color MediumPurple1 { Physical Volume{1, 4}; }
Recursive Color DarkTurquoise { Physical Volume{3}; }
Recursive Color RoyalBlue1 { Physical Volume{2}; }
Recursive Color LightSalmon { Physical Volume{5}; }
