// Parameters shared by Gmsh and GetDP.

mm = 1e-3;
deg = Pi / 180;

// The rotor: an iron core with 4 surface magnets, separated by air pockets
NbPoles = 4;
rRotor = 20 * mm; // radius of the iron core
rMagnet = 24 * mm; // outer radius of the magnets
MagnetSpan = 70; // angular span of each magnet [deg] (90 per pole)

// The stator: 6 slots, with a coil around each tooth (the coils of the
// opposite teeth k and k + 3 make the phase k = 0, 1, 2)
NbSlots = 6;
rBore = 25.5 * mm; // inner radius of the stator
rSlot1 = 27 * mm; // bottom of the slots (near the air gap)
rSlot2 = 38 * mm; // top of the slots
rStator = 45 * mm; // outer radius of the stator
SlotSpan = 30; // angular span of each slot [deg] (60 per slot)
OpeningSpan = 6; // angular span of the slot openings [deg]

// The air gap, between rMagnet and rBore, holds the interface between the
// rotor and the stator: a band between rBand1 and rBand2 (moving band), or a
// circle of radius rSliding (sliding surface)
rBand1 = 24.5 * mm;
rBand2 = 25 * mm;
rSliding = 24.75 * mm;

// The number of nodes on the circles of the interface: the rotation steps of
// the sliding surface are multiples of 360 / NbDivisions degrees
NbDivisions = 360;

DefineConstant[
  Method = {0, Choices{0 = "Moving band", 1 = "Sliding surface",
                       2 = "Full remeshing"},
    Name "Parameters/0Method"}
];

DefineConstant[
  AngleMax = {90, Name "Parameters/1Final angle [deg]"},
  AngleStep = {1, Name "Parameters/1Angle step [deg]"}
];

// The angle of the rotor: with full remeshing, the mesh is made for this angle,
// and the Gmsh window runs GetDP for each angle from 0 to AngleMax by
// AngleStep, remeshing each time ("Loop"); with the moving band and the sliding
// surface, the rotor is turned by GetDP from 0 to AngleMax
If(Method == 2)
  DefineConstant[
    Angle = {0, Min 0, Max AngleMax, Step AngleStep, Loop "1",
      Name "Parameters/1Angle of the rotor [deg]"}
  ];
Else
  Angle = 0;
EndIf
