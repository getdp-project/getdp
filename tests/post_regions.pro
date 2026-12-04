/* The values per region of a post-processing (Print OnRegion and OnGlobal),
   with Integral and Term values (global quantities, constants), checked
   against the values that they must have: a value is computed over its
   regions, i.e. the regions of its In group, within the support of the Print
   (q[S]) and within the region of OnRegion; an Integral is integrated over
   them, a Term evaluated in each of them and summed (once if it has no
   In).

   getdp post_regions.pro -solve Check

   A quantity with a support (q[S]) printed on elements gives the integral over
   S on each element (e.g. a torque, shown on the elements of the air gap), as
   an Integral with Type Global (an older form) on the elements of its In
   group.

   The electrodes (post_regions.geo) have the voltages 3 and 5 and the
   length 1; the conductor has the area 1. */

Group {
  Omega = Region[1]; Electrode1 = Region[2]; Electrode2 = Region[4];
  Ground = Region[3];
  Electrodes = Region[{Electrode1, Electrode2}];
  Domain = Region[{Omega, Electrodes}];
}

Constraint {
  { Name V; Case { { Region Ground; Value 0; } } }
  { Name U; Case { { Region Electrode1; Value 3; } { Region Electrode2; Value 5; } } }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef vn; Function BF_Node;
        Support Omega; Entity NodesOf[All, Not Electrodes]; }
      { Name se; NameOfCoef ve; Function BF_GroupOfNodes;
        Support Omega; Entity GroupsOfNodesOf[Electrodes]; }
    }
    GlobalQuantity {
      { Name U; Type AliasOf; NameOfCoef ve; }
      { Name I; Type AssociatedWith; NameOfCoef ve; }
    }
    Constraint {
      { NameOfCoef vn; EntityType NodesOf; NameOfConstraint V; }
      { NameOfCoef U; EntityType GroupsOfNodesOf; NameOfConstraint U; }
    }
  }
}

Jacobian {
  { Name Vol; Case { { Region Domain; Jacobian Vol; } } }
  { Name Sur; Case { { Region Domain; Jacobian Sur; } } }
}

Integration {
  { Name Int; Case { { Type Gauss; Case {
    { GeoElement Triangle; NumberOfPoints 3; }
    { GeoElement Line; NumberOfPoints 2; } } } } }
}

Formulation {
  { Name EK; Type FemEquation;
    Quantity {
      { Name v; Type Local; NameOfSpace H; }
      { Name U; Type Global; NameOfSpace H[U]; }
      { Name I; Type Global; NameOfSpace H[I]; }
    }
    Equation {
      Integral { [ 2 * Dof{d v}, {d v} ]; In Omega; Jacobian Vol; Integration Int; }
      GlobalTerm { [ Dof{I}, {U} ]; In Electrodes; }
    }
  }
}

PostProcessing {
  { Name EK; NameOfFormulation EK;
    Quantity {
      // the voltage of each electrode
      { Name U; Value { Term { [ {U} ]; In Electrodes; } } }
      // a constant, everywhere
      { Name C; Value { Term { [ 1.9 ]; } } }
      // the length of the electrodes
      { Name L; Value {
          Integral { [ 1 ]; In Electrodes; Jacobian Sur; Integration Int; } } }
      // the length plus the voltage, in both orders
      { Name LU; Value {
          Integral { [ 1 ]; In Electrodes; Jacobian Sur; Integration Int; }
          Term { [ {U} ]; In Electrodes; } } }
      { Name UL; Value {
          Term { [ {U} ]; In Electrodes; }
          Integral { [ 1 ]; In Electrodes; Jacobian Sur; Integration Int; } } }
      // the length with Type Global, an older form of a support: the length of
      // all the electrodes, also in each of their elements
      { Name LG; Value {
          Integral { Type Global; [ 1 ]; In Electrodes; Jacobian Sur;
            Integration Int; } } }
      // the area plus the voltage
      { Name AU; Value {
          Integral { [ 1 ]; In Omega; Jacobian Vol; Integration Int; }
          Term { [ {U} ]; In Electrodes; } } }
    }
  }
}

