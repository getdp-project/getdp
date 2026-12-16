// Integrals of integral quantities in a PostProcessing, printed OnGlobal and
// OnRegion (they stopped with an error). The current density j = 1 +
// x, along z, is projected on the elements of a square conductor, and its field
// h is an integral quantity (Biot-Savart law), also with Dof{j} (hD). b is h
// projected on the elements with the integration rule of the integrals: it is
// constant in each element, so that its integral is the one of h.

Group { Conductor = Region[1]; }

Function {
  js[] = Vector[0, 0, 1 + X[]];
  Same[] = Norm[$1 - $2] <= 1e-10 * Norm[$2];
}

Jacobian { { Name Vol; Case { { Region All; Jacobian Vol; } } } }

Integration {
  { Name Field; Case { { Type Gauss;
        Case { { GeoElement Triangle; NumberOfPoints 4; } } } } }
  // (another rule for the source: its points are not those of the field)
  { Name Source; Case { { Type Gauss;
        Case { { GeoElement Triangle; NumberOfPoints 3; } } } } }
}

FunctionSpace {
  { Name CurrentDensity; Type Vector;
    BasisFunction {
      { Name sz; NameOfCoef jz; Function BF_VolumeZ;
        Support Conductor; Entity VolumesOf[All]; }
    }
  }
  { Name Field; Type Vector;
    BasisFunction {
      { Name sx; NameOfCoef bx; Function BF_VolumeX;
        Support Conductor; Entity VolumesOf[All]; }
      { Name sy; NameOfCoef by; Function BF_VolumeY;
        Support Conductor; Entity VolumesOf[All]; }
    }
  }
}

Formulation {
  { Name CurrentDensity; Type FemEquation;
    Quantity { { Name j; Type Local; NameOfSpace CurrentDensity; } }
    Equation {
      Integral { [ Dof{j}, {j} ];
        In Conductor; Jacobian Vol; Integration Field; }
      Integral { [ -js[], {j} ];
        In Conductor; Jacobian Vol; Integration Field; }
    }
  }
  { Name Field; Type FemEquation;
    Quantity {
      { Name b; Type Local; NameOfSpace Field; }
      { Name j; Type Local; NameOfSpace CurrentDensity; }
      { Name h; Type Integral; [ {j} /\ BiotSavart[]{2} ];
        In Conductor; Jacobian Vol; Integration Source; }
      { Name hD; Type Integral; [ Dof{j} /\ BiotSavart[]{2} ];
        In Conductor; Jacobian Vol; Integration Source; }
    }
    Equation {
      Integral { [ Dof{b}, {b} ];
        In Conductor; Jacobian Vol; Integration Field; }
      Integral { [ -{h}, {b} ];
        In Conductor; Jacobian Vol; Integration Field; }
    }
  }
}

PostProcessing {
  { Name Field; NameOfFormulation Field; NameOfSystem B;
    Quantity {
      { Name B; Value { Integral { [ {b} ];
            In Conductor; Jacobian Vol; Integration Field; } } }
      { Name H; Value { Integral { [ {h} ];
            In Conductor; Jacobian Vol; Integration Field; } } }
      { Name HD; Value { Integral { [ {hD} ];
            In Conductor; Jacobian Vol; Integration Field; } } }
      // (with a local quantity, before and after the integral quantity)
      { Name S; Value {
          Integral { [ {b} ];
            In Conductor; Jacobian Vol; Integration Field; }
          Integral { [ {h} ];
            In Conductor; Jacobian Vol; Integration Field; }
          Integral { [ {b} ];
            In Conductor; Jacobian Vol; Integration Field; } } }
    }
  }
}

PostOperation {
  { Name Field; NameOfPostProcessing Field;
    Operation {
      Print[ B[Conductor], OnGlobal, Format Table, File "integrals.txt",
        StoreInVariable $intB ];
      Print[ H[Conductor], OnGlobal, Format Table, File >> "integrals.txt",
        StoreInVariable $intH ];
      Print[ HD[Conductor], OnGlobal, Format Table, File >> "integrals.txt",
        StoreInVariable $intHD ];
      Print[ H, OnRegion Conductor, Format Table, File >> "integrals.txt",
        StoreInVariable $intHR ];
      Print[ S[Conductor], OnGlobal, Format Table, File >> "integrals.txt",
        StoreInVariable $intS ];
    }
  }
}

Resolution {
  { Name Run;
    System {
      { Name J; NameOfFormulation CurrentDensity; }
      { Name B; NameOfFormulation Field; }
    }
    Operation {
      Generate[J]; Solve[J]; SaveSolution[J];
      Generate[B]; Solve[B]; SaveSolution[B];
      PostOperation[Field];
      Test[Norm[$intB] > 1e-6]{}{
        Error["No field to compare with"]; }
      Test[Same[$intH, $intB] && Same[$intHD, $intB] && Same[$intHR, $intB]]{}{
        Error["Wrong integral of an integral quantity"]; }
      Test[Same[$intS, 3 * $intB]]{}{
        Error["Wrong sum of integrals of local and integral quantities"]; }
    }
  }
}
