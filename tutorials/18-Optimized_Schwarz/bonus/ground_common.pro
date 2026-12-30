// Parameters shared by Gmsh and GetDP.

DefineConstant[
  Freq = {100, Min 25, Max 400, Step 25, Name "Parameters/0Frequency [MHz]"},
  ElementsPerWavelength = {5, Name "Parameters/}Mesh elements per wavelength"}
];

// The block of ground, whose top face is the surface:
L = 4; // width [m]
H = 2; // depth [m]
W = 1; // thickness along "z" [m]

// The relative permittivity of the three layers, from the surface down, and
// of the cavity that lies in the deepest one:
epsTop = 16;
epsMiddle = 9;
epsBottom = 4;
epsCavity = 1;

// The speed of light in vacuum [m/s]:
c0 = 299792458;

// The antenna, a small source of current along "x" below the surface, in the
// middle of the thickness: its center and its radius [m]
xAntenna = 1.2;
yAntenna = -0.2;
zAntenna = W / 2;
rAntenna = 0.1;
