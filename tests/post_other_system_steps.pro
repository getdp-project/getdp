// The post-processing of a system that uses the solution of another system,
// when the two do not have the same list of solutions (#228): the solution of
// the other system must be that of the same time step, not that at the same
// position in its list.
//
//   getdp post_other_system_steps.pro -solve Run -pos CheckW CheckX
//
// v'' = 0 on [0, 1] with v(0) = 0 and v(1) = t (system V), and the same for w
// in the systems W and X, at t = 1, 2, ..., 6: at x = 1 each value is the time
// of its solution, and v - w must be 0. W is not solved at the time step 3
// (its solutions are those of t = 0, 1, 2, 4, 5, 6), X has no initial solution
// (t = 1, ..., 6), V has all of them (t = 0, ..., 6). The post-processings of
// W and X (with the quantity v of V) are checked at each time step, in the
// time loop with LastTimeStepOnly (v was that of the previous time step), and
// after the time loop at each of their solutions (v was that of t = 3, 4, 5
// instead of 4, 5, 6 for W, and of t - 1 for X), in the resolution: with -pos
// the solutions of all the time steps are kept in memory.

Group { Omega = Region[1]; Left = Region[2]; Right = Region[3]; }

Constraint {
  { Name D;
    Case {
      { Region Left; Value 0; }
      { Region Right; Value 1; TimeFunction $Time; }
    }
  }
}

FunctionSpace {
  { Name Hv; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node; Support Omega;
        Entity NodesOf[All]; }
    }
    Constraint { { NameOfCoef un; EntityType NodesOf; NameOfConstraint D; } }
  }
  { Name Hw; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node; Support Omega;
        Entity NodesOf[All]; }
    }
    Constraint { { NameOfCoef un; EntityType NodesOf; NameOfConstraint D; } }
  }
  { Name Hx; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node; Support Omega;
        Entity NodesOf[All]; }
    }
    Constraint { { NameOfCoef un; EntityType NodesOf; NameOfConstraint D; } }
  }
}

Jacobian { { Name J; Case { { Region All; Jacobian Vol; } } } }

Integration {
  { Name I; Case { { Type Gauss;
        Case { { GeoElement Line; NumberOfPoints 2; } } } } }
}

Formulation {
  { Name FV; Type FemEquation;
    Quantity { { Name v; Type Local; NameOfSpace Hv; } }
    Equation {
      Integral { [ Dof{d v}, {d v} ]; In Omega; Jacobian J; Integration I; }
    }
  }
  { Name FW; Type FemEquation;
    Quantity {
      { Name w; Type Local; NameOfSpace Hw; }
      { Name v; Type Local; NameOfSpace Hv; }
    }
    Equation {
      Integral { [ Dof{d w}, {d w} ]; In Omega; Jacobian J; Integration I; }
    }
  }
  { Name FX; Type FemEquation;
    Quantity {
      { Name w; Type Local; NameOfSpace Hx; }
      { Name v; Type Local; NameOfSpace Hv; }
    }
    Equation {
      Integral { [ Dof{d w}, {d w} ]; In Omega; Jacobian J; Integration I; }
    }
  }
}

Resolution {
  { Name Run;
    System {
      { Name V; NameOfFormulation FV; }
      { Name W; NameOfFormulation FW; }
      { Name X; NameOfFormulation FX; }
    }
    Operation {
      DeleteFile["last_w.txt"]; DeleteFile["last_x.txt"];
      InitSolution[V];
      InitSolution[W];
      Evaluate[ $emax = 0 ];
      TimeLoopTheta[0, 6, 1, 1] {
        Generate[V]; Solve[V]; SaveSolution[V];
        Test[$TimeStep != 3] { Generate[W]; Solve[W]; SaveSolution[W]; }
        Generate[X]; Solve[X]; SaveSolution[X];
        PostOperation[LastW];
        PostOperation[LastX];
        Evaluate[ $emax = Max[$emax, Max[Abs[$dw], Abs[$dx]]] ];
      }
      Test[$emax > 1e-10] {
        Error["Not the v of the last time step of W or X (see last_*.txt)"]; }
      PostOperation[CheckW];
      PostOperation[CheckX];
      For k In {0:5}
        Test[Abs[$dw~{k}] > 1e-10] {
          Error["Not the v of the time step of W (see all_w.txt)"]; }
        Test[Abs[$dx~{k}] > 1e-10] {
          Error["Not the v of the time step of X (see all_x.txt)"]; }
      EndFor
    }
  }
}

PostProcessing {
  { Name W; NameOfFormulation FW; NameOfSystem W;
    Quantity {
      { Name v; Value { Term { [ {v} ]; In Omega; Jacobian J; } } }
      { Name w; Value { Term { [ {w} ]; In Omega; Jacobian J; } } }
      { Name d; Value { Term { [ {v} - {w} ]; In Omega; Jacobian J; } } }
    }
  }
  { Name X; NameOfFormulation FX; NameOfSystem X;
    Quantity {
      { Name v; Value { Term { [ {v} ]; In Omega; Jacobian J; } } }
      { Name w; Value { Term { [ {w} ]; In Omega; Jacobian J; } } }
      { Name d; Value { Term { [ {v} - {w} ]; In Omega; Jacobian J; } } }
    }
  }
}

PostOperation {
  // in the time loop
  { Name LastW; NameOfPostProcessing W;
    Operation {
      Print[ v, OnPoint {1, 0, 0}, Format TimeTable, LastTimeStepOnly,
        File > "last_w.txt" ];
      Print[ d, OnPoint {1, 0, 0}, Format TimeTable, LastTimeStepOnly,
        File > "last_w.txt", StoreInVariable $dw ];
    }
  }
  { Name LastX; NameOfPostProcessing X;
    Operation {
      Print[ v, OnPoint {1, 0, 0}, Format TimeTable, LastTimeStepOnly,
        File > "last_x.txt" ];
      Print[ d, OnPoint {1, 0, 0}, Format TimeTable, LastTimeStepOnly,
        File > "last_x.txt", StoreInVariable $dx ];
    }
  }
  // after the time loop
  { Name CheckW; NameOfPostProcessing W;
    Operation {
      Print[ w, OnPoint {1, 0, 0}, Format TimeTable, File "all_w.txt" ];
      Print[ v, OnPoint {1, 0, 0}, Format TimeTable, File > "all_w.txt" ];
      For k In {0:5}
        Print[ d, OnPoint {1, 0, 0}, Format TimeTable, TimeStep k,
          File > "all_w.txt", StoreInVariable $dw~{k} ];
      EndFor
    }
  }
  { Name CheckX; NameOfPostProcessing X;
    Operation {
      Print[ w, OnPoint {1, 0, 0}, Format TimeTable, File "all_x.txt" ];
      Print[ v, OnPoint {1, 0, 0}, Format TimeTable, File > "all_x.txt" ];
      For k In {0:5}
        Print[ d, OnPoint {1, 0, 0}, Format TimeTable, TimeStep k,
          File > "all_x.txt", StoreInVariable $dx~{k} ];
      EndFor
    }
  }
}
