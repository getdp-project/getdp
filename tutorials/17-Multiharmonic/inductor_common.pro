// Parameters shared by Gmsh and GetDP.

mm = 1e-3;

// Core: three limbs of width wLimb, 100 mm apart, joined by a yoke at the top;
// the windows between the limbs are hWindow high (in the half model)
wLimb = 40 * mm;
dLimb = 100 * mm;
hWindow = 60 * mm;
hYoke = 40 * mm;

// Coil sides, on both sides of each limb
wCoil = 20 * mm;
hCoil = hWindow;

// Box of air around the core
wBox = 500 * mm;
hBox = 180 * mm;
