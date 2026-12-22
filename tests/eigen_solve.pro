/* EigenSolve, on the unit square of parallel.geo:

   getdp eigen_solve.pro -msh parallel.msh -solve Eigen
   getdp eigen_solve.pro -msh parallel.msh -solve FromRes

   The modes of -Laplacian(u) = w^2 u, with u = 0 on the left and the right
   sides and du/dn = 0 on the others, are sin(m Pi x) cos(n Pi y), of pulsation
   w = Pi Sqrt[m^2 + n^2] (m > 0, n >= 0): the three first ones are Pi,
   Pi Sqrt[2] and 2 Pi. They are computed at the time 7, and saved; Eigen
   checks their eigenvalues, and that the time is still 7 (each eigenvector
   stores its eigenvalue apart from its time), and FromRes does the same with
   the solutions read from the .res file. The checks stop getdp with an error
   otherwise. (With -arpack, Arpack uses its default parameters, with no
   eigen.par file and no standard input.)

   getdp eigen_solve.pro -msh parallel.msh -solve EigenReal
   getdp eigen_solve.pro -msh parallel.msh -solve Twice

   EigenReal does the same with a real system (Type Real): Arpack, which works
   on complex vectors, only gave their real parts to the operator, and
   returned w = 3.14254, 4.44656 and 6.29009 instead of the 3.14244, 4.44524
   and 6.28992 of the complex system (the eigenvalues of the discrete
   problem). Twice computes the two first modes, then the mode closest to
   w^2 = 40, the third one, with a second EigenSolve: the system must then
   hold the three modes, and the second EigenSolve replaced the second mode
   by the third one. */

Group {
  Domain = Region[1];
  Left = Region[2];
  Right = Region[3];
}

Constraint {
  { Name Dirichlet; Case { { Region Region[{Left, Right}]; Value 0; } } }
}

Integration {
  { Name I; Case { { Type Gauss; Case { { GeoElement Triangle; NumberOfPoints 3; } } } } }
}

Jacobian {
  { Name J; Case { { Region All; Jacobian Vol; } } }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name s; NameOfCoef u; Function BF_Node; Support Domain; Entity NodesOf[All]; }
    }
    Constraint {
      { NameOfCoef u; EntityType NodesOf; NameOfConstraint Dirichlet; }
    }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity {
      { Name u; Type Local; NameOfSpace H; }
    }
    Equation {
      Integral { [ Dof{d u}, {d u} ]; In Domain; Jacobian J; Integration I; }
      Integral { DtDtDof[ Dof{u}, {u} ]; In Domain; Jacobian J; Integration I; }
    }
  }
}

Macro Check
  For k In {1:3}
    PostOperation[Values~{k}];
    Print[{k, $w~{k}, w~{k}, $t~{k}},
          Format "Mode %g: w = %.10g (exact %.10g), time %g"];
    Test[Abs[$w~{k} - w~{k}] > 1e-2 * w~{k} || $t~{k} != 7] {
      Error["Wrong eigenvalue or time of an eigenvector"];
    }
  EndFor
Return

w_1 = Pi; w_2 = Pi * Sqrt[2]; w_3 = 2 * Pi;

Resolution {
  { Name Eigen;
    System { { Name A; NameOfFormulation F; Type Complex; } }
    Operation {
      SetTime[7];
      GenerateSeparate[A];
      EigenSolve[A, 3, 0, 0];
      Test[$Time != 7] { Error["EigenSolve changed the time"]; }
      Call Check;
      SaveSolutions[A];
    }
  }
  { Name EigenReal;
    System { { Name A; NameOfFormulation F; Type Real; } }
    Operation {
      SetTime[7];
      GenerateSeparate[A];
      EigenSolve[A, 3, 0, 0];
      Call Check;
    }
  }
  { Name Twice;
    System { { Name A; NameOfFormulation F; Type Complex; } }
    Operation {
      SetTime[7];
      GenerateSeparate[A];
      EigenSolve[A, 2, 0, 0];
      EigenSolve[A, 1, 40, 0];
      Call Check;
    }
  }
  { Name FromRes;
    System { { Name A; NameOfFormulation F; Type Complex; } }
    Operation {
      ReadSolution[A];
      Call Check;
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name w; Value { Term { [ $EigenvalueReal ]; In Domain; Jacobian J; } } }
      { Name t; Value { Term { [ $Time ]; In Domain; Jacobian J; } } }
    }
  }
}

PostOperation {
  For k In {1:3}
    { Name Values~{k}; NameOfPostProcessing P;
      Operation {
        Print[ w, OnPoint {0.5, 0.5, 0}, TimeStep k - 1, Format Table,
               StoreInVariable $w~{k}, File > "w.txt" ];
        Print[ t, OnPoint {0.5, 0.5, 0}, TimeStep k - 1, Format Table,
               StoreInVariable $t~{k}, File > "t.txt" ];
      }
    }
  EndFor
}
