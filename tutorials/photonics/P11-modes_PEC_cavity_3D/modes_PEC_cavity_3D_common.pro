// Parameters shared by Gmsh and GetDP (see photonics tutorial P01): geometry,
// discretization and eigensolver. All lengths are in nanometers (see photonics
// tutorial P01).

// see ONELAB menu and color conventions in P01
pp1 = "1Geometry/";
pp5 = "5Discretization/";
pp6 = "6Eigensolver/";

DefineConstant[
  // Rectangular box "[0, a] x [0, b] x [0, c]", with "a > b > c", so that the
  // fundamental mode is not degenerate (see "modes_PEC_cavity_3D.pro"). This
  // mode does not depend on z: a thin box keeps the cost of the 3D computations
  // low:
  a = {400, Min 10, Max 10000, Step 10,
    Name StrCat[pp1, "0Length a (along x) [nm]"], Highlight "PaleTurquoise"}
  b = {300, Min 10, Max 10000, Step 10,
    Name StrCat[pp1, "1Width b (along y) [nm]"], Highlight "PaleTurquoise"}
  c = {100, Min 10, Max 10000, Step 10,
    Name StrCat[pp1, "2Height c (along z) [nm]"], Highlight "PaleTurquoise"}

  // Structured mesh (see "modes_PEC_cavity_3D.geo"): "nb_div" cubes along "a",
  // of side "h = a / nb_div":
  nb_div = {8, Min 1, Max 100, Step 1,
    Name StrCat[pp5, "0Number of cubes along a"]}
  // Order of the hierarchical edge elements (see the .pro file):
  FE_order = {2, Choices{0="0 (6 DOFs, Whitney)", 1="1 (12 DOFs)",
      2="2 (30 DOFs)", 3="3 (60 DOFs)"},
    Name StrCat[pp5, "1Finite element order"]}
  // Order of the elements on which the modes are exported (see the
  // PostOperation in "modes_PEC_cavity_3D.pro"):
  post_order = {1, Choices{1="1 (values at the vertices)", 2="2", 3="3"},
    Name StrCat[pp5, "9Order of the exported modes"]}
  // Relative tolerance of the eigensolver (see photonics tutorial P02):
  eig_tol = {1e-8, Min 1e-14, Max 1e-4, Step 1e-9,
    Name StrCat[pp6, "0Relative tolerance"]}
];

// Size of the cubes of the mesh:
h = a / nb_div;
