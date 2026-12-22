/* The exchange of run-time variables and of fields (Gmsh views) between the
   ranks:

   mpiexec -n 3 getdp broadcast.pro -msh parallel.msh -solve Broadcast

   - BroadcastVariables: all the ranks get the variable of the rank 0, the
     variables of the rank 0 for a list of numbers, or the variable that each
     rank names after itself;
   - GatherVariables: all the ranks (or the last one) get the variables that
     each rank names after itself;
   - ScatterVariables: each rank gets its variable from the rank 0, which has
     them all;
   - BroadcastFields: all the ranks get the view that the last rank read
     (broadcast_view.geo, the field 1 + x + 2 y on a triangle).

   The checks stop getdp with an error otherwise. */

last = MPI_Size - 1;

Group {
  Domain = Region[1];
}

Jacobian {
  { Name J; Case { { Region All; Jacobian Vol; } } }
}

Integration {
  { Name I; Case { { Type Gauss; Case { { GeoElement Triangle; NumberOfPoints 1; } } } } }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name s; NameOfCoef u; Function BF_Node; Support Domain; Entity NodesOf[All]; }
    }
  }
}

// (a resolution needs a system)
Formulation {
  { Name F; Type FemEquation;
    Quantity {
      { Name u; Type Local; NameOfSpace H; }
    }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Domain; Jacobian J; Integration I; }
    }
  }
}

Resolution {
  { Name Broadcast;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      Evaluate[ $a = 10 + MPI_Rank ];
      BroadcastVariables[$a]{}{0};
      Test[$a != 10] { Error["Wrong variable after BroadcastVariables"]; }

      If(MPI_Rank == 0)
        Evaluate[ $g_3 = 3, $g_5 = 5 ];
      EndIf
      BroadcastVariables[$g]{{3, 5}}{0};
      Test[$g_3 != 3 || $g_5 != 5] { Error["Wrong variable after BroadcastVariables with numbers"]; }
      // (numbers of 7 digits, all of which must be in the names)
      If(MPI_Rank == 0)
        Evaluate[ $g_1000001 = 1, $g_1000002 = 2 ];
      EndIf
      BroadcastVariables[$g]{{1000001, 1000002}}{0};
      Test[$g_1000001 != 1 || $g_1000002 != 2] { Error["Wrong variable after BroadcastVariables with large numbers"]; }
      Evaluate[ $h~{MPI_Rank} = 400 + MPI_Rank ];
      BroadcastVariables[$h]{MPI_Rank};
      For r In {0:last}
        Test[$h~{r} != 400 + r] { Error["Wrong variable after BroadcastVariables with numbers"]; }
      EndFor

      Evaluate[ $b~{MPI_Rank} = 100 + MPI_Rank, $c~{MPI_Rank} = 200 + MPI_Rank ];
      GatherVariables[$b]{MPI_Rank}{-1};
      GatherVariables[$c]{MPI_Rank}{last};
      For r In {0:last}
        Test[$b~{r} != 100 + r] { Error["Wrong variable after GatherVariables"]; }
        If(MPI_Rank == last)
          Test[$c~{r} != 200 + r] { Error["Wrong variable after GatherVariables"]; }
        EndIf
      EndFor

      If(MPI_Rank == 0)
        For r In {0:last}
          Evaluate[ $d~{r} = 300 + r ];
        EndFor
      EndIf
      ScatterVariables[$d]{MPI_Rank}{0};
      Test[$d~{MPI_Rank} != 300 + MPI_Rank] { Error["Wrong variable after ScatterVariables"]; }

      If(MPI_Rank == last)
        GmshRead["broadcast_view.geo", 7];
      EndIf
      BroadcastFields[{7}];
      Evaluate[ $f = ScalarField[Vector[0.25, 0.25, 0]]{7} ];
      Test[Abs[$f - 1.75] > 1e-12] { Error["Wrong field after BroadcastFields"]; }
      // (the same values for any number of ranks: the parallel runs are
      // compared with the run without MPI)
      Print[{$a, $b_0, $d~{MPI_Rank}, $f}, Format "a = %g, b_0 = %g, d = %g, f = %g",
            File "broadcast.txt"];
    }
  }
}
