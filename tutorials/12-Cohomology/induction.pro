// This tutorial computes the eddy currents in an induction heating device: a
// coil fed by an alternating current or voltage, around a conducting tube. The
// magneto-quasistatic problem is solved in the frequency domain with two
// formulations, "h-phi" and "a-v", which both rely on a scalar potential that
// cannot be single-valued. This is handled with cuts:
//
//  - Cuts in the air, for the h-phi formulation. In the air "curl h = 0", so
//    that "h = grad phi", with one unknown per node instead of one per edge.
//    But by Ampere's law the circulation of "h" around a conductor is its
//    current: "phi" must jump by this current through a cut, i.e. a surface
//    that all the closed paths around the conductor cross. Each conductor gets
//    one global basis function, built on its cut, whose coefficient is its
//    current.
//
//  - Cuts in the conductors, for the a-v formulation. In a conductor that
//    closes on itself (the tube, or a ring) the circulation of "grad v" around
//    the loop must be the voltage. The cut is a cross-section of the
//    conductor, as in tutorial 10, and the coefficient of its global basis
//    function is the voltage.
//
//  - Cuts drawn by hand or computed by Gmsh. For a ring the cuts are easily
//    drawn as surfaces in the .geo file; for a helix this becomes tedious. But
//    a discrete cut is only a set of oriented edges of the mesh, which Gmsh
//    computes as a basis of a cohomology space of the domain (see the
//    "Cohomology" commands in the .geo file, and M. Pellikka, S. Suuriniemi,
//    L. Kettunen and C. Geuzaine, "Homology and cohomology computation in
//    finite element modeling", SIAM Journal on Scientific Computing 35(5),
//    2013).
//
//  - Two forms of the global function of a cut drawn by hand: a group of
//    edges, like for a computed cut, or the gradient of a group of nodes, as
//    in the papers that introduced these functions (P. Dular, C. Geuzaine and
//    W. Legros, "A natural method for coupling magnetodynamic h-formulations
//    and circuit equations", and P. Dular, F. Henrotte and W. Legros, "A
//    general and natural method to define circuit relations associated with
//    magnetic vector potential formulations", IEEE Transactions on Magnetics
//    35(3), 1999).
//
// h-phi satisfies Ampere's law exactly and Faraday's law weakly, and a-v the
// opposite: the impedances that they give converge from both sides when the
// mesh is refined.

Include "induction_common.pro";

DefineConstant[
  FormulationType = {0, Choices{0="h-phi", 1="a-v"},
    Name "Parameters/2Formulation"}
  // The cuts of the helix are not drawn in the .geo file:
  CutType = {CoilType, Choices{0="Drawn by hand", 1="Computed by Gmsh"},
    ReadOnly CoilType, Name "Parameters/3Cuts"}
  CutFunction = {0, Choices{0="Group of edges", 1="Gradient of group of nodes"},
    Visible !CutType, Name "Parameters/4Function of a cut drawn by hand"}
  SourceType = {0, Choices{0="Current", 1="Voltage"},
    Name "Parameters/5Source"}
  Current = {1000, Min 1, Max 1e4, Step 1, Visible !SourceType,
    Name "Parameters/6Coil current [A]"}
  Voltage = {0.1, Min 1e-3, Max 10, Step 1e-3, Visible SourceType,
    Name "Parameters/6Coil voltage [V]"}
  f = {50, Min 1, Max 1e3, Step 1,
    Name "Parameters/7Frequency [Hz]"}
];
If(CoilType == 1)
  CutType = 1;
EndIf

