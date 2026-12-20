/* What a linear solver of PETSc keeps from one solve to the next, on the mesh
   of ams_air.geo:

   getdp solver_state.pro -msh ams_air.msh -solve Tolerance -ksp_type gmres
     -pc_type jacobi
   getdp solver_state.pro -msh ams_air.msh -solve Systems

   Tolerance: the relative tolerance set by LinearSolverTolerance in an
   IterativeLoopAdvanced is that of the solves in the loop only: the same
   system solved before and after the loop needs the same number of
   iterations. Systems: with -getdp_solver auto, the options that GetDP gives
   the fields of a system are not those of the next system, whose unknowns have
   the same names but another kind (BoomerAMG on the nodal unknowns u of the
   first one, AMS on the edge unknowns u of the second one). Both stop getdp
   with an error otherwise. */

Group {
  Bar = Region[1];
  Boundary = Region[13];
  Domain = Region[{1, 2, 3, 4}];
}

Function {
  k[] = $k;
}

Constraint {
  { Name Zero; Case { { Region Boundary; Value 0; } } }
}

FunctionSpace {
  { Name Nodes; Type Form0;
    BasisFunction {
      { Name s; NameOfCoef u; Function BF_Node; Support Domain;
        Entity NodesOf[All]; }
    }
    Constraint { { NameOfCoef u; EntityType NodesOf; NameOfConstraint Zero; } }
  }
  { Name Edges; Type Form1;
    BasisFunction {
      { Name s; NameOfCoef u; Function BF_Edge; Support Domain;
        Entity EdgesOf[All]; }
    }
    Constraint { { NameOfCoef u; EntityType EdgesOf; NameOfConstraint Zero; } }
  }
  // (a global unknown, which makes a fieldsplit with -getdp_solver auto)
  { Name Global; Type Form0;
    BasisFunction {
      { Name s; NameOfCoef l; Function BF_Region; Support Bar; Entity Bar; }
    }
  }
}

Formulation {
  { Name N; Type FemEquation;
    Quantity {
      { Name u; Type Local; NameOfSpace Nodes; }
      { Name l; Type Local; NameOfSpace Global; }
    }
    Equation {
      Integral { [ Dof{d u}, {d u} ]; In Domain; }
      Integral { [ k[] * Dof{u}, {u} ]; In Domain; }
      Integral { [ -1, {u} ]; In Domain; }
      Integral { [ Dof{l}, {l} ]; In Bar; }
      Integral { [ -1, {l} ]; In Bar; }
    }
  }
  { Name E; Type FemEquation;
    Quantity {
      { Name u; Type Local; NameOfSpace Edges; }
      { Name l; Type Local; NameOfSpace Global; }
    }
    Equation {
      Integral { [ Dof{d u}, {d u} ]; In Domain; }
      Integral { [ Dof{u}, {u} ]; In Domain; }
      Integral { [ -Vector[Y[], -X[], 1], {u} ]; In Domain; }
      Integral { [ Dof{l}, {l} ]; In Bar; }
      Integral { [ -1, {l} ]; In Bar; }
    }
  }
}

Resolution {
  { Name Tolerance;
    System { { Name A; NameOfFormulation N; } }
    Operation {
      InitSolution[A];
      Evaluate[$k = 1];
      Generate[A]; Solve[A]; Evaluate[$before = $KSPIterations];
      IterativeLoopAdvanced[3, 1, System { { A, 1e-6, 1e-12, Solution LinfNorm } },
                            LinearSolverTolerance {1e-1, 1e-2}] {
        GenerateJac[A]; SolveJac[A];
      }
      Generate[A]; Solve[A]; Evaluate[$after = $KSPIterations];
      Print[{$before, $after}, Format "Iterations before the loop: %g, after: %g"];
      Test[$after != $before] {
        Error["The tolerance of LinearSolverTolerance was kept after the loop"];
      }
      // (the result compared with the reference and between the runs)
      Print[{$after == $before}, Format "%g", File "tolerance.txt"];
    }
  }
  { Name Systems;
    System {
      { Name A; NameOfFormulation N; }
      { Name B; NameOfFormulation E; }
    }
    Operation {
      SetSolverOptions["-getdp_solver auto -ksp_max_it 100"];
      Evaluate[$k = 0];
      Generate[A]; Solve[A];
      Generate[B]; Solve[B];
      Print[{$KSPIterations}, Format "Iterations of the second system: %g"];
      Test[$KSPConvergedReason <= 0 || $KSPIterations > 20] {
        Error["The second system got the solver of the first one"];
      }
      // (the result compared with the reference and between the runs)
      Print[{$KSPIterations <= 20}, Format "%g", File "systems.txt"];
    }
  }
}
