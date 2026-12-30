// Parameters shared by Gmsh and GetDP.

DefineConstant[
  Dim = {2, Choices{2 = "2D", 3 = "3D"}, Name "Parameters/0Dimension"},
  // (a lower frequency by default in 3D, where the number of unknowns grows as
  // the cube of the frequency)
  Freq = {(Dim == 2) ? 10 : 3, Min 1, Max 30, Step 1,
    Name "Parameters/0Frequency [Hz]"},
  ElementsPerWavelength = {8, Name "Parameters/}Mesh elements per wavelength"}
];

// The section of ground, a rectangle whose top side is the surface, extruded
// along "z" in 3D:
L = 4000; // width [m]
H = 2000; // depth [m]
W = 1000; // thickness along "z" in 3D [m]

// The speed of the waves in the three layers, from the surface down, and in
// the salt body that lies in the deepest one [m/s]:
cTop = 1500;
cMiddle = 2500;
cBottom = 3500;
cSalt = 4500;

// The source, a point below the surface (in the middle of the thickness in
// 3D):
xSource = 1200;
ySource = -100;
zSource = (Dim == 3) ? W / 2 : 0;