Group {
  // Physical regions:
  Coil = Region[ 1 ];
  Tube = Region[ 2 ];
  Air = Region[ 3 ];
  SkinCoil = Region[ 11 ];
  SkinTube = Region[ 12 ];
  PointOfTube = Region[ 21 ];
  PointOfBox = Region[ 100 ];
  If(CoilType == 0)
    // The ring is closed:
    Terminals = Region[ {} ];
    PointOfCoil = Region[ 22 ];
  Else
    // The helix starts and ends on the boundary of the box:
    Terminals = Region[ {14, 15} ];
    PointOfCoil = Region[ {} ];
  EndIf
  Bnd = Region[ {13, Terminals} ];

  // The cuts: surfaces when drawn by hand, sets of edges (in physical groups
  // that Gmsh adds to the mesh) when computed.
  If(CutType == 0)
    CutCoil_Air = Region[ 31 ];
    CutTube_Air = Region[ 32 ];
    CutCoil = Region[ 33 ];
    CutTube = Region[ 34 ];
  Else
    CutCoil = Region[ 101 ];
    CutTube = Region[ 102 ];
    CutTube_Air = Region[ 103 ];
    CutCoil_Air = Region[ 104 ];
  EndIf

  // Abstract regions:
  //  - "Vol_Mag": full magnetic domain
  //  - "Vol_C_Mag": massive conductors
  //  - "Sur_Skin_Mag": boundary of the conductors in contact with the air
  //  - "Sur_Bnd_Mag": boundary of the domain
  //  - "Cut_Air_Mag": cuts of the air (one per conductor)
  //  - "Cut_C_Mag": cuts of the conductors (one per conductor)
  Vol_Mag = Region[ {Air, Coil, Tube} ];
  Vol_C_Mag = Region[ {Coil, Tube} ];
  Sur_Skin_Mag = Region[ {SkinCoil, SkinTube} ];
  Sur_Bnd_Mag = Region[ Bnd ];
  Cut_Air_Mag = Region[ {CutCoil_Air, CutTube_Air} ];
  Cut_C_Mag = Region[ {CutCoil, CutTube} ];

  // A cut drawn by hand is turned into a set of edges with the layer of
  // elements that touch the surface on the side where its normal points (see
  // tutorial 10): the edges of the cut are those of the layer that have
  // exactly one node on the surface. ("Layer_Skin_Mag" is only used by the
  // second form of the function of a cut.)
  If(CutType == 0)
    Layer_Air_Mag = ElementsOf[ Air, OnPositiveSideOf Cut_Air_Mag ];
    Layer_C_Mag = ElementsOf[ Vol_C_Mag, OnPositiveSideOf Cut_C_Mag ];
    Layer_Skin_Mag = ElementsOf[ Sur_Skin_Mag, OnPositiveSideOf Cut_Air_Mag ];
  EndIf

  // Cuts used in the post-processing:
  If(FormulationType == 0)
    Cut_Coil = Region[ CutCoil_Air ];
    Cut_Tube = Region[ CutTube_Air ];
  Else
    Cut_Coil = Region[ CutCoil ];
    Cut_Tube = Region[ CutTube ];
  EndIf
}

Function {
  mu0 = 4e-7 * Pi;
  mu[] = mu0;
  nu[] = 1 / mu0;
  sigma[ Coil ] = 6e7; // copper
  sigma[ Tube ] = 3e7; // aluminum
  rho[] = 1 / sigma[];
}

Constraint {
  // The current or the voltage of the coil is imposed on its cut, and the tube
  // is short-circuited (zero voltage):
  { Name Current_h;
    Case {
      If(SourceType == 0)
        { Region CutCoil_Air; Value Current; }
      EndIf
    }
  }
  { Name Voltage_h;
    Case {
      If(SourceType == 1)
        { Region CutCoil_Air; Value Voltage; }
      EndIf
      { Region CutTube_Air; Value 0; }
    }
  }
  { Name Current_a;
    Case {
      If(SourceType == 0)
        { Region CutCoil; Value Current; }
      EndIf
    }
  }
  { Name Voltage_a;
    Case {
      If(SourceType == 1)
        { Region CutCoil; Value Voltage; }
      EndIf
      { Region CutTube; Value 0; }
    }
  }

  // The scalar potentials are fixed at one point: "phi" in the air, and "v" in
  // each conductor without terminals. On the terminals "v" is zero, the
  // voltage being carried by the cut.
  { Name MagneticScalarPotential;
    Case {
      { Region PointOfBox; Value 0; }
    }
  }
  { Name ElectricScalarPotential;
    Case {
      { Region Region[ {PointOfTube, PointOfCoil, Terminals} ]; Value 0; }
    }
  }

  // Tree-cotree gauge of the magnetic vector potential (see tutorials 8 and
  // 10):
  { Name GaugeCondition;
    Case {
      { Region Vol_Mag; SubRegion Sur_Bnd_Mag; Value 0; }
    }
  }
}

// The Jacobian and the integration quadratures are chosen automatically (see
// tutorial 5).

