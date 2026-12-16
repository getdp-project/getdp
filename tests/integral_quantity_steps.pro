// The integral quantities of a source that changes and moves in time, on the
// mesh of integral_quantity_table.geo, against integrals computed without
// integral quantity (Integrals of a PostProcessing on the source, for fixed
// points P1 and P2 of the field):
//
// - in each time step, after the conductor has moved and the current density j
//   has changed: the values at P1 (in the general way) and at P2 (from the
//   table of the source) must be those of the new position and of the new j;
// - in the resolution Steps, run after Run, all the time steps in one Print:
//   there is a table per step;
// - the same quantity with and without Dof in an integral quantity;
// - an integral quantity in the coefficient of a term with the Dof of another
//   one, whose loop on the source it must not change.
//
// (The comparisons are written so that they fail with NaN.)

DefineConstant[ Cplx = 0 ];

Group { Cond = Region[1]; Air = Region[2]; Domain = Region[{Cond, Air}]; }

Function {
  js[] = Vector[0, 0, $Time * (1 + X[] + 2 * Y[]) + $Time^2];
  x_1 = 0.63; y_1 = 0.41;
  x_2 = -0.57; y_2 = 0.36;
  // Laplace[]{2} between the current point and P1 or P2
  For p In {1:2}
    G~{p}[] = -1 / (4 * Pi) * Log[(X[] - x~{p})^2 + (Y[] - y~{p})^2];
  EndFor
  // 0 if a and b are the same, 1 otherwise
  Differ[] = (Norm[$1 - $2] <= 1e-10 * Norm[$2]) ? 0 : 1;
}

Jacobian { { Name Vol; Case { { Region All; Jacobian Vol; } } } }

Integration {
  { Name One; Case { { Type Gauss;
        Case { { GeoElement Triangle; NumberOfPoints 1; } } } } }
  { Name Source; Case { { Type Gauss;
        Case { { GeoElement Triangle; NumberOfPoints 3; } } } } }
}

FunctionSpace {
  For i In {1:2}
    { Name J~{i}; Type Vector;
      BasisFunction { { Name sz; NameOfCoef jz; Function BF_VolumeZ;
          Support Cond; Entity VolumesOf[All]; } }
    }
    { Name U~{i}; Type Scalar;
      BasisFunction { { Name s; NameOfCoef u; Function BF_Volume;
          Support Domain; Entity VolumesOf[All]; } }
    }
    { Name V~{i}; Type Scalar;
      BasisFunction { { Name s; NameOfCoef v; Function BF_Volume;
          Support Domain; Entity VolumesOf[All]; } }
    }
  EndFor
}

Formulation {
  { Name J; Type FemEquation;
    Quantity {
      { Name j; Type Local; NameOfSpace J_1; }
      { Name a; Type Integral; [ CompZ[{j}] * Laplace[]{2} ];
        In Cond; Jacobian Vol; Integration Source; }
      { Name aG; Type Integral; [ (CompZ[{j}] + 0 * X[]) * Laplace[]{2} ];
        In Cond; Jacobian Vol; Integration Source; }
      // (the same quantity with and without Dof)
      { Name q; Type Integral; [ CompZ[{j}] * CompZ[Dof{j}] * Laplace[]{2} ];
        In Cond; Jacobian Vol; Integration Source; }
    }
    Equation {
      Integral { [ Dof{j}, {j} ]; In Cond; Jacobian Vol; Integration One; }
      Integral { [ -js[], {j} ]; In Cond; Jacobian Vol; Integration One; }
    }
  }
  // u = X[] int(j2 G), with the integral quantity a times 0 in the coefficient
  // (computed in the general way in U_1, from its table in U_2), and the same
  // without it (v)
  For i In {1:2}
    { Name U~{i}; Type FemEquation;
      Quantity {
        { Name j; Type Local; NameOfSpace J_1; }
        { Name j2; Type Local; NameOfSpace J_2; }
        { Name u; Type Local; NameOfSpace U~{i}; }
        { Name v; Type Local; NameOfSpace V~{i}; }
        { Name b; Type Integral; [ CompZ[Dof{j2}] * Laplace[]{2} ];
          In Cond; Jacobian Vol; Integration Source; }
        If(i == 1)
          { Name a; Type Integral; [ (CompZ[{j}] + 0 * X[]) * Laplace[]{2} ];
            In Cond; Jacobian Vol; Integration Source; }
        Else
          { Name a; Type Integral; [ CompZ[{j}] * Laplace[]{2} ];
            In Cond; Jacobian Vol; Integration Source; }
        EndIf
      }
      Equation {
        Integral { [ Dof{j2}, {j2} ]; In Cond; Jacobian Vol; Integration One; }
        Integral { [ -js[], {j2} ]; In Cond; Jacobian Vol; Integration One; }
        Integral { [ Dof{u}, {u} ]; In Domain; Jacobian Vol; Integration One; }
        Integral { [ -(X[] + 0 * {a}) * Dof{b}, {u} ];
          In Domain; Jacobian Vol; Integration One; }
        Integral { [ Dof{v}, {v} ]; In Domain; Jacobian Vol; Integration One; }
        Integral { [ -X[] * Dof{b}, {v} ];
          In Domain; Jacobian Vol; Integration One; }
      }
    }
  EndFor
}

