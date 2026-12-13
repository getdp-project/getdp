// Gmsh script describing a small 2D permanent magnet machine: a rotor with 4
// surface magnets inside a stator with 6 slots and a coil around each tooth.
// The air gap between them is prepared for the method of movement chosen with
// "Method" (see machine.pro):
//
//  - moving band: the rotor side of the air gap ends at the circle of radius
//    rBand1 and the stator side starts at the circle of radius rBand2; the band
//    of air between them is not meshed (GetDP meshes it at each position of the
//    rotor), and both circles have NbDivisions elements;
//
//  - sliding surface: the rotor side and the stator side of the air gap meet
//    at the circle of radius rSliding, as two different curves at the same
//    place (with their own nodes, linked by GetDP), with NbDivisions elements
//    each;
//
//  - full remeshing: the rotor is turned by "Angle" here, and the whole
//    geometry, with a single air gap, is meshed again for each angle.

Include "machine_common.pro";

SetFactory("OpenCASCADE");

// The rotor: the iron core, and the ring of the magnets, cut into 4 magnets and
// 4 air pockets by radial segments
Disk(1) = {0, 0, 0, rRotor};
Disk(2) = {0, 0, 0, rMagnet};
Disk(3) = {0, 0, 0, rRotor};
ring() = BooleanDifference{ Surface{2}; Delete; }{ Surface{3}; Delete; };
rotorCuts() = {};
For k In {0:NbPoles - 1}
  For side In {-1:1:2}
    a = (k * 360 / NbPoles + side * MagnetSpan / 2) * deg;
    p1 = newp; Point(p1) = {rRotor * Cos(a), rRotor * Sin(a), 0};
    p2 = newp; Point(p2) = {rMagnet * Cos(a), rMagnet * Sin(a), 0};
    rotorCuts() += newc; Line(newc) = {p1, p2};
  EndFor
EndFor
rotor() = {1, ring()};

// The air gap layers (and, with full remeshing, the whole air gap)
If(Method == 0)
  Disk(4) = {0, 0, 0, rBand1};
  Disk(5) = {0, 0, 0, rMagnet};
  rotorAir() = BooleanDifference{ Surface{4}; Delete; }{ Surface{5}; Delete; };
  Disk(6) = {0, 0, 0, rBore};
  Disk(7) = {0, 0, 0, rBand2};
  statorAir() = BooleanDifference{ Surface{6}; Delete; }{ Surface{7}; Delete; };
ElseIf(Method == 1)
  Disk(4) = {0, 0, 0, rSliding};
  Disk(5) = {0, 0, 0, rMagnet};
  rotorAir() = BooleanDifference{ Surface{4}; Delete; }{ Surface{5}; Delete; };
  Disk(6) = {0, 0, 0, rBore};
  Disk(7) = {0, 0, 0, rSliding};
  statorAir() = BooleanDifference{ Surface{6}; Delete; }{ Surface{7}; Delete; };
Else
  rotorAir() = {};
  Disk(6) = {0, 0, 0, rBore};
  Disk(7) = {0, 0, 0, rMagnet};
  statorAir() = BooleanDifference{ Surface{6}; Delete; }{ Surface{7}; Delete; };
  // the rotor turned by Angle
  Rotate{ {0, 0, 1}, {0, 0, 0}, Angle * deg }{
    Surface{rotor()}; Curve{rotorCuts()};
  }
EndIf

// The stator: the iron, the ring of the slots and the ring of the slot
// openings, cut by radial segments at the sides of the slots, in the middle of
// the slots (between the two coils in each slot), and at the sides of the
// openings
Disk(10) = {0, 0, 0, rStator};
Disk(11) = {0, 0, 0, rBore};
statorIron() = BooleanDifference{ Surface{10}; Delete; }{ Surface{11}; Delete; };
statorCuts() = {};
For k In {0:NbSlots - 1}
  c = (k + 0.5) * 360 / NbSlots; // the middle of slot k
  For j In {-1:1}
    a = c + j * SlotSpan / 2;
    p1 = newp; Point(p1) = {rSlot1 * Cos(a * deg), rSlot1 * Sin(a * deg), 0};
    p2 = newp; Point(p2) = {rSlot2 * Cos(a * deg), rSlot2 * Sin(a * deg), 0};
    statorCuts() += newc; Line(newc) = {p1, p2};
  EndFor
  For j In {-1:1:2}
    a = c + j * OpeningSpan / 2;
    p1 = newp; Point(p1) = {rBore * Cos(a * deg), rBore * Sin(a * deg), 0};
    p2 = newp; Point(p2) = {rSlot1 * Cos(a * deg), rSlot1 * Sin(a * deg), 0};
    statorCuts() += newc; Line(newc) = {p1, p2};
  EndFor
EndFor
Circle(newc) = {0, 0, 0, rSlot1};
statorCuts() += newc - 1;
Circle(newc) = {0, 0, 0, rSlot2};
statorCuts() += newc - 1;

// The fragments make the pieces conformal (see "Coherence" in tutorial 3).
// With the sliding surface, the rotor and the stator are fragmented apart, so
// that their circles of radius rSliding stay two different curves; with full
// remeshing, the rotor and the air gap are fragmented together.
If(Method == 2)
  BooleanFragments{ Surface{rotor(), statorAir(), statorIron()}; Delete; }{
    Curve{rotorCuts(), statorCuts()}; Delete; }
Else
  BooleanFragments{ Surface{rotor(), rotorAir()}; Delete; }{
    Curve{rotorCuts()}; Delete; }
  BooleanFragments{ Surface{statorAir(), statorIron()}; Delete; }{
    Curve{statorCuts()}; Delete; }
EndIf

