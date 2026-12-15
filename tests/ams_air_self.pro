/* The model of ams_air.pro solved on the first rank only, with SetCommSelf,
   under mpirun: AMS must only communicate on the communicator of the matrix
   (in its own file, as SetCommSelf makes all the ranks define all the Dofs)

   mpirun -np 2 getdp ams_air_self.pro -msh ams_air.msh -setnumber Source 1
     -solve Self -getdp_solver auto */

Include "ams_air.pro";

Resolution {
  { Name Self;
    System { { Name S; NameOfFormulation AV; } }
    Operation {
      SetCommSelf;
      InitSolution[S];
      TimeLoopTheta[0, 1e-3, 1e-3, 1] {
        Generate[S];
        If(MPI_Rank == 0)
          Solve[S]; SaveSolution[S];
        EndIf
      }
      SetCommWorld;
      // (the end is reached)
      Print[ {1}, Format "%g", File "done.txt" ];
    }
  }
}
