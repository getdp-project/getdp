/* A GlobalTerm given on more regions than its global quantities, on the
   square of global_term_regions.geo:

   gmsh global_term_regions.geo -2
   getdp global_term_regions.pro -solve Check

   The potential is 0 on the bottom electrode and 1 on the top one, with unit
   conductivity: the charges (here the currents) of the electrodes are -1 and
   1. The GlobalTerm that gives them is written on a group with a third
   region, the right side, which is not an electrode: the global quantities
   do not exist there, and the term is nothing there (it was assembled once
   more in the equation of the electrode before it: the charge of the top
   electrode was 0.5). */

Group {
  Omega = Region[1];
  Electrodes = Region[{10, 11}];
  Boundaries = Region[{10, 11, 12}];
}

Constraint {
  { Name Potential;
    Case {
      { Region Region[10]; Value 0; }
      { Region Region[11]; Value 1; }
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
  { Name H; Type Form0;
    BasisFunction {
      { Name s; NameOfCoef v; Function BF_Node;
        Support Omega; Entity NodesOf[All, Not Electrodes]; }
      { Name f; NameOfCoef vf; Function BF_GroupOfNodes;
        Support Omega; Entity GroupsOfNodesOf[Electrodes]; }
    }
    GlobalQuantity {
      { Name U; Type AliasOf; NameOfCoef vf; }
      { Name Q; Type AssociatedWith; NameOfCoef vf; }
    }
    Constraint {
      { NameOfCoef U; EntityType GroupsOfNodesOf; NameOfConstraint Potential; }
    }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity {
      { Name v; Type Local; NameOfSpace H; }
      { Name U; Type Global; NameOfSpace H[U]; }
      { Name Q; Type Global; NameOfSpace H[Q]; }
    }
    Equation {
      Integral { [ Dof{d v}, {d v} ]; In Omega; Jacobian Vol; Integration Int; }
      GlobalTerm { [ -Dof{Q}, {U} ]; In Boundaries; }
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name Q; Value { Term { [ {Q} ]; In Electrodes; } } }
    }
  }
}

PostOperation {
  { Name P; NameOfPostProcessing P;
    Operation {
      Print[ Q, OnRegion Region[11], Format Table, StoreInVariable $Q,
        File "Q.txt" ];
    }
  }
}

Resolution {
  { Name Check;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      PostOperation[P];
      Test[Fabs[$Q - 1] > 1e-10] {
        Error["Wrong global quantity with a GlobalTerm on more regions"];
      }
    }
  }
}
