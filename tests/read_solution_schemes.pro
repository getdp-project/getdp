// ReadSolution of several solutions, followed by a time scheme that uses two
// past solutions (TimeLoopBDF of order 2 with Sch = 0, TimeLoopNewmark with
// Sch = 1), with a constraint that has a TimeFunction: the values of the time
// function of all the solutions read are needed, not only those of the last
// one. Stage 1 computes and saves the steps up to t = 0.5, stage 2 reads them
// (-res) and goes on to t = 1, stage 0 does all the steps in one run: stage 2
// must give the solution of stage 0.

Function { DefineConstant[ Stage = 0, Sch = 0 ]; g[] = Sin[$Time]; }
Group { Omega = Region[1]; Left = Region[2]; }
Jacobian { { Name J; Case { { Region All; Jacobian Lin; } } } }
Integration { { Name I; Case { { Type Gauss; Case {
  { GeoElement Line; NumberOfPoints 2; } } } } } }
Constraint {
  { Name D; Case { { Region Left; Value 1; TimeFunction g[]; } } }
}
FunctionSpace {
  { Name H; Type Form0;
    BasisFunction { { Name sn; NameOfCoef un; Function BF_Node; Support Omega;
        Entity NodesOf[All]; } }
    Constraint { { NameOfCoef un; EntityType NodesOf; NameOfConstraint D; } }
  }
}
Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      If(Sch == 1)
        Integral { DtDtDof[ Dof{u}, {u} ]; In Omega; Jacobian J; Integration I; }
      Else
        Integral { DtDof[ Dof{u}, {u} ]; In Omega; Jacobian J; Integration I; }
      EndIf
      Integral { [ Dof{d u}, {d u} ]; In Omega; Jacobian J; Integration I; }
    }
  }
}
Resolution {
  { Name R;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      If(Stage == 2)
        ReadSolution[A];
        t0 = 0.5;
      Else
        InitSolution[A]; InitSolution[A];
        t0 = 0;
      EndIf
      t1 = (Stage == 1) ? 0.5 : 1;
      If(Sch == 1)
        TimeLoopNewmark[t0, t1, 0.1, 0.25, 0.5] {
          Generate[A]; Solve[A]; SaveSolution[A];
        }
      Else
        TimeLoopBDF[t0, t1, 0.1, 2] { Generate[A]; Solve[A]; SaveSolution[A]; }
      EndIf
      If(Stage != 1)
        PostOperation[P];
      EndIf
    }
  }
}
PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity { { Name u; Value { Term { [ {u} ]; In Omega; Jacobian J; } } } }
  }
}
PostOperation {
  { Name P; NameOfPostProcessing P;
    Operation {
      Print[ u, OnPoint{0.3, 0, 0}, LastTimeStepOnly, Format Table,
        File Sprintf("read_solution_schemes_%g_%g.txt", Sch, Stage) ];
    }
  }
}
