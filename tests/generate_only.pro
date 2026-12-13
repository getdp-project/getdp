/* GenerateOnly, on the unit square of parallel.geo, run without MPI and on
   several ranks (see utils/misc/run_test.py):

   getdp generate_only.pro -msh parallel.msh -solve Check -pos Check

   A reaction-diffusion problem with a source, a Dirichlet condition on the
   left side and a Robin condition on the right side is solved twice: with
   Generate, and with its reaction term in a matrix of its own (MatrixIndex),
   generated once by GenerateOnly and added to the rest of the system by
   Solve. The reaction and the diffusion terms have the same Dofs in each
   element. The two solutions must agree: the comparison stops getdp with an
   error otherwise. */

Group {
  Domain = Region[1];
  Left = Region[2];
  Right = Region[3];
  Everything = Region[{Domain, Left, Right}];
}

Function {
  f[] = 10 * Sin[3 * X[]] * Cos[2 * Y[]];
  c[] = 5 + X[];
  h[] = 2;
  g[] = 1 + Y[]^2;
}

Constraint {
  { Name Dirichlet; Case { { Region Left; Value 0; } } }
}

FunctionSpace {
  For i In {1:2}
    { Name H~{i}; Type Form0;
      BasisFunction {
        { Name sn; NameOfCoef un; Function BF_Node; Support Everything;
          Entity NodesOf[All]; }
      }
      Constraint {
        { NameOfCoef un; EntityType NodesOf; NameOfConstraint Dirichlet; }
      }
    }
  EndFor
}

Formulation {
  For i In {1:2}
    { Name F~{i}; Type FemEquation;
      Quantity { { Name u; Type Local; NameOfSpace H~{i}; } }
      Equation {
        Integral { [ Dof{d u}, {d u} ]; In Domain; }
        If(i == 1)
          Integral { [ c[] * Dof{u}, {u} ]; In Domain; }
        Else
          Integral { [ c[] * Dof{u}, {u} ]; In Domain; MatrixIndex[1]; }
        EndIf
        Integral { [ -f[], {u} ]; In Domain; }
        Integral { [ h[] * Dof{u}, {u} ]; In Right; }
        Integral { [ -g[], {u} ]; In Right; }
      }
    }
  EndFor
}

Resolution {
  { Name Check;
    System {
      For i In {1:2}
        { Name A~{i}; NameOfFormulation F~{i}; }
      EndFor
    }
    Operation {
      Generate[A_1]; Solve[A_1]; CopySolution[A_1, "x_1"];
      // the reaction term in the matrix 1, then the other terms, and the sum
      GenerateOnly[A_2, {1}]; GenerateOnly[A_2, {0}]; Solve[A_2];
      CopySolution[A_2, "x"];
      AddVector[A_2, 1, "x", -1, "x_1", "diff"];
      GetNormSolution[A_2, $norm];
      CopySolution["diff", A_2];
      GetNormSolution[A_2, $diff];
      CopySolution["x", A_2];
      Test[$diff > 1e-10 * $norm] {
        Error["The solution with GenerateOnly differs"];
      }
      SaveSolution[A_2];
    }
  }
}

PostProcessing {
  { Name Check; NameOfFormulation F_2;
    Quantity {
      { Name u; Value { Term { [ {u} ]; In Domain; } } }
      { Name int_u; Value { Integral { [ {u} ]; In Domain; } } }
    }
  }
}

PostOperation {
  { Name Check; NameOfPostProcessing Check;
    Operation {
      Print[ u, OnLine {{0.013, 0.021, 0} {0.987, 0.933, 0}} {20},
        Format Table, File "line_u.txt" ];
      Print[ int_u[Domain], OnGlobal, Format Table, File "integral_u.txt" ];
    }
  }
}
