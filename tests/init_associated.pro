/* An initial value for a global quantity associated with a fixed one, on the
   square of link_floquet.geo:

   getdp init_associated.pro -msh link_floquet.msh -solve Check

   The potentials of the left and right sides are 0 and 1, and the charge of
   the right side has the initial value 5 (Init): it is still the unknown
   associated with the fixed potential, and is found to be 1 (it had no
   equation: the system was singular). getdp stops with an error if the initial
   value or the charges are wrong. */

Group {
  Omega = Region[1];
  Left = Region[10];
  Right = Region[11];
  Electrodes = Region[{Left, Right}];
}

Constraint {
  { Name Potential;
    Case {
      { Region Left; Value 0; }
      { Region Right; Value 1; }
    }
  }
  { Name Charge;
    Case { { Region Right; Type Init; Value 5; } }
  }
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Vol; } } }
}

Integration {
  { Name Int; Case { { Type Gauss; Case {
          { GeoElement Triangle; NumberOfPoints 1; } } } } }
}

FunctionSpace {
  { Name Hgrad; Type Form0;
    BasisFunction {
      { Name s; NameOfCoef v; Function BF_Node; Support Omega;
        Entity NodesOf[All, Not Electrodes]; }
      { Name f; NameOfCoef vf; Function BF_GroupOfNodes; Support Omega;
        Entity GroupsOfNodesOf[Electrodes]; }
    }
    GlobalQuantity {
      { Name U; Type AliasOf; NameOfCoef vf; }
      { Name Q; Type AssociatedWith; NameOfCoef vf; }
    }
    Constraint {
      { NameOfCoef U; EntityType Region; NameOfConstraint Potential; }
      { NameOfCoef Q; EntityType Region; NameOfConstraint Charge; }
    }
  }
}

Formulation {
  { Name Electrostatics; Type FemEquation;
    Quantity {
      { Name v; Type Local; NameOfSpace Hgrad; }
      { Name U; Type Global; NameOfSpace Hgrad[U]; }
      { Name Q; Type Global; NameOfSpace Hgrad[Q]; }
    }
    Equation {
      Integral { [ Dof{d v}, {d v} ]; In Omega; Jacobian Vol; Integration Int; }
      GlobalTerm { [ -Dof{Q}, {U} ]; In Electrodes; }
    }
  }
}

Resolution {
  { Name Check;
    System { { Name A; NameOfFormulation Electrostatics; } }
    Operation {
      InitSolution[A];
      PostOperation[Initial];
      Generate[A]; Solve[A]; SaveSolution[A];
      PostOperation[Final];
      Test[Fabs[#1 - 5] > 1e-10 || Fabs[#2 + 1] > 1e-10 ||
        Fabs[#3 - 1] > 1e-10] {
        Error["Wrong charges with an initial value"];
      }
    }
  }
}

PostProcessing {
  { Name Charges; NameOfFormulation Electrostatics;
    Quantity {
      { Name Q; Value { Term { [ {Q} ]; In Electrodes; } } }
    }
  }
}

PostOperation {
  { Name Initial; NameOfPostProcessing Charges;
    Operation {
      Print[ Q, OnRegion Right, Format Table, StoreInRegister 1 ];
    }
  }
  { Name Final; NameOfPostProcessing Charges;
    Operation {
      Print[ Q, OnRegion Left, Format Table, StoreInRegister 2 ];
      Print[ Q, OnRegion Right, Format Table, StoreInRegister 3 ];
      Print[ Q, OnRegion Electrodes, Format Table,
        File "init_associated.txt" ];
    }
  }
}
