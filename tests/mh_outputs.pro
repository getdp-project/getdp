/* Outputs of a multi-harmonic solution, on the mesh of line_search.geo:

   getdp mh_outputs.pro -msh line_search.msh -solve R

   With the frequencies 1 and 2 Hz, u = 1 + 2 j at 1 Hz and 3 + 4 j at 2 Hz
   everywhere (u(t) = cos 2 pi t - 2 sin 2 pi t + 3 cos 4 pi t - 4 sin 4 pi t,
   i.e. 4, -5, 2, -1, 4 at t = 0, 1/4, 1/2, 3/4, 1), and two global quantities
   I1 and I2 coupled by I1 + I2 = 1, I2 = I1 / 2, I2 having no harmonics at 2
   Hz (FrequencySpectrum, DofsFrequencySpectrum): I1 = 2/3 and I2 = 1/3 at 1
   Hz, I1 = 1 and I2 = 0 at 2 Hz (the harmonics left out stayed coupled). A
   third one, I3, also without harmonics at 2 Hz, has the equation dI3/dt = 1,
   whose own term is imaginary: I3 = -j / (2 Pi) at 1 Hz and 0 at 2 Hz.
   The files written:

   - mh_outputs_tt.txt: u in time on the elements (TimeTable), at both nodes
     of each element (only the first one was written);
   - mh_outputs_gp.txt: u in time at a point (Gnuplot; the first harmonic was
     lost);
   - mh_outputs_f.txt: I1 with its frequencies (FrequencyTable; each was
     labelled with the first one);
   - mh_outputs.pos: u in time in a list-based view (the instants were the
     time of the solution);
   - mh_outputs_I.txt: I1, I2 and I3.

   getdp mh_outputs.pro -msh line_search.msh -solve ReadOne

   then reads the solution in a system with the frequency 1 Hz only, and
   writes u on the elements, I1, I2 and I3 in mh_outputs_read.txt (the
   solution with more frequencies than the system was read as it is, mixing
   the unknowns). */

Group {
  L = Region[{1}];
  Loop = Region[{100}]; // (not in the mesh)
}

Function {
  Frequencies() = {1, 2};
}

Jacobian {
  { Name J; Case { { Region All; Jacobian Lin; } } }
}

Integration {
  { Name I; Case { { Type Gauss; Case { { GeoElement Line; NumberOfPoints 2; } } } } }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node; Support L; Entity NodesOf[All]; }
    }
  }
  { Name H1; Type Scalar;
    BasisFunction {
      { Name s; NameOfCoef i1; Function BF_Region; Support Loop; Entity Loop; }
    }
    GlobalQuantity { { Name I1; Type AliasOf; NameOfCoef i1; } }
  }
  { Name H2; Type Scalar;
    BasisFunction {
      { Name s; NameOfCoef i2; Function BF_Region; Support Loop; Entity Loop; }
    }
    GlobalQuantity { { Name I2; Type AliasOf; NameOfCoef i2; } }
  }
  { Name H3; Type Scalar;
    BasisFunction {
      { Name s; NameOfCoef i3; Function BF_Region; Support Loop; Entity Loop; }
    }
    GlobalQuantity { { Name I3; Type AliasOf; NameOfCoef i3; } }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity {
      { Name u; Type Local; NameOfSpace H; }
      { Name I1; Type Global; NameOfSpace H1 [I1]; }
      // (the frequencies that I2 does not have)
      { Name I2; Type Global; NameOfSpace H2 [I2]; FrequencySpectrum {2}; }
      { Name I3; Type Global; NameOfSpace H3 [I3]; FrequencySpectrum {2}; }
    }
    Equation {
      Galerkin { [ Dof{u}, {u} ]; In L; Jacobian J; Integration I; }
      Galerkin { [ -Complex[1, 2, 3, 4], {u} ]; In L; Jacobian J; Integration I; }
      GlobalTerm { [ Dof{I1}, {I1} ]; In Loop; }
      GlobalTerm { [ Dof{I2}, {I1} ]; In Loop; }
      GlobalTerm { [ -1, {I1} ]; In Loop; }
      GlobalTerm { [ Dof{I2}, {I2} ]; In Loop; }
      GlobalTerm { [ -0.5 * Dof{I1}, {I2} ]; In Loop; }
      GlobalTerm { DtDof[ Dof{I3}, {I3} ]; In Loop; }
      GlobalTerm { [ -1, {I3} ]; In Loop; }
    }
  }
}

Resolution {
  { Name R;
    System { { Name A; NameOfFormulation F; Type Complex; Frequency Frequencies(); } }
    Operation {
      DofsFrequencySpectrum[A];
      Generate[A]; Solve[A]; SaveSolution[A];
      PostOperation[P];
    }
  }
  { Name ReadOne;
    System { { Name A; NameOfFormulation F; Type Complex; Frequency 1; } }
    Operation {
      ReadSolution[A];
      PostOperation[PRead];
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name u; Value { Term { [ {u} ]; In L; Jacobian J; } } }
      { Name I1; Value { Term { [ {I1} ]; In Loop; } } }
      { Name I2; Value { Term { [ {I2} ]; In Loop; } } }
      { Name I3; Value { Term { [ {I3} ]; In Loop; } } }
    }
  }
}

PostOperation {
  { Name P; NameOfPostProcessing P;
    Operation {
      Print[ u, OnElementsOf L, Format TimeTable, HarmonicToTime 5,
             File "mh_outputs_tt.txt" ];
      Print[ u, OnPoint {0.5, 0, 0}, Format Gnuplot, HarmonicToTime 5,
             File "mh_outputs_gp.txt" ];
      Print[ I1, OnRegion Loop, Format FrequencyTable, File "mh_outputs_f.txt" ];
      Print[ u, OnElementsOf L, Format GmshParsed, HarmonicToTime 5,
             File "mh_outputs.pos" ];
      Print[ I1, OnRegion Loop, Format Table, File "mh_outputs_I.txt" ];
      Print[ I2, OnRegion Loop, Format Table, File >> "mh_outputs_I.txt" ];
      Print[ I3, OnRegion Loop, Format Table, File >> "mh_outputs_I.txt" ];
    }
  }
  { Name PRead; NameOfPostProcessing P;
    Operation {
      Print[ u, OnElementsOf L, Format Table, File "mh_outputs_read.txt" ];
      Print[ I1, OnRegion Loop, Format Table, File >> "mh_outputs_read.txt" ];
      Print[ I2, OnRegion Loop, Format Table, File >> "mh_outputs_read.txt" ];
      Print[ I3, OnRegion Loop, Format Table, File >> "mh_outputs_read.txt" ];
    }
  }
}
