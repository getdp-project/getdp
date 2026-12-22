/* HarmonicToTime in mesh-based views, at two frequencies set in a loop by
   SetFrequency: the instants of each view span one period of its own
   frequency (0 to 0.5 s at 2 Hz, 0 to 0.25 s at 4 Hz), and the values are
   Re[u] cos(wt) - Im[u] sin(wt); then a smoothed view of the two steps, which
   only has the last one (0 to 0.25 s); then, with Real, a real solution, which
   has no instants: HarmonicToTime is ignored (with a warning)

   getdp harmonic_to_time.pro -msh harmonic_to_time.msh -solve R
   getdp harmonic_to_time.pro -msh harmonic_to_time.msh -solve Real */

Group {
  Omega = Region[1];
  Left = Region[2];
}

Constraint {
  { Name u; Case { { Region Left; Value 1; } } }
}

Jacobian { { Name Vol; Case { { Region All; Jacobian Vol; } } } }

Integration {
  { Name I; Case { { Type Gauss; Case {
    { GeoElement Triangle; NumberOfPoints 3; } } } } }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node; Support Omega;
        Entity NodesOf[All]; }
    }
    Constraint { { NameOfCoef un; EntityType NodesOf; NameOfConstraint u; } }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{d u}, {d u} ]; In Omega; Jacobian Vol; Integration I; }
      Integral { DtDof [ Dof{u}, {u} ]; In Omega; Jacobian Vol;
        Integration I; }
    }
  }
  { Name Static; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{d u}, {d u} ]; In Omega; Jacobian Vol; Integration I; }
      Integral { [ Dof{u}, {u} ]; In Omega; Jacobian Vol; Integration I; }
    }
  }
}

Resolution {
  { Name R;
    System { { Name A; NameOfFormulation F; Type Complex; Frequency 2; } }
    Operation {
      For i In {1:2}
        SetTimeStep[i];
        SetFrequency[A, 2 * i];
        Generate[A]; Solve[A]; SaveSolution[A];
        PostOperation[Map~{i}];
      EndFor
      PostOperation[Smoothed];
    }
  }
  { Name Real;
    System { { Name A; NameOfFormulation Static; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      PostOperation[MapReal];
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name u; Value { Term { [ {u} ]; In Omega; Jacobian Vol; } } }
    }
  }
  { Name PReal; NameOfFormulation Static;
    Quantity {
      { Name u; Value { Term { [ {u} ]; In Omega; Jacobian Vol; } } }
    }
  }
}

PostOperation {
  { Name Smoothed; NameOfPostProcessing P;
    Operation {
      Print[ u, OnElementsOf Omega, HarmonicToTime 3, Smoothing,
        File "u_smoothed.pos" ];
    }
  }
  { Name MapReal; NameOfPostProcessing PReal;
    Operation {
      Print[ u, OnElementsOf Omega, HarmonicToTime 3, File "u_real.pos" ];
      Print[ u, OnElementsOf Omega, HarmonicToTime 3, Format Table,
        File "u_real.txt" ];
    }
  }
}

For i In {1:2}
  PostOperation {
    { Name Map~{i}; NameOfPostProcessing P;
      Operation {
        Print[ u, OnElementsOf Omega, HarmonicToTime 3, LastTimeStepOnly,
          File Sprintf("u_%g.pos", i) ];
      }
    }
  }
EndFor
