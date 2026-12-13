// Parameters shared by Gmsh and GetDP.

mm = 1e-3;

// The steel plate, crossed along "x" by copper rods, from one end face to the
// other:
xPlate = 60 * mm; // half length
yPlate = 60 * mm; // half width
zPlate = 10 * mm; // half thickness
NbRods = 5;
rRod = 3 * mm; // radius of the rods
dyRods = 20 * mm; // distance between the rods

// The circular coil above the plate:
rCoilInt = 30 * mm;
rCoilExt = 45 * mm;
zCoil = 20 * mm; // bottom of the coil
dzCoil = 20 * mm; // height of the coil

// The box of air around:
xyzBox = 200 * mm;