FunctionSpace {
  // Magnetic field of the h-phi formulation:
  //
  //   h = sum_e he_e se_e + sum_n phin_n grad sn_n + sum_c Ic_c sc_c
  //
  //  - "se": edge functions of the edges inside the conductors (not on their
  //    skin, where the tangential component of "h" is the one of the air).
  //
  //  - "grad sn": gradients of the nodal functions of the nodes of the air,
  //    skin of the conductors included: "h = grad phi" in the air.
  //
  //  - "sc": one global function per cut, the sum of the edge functions of its
  //    edges ("BF_GroupOfEdges"). For a cut drawn by hand this is the
  //    gradient, on the layer, of the sum of the nodal functions of the nodes
  //    of the surface: a potential that jumps by 1 through the surface. "sc"
  //    is curl-free in the air and its circulation around the conductor is 1:
  //    "Ic" is the current of the conductor.
  //
  // The current is thus a degree of freedom (the alias of "Ic"), and the
  // voltage is the global quantity associated with it (see tutorial 6).
  //
  // With "CutFunction = 1" the function of a cut drawn by hand is written in
  // two parts, as in the paper on h-formulations cited above. Basis functions
  // with the same name are the pieces of one function, on different supports,
  // with the same coefficient:
  //
  //  - in the air, the gradient of the sum of the nodal functions of the nodes
  //    of the surface ("BF_GradGroupOfNodes"), on the layer (the "transition
  //    layer" of the paper);
  //
  //  - in the conductors, the edge functions of the edges of the skin that
  //    leave the surface on the same side: the trace of the first part, which
  //    makes "sc" tangentially continuous through the skin.
  { Name Hcurl_h_Mag; Type Form1;
    BasisFunction {
      { Name se; NameOfCoef he; Function BF_Edge;
        Support Vol_C_Mag; Entity EdgesOf[ All, Not Sur_Skin_Mag ]; }
      { Name sn; NameOfCoef phin; Function BF_GradNode;
        Support Vol_Mag; Entity NodesOf[ Air ]; }
      If(CutType == 0 && CutFunction == 1)
        { Name sc; NameOfCoef Ic; Function BF_GradGroupOfNodes;
          Support Layer_Air_Mag; Entity GroupsOfNodesOf[ Cut_Air_Mag ]; }
        { Name sc; NameOfCoef Ic2; Function BF_GroupOfEdges;
          Support Vol_C_Mag;
          Entity GroupsOfEdgesOf[ Cut_Air_Mag, InSupport Layer_Skin_Mag ]; }
      ElseIf(CutType == 0)
        { Name sc; NameOfCoef Ic; Function BF_GroupOfEdges;
          Support Vol_Mag;
          Entity GroupsOfEdgesOf[ Cut_Air_Mag, InSupport Layer_Air_Mag ]; }
      Else
        { Name sc; NameOfCoef Ic; Function BF_GroupOfEdges;
          Support Vol_Mag; Entity GroupsOfEdgesOf[ Cut_Air_Mag ]; }
      EndIf
    }
    GlobalQuantity {
      { Name Current; Type AliasOf; NameOfCoef Ic; }
      { Name Voltage; Type AssociatedWith; NameOfCoef Ic; }
    }
    Constraint {
      { NameOfCoef phin; EntityType NodesOf;
        NameOfConstraint MagneticScalarPotential; }
      { NameOfCoef Current; EntityType GroupsOfEdgesOf;
        NameOfConstraint Current_h; }
      If(CutType == 0 && CutFunction == 1)
        { NameOfCoef Ic2; EntityType GroupsOfEdgesOf;
          NameOfConstraint Current_h; }
      EndIf
      { NameOfCoef Voltage; EntityType GroupsOfEdgesOf;
        NameOfConstraint Voltage_h; }
    }
  }

  // Magnetic vector potential of the a-v formulation, with edge functions in
  // the whole domain and "n x a = 0" on its boundary:
  { Name Hcurl_a_Mag; Type Form1;
    BasisFunction {
      { Name se; NameOfCoef ae; Function BF_Edge;
        Support Vol_Mag; Entity EdgesOf[ All, Not Sur_Bnd_Mag ]; }
    }
    Constraint {
      { NameOfCoef ae; EntityType EdgesOfTreeIn; EntitySubType StartingOn;
        NameOfConstraint GaugeCondition; }
    }
  }

  // Gradient of the electric scalar potential of the a-v formulation, in the
  // conductors:
  //
  //   ur = sum_n vn_n grad sn_n + sum_c Uc_c sc_c
  //
  // The roles are exchanged with respect to "Hcurl_h_Mag": the functions "sc"
  // are built in the same way on the cuts of the conductors, their
  // coefficients are the voltages, and the currents are the associated global
  // quantities. (In tutorial 8 "sc" was attached to a terminal; a cut also
  // handles the conductors that have none.)
  //
  // With "CutFunction = 1" a single part is enough, the layer being inside the
  // conductor (as in the paper on vector potential formulations cited above,
  // and as for the coils of tutorial 10).
  { Name Hcurl_u_Mag; Type Form1;
    BasisFunction {
      { Name sn; NameOfCoef vn; Function BF_GradNode;
        Support Vol_C_Mag; Entity NodesOf[ All ]; }
      If(CutType == 0 && CutFunction == 1)
        { Name sc; NameOfCoef Uc; Function BF_GradGroupOfNodes;
          Support Layer_C_Mag; Entity GroupsOfNodesOf[ Cut_C_Mag ]; }
      ElseIf(CutType == 0)
        { Name sc; NameOfCoef Uc; Function BF_GroupOfEdges;
          Support Vol_C_Mag;
          Entity GroupsOfEdgesOf[ Cut_C_Mag, InSupport Layer_C_Mag ]; }
      Else
        { Name sc; NameOfCoef Uc; Function BF_GroupOfEdges;
          Support Vol_C_Mag; Entity GroupsOfEdgesOf[ Cut_C_Mag ]; }
      EndIf
    }
    GlobalQuantity {
      { Name Voltage; Type AliasOf; NameOfCoef Uc; }
      { Name Current; Type AssociatedWith; NameOfCoef Uc; }
    }
    Constraint {
      { NameOfCoef vn; EntityType NodesOf;
        NameOfConstraint ElectricScalarPotential; }
      { NameOfCoef Current; EntityType GroupsOfEdgesOf;
        NameOfConstraint Current_a; }
      { NameOfCoef Voltage; EntityType GroupsOfEdgesOf;
        NameOfConstraint Voltage_a; }
    }
  }
}

