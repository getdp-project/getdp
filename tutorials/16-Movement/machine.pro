// This tutorial turns the rotor of a small permanent magnet machine, and
// computes at each position its cogging torque (the torque of the magnets
// alone) and the flux linkages of the three phases of its stator winding, with
// three ways of moving a part of the mesh in a finite element model:
//
//  - the moving band ("Method 0"): the rotor and the stator are meshed apart,
//    with a band of air between them that is not meshed by Gmsh. GetDP rotates
//    the nodes of the rotor ("ChangeOfCoordinates") and meshes the band again
//    between the two circles that bound it ("MeshMovingBand2D"), with elements
//    that connect the nodes of the rotor and of the stator that face each
//    other. The mesh of the rotor and of the stator never changes;
//
//  - the sliding surface ("Method 1"): the rotor and the stator meet at a
//    circle of the air gap, which is meshed twice, once as a curve of the rotor
//    and once as a curve of the stator, with nodes at the same places. GetDP
//    rotates the nodes of the rotor, and links the unknowns of the nodes of the
//    rotor side of the circle to those of the stator side that coincide with
//    them ("Link" constraint, updated at each position with
//    "UpdateConstraint"). The rotor can only turn by multiples of the distance
//    between the nodes of the circle (here 1 degree);
//
//  - full remeshing ("Method 2"): the geometry is built by Gmsh with the rotor
//    turned, and meshed again, for each position; GetDP computes one position
//    at each run. The meshes of two positions have nothing in common.
//
// All three compute the same physical problem (magnetostatics, as in tutorial
// 3, with the magnets as source), and their results can be compared. The
// cogging torque has 12 periods per turn (the least common multiple of 4
// poles and 6 slots), and the three methods agree within a few percent on
// its peak, and much better on the flux linkages. With the moving band and
// the sliding surface, the meshes of the iron and of the magnets are the same
// at each position, and the difference between the two is smooth: the two
// meshes of the air gap differ, and so do their discretization errors. Full
// remeshing changes all the mesh: its small cogging torque is noisier (it is
// not exactly zero at the positions where it should be by symmetry), a noise
// that does not decrease with the angle step, and it is much slower, with
// one mesh and one run per position.
//
// The torque is computed with the eggshell method of tutorial 15, on the layer
// of air elements touching the rotor. It is written in "T.txt" and the flux
// linkages in "Flux_0.txt", "Flux_1.txt" and "Flux_2.txt", as functions of
// the angle; their derivatives with respect to the angle give the
// electromotive forces at a given speed ("e = omega dPhi/dtheta"). The field
// is written in "b.pos" and "az.pos", by default at each position, each one
// replacing the previous one in the Gmsh window, so that the rotor is seen
// turning, or only at the last position with "-setnumber ShowField 0", which
// makes the run about 3 times faster.
//
// With full remeshing, each angle is a run of Gmsh and of GetDP, with
// "-setnumber Method 2 -setnumber Angle <angle>" given to both, e.g. in a
// loop of the shell. In the Gmsh window, the angle is a parameter of the
// geometry with a "Loop" attribute: "Run" goes through its values, meshing
// the geometry again before each run of GetDP.

Include "machine_common.pro";

DefineConstant[
  Current = {0, Name "Parameters/2Current in phase 0 [A]"},
  // the field maps at each position (in the Gmsh window, each map replaces the
  // previous one, so that the rotor is seen turning), or only at the last one
  // (e.g. for timings)
  ShowField = {1, Choices{0, 1},
    Name "Parameters/3Show the field at each position"},
  R_ = {"Analysis", Name "GetDP/1ResolutionChoices", Visible 0},
  C_ = {"-solve -pos -v 3", Name "GetDP/9ComputeCommand", Visible 0}
];

NbTurns = 100; // turns of each coil
Length = 50 * mm; // axial length of the machine
Br = 1.2; // remanent flux density of the magnets [T]
SCoil = SlotSpan / 2 * deg * (rSlot2^2 - rSlot1^2) / 2; // area of a coil side

