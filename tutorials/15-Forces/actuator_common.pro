// Parameters shared by Gmsh and GetDP.

mm = 1e-3;
deg = Pi / 180;

// The U-shaped yoke (legs pointing down) and the armature below it:
xYoke = 60 * mm; // half width of the yoke
dyYoke = 80 * mm; // height of the yoke
xWindow = 30 * mm; // half width of the window between the legs
dyWindow = 50 * mm; // height of the window
xCoil = 25 * mm; // half width of the coil sides
dyCoil = 30 * mm; // height of the coil sides
xArmature = 60 * mm; // half length of the armature
dyArmature = 30 * mm; // thickness of the armature
xSupport = 5 * mm; // half length of the support under the armature

// The air around, with an infinite shell:
rInt = 250 * mm;
rExt = 300 * mm;

DefineConstant[
  Gap = {5, Min 2, Max 20, Step 1, Name "Parameters/0Air gap [mm]"},
  Shift = {10, Min -20, Max 20, Step 1,
    Name "Parameters/1Horizontal shift of the armature [mm]"},
  Angle = {0, Min -5, Max 5, Step 0.5,
    Name "Parameters/2Rotation of the armature [deg]"}
];

// the center of the armature, about which it is rotated (and the torque
// computed)
xCenter = Shift * mm;
yCenter = -dyArmature / 2;