Formulation {
  // h-phi formulation: Faraday's law "curl e + Dt b = 0" is tested with the
  // functions of "Hcurl_h_Mag", with "e = rho curl h" in the conductors and
  // "b = mu h". The test with the global functions leaves a boundary term, the
  // voltage times the test current: the "GlobalTerm" on the cuts.
  { Name MagDyn_h; Type FemEquation;
    Quantity {
      { Name h; Type Local; NameOfSpace Hcurl_h_Mag; }
      { Name I; Type Global; NameOfSpace Hcurl_h_Mag [Current]; }
      { Name U; Type Global; NameOfSpace Hcurl_h_Mag [Voltage]; }
    }
    Equation {
      Integral { DtDof[ mu[] * Dof{h}, {h} ]; In Vol_Mag; }
      Integral { [ rho[] * Dof{d h}, {d h} ]; In Vol_C_Mag; }
      GlobalTerm { [ -Dof{U}, {I} ]; In Cut_Air_Mag; }
    }
  }

  // a-v formulation, as in tutorial 8, with "e = -Dt a - ur": the test of
  // "div j = 0" with the global functions gives the currents.
  { Name MagDyn_a; Type FemEquation;
    Quantity {
      { Name a; Type Local; NameOfSpace Hcurl_a_Mag; }
      { Name ur; Type Local; NameOfSpace Hcurl_u_Mag; }
      { Name I; Type Global; NameOfSpace Hcurl_u_Mag [Current]; }
      { Name U; Type Global; NameOfSpace Hcurl_u_Mag [Voltage]; }
    }
    Equation {
      Integral { [ nu[] * Dof{d a}, {d a} ]; In Vol_Mag; }
      Integral { DtDof[ sigma[] * Dof{a}, {a} ]; In Vol_C_Mag; }
      Integral { [ sigma[] * Dof{ur}, {a} ]; In Vol_C_Mag; }
      Integral { DtDof[ sigma[] * Dof{a}, {ur} ]; In Vol_C_Mag; }
      Integral { [ sigma[] * Dof{ur}, {ur} ]; In Vol_C_Mag; }
      GlobalTerm { [ -Dof{I}, {U} ]; In Cut_C_Mag; }
    }
  }
}

Resolution {
  { Name Mag;
    System {
      If(FormulationType == 0)
        { Name A; NameOfFormulation MagDyn_h; Type Complex; Frequency f; }
      Else
        { Name A; NameOfFormulation MagDyn_a; Type Complex; Frequency f; }
      EndIf
    }
    Operation {
      // (More work space for MUMPS, needed by the real form of the h-phi
      // system when GetDP is built with a real-valued PETSc.)
      SetGlobalSolverOptions["-mat_mumps_icntl_14 100"];
      Generate[A]; Solve[A]; SaveSolution[A];
    }
  }
}