// The pieces, found by a point inside each of them (Closest gives all the
// entities sorted by their distance to the point: the first one contains it):
r0 = (Method == 2) ? Angle : 0; // the angle of the rotor in the geometry
tmp() = Closest{0, 0, 0}{ Surface{:}; };
core() = tmp(0);
rM = (rRotor + rMagnet) / 2;
magnets() = {}; pockets() = {};
For k In {0:NbPoles - 1}
  a = (k * 360 / NbPoles + r0) * deg;
  tmp() = Closest{rM * Cos(a), rM * Sin(a), 0}{ Surface{:}; };
  magnets() += tmp(0);
  a = ((k + 0.5) * 360 / NbPoles + r0) * deg;
  tmp() = Closest{rM * Cos(a), rM * Sin(a), 0}{ Surface{:}; };
  pockets() += tmp(0);
EndFor
If(Method == 0)
  rA = (rMagnet + rBand1) / 2; rS = (rBand2 + rBore) / 2;
ElseIf(Method == 1)
  rA = (rMagnet + rSliding) / 2; rS = (rSliding + rBore) / 2;
Else
  rA = (rMagnet + rBore) / 2; rS = rA;
EndIf
tmp() = Closest{rA, 0, 0}{ Surface{:}; };
rotorAir() = tmp(0);
tmp() = Closest{rS, 0, 0}{ Surface{:}; };
statorAir() = tmp(0);
rC = (rSlot1 + rSlot2) / 2; rO = (rBore + rSlot1) / 2;
openings() = {};
For k In {0:NbSlots - 1}
  // the two sides of the coil around tooth k: in the slot after the tooth
  // (counterclockwise), and in the slot before it
  a = (k * 360 / NbSlots + SlotSpan / 4 + (360 / NbSlots - SlotSpan) / 2) * deg;
  tmp() = Closest{rC * Cos(a), rC * Sin(a), 0}{ Surface{:}; };
  coilPlus~{k}() = tmp(0);
  a = (k * 360 / NbSlots - SlotSpan / 4 - (360 / NbSlots - SlotSpan) / 2) * deg;
  tmp() = Closest{rC * Cos(a), rC * Sin(a), 0}{ Surface{:}; };
  coilMinus~{k}() = tmp(0);
  a = (k + 0.5) * 360 / NbSlots * deg;
  tmp() = Closest{rO * Cos(a), rO * Sin(a), 0}{ Surface{:}; };
  openings() += tmp(0);
EndFor
iron() = Surface{:};
iron() -= {core(), magnets(), pockets(), rotorAir(), statorAir(), openings()};
For k In {0:NbSlots - 1}
  iron() -= {coilPlus~{k}(), coilMinus~{k}()};
EndFor

Physical Surface("StatorIron", 1) = iron();
Physical Surface("RotorIron", 2) = core();
Physical Surface("Pockets", 3) = pockets();
If(Method != 2)
  Physical Surface("RotorAir", 4) = rotorAir();
  Physical Surface("StatorAir", 5) = {statorAir(), openings()};
Else
  Physical Surface("AirGap", 6) = {statorAir(), openings()};
EndIf
For k In {0:NbPoles - 1}
  Physical Surface(Sprintf("Magnet %g", k), 10 + k) = magnets(k);
EndFor
For k In {0:NbSlots - 1}
  Physical Surface(Sprintf("Coil %g +", k), 20 + 2 * k) = coilPlus~{k}();
  Physical Surface(Sprintf("Coil %g -", k), 21 + 2 * k) = coilMinus~{k}();
EndFor

// The curves: the surface of the rotor (the outer arcs of the magnets and of
// the pockets, i.e. their boundary with the air), the outer boundary, and the
// circles of the interface (found as the curves of the boundary of the air
// layers closest to a point of the circle)
rotorEdges() = Abs(Boundary{ Surface{magnets(), pockets()}; });
airEdges() = Abs(Boundary{ Surface{rotorAir()}; });
notShared() = rotorEdges();
notShared() -= airEdges();
skin() = rotorEdges();
skin() -= notShared();
Physical Curve("RotorSkin", 100) = skin();
tmp() = Closest{rStator, 0, 0}{ Curve{Abs(Boundary{ Surface{iron()}; })}; };
Physical Curve("Outer", 105) = tmp(0);
If(Method == 0)
  tmp() = Closest{rBand1, 0, 0}{ Curve{airEdges()}; };
  band1 = tmp(0);
  tmp() = Closest{rBand2, 0, 0}{ Curve{Abs(Boundary{ Surface{statorAir()}; })}; };
  band2 = tmp(0);
  Physical Curve("RotorBand", 101) = band1;
  Physical Curve("StatorBand", 102) = band2;
  Transfinite Curve{band1, band2} = NbDivisions + 1;
ElseIf(Method == 1)
  tmp() = Closest{rSliding, 0, 0}{ Curve{airEdges()}; };
  sliding1 = tmp(0);
  tmp() = Closest{rSliding, 0, 0}{ Curve{Abs(Boundary{ Surface{statorAir()}; })}; };
  sliding2 = tmp(0);
  Physical Curve("RotorSliding", 103) = sliding1;
  Physical Curve("StatorSliding", 104) = sliding2;
  Transfinite Curve{sliding1, sliding2} = NbDivisions + 1;
EndIf

// Mesh sizes, refined everywhere with the factor "s":
DefineConstant[
  s = {1, Name "Parameters/}Global mesh size factor"}
];
MeshSize{:} = 2 * mm * s;
MeshSize{ PointsOf{ Surface{magnets(), pockets()}; } } = 1 * mm * s;
MeshSize{ PointsOf{ Surface{rotorAir(), statorAir(), openings()}; } } =
  2 * Pi * rSliding / NbDivisions * s;
