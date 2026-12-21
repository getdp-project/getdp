/* CopyDegreesOfFreedom: 5 numbers for each degree of freedom, also for a fixed
   value that waits for a pre-resolution and has an associated unknown (type
   6), on the mesh of time_reduction.geo:

   getdp copy_dofs.pro -msh time_reduction.msh -solve R

   The voltage U of the system A is fixed by a pre-resolution that does not
   transfer it, and its current I is unknown. The list of the 2 degrees of
   freedom of A is copied to the solution of the system C, with 10 unknowns
   (an error if it does not have 10 numbers), which is checked: getdp stops
   with an error if a number is wrong. */

Group {
  R = Region[1];
  For i In {1:10}
    N~{i} = Region[{(100 + i)}];
  EndFor
  Ns = Region[{101:110}];
}

Constraint {
  { Name CU;
    Case { { Region R; Type AssignFromResolution; NameOfResolution Pre; } }
  }
}

FunctionSpace {
  { Name S; Type Scalar;
    BasisFunction {
      { Name sr; NameOfCoef ur; Function BF_Region; Support R; Entity R; }
    }
    GlobalQuantity {
      { Name U; Type AliasOf; NameOfCoef ur; }
      { Name I; Type AssociatedWith; NameOfCoef ur; }
    }
    Constraint {
      { NameOfCoef U; EntityType Region; NameOfConstraint CU; }
    }
  }
  { Name L; Type Scalar;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Region; Support Ns; Entity Ns; }
    }
    GlobalQuantity { { Name V; Type AliasOf; NameOfCoef un; } }
  }
}

Formulation {
  { Name FPre; Type FemEquation;
    Quantity { { Name U; Type Global; NameOfSpace S[U]; } }
    Equation {
      GlobalTerm { [ Dof{U}, {U} ]; In R; }
      GlobalTerm { [ -7, {U} ]; In R; }
    }
  }
  { Name F; Type FemEquation;
    Quantity {
      { Name U; Type Global; NameOfSpace S[U]; }
      { Name I; Type Global; NameOfSpace S[I]; }
    }
    Equation {
      GlobalTerm { [ 2 * Dof{U}, {U} ]; In R; }
      GlobalTerm { [ -Dof{I}, {U} ]; In R; }
    }
  }
  { Name FList; Type FemEquation;
    Quantity { { Name V; Type Global; NameOfSpace L[V]; } }
    Equation {
      GlobalTerm { [ Dof{V}, {V} ]; In Ns; }
    }
  }
}

Resolution {
  { Name Pre; Hidden 1;
    System {
      { Name B; NameOfFormulation FPre; DestinationSystem A; }
    }
    Operation { Generate[B]; Solve[B]; }
  }
  { Name R;
    System {
      { Name A; NameOfFormulation F; }
      { Name C; NameOfFormulation FList; }
    }
    Operation {
      CopyDegreesOfFreedom[A, dofs()];
      Generate[C]; Solve[C];
      CopySolution[dofs(), C];
      SaveSolution[C];
      PostOperation[Numbers];
      Print[{$n_1, $n_2, $n_3, $n_4, $n_5, $n_6, $n_7, $n_8, $n_9, $n_10},
        Format "%g %g %g %g %g %g %g %g %g %g", File "copy_dofs.txt"];
      // the type 6 and the number of the associated unknown, which is the
      // unknown of the other degree of freedom (type 1)
      Test[$n_4 != 6 || $n_9 != 1 || $n_5 != 1 || $n_10 != 1] {
        Error["Wrong list of degrees of freedom"];
      }
      // the same entity
      Test[$n_2 != 1 || $n_7 != 1] {
        Error["Wrong list of degrees of freedom"];
      }
    }
  }
}

PostProcessing {
  { Name Numbers; NameOfFormulation FList;
    Quantity {
      { Name V; Value { Term { [ {V} ]; In Ns; } } }
    }
  }
}

PostOperation {
  { Name Numbers; NameOfPostProcessing Numbers;
    Operation {
      For i In {1:10}
        Print[ V, OnRegion N~{i}, Format Table, StoreInVariable $n~{i},
          File "" ];
      EndFor
    }
  }
}
