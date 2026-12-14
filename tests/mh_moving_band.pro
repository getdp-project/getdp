/* The moving band of a multi-harmonic problem (real arithmetic only), on the
   machine of mh_moving_band.geo:

   getdp mh_moving_band.pro -msh mh_moving_band.msh -solve Check

   A linear magnetodynamic problem (a vector potential a, with coils fed by a
   current at the frequency f) is solved in the frequency domain, with a
   rotor that turns 'speed' times per period. With a moving band, the terms
   of the band are computed on NbrStep positions of the rotor over a period,
   and transformed into couplings between the harmonics; the other terms are
   assembled as usual. The same problem is solved four times:

   - A_0: without moving band (the band is meshed once, and assembled as the
          rest of the domain);
   - A_1: with GenerateMHMoving and a rotor that does not turn;
   - A_2: with GenerateMHMoving and a rotor that turns;
   - A_3: with GenerateMHMovingSeparate (the band in a matrix of its own,
          added to the system by the next Generate) and a rotor that turns.

   A_1 must be the same as A_0 and A_3 the same as A_2 (the comparison stops
   getdp with an error otherwise), and the rotation must change the solution
   (the rotor has a salient air bar).

   getdp mh_moving_band.pro -msh mh_moving_band.msh -solve Paths

   checks the other generations of a system with a moving band, in the
   systems A_i, i > 0, which must have the solution of A_0, with the band of
   GenerateMHMovingSeparate:

   - A_1: GenerateRHS after Generate (it added the band to A again);
   - A_2: SolveJac_AdaptRelax, which generates the system again for its
          residual (it added the band to the band assembled as the rest of
          the domain);
   - A_3: GenerateJac then GenerateMHMoving (the Jacobian matrix and the
          residual left out the band);
   - A_4: a cumulative generation (PETSc error: new nonzero);
   - A_5: SolveNL, whose residual is also that of the system generated again
          (it left out the band).

   With -setnumber DirichletBand 1, the potential on the stator side of the
   band has a nonzero Dirichlet value: A_6 (GenerateMHMovingSeparate, rotor at
   rest) must then be the same as A_7 (Generate, without moving band); the
   values of the band were left out. */

DefineConstant[
  f = 50, // frequency
  NbrStep = 16, // number of positions of the rotor over a period
  speed = 1, // number of revolutions of the rotor per period
  DirichletBand = 0 // a Dirichlet value on the stator side of the band
];

T = 1 / f;

Group {
  RotorIron = Region[1]; RotorBar = Region[2]; RotorGap = Region[3];
  StatorGap = Region[4]; StatorIron = Region[5];
  CoilP = Region[6]; CoilM = Region[7]; Coils = Region[{CoilP, CoilM}];
  Outer = Region[10];
  RotorBndMB = Region[11]; StatorBndMB = Region[12];

  // the moving band: its elements (with the physical number 100) are made
  // by GetDP between the two circles, at each position of the rotor
  MB = MovingBand2D[100, StatorBndMB, RotorBndMB, 1];

  Rotor = Region[{RotorIron, RotorBar, RotorGap, RotorBndMB}];
  Domain = Region[{RotorIron, RotorBar, RotorGap, StatorGap, StatorIron,
                   Coils, MB}];
  Domain_noMB = Region[{Domain, -MB}];
}

Function {
  nu[Region[{RotorIron, StatorIron}]] = 1e-3;
  nu[Region[{RotorBar, RotorGap, StatorGap, Coils, MB}]] = 1;
  // the current densities, at the frequency f
  js[CoilP] = Vector[0, 0, 1];
  js[CoilM] = Vector[0, 0, -1];
  RotatePZ[] = Rotate[Vector[$X, $Y, $Z], 0, 0, $1];
}

Constraint {
  { Name Dirichlet;
    Case {
      { Region Outer; Value 0; }
      If(DirichletBand)
        { Region StatorBndMB; Value 0.5 * X[]; }
      EndIf
    }
  }
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Vol; } } }
}

Integration {
  { Name Int;
    Case { { Type Gauss; Case { { GeoElement Triangle; NumberOfPoints 3; } } } }
  }
}

