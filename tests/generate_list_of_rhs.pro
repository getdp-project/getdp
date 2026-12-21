/* GenerateListOfRHS: the system is generated on the group given, as with
   GenerateGroup (the group was ignored), and the generations that follow are
   the usual ones (they added vectors to the list), on the mesh of
   generate_list_of_rhs.geo:

   getdp generate_list_of_rhs.pro -msh generate_list_of_rhs.msh -solve R

   The solution of int (u - f) v = 0 is f = 1 + x at the nodes, on the line
   made of the halves A1 and A2. getdp stops with an error if a value is
   wrong. */

Group {
  A1 = Region[1];
  A2 = Region[2];
  Omega = Region[{A1, A2}];
}

Jacobian {
  { Name J; Case { { Region All; Jacobian Vol; } } }
}

Integration {
  { Name I;
    Case {
      { Type Gauss;
        Case { { GeoElement Line; NumberOfPoints 3; } }
      }
    }
  }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node; Support Omega;
        Entity NodesOf[All]; }
    }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Omega; Jacobian J; Integration I; }
      Integral { [ -(1 + X[]), {u} ]; In Omega; Jacobian J; Integration I; }
    }
  }
}

Resolution {
  { Name R;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      InitSolution[A];

      // the right-hand side of a group is that of GenerateGroup
      GenerateGroup[A, A1];
      GetNormRightHandSide[A, $group];
      GenerateListOfRHS[A, A1, 2];
      GetNormRightHandSide[A, $first];
      GenerateListOfRHS[A, Omega, 2];
      GetNormRightHandSide[A, $second];
      Generate[A];
      GetNormRightHandSide[A, $all];
      Print[{$group, $first, $second, $all},
        Format "norms of the right-hand sides: %.12g %.12g %.12g %.12g",
        File "generate_list_of_rhs.txt"];
      Test[Abs[$first - $group] > 1e-12 * $all] {
        Error["GenerateListOfRHS does not use its group"];
      }
      Test[Abs[$second - $all] > 1e-12 * $all] {
        Error["Wrong right-hand side in GenerateListOfRHS"];
      }

      // the system of a group, completed by a cumulative generation
      GenerateListOfRHS[A, A1, 3];
      GenerateGroupCumulative[A, A2];
      Solve[A];
      PostOperation[Check];
      Test[Abs[$error] > 1e-20] {
        Error["Wrong solution after GenerateListOfRHS"];
      }
    }
  }
}

PostProcessing {
  { Name Check; NameOfFormulation F;
    Quantity {
      { Name error;
        Value {
          Integral { [ ({u} - 1 - X[])^2 ]; In Omega; Jacobian J;
            Integration I; }
        }
      }
    }
  }
}

PostOperation {
  { Name Check; NameOfPostProcessing Check;
    Operation {
      Print[ error[Omega], OnGlobal, Format Table, StoreInVariable $error,
        File "" ];
    }
  }
}
