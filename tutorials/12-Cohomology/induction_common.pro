// Parameters shared by Gmsh and GetDP: the shape of the coil and the
// dimensions of the induction heating device.

DefineConstant[
  CoilType = {0, Choices{0="Ring", 1="Helix with terminals"},
    Name "Parameters/0Coil"}
  NumTurns = {2, Min 1, Max 8, Step 1, Visible CoilType,
    Name "Parameters/1Number of turns of the helix"}
];

mm = 1e-3;
rCoil = 110 * mm; // radius of the coil
rWire = 10 * mm; // radius of the wire of the coil
hCoil = 200 * mm; // height of the helix
hTube = 300 * mm; // height of the tube
rTubeInt = 81 * mm; // internal radius of the tube
rTubeExt = 92 * mm; // external radius of the tube
wBox = 1; // width of the box of air
