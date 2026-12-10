// div(sigma grad v) = 0 with sigma = exp(x), between two electrodes (x = 0 at
// potential 1, x = 1 at potential 0, global quantities with BF_GroupOfNodes),
// with the functions of BF_H1Legendre of order p on all the entities but those
// of the electrodes (Entity Auto[All, Not Electrodes]); the current is
// 1 / (1 - 1/e) = 1.58197670686933
DefineConstant[ p = 2, dim = 2 ];
Include "legendre_common.pro";
Group {
  Electrodes = Region[{Left, Right}];
  DomV = Region[{Omega, Electrodes}];
}
Function {
  sigma[] = Exp[X[]];
  vex[] = (Exp[-X[]] - Exp[-1]) / (1 - Exp[-1]);
}
Constraint {
  { Name V; Case { { Region Left; Value 1; } { Region Right; Value 0; } } }
}
FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name s; NameOfCoef u; Function BF_H1Legendre; Order p;
        Support DomV; Entity Auto[All, Not Electrodes]; }
      { Name sg; NameOfCoef ug; Function BF_GroupOfNodes;
        Support DomV; Entity GroupsOfNodesOf[Electrodes]; }
    }
    GlobalQuantity {
      { Name U; Type AliasOf; NameOfCoef ug; }
      { Name I; Type AssociatedWith; NameOfCoef ug; }
    }
    Constraint {
      { NameOfCoef U; EntityType GroupsOfNodesOf; NameOfConstraint V; }
    }
  }
}
Formulation {
  { Name F; Type FemEquation;
    Quantity {
      { Name v; Type Local; NameOfSpace H; }
      { Name U; Type Global; NameOfSpace H [U]; }
      { Name I; Type Global; NameOfSpace H [I]; }
    }
    Equation {
      Integral { [ sigma[] * Dof{d v}, {d v} ]; In Omega; Jacobian Vol; Integration I; }
      GlobalTerm { [ -Dof{I}, {U} ]; In Electrodes; }
    }
  }
}
Resolution {
  { Name R; System { { Name A; NameOfFormulation F; } }
    Operation { Generate[A]; Solve[A]; SaveSolution[A]; } }
}
PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name ev; Value { Integral { [ SquNorm[{v} - vex[]] ]; In Omega; Jacobian Vol; Integration I; } } }
      { Name I; Value { Term { [ {I} ]; In Left; } } }
    }
  }
}
PostOperation {
  { Name P; NameOfPostProcessing P;
    Operation {
      Print[ ev[Omega], OnGlobal, Format Table, File "ev.txt" ];
      Print[ I, OnRegion Left, Format Table, File "I.txt" ];
    }
  }
}