PostOperation {
  { Name Values; NameOfPostProcessing EK;
    Operation {
      Print[ U, OnRegion Electrode2, Format Table, File "U.txt", StoreInVariable $U2 ];
      Print[ U, OnGlobal, Format Table, File > "U.txt", StoreInVariable $Uglob ];
      Print[ U[Electrodes], OnGlobal, Format Table, File > "U.txt", StoreInVariable $USup ];
      Print[ C, OnGlobal, Format Table, File "C.txt", StoreInVariable $Cglob ];
      Print[ C, OnRegion Electrode1, Format Table, File > "C.txt", StoreInVariable $C1 ];
      Print[ L[Electrodes], OnGlobal, Format Table, File "L.txt", StoreInVariable $LS ];
      Print[ L, OnRegion Electrode1, Format Table, File > "L.txt", StoreInVariable $L1 ];
      Print[ L[Electrode2], OnRegion Electrode1, Format Table, File > "L.txt",
        StoreInVariable $L21 ];
      Print[ LU[Electrodes], OnGlobal, Format Table, File "LU.txt", StoreInVariable $LUS ];
      Print[ UL[Electrodes], OnGlobal, Format Table, File > "LU.txt", StoreInVariable $ULS ];
      Print[ LU, OnRegion Electrode2, Format Table, File > "LU.txt", StoreInVariable $LU2 ];
      Print[ UL, OnRegion Electrode2, Format Table, File > "LU.txt", StoreInVariable $UL2 ];
      Print[ AU[Domain], OnGlobal, Format Table, File "AU.txt", StoreInVariable $AUS ];
      // a total on elements: with a support (in parallel, each rank prints its
      // own elements, the integral being computed by all the ranks before)
      Print[ L[Electrodes], OnElementsOf Electrodes, Format Table, File "LS.txt" ];
      Print[ L[Electrodes], OnElementsOf Electrodes, Format Table,
        File "LS_minmax.txt", StoreMinInRegister 3, StoreMaxInRegister 4 ];
      // the same with the older form
      Print[ LG, OnElementsOf Electrodes, Format Table, File "LG.txt" ];
      Print[ LG, OnElementsOf Electrodes, Format Table, File "LG_minmax.txt",
        StoreMinInRegister 1, StoreMaxInRegister 2 ];
    }
  }
}

Resolution {
  { Name Check;
    System { { Name A; NameOfFormulation EK; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      PostOperation[Values];
      Test[Fabs[$U2 - 5] > 1e-10] { Error["U OnRegion Electrode2 is not 5 (see the .txt files)"]; }
      Test[Fabs[$Uglob - 8] > 1e-10] { Error["U OnGlobal is not 8 (see the .txt files)"]; }
      Test[Fabs[$USup - 8] > 1e-10] { Error["U[Electrodes] OnGlobal is not 8 (see the .txt files)"]; }
      Test[Fabs[$Cglob - 1.9] > 1e-10] { Error["C OnGlobal is not 1.9 (see the .txt files)"]; }
      Test[Fabs[$C1 - 1.9] > 1e-10] { Error["C OnRegion is not 1.9 (see the .txt files)"]; }
      Test[Fabs[$LS - 2] > 1e-10] { Error["L[Electrodes] OnGlobal is not 2 (see the .txt files)"]; }
      Test[Fabs[$L1 - 1] > 1e-10] { Error["L OnRegion Electrode1 is not 1 (see the .txt files)"]; }
      Test[Fabs[$L21] > 1e-10] { Error["L[Electrode2] OnRegion Electrode1 is not 0 (see the .txt files)"]; }
      Test[Fabs[$LUS - 10] > 1e-10] { Error["LU[Electrodes] OnGlobal is not 10 (see the .txt files)"]; }
      Test[Fabs[$ULS - 10] > 1e-10] { Error["UL[Electrodes] OnGlobal is not 10 (see the .txt files)"]; }
      Test[Fabs[$LU2 - 6] > 1e-10] { Error["LU OnRegion Electrode2 is not 6 (see the .txt files)"]; }
      Test[Fabs[$UL2 - 6] > 1e-10] { Error["UL OnRegion Electrode2 is not 6 (see the .txt files)"]; }
      Test[Fabs[$AUS - 9] > 1e-10] { Error["AU[Domain] OnGlobal is not 9 (see the .txt files)"]; }
      Test[Fabs[#3 - 2] > 1e-10 || Fabs[#4 - 2] > 1e-10] {
        Error["L[Electrodes] OnElementsOf Electrodes is not 2 (see the .txt files)"]; }
      Test[Fabs[#1 - 2] > 1e-10 || Fabs[#2 - 2] > 1e-10] {
        Error["LG OnElementsOf Electrodes is not 2 (see the .txt files)"]; }
    }
  }
}