Group {
  StatorIron = Region[1];
  RotorIron = Region[2];
  Pockets = Region[3];
  RotorAir = Region[4];
  StatorAir = Region[5];
  AirGap = Region[6];
  Magnets = Region[{}];
  Coils = Region[{}];
  For k In {0:NbPoles - 1}
    Magnet~{k} = Region[(10 + k)];
    Magnets += Region[Magnet~{k}];
  EndFor
  For k In {0:NbSlots - 1}
    CoilPlus~{k} = Region[(20 + 2 * k)];
    CoilMinus~{k} = Region[(21 + 2 * k)];
    Coils += Region[{CoilPlus~{k}, CoilMinus~{k}}];
  EndFor
  // the coils of the opposite teeth p and p + 3 make phase p
  For p In {0:2}
    Phase~{p} = Region[{CoilPlus~{p}, CoilMinus~{p}, CoilPlus~{p + 3},
                        CoilMinus~{p + 3}}];
  EndFor
  RotorSkin = Region[100];
  RotorBand = Region[101];
  StatorBand = Region[102];
  RotorSliding = Region[103];
  StatorSliding = Region[104];
  Outer = Region[105];

  If(Method == 0)
    // The moving band: the band of air between the circles StatorBand and
    // RotorBand, which GetDP meshes (its region number, 7, is not one of the
    // mesh)
    Band = Region[7];
    MovingBand = MovingBand2D[ Band, StatorBand, RotorBand, 1 ];
    Air = Region[{Pockets, RotorAir, StatorAir, MovingBand}];
  Else
    Air = Region[{Pockets, RotorAir, StatorAir, AirGap}];
  EndIf
  Domain = Region[{StatorIron, RotorIron, Magnets, Coils, Air}];

  // what turns with the rotor (with the moving band and the sliding surface),
  // with the circle of the interface on its side
  Rotor = Region[{RotorIron, Pockets, Magnets, RotorAir, RotorBand,
                  RotorSliding}];

  // the eggshell of tutorial 15: the elements of air touching the rotor
  If(Method == 2)
    Eggshell = ElementsOf[AirGap, OnOneSideOf RotorSkin];
  Else
    Eggshell = ElementsOf[RotorAir, OnOneSideOf RotorSkin];
  EndIf
}

Function {
  mu0 = 4 * Pi * 1e-7;
  nu[Region[{StatorIron, RotorIron}]] = 1 / (1000 * mu0);
  nu[Magnets] = 1 / (1.05 * mu0);
  nu[Region[{Air, Coils}]] = 1 / mu0;

  // The magnets are magnetized radially, alternately outwards and inwards: the
  // direction is computed from the coordinates, which turn with the rotor
  For k In {0:NbPoles - 1}
    br[Magnet~{k}] = Br * (-1)^k * Vector[X[], Y[], 0] / Sqrt[X[]^2 + Y[]^2];
  EndFor

  // The current density of the coils of phase 0, and the direction of the
  // turns of each coil side (+1 out of the plane, -1 into it)
  For k In {0:NbSlots - 1}
    dir[CoilPlus~{k}] = 1;
    dir[CoilMinus~{k}] = -1;
  EndFor
  js[Phase_0] = Vector[0, 0, dir[] * NbTurns * Current / SCoil];
  js[Region[{Phase_1, Phase_2}]] = Vector[0, 0, 0];

  // The rotation of a point by $1 radians about the z axis ($X, $Y, $Z are the
  // coordinates of the node being moved by ChangeOfCoordinates)
  RotatePZ[] = Rotate[Vector[$X, $Y, $Z], 0, 0, $1];

  // The magnetic stress tensor of the air (see tutorial 15)
  sigma[] = nu[] * (SquDyadicProduct[$1] - 0.5 * SquNorm[$1] *
                    TensorDiag[1, 1, 1]);
}

Constraint {
  { Name a;
    Case {
      { Region Outer; Value 0; }
      If(Method == 1)
        // The sliding surface: the unknown of each node of the rotor side of
        // the circle is the one of the node of the stator side at the same
        // place (the identity "Function" maps each node of RotorSliding onto
        // a node of StatorSliding)
        { Type Link; Region RotorSliding; RegionRef StatorSliding;
          Coefficient 1; Function XYZ[]; FunctionRef XYZ[]; }
      EndIf
    }
  }
  // gamma of the eggshell: 1 on the nodes of the surface of the rotor
  { Name GammaSkin;
    Case {
      { Region RotorSkin; Value 1; }
    }
  }
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Vol; } } }
}

Integration {
  { Name I;
    Case {
      { Type Gauss;
        Case {
          { GeoElement Triangle; NumberOfPoints 3; }
          { GeoElement Line; NumberOfPoints 2; }
        }
      }
    }
  }
}

FunctionSpace {
  { Name Hcurl_a; Type Form1P;
    BasisFunction {
      { Name se; NameOfCoef ae; Function BF_PerpendicularEdge;
        Support Region[{Domain, RotorSliding, StatorSliding}];
        Entity NodesOf[All]; }
    }
    Constraint {
      { NameOfCoef ae; EntityType NodesOf; NameOfConstraint a; }
    }
  }
  { Name H_gamma; Type Form0;
    BasisFunction {
      { Name sg; NameOfCoef gg; Function BF_GroupOfNodes;
        Support Eggshell; Entity GroupsOfNodesOf[RotorSkin]; }
    }
    Constraint {
      { NameOfCoef gg; EntityType GroupsOfNodesOf; NameOfConstraint GammaSkin; }
    }
  }
}

