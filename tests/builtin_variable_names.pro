// Run-time variables stored with the name of a built-in value ($Z, $V, $B):
// they cannot be read in expressions, where the name gives the built-in value,
// and a warning tells so (#246). With another name ($z) the value stored is
// read.

Group { Omega = Region[1]; }

Jacobian { { Name Vol; Case { { Region All; Jacobian Vol; } } } }

Integration {
  { Name I; Case { { Type Gauss;
        Case { { GeoElement Triangle; NumberOfPoints 3; } } } } }
}

FunctionSpace {
  { Name U; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node;
        Support Omega; Entity NodesOf[All]; }
    }
  }
}

Formulation {
  { Name U; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace U; } }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Omega; Jacobian Vol; Integration I; }
      Integral { [ -2, {u} ]; In Omega; Jacobian Vol; Integration I; }
    }
  }
}

PostProcessing {
  { Name U; NameOfFormulation U;
    Quantity {
      { Name Int; Value { Integral { [ {u} ];
            In Omega; Jacobian Vol; Integration I; } } }
    }
  }
}

PostOperation {
  { Name U; NameOfPostProcessing U;
    Operation {
      Print[ Int[Omega], OnGlobal, Format Table, File "int.txt",
        StoreInVariable $Z ];
      Print[ Int[Omega], OnGlobal, Format Table, File >> "int.txt",
        StoreInVariable $z ];
    }
  }
}

Resolution {
  { Name Run;
    System { { Name A; NameOfFormulation U; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      GetNormSolution[A, $B];
      Evaluate[ $V = 3 ];
      PostOperation[U];
      // (the integral of 2 on a square of side 1)
      Test[Abs[$z - 2] < 1e-8 && $Z == 0]{}{
        Error["Wrong value of a run-time or of a built-in variable"]; }
    }
  }
}