FunctionSpace {
  { Name Hcurl_a; Type Form1P;
    BasisFunction {
      { Name se; NameOfCoef ae; Function BF_PerpendicularEdge;
        Support Domain; Entity NodesOf[All]; }
    }
    Constraint {
      { NameOfCoef ae; EntityType NodesOf; NameOfConstraint Dirichlet; }
    }
  }
}

Formulation {
  { Name MagDyn; Type FemEquation;
    Quantity { { Name a; Type Local; NameOfSpace Hcurl_a; } }
    Equation {
      Integral { [ nu[] * Dof{d a}, {d a} ];
        In Domain; Jacobian Vol; Integration Int; }
      Integral { [ -js[], {a} ];
        In Coils; Jacobian Vol; Integration Int; }
    }
  }
}

// the rotation of the rotor between two positions
dtheta~{0} = 0; dtheta~{1} = 0;
dtheta~{2} = 2 * Pi * speed / NbrStep; dtheta~{3} = dtheta~{2};

Resolution {
  { Name Check;
    System {
      For i In {0:3}
        { Name A~{i}; NameOfFormulation MagDyn; Frequency f; }
      EndFor
    }
    Operation {
      InitMovingBand2D[MB];
      MeshMovingBand2D[MB];
      Generate[A_0]; Solve[A_0]; SaveSolution[A_0];

      For i In {1:3}
        // the positions of the rotor: from 0 to (NbrStep - 1) dtheta, and
        // back at 0 after the generation
        ChangeOfCoordinates[NodesOf[Rotor], RotatePZ[-dtheta~{i}]];
        MeshMovingBand2D[MB];
        If(i < 3)
          GenerateGroup[A~{i}, Domain_noMB];
          GenerateMHMoving[A~{i}, MB, T, NbrStep] {
            ChangeOfCoordinates[NodesOf[Rotor], RotatePZ[dtheta~{i}]];
            MeshMovingBand2D[MB];
          }
        Else
          GenerateMHMovingSeparate[A~{i}, MB, T, NbrStep] {
            ChangeOfCoordinates[NodesOf[Rotor], RotatePZ[dtheta~{i}]];
            MeshMovingBand2D[MB];
          }
          GenerateGroup[A~{i}, Domain_noMB];
        EndIf
        ChangeOfCoordinates[NodesOf[Rotor],
                            RotatePZ[-dtheta~{i} * (NbrStep - 1)]];
        MeshMovingBand2D[MB];
        Solve[A~{i}]; SaveSolution[A~{i}];
      EndFor

      For i In {0:3}
        PostOperation[Values~{i}];
      EndFor
      Print[{$w_0, $w_1, $w_2, $w_3}, Format "Energies: %.12g %.12g %.12g %.12g"];
      Print[{$phi_0, $phi_1, $phi_2, $phi_3},
            Format "Fluxes: %.12g %.12g %.12g %.12g"];
      // (the stored values have the two harmonics of the frequency)
      Test[Norm[$w_1 - $w_0] > 1e-8 * Norm[$w_0] ||
           Norm[$phi_1 - $phi_0] > 1e-8 * Norm[$phi_0]] {
        Error["GenerateMHMoving with a fixed rotor differs from Generate"];
      }
      Test[Norm[$w_3 - $w_2] > 1e-8 * Norm[$w_2] ||
           Norm[$phi_3 - $phi_2] > 1e-8 * Norm[$phi_2]] {
        Error["GenerateMHMovingSeparate differs from GenerateMHMoving"];
      }
      Test[Norm[$w_2 - $w_0] < 1e-3 * Norm[$w_0]] {
        Error["The rotation of the rotor has no effect"];
      }
    }
  }
}

// the generation of a system with the moving band of GenerateMHMovingSeparate
// (the rotor is at the position 0 before and after)
Macro GenerateBand
  ChangeOfCoordinates[NodesOf[Rotor], RotatePZ[-dtheta~{2}]];
  MeshMovingBand2D[MB];
  GenerateMHMovingSeparate[A~{i}, MB, T, NbrStep] {
    ChangeOfCoordinates[NodesOf[Rotor], RotatePZ[dtheta~{2}]];
    MeshMovingBand2D[MB];
  }
  ChangeOfCoordinates[NodesOf[Rotor], RotatePZ[-dtheta~{2} * (NbrStep - 1)]];
  MeshMovingBand2D[MB];
Return