Formulation {
  // magnetostatics with permanent magnets: Integral of nu (curl a - br) .
  // curl a' = Integral of js . a'
  { Name Magnetostatics; Type FemEquation;
    Quantity {
      { Name a; Type Local; NameOfSpace Hcurl_a; }
      // (gamma of the eggshell, for the torque: it appears in no term, and its
      // single degree of freedom, fixed by its constraint, is defined anyway)
      { Name g; Type Local; NameOfSpace H_gamma; }
    }
    Equation {
      Integral { [ nu[] * Dof{d a}, {d a} ];
        In Domain; Jacobian Vol; Integration I; }
      Integral { [ -nu[] * br[], {d a} ];
        In Magnets; Jacobian Vol; Integration I; }
      Integral { [ -js[], {a} ];
        In Coils; Jacobian Vol; Integration I; }
    }
  }
}

Resolution {
  { Name Analysis;
    System {
      { Name A; NameOfFormulation Magnetostatics; }
    }
    Operation {
      If(Method == 2)
        // one position per run, labelled by its angle (the results of the
        // runs are appended to the same files, which the first one deletes)
        SetTime[Angle];
        Test[ Angle == 0 ] {
          DeleteFile["T.txt"];
          For p In {0:2}
            DeleteFile[Sprintf["Flux_%g.txt", p]];
          EndFor
        }
        Generate[A]; Solve[A]; SaveSolution[A];
        PostOperation[Results];
        If(ShowField || Angle >= AngleMax)
          PostOperation[Maps];
        EndIf
      Else
        DeleteFile["T.txt"];
        For p In {0:2}
          DeleteFile[Sprintf["Flux_%g.txt", p]];
        EndFor
        If(Method == 0)
          // the band between the rotor and the stator, meshed at the initial
          // position
          InitMovingBand2D[MovingBand];
          MeshMovingBand2D[MovingBand];
        EndIf
        SetTime[0];
        Generate[A]; Solve[A]; SaveSolution[A];
        PostOperation[Results];
        If(ShowField)
          PostOperation[Maps];
        EndIf
        // the "time" of the loop is the angle of the rotor [deg]
        TimeLoopTheta[0, AngleMax, AngleStep, 1] {
          ChangeOfCoordinates[ NodesOf[Rotor], RotatePZ[AngleStep * deg] ];
          If(Method == 0)
            MeshMovingBand2D[MovingBand];
          Else
            UpdateConstraint[A];
          EndIf
          Generate[A]; Solve[A]; SaveSolution[A];
          PostOperation[Results];
          If(ShowField)
            PostOperation[Maps];
          EndIf
        }
        If(!ShowField)
          PostOperation[Maps];
        EndIf
      EndIf
    }
  }
}

PostProcessing {
  { Name Magnetostatics; NameOfFormulation Magnetostatics;
    Quantity {
      { Name az; Value {
          Term { [ CompZ[{a}] ]; In Domain; Jacobian Vol; } } }
      { Name b; Value {
          Term { [ {d a} ]; In Domain; Jacobian Vol; } } }
      // the torque about the axis [N m], with the eggshell of tutorial 15
      { Name T; Value {
          Integral {
            [ -Length * (sigma[{d a}] * {d g}) * (Vector[0, 0, 1] /\ XYZ[]) ];
            In Eggshell; Jacobian Vol; Integration I; } } }
      // the flux linkage of each phase [Wb]: the mean of az over each coil
      // side, times the number of turns and the axial length, with the
      // direction of the turns
      For p In {0:2}
        { Name Flux~{p}; Value {
            Integral { [ Length * NbTurns * dir[] * CompZ[{a}] / SCoil ];
              In Phase~{p}; Jacobian Vol; Integration I; } } }
      EndFor
    }
  }
}

PostOperation {
  // at each position: the torque and the flux linkages, appended to tables of
  // the angle (the "time" of the steps)
  { Name Results; NameOfPostProcessing Magnetostatics;
    Operation {
      Print[ T[Eggshell], OnGlobal, Format Table, File >> "T.txt",
        LastTimeStepOnly, SendToServer "Output/0Torque [N m]" ];
      For p In {0:2}
        Print[ Flux~{p}[Phase~{p}], OnGlobal, Format Table,
          File >> Sprintf["Flux_%g.txt", p], LastTimeStepOnly,
          SendToServer Sprintf["Output/1Flux linkage of phase %g [Wb]", p] ];
      EndFor
    }
  }
  // the field maps (at each position, or only at the last one)
  { Name Maps; NameOfPostProcessing Magnetostatics;
    Operation {
      Print[ b, OnElementsOf Domain, File "b.pos", LastTimeStepOnly ];
      Print[ az, OnElementsOf Domain, File "az.pos", LastTimeStepOnly ];
    }
  }
}