PostProcessing {
  { Name J; NameOfFormulation J; NameOfSystem J;
    Quantity {
      // (without integral quantity)
      For p In {1:2}
        { Name e~{p}; Value { Integral { [ CompZ[{j}] * G~{p}[] ];
              In Cond; Jacobian Vol; Integration Source; } } }
      EndFor
      { Name f_1; Value { Integral { [ CompZ[{j}]^2 * G_1[] ];
            In Cond; Jacobian Vol; Integration Source; } } }
      { Name a; Value { Term { [ {a} ]; In Domain; Jacobian Vol; } } }
      { Name q; Value { Term { [ {q} ]; In Domain; Jacobian Vol; } } }
      // at P1 and P2: 0 if a is right (the errors are counted in $bad)
      { Name da; Value { Term { [ $bad = $bad + ((X[] > 0) ?
                                    Differ[{a}, $e_1] : Differ[{a}, $e_2]) ];
            In Domain; Jacobian Vol; } } }
      // 0 if the table gives the integral of the general way
      { Name dT; Value { Term { [ Differ[{a}, {aG}] ];
            In Air; Jacobian Vol; } } }
    }
  }
  For i In {1:2}
    { Name U~{i}; NameOfFormulation U~{i}; NameOfSystem U~{i};
      Quantity {
        { Name d; Value { Term { [ Differ[{u}, {v}] ];
              In Domain; Jacobian Vol; } } }
      }
    }
  EndFor
}

PostOperation {
  { Name Exact; NameOfPostProcessing J; LastTimeStepOnly;
    Operation {
      For p In {1:2}
        Print[ e~{p}[Cond], OnGlobal, Format Table, File >> "e.txt",
          StoreInVariable $e~{p} ];
      EndFor
      Print[ f_1[Cond], OnGlobal, Format Table, File >> "e.txt",
        StoreInVariable $f_1 ];
    }
  }
  { Name Step; NameOfPostProcessing J; LastTimeStepOnly;
    Operation {
      Print[ a, OnPoint {x_1, y_1, 0}, Format Table, File >> "a.txt",
        StoreInVariable $a_1 ];
      Print[ q, OnPoint {x_1, y_1, 0}, Format Table, File >> "a.txt",
        StoreInVariable $q_1 ];
      // (P1, then P2)
      Print[ da, OnLine {{x_1, y_1, 0} {x_2, y_2, 0}} {1}, Format Table,
        File >> "da.txt" ];
    }
  }
  { Name AllSteps; NameOfPostProcessing J;
    Operation {
      Print[ a, OnElementsOf Air, Format Table, File "a_all.txt" ];
      Print[ dT, OnElementsOf Air, Format Table, File "dT.txt",
        StoreMaxInRegister 1 ];
    }
  }
  For i In {1:2}
    { Name U~{i}; NameOfPostProcessing U~{i}; LastTimeStepOnly;
      Operation {
        Print[ d, OnElementsOf Domain, Depth 0, Format Table,
          File Sprintf["u%g.txt", i], StoreMaxInRegister 2 ];
      }
    }
  EndFor
}

Macro Run
  InitSolution[J];
  TimeLoopTheta[0, 3, 1, 1] {
    ChangeOfCoordinates[ NodesOf[Cond], XYZ[] + Vector[0.04, 0.02, 0] ];
    Generate[J]; Solve[J]; SaveSolution[J];
    PostOperation[Exact];
    Evaluate[$bad = 0];
    PostOperation[Step];
    Test[Norm[$a_1 - $e_1] <= 1e-10 * Norm[$e_1] &&
         Norm[$q_1 - $f_1] <= 1e-10 * Norm[$f_1] && $bad <= 0.5]{}{
      Error["An integral quantity is not the integral on the source"]; }
  }
  For i In {1:2}
    Generate[U~{i}]; Solve[U~{i}]; SaveSolution[U~{i}];
    PostOperation[U~{i}];
    Test[#2 <= 0.5]{}{
      Error["Wrong integral quantity with Dof"]; }
  EndFor
Return

Resolution {
  { Name Run;
    System {
      If(Cplx)
        { Name J; NameOfFormulation J; Type Complex; }
        { Name U_1; NameOfFormulation U_1; Type Complex; }
        { Name U_2; NameOfFormulation U_2; Type Complex; }
      Else
        { Name J; NameOfFormulation J; }
        { Name U_1; NameOfFormulation U_1; }
        { Name U_2; NameOfFormulation U_2; }
      EndIf
    }
    Operation { Call Run; }
  }
  { Name Steps;
    System {
      If(Cplx)
        { Name J; NameOfFormulation J; Type Complex; }
      Else
        { Name J; NameOfFormulation J; }
      EndIf
    }
    Operation {
      ReadSolution[J]; // (the solutions of all the time steps)
      PostOperation[AllSteps];
      Test[#1 <= 0.5]{}{
        Error["Wrong integral quantity with several time steps"]; }
    }
  }
}
