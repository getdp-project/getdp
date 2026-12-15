// Parameters shared by Gmsh and GetDP: shape of the mesh elements.

DefineConstant[
  shape = {0, Choices{0="Tetrahedra", 1="Hexahedra"},
    Name "Parameters/0Shape of the mesh elements"}
];