Resolution {
  { Name Paths;
    System {
      For i In {0:7}
        { Name A~{i}; NameOfFormulation MagDyn; Frequency f; }
      EndFor
    }
    Operation {
      InitMovingBand2D[MB];
      MeshMovingBand2D[MB];
      For i In {0:5}
        If(i != 3)
          Call GenerateBand;
        EndIf
      EndFor
      GenerateGroup[A_0, Domain_noMB]; Solve[A_0];
      GenerateGroup[A_1, Domain_noMB]; Solve[A_1];
      GenerateRHSGroup[A_1, Domain_noMB]; Solve[A_1];
      GenerateJacGroup[A_2, Domain_noMB]; SolveJac_AdaptRelax[A_2, {1, 0.5}, 0];
      // (GenerateMHMoving adds the band to the system just generated)
      ChangeOfCoordinates[NodesOf[Rotor], RotatePZ[-dtheta~{2}]];
      MeshMovingBand2D[MB];
      GenerateJacGroup[A_3, Domain_noMB];
      GenerateMHMoving[A_3, MB, T, NbrStep] {
        ChangeOfCoordinates[NodesOf[Rotor], RotatePZ[dtheta~{2}]];
        MeshMovingBand2D[MB];
      }
      ChangeOfCoordinates[NodesOf[Rotor], RotatePZ[-dtheta~{2} * (NbrStep - 1)]];
      MeshMovingBand2D[MB];
      SolveJac[A_3];
      GenerateGroup[A_4, Region[{Domain_noMB, -Coils}]];
      GenerateGroupCumulative[A_4, Coils]; Solve[A_4];
      GenerateGroup[A_5, Domain_noMB]; SolveNL[A_5];
      For i In {0:5}
        PostOperation[Values~{i}];
      EndFor
      Print[{$w_0, $w_1, $w_2, $w_3, $w_4, $w_5},
            Format "Energies: %.12g %.12g %.12g %.12g %.12g %.12g"];
      For i In {1:5}
        Test[Norm[$w~{i} - $w_0] > 1e-8 * Norm[$w_0] ||
             Norm[$phi~{i} - $phi_0] > 1e-8 * Norm[$phi_0]] {
          Error[Sprintf("The generation of A_%g differs from that of A_0", i)];
        }
      EndFor
      If(DirichletBand)
        // the rotor at rest
        GenerateMHMovingSeparate[A_6, MB, T, NbrStep] { }
        GenerateGroup[A_6, Domain_noMB]; Solve[A_6];
        Generate[A_7]; Solve[A_7];
        PostOperation[Values~{6}];
        PostOperation[Values~{7}];
        Print[{$w_6, $w_7}, Format "Energies at rest: %.12g %.12g"];
        Test[Norm[$w_6 - $w_7] > 1e-8 * Norm[$w_7] ||
             Norm[$phi_6 - $phi_7] > 1e-8 * Norm[$phi_7]] {
          Error["GenerateMHMovingSeparate differs from Generate (Dirichlet)"];
        }
      EndIf
    }
  }
}

PostProcessing {
  For i In {0:7}
    { Name MagDyn~{i}; NameOfFormulation MagDyn; NameOfSystem A~{i};
      Quantity {
        { Name a; Value { Term { [ CompZ[{a}] ]; In Domain; Jacobian Vol; } } }
        // the magnetic energy (the sum over the harmonics)
        { Name w; Value { Integral { [ nu[] * SquNorm[{d a}] / 2 ];
              In Domain_noMB; Jacobian Vol; Integration Int; } } }
        // the flux through the coils (the cosine part)
        { Name phi; Value { Integral { [ js[] * {a} ];
              In Coils; Jacobian Vol; Integration Int; } } }
      }
    }
  EndFor
}

PostOperation {
  For i In {0:7}
    { Name Values~{i}; NameOfPostProcessing MagDyn~{i};
      Operation {
        Print[ w[Domain_noMB], OnGlobal, Format Table, StoreInVariable $w~{i},
               File Sprintf("w_%g.txt", i) ];
        Print[ phi[Coils], OnGlobal, Format Table, StoreInVariable $phi~{i},
               File Sprintf("phi_%g.txt", i) ];
        Print[ a, OnLine {{-1.9, 0.5, 0}{1.9, 0.5, 0}}{40}, Format Table,
               File Sprintf("a_%g.txt", i) ];
      }
    }
  EndFor
}
