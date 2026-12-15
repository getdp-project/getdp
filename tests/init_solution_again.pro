/* InitSolution called again, with an Init constraint (#238): each InitSolution
   gives the values of the Init constraint, as evaluated last (at the
   pre-processing or by UpdateConstraint). Only the first one did: the next ones
   copied the last solution.

   gmsh init_solution_again.geo -1
   getdp init_solution_again.pro -solve Again
   getdp init_solution_again.pro -solve Updated
   getdp init_solution_again.pro -solve Both

   Again: the cooling of the bar, of temperature 1 at t = 0 (Init) and 0 at its
   ends, computed twice: the second transient must start from 1, and be the
   same as the first one (it started from the end of the first one).

   Updated: the initial temperature is g[] = $g, evaluated again by
   UpdateConstraint before each InitSolution: $g = 1 and then 2 (the second
   InitSolution gave 1).

   Both: InitSolution and then InitSolution1, with Value [3, 4]: 4 and then 3
   (InitSolution1 gave 4). The values at the center are in center.txt. */

Group {
  Ends = Region[1];
  Bar = Region[2];
}

Function {
  g[] = $g;
}

DefineConstant[ Two = 0 ];

Constraint {
  { Name Temperature; Case { { Region Ends; Value 0; } } }
  { Name InitialTemperature;
    Case {
      If(Two)
        { Region Bar; Type Init; Value [3, 4]; }
      Else
        { Region Bar; Type Init; Value g[]; }
      EndIf
    }
  }
}

FunctionSpace {
  { Name H1; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef Tn; Function BF_Node;
        Support Bar; Entity NodesOf[All]; }
    }
    Constraint {
      { NameOfCoef Tn; EntityType NodesOf; NameOfConstraint Temperature; }
      { NameOfCoef Tn; EntityType NodesOf;
        NameOfConstraint InitialTemperature; }
    }
  }
}

Jacobian { { Name J; Case { { Region All; Jacobian Lin; } } } }

Integration {
  { Name I; Case { { Type Gauss;
        Case { { GeoElement Line; NumberOfPoints 2; } } } } }
}

Formulation {
  { Name Heat; Type FemEquation;
    Quantity { { Name T; Type Local; NameOfSpace H1; } }
    Equation {
      Integral { DtDof[ Dof{T}, {T} ]; In Bar; Jacobian J; Integration I; }
      Integral { [ Dof{d T}, {d T} ]; In Bar; Jacobian J; Integration I; }
    }
  }
}

// the temperature at the center, of the last solution, in $c (and center.txt)
Macro Center
  PostOperation[Center];
Return

Macro Transient
  TimeLoopTheta[0, 0.1, 0.01, 1] { Generate[A]; Solve[A]; }
Return

Resolution {
  { Name Again;
    System { { Name A; NameOfFormulation Heat; } }
    Operation {
      Evaluate[$g = 1]; UpdateConstraint[A, Bar, Init];
      InitSolution[A]; Call Center; Evaluate[$c0 = $c];
      Call Transient; Call Center; Evaluate[$c1 = $c];
      // back to t = 0, with the next time step number
      SetTime[0]; SetTimeStep[$TimeStep + 1];
      InitSolution[A]; Call Center;
      Test[Abs[$c - 1] > 1e-12 || Abs[$c0 - 1] > 1e-12] {
        Error["The transients do not start from the Init value 1"]; }
      Call Transient; Call Center;
      Test[Abs[$c - $c1] > 1e-12 || $c1 > 0.6 || $c1 < 0.4] {
        Error["The two transients are not the same"]; }
    }
  }
  { Name Updated;
    System { { Name A; NameOfFormulation Heat; } }
    Operation {
      Evaluate[$g = 1]; UpdateConstraint[A, Bar, Init];
      InitSolution[A]; Call Center; Evaluate[$c0 = $c];
      Evaluate[$g = 2]; UpdateConstraint[A, Bar, Init];
      InitSolution[A]; Call Center;
      Test[Abs[$c0 - 1] > 1e-12 || Abs[$c - 2] > 1e-12] {
        Error["InitSolution does not give the updated Init values 1 and 2"]; }
    }
  }
  { Name Both;
    System { { Name A; NameOfFormulation Heat; } }
    Operation {
      InitSolution[A]; Call Center; Evaluate[$c0 = $c];
      InitSolution1[A]; Call Center;
      Test[Abs[$c0 - 4] > 1e-12 || Abs[$c - 3] > 1e-12] {
        Error["InitSolution and InitSolution1 do not give 4 and 3"]; }
    }
  }
}

PostProcessing {
  { Name Heat; NameOfFormulation Heat;
    Quantity { { Name T; Value { Term { [ {T} ]; In Bar; Jacobian J; } } } }
  }
}

PostOperation {
  { Name Center; NameOfPostProcessing Heat; LastTimeStepOnly;
    Operation {
      Print[ T, OnPoint {0.5, 0, 0}, Format Table, File >> "center.txt",
        StoreInVariable $c ];
    }
  }
}