PostProcessing {
  { Name MagDyn_h; NameOfFormulation MagDyn_h;
    Quantity {
      { Name h; Value { Term { [ {h} ]; In Vol_Mag; } } }
      { Name b; Value { Term { [ mu[] * {h} ]; In Vol_Mag; } } }
      { Name j; Value { Term { [ {d h} ]; In Vol_C_Mag; } } }
      // Time average of the Joule losses:
      { Name JouleLosses; Value { Integral {
            [ 0.5 * rho[] * SquNorm[{d h}] ]; In Vol_C_Mag; } } }
      { Name U; Value { Term { [ {U} ]; In Cut_Air_Mag; } } }
      { Name I; Value { Term { [ {I} ]; In Cut_Air_Mag; } } }
      { Name NormI; Value { Term { [ Norm[{I}] ]; In Cut_Air_Mag; } } }
      // Resistance and inductance seen from the source:
      { Name R; Value { Term { [ Re[{U} / {I}] ]; In Cut_Air_Mag; } } }
      { Name L; Value { Term { [ Im[{U} / {I}] / (2 * Pi * f) ];
            In Cut_Air_Mag; } } }
    }
  }
  { Name MagDyn_a; NameOfFormulation MagDyn_a;
    Quantity {
      { Name a; Value { Term { [ {a} ]; In Vol_Mag; } } }
      { Name b; Value { Term { [ {d a} ]; In Vol_Mag; } } }
      { Name j; Value { Term { [ -sigma[] * (Dt[{a}] + {ur}) ];
            In Vol_C_Mag; } } }
      { Name JouleLosses; Value { Integral {
            [ 0.5 * sigma[] * SquNorm[Dt[{a}] + {ur}] ]; In Vol_C_Mag; } } }
      { Name U; Value { Term { [ {U} ]; In Cut_C_Mag; } } }
      { Name I; Value { Term { [ {I} ]; In Cut_C_Mag; } } }
      { Name NormI; Value { Term { [ Norm[{I}] ]; In Cut_C_Mag; } } }
      { Name R; Value { Term { [ Re[{U} / {I}] ]; In Cut_C_Mag; } } }
      { Name L; Value { Term { [ Im[{U} / {I}] / (2 * Pi * f) ];
            In Cut_C_Mag; } } }
    }
  }
}

// The same quantities are defined for both formulations, so that a single
// "PostOperation" serves both. The sign of the current of the tube depends on
// the arbitrary orientation of its cut: only its norm is sent to the "Output"
// panel.
PostOperation {
  { Name Map;
    If(FormulationType == 0)
      NameOfPostProcessing MagDyn_h;
    Else
      NameOfPostProcessing MagDyn_a;
    EndIf
    Operation {
      Print[ b, OnElementsOf Vol_Mag, File "b.pos" ];
      Print[ j, OnElementsOf Vol_C_Mag, File "j.pos" ];
      Echo[ "Coil", Format Table, File "UI.txt" ];
      Print[ U, OnRegion Cut_Coil, Format FrequencyTable, File > "UI.txt" ];
      Print[ I, OnRegion Cut_Coil, Format FrequencyTable, File > "UI.txt" ];
      Echo[ "Tube", Format Table, File > "UI.txt" ];
      Print[ U, OnRegion Cut_Tube, Format FrequencyTable, File > "UI.txt" ];
      Print[ I, OnRegion Cut_Tube, Format FrequencyTable, File > "UI.txt" ];
      Print[ R, OnRegion Cut_Coil, Format Table, File "",
        SendToServer "}Output/0Resistance [Ohm]"{0} ];
      Print[ L, OnRegion Cut_Coil, Format Table, File "",
        SendToServer "}Output/1Inductance [H]"{0} ];
      Print[ NormI, OnRegion Cut_Tube, Format Table, File "",
        SendToServer "}Output/2Current in the tube [A]"{0} ];
      Print[ JouleLosses[Coil], OnGlobal, Format Table, File "",
        SendToServer "}Output/3Losses in the coil [W]"{0} ];
      Print[ JouleLosses[Tube], OnGlobal, Format Table, File "",
        SendToServer "}Output/4Losses in the tube [W]"{0} ];
    }
  }
}
