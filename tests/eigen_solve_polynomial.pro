/* EigenSolve of polynomial and rational eigenvalue problems (SLEPc PEP and
   NEP, with PETSc in complex arithmetic), on the unit square of parallel.geo:

   getdp eigen_solve_polynomial.pro -msh parallel.msh -solve Quadratic
   getdp eigen_solve_polynomial.pro -msh parallel.msh -solve Quartic
   getdp eigen_solve_polynomial.pro -msh parallel.msh -solve RationalFunction
   getdp eigen_solve_polynomial.pro -msh parallel.msh -solve RationalConstant

   With K the stiffness and M the mass matrix of the Laplacian of
   eigen_solve.pro, whose discrete eigenvalues mu (K u = mu M u) are computed
   first (the linear problem of the formulation F_1), each resolution solves a
   problem with the same eigenvectors, whose pulsations w are known from mu
   (d/dt is i w):

   - Quadratic (F_2): K u + c dt(M u) + dtdt(M u) = 0, i.e. w^2 - i c w - mu = 0:
     w = Sqrt[mu - c^2 / 4] + i c / 2;

   - Quartic (F_3): K u + dtdt(M u) + a dtdtdtdt(M u) = 0, with no term of order 1
     and 3 (they get empty matrices), i.e. a w^4 - w^2 + mu = 0:
     w = Sqrt[(1 - Sqrt[1 - 4 a mu]) / (2 a)];

   - RationalFunction (F_4): K u + (i w)^2 / (1 + b i w) M u = 0, i.e. w^2 - i b mu w - mu =
     0: w = Sqrt[mu - (b mu)^2 / 4] + i b mu / 2. (The solver NLEIGS needs the
     region of the complex plane where the eigenvalues i w are searched.)

   - RationalConstant (F_5): the same problem, with half of K in a term
     without Eig, which is the constant part of a rational problem: K / 2 u +
     K / 2 u + (i w)^2 / (1 + b i w) M u = 0. (This term was ignored: EigenSolve
     solved the problem with K / 2 only.)

   The shift is on i w: the three eigenvalues closest to 3 i are those of the
   three first modes, in the same order. The checks stop getdp with an error
   otherwise. (The options of the solvers win over the defaults: a tolerance
   smaller than the default 1e-6 is set that way, for the comparison of the
   parallel runs.) */

c = 2; a = 1e-3; b = 0.1;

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
  { Name F_1; Type FemEquation;
    Quantity {
      { Name u; Type Local; NameOfSpace H; }
    }
    Equation {
      Integral { [ Dof{d u}, {d u} ]; In Domain; Jacobian J; Integration I; }
      Integral { DtDtDof[ Dof{u}, {u} ]; In Domain; Jacobian J; Integration I; }
    }
  }
  { Name F_2; Type FemEquation;
    Quantity {
      { Name u; Type Local; NameOfSpace H; }
    }
    Equation {
      Integral { [ Dof{d u}, {d u} ]; In Domain; Jacobian J; Integration I; }
      Integral { DtDof[ c * Dof{u}, {u} ]; In Domain; Jacobian J; Integration I; }
      Integral { DtDtDof[ Dof{u}, {u} ]; In Domain; Jacobian J; Integration I; }
    }
  }
  { Name F_3; Type FemEquation;
    Quantity {
      { Name u; Type Local; NameOfSpace H; }
    }
    Equation {
      Integral { [ Dof{d u}, {d u} ]; In Domain; Jacobian J; Integration I; }
      Integral { DtDtDof[ Dof{u}, {u} ]; In Domain; Jacobian J; Integration I; }
      Integral { DtDtDtDtDof[ a * Dof{u}, {u} ]; In Domain; Jacobian J; Integration I; }
    }
  }
  { Name F_4; Type FemEquation;
    Quantity {
      { Name u; Type Local; NameOfSpace H; }
    }
    Equation {
      Integral { Eig[ Dof{d u}, {d u} ]; Rational 1; In Domain; Jacobian J; Integration I; }
      Integral { Eig[ Dof{u}, {u} ]; Rational 2; In Domain; Jacobian J; Integration I; }
    }
  }
  // (the same problem, half of K in a term without Eig)
  { Name F_5; Type FemEquation;
    Quantity {
      { Name u; Type Local; NameOfSpace H; }
    }
    Equation {
      Integral { [ 0.5 * Dof{d u}, {d u} ]; In Domain; Jacobian J; Integration I; }
      Integral { Eig[ 0.5 * Dof{d u}, {d u} ]; Rational 1; In Domain; Jacobian J; Integration I; }
      Integral { Eig[ Dof{u}, {u} ]; Rational 2; In Domain; Jacobian J; Integration I; }
    }
  }
}

Function {
  Keep[] = 1;
}

// Checks the eigenvalues of the system A, $re~{k} + i $im~{k}, against those
// expected from the eigenvalues of the system L, $wr~{k} + i $wi~{k}
Macro Check
  For k In {1:3}
    Print[{k, $re~{k}, $im~{k}, $wr~{k}, $wi~{k}},
          Format "Mode %g: w = %.10g + i %.10g (exact %.10g + i %.10g)"];
    Test[Abs[$re~{k} - $wr~{k}] > 1e-4 * $wr~{k} ||
         Abs[$im~{k} - $wi~{k}] > 1e-4 * $wr~{k}] {
      Error["Wrong eigenvalue"];
    }
  EndFor
Return

Resolution {
  { Name Quadratic;
    System {
      { Name L; NameOfFormulation F_1; Type Complex; }
      { Name A; NameOfFormulation F_2; Type Complex; }
    }
    Operation {
      SetSolverOptions["-eps_tol 1e-10 -pep_tol 1e-10"];
      GenerateSeparate[L]; EigenSolve[L, 3, 0, 0];
      GenerateSeparate[A]; EigenSolve[A, 3, 0, 3];
      For k In {1:3}
        PostOperation[Values_1~{k}];
        Evaluate[ $mu~{k} = $re~{k}^2 ];
        Evaluate[ $wr~{k} = Sqrt[$mu~{k} - c^2 / 4], $wi~{k} = c / 2 ];
        PostOperation[Values_2~{k}];
      EndFor
      Call Check;
    }
  }
  { Name Quartic;
    System {
      { Name L; NameOfFormulation F_1; Type Complex; }
      { Name A; NameOfFormulation F_3; Type Complex; }
    }
    Operation {
      SetSolverOptions["-eps_tol 1e-10 -pep_tol 1e-10"];
      GenerateSeparate[L]; EigenSolve[L, 3, 0, 0];
      GenerateSeparate[A]; EigenSolve[A, 3, 0, 3];
      For k In {1:3}
        PostOperation[Values_1~{k}];
        Evaluate[ $mu~{k} = $re~{k}^2 ];
        Evaluate[ $wr~{k} = Sqrt[(1 - Sqrt[1 - 4 * a * $mu~{k}]) / (2 * a)],
                  $wi~{k} = 0 ];
        PostOperation[Values_3~{k}];
      EndFor
      Call Check;
    }
  }
  { Name RationalFunction;
    System {
      { Name L; NameOfFormulation F_1; Type Complex; }
      { Name A; NameOfFormulation F_4; Type Complex; }
    }
    Operation {
      SetSolverOptions["-eps_tol 1e-10"];
      GenerateSeparate[L]; EigenSolve[L, 3, 0, 0];
      // (the region is also that of the linear solver: it is set after it)
      SetSolverOptions["-nep_tol 1e-10 -rg_type interval -rg_interval_endpoints -3,1,1,7.5"];
      GenerateSeparate[A];
      EigenSolve[A, 3, 0, 3, Keep[], { {1}, {1, 0, 0} }, { {1}, {b, 1} }];
      For k In {1:3}
        PostOperation[Values_1~{k}];
        Evaluate[ $mu~{k} = $re~{k}^2 ];
        Evaluate[ $wr~{k} = Sqrt[$mu~{k} - (b * $mu~{k})^2 / 4],
                  $wi~{k} = b * $mu~{k} / 2 ];
        PostOperation[Values_4~{k}];
      EndFor
      Call Check;
    }
  }
  { Name RationalConstant;
    System {
      { Name L; NameOfFormulation F_1; Type Complex; }
      { Name A; NameOfFormulation F_5; Type Complex; }
    }
    Operation {
      SetSolverOptions["-eps_tol 1e-10"];
      GenerateSeparate[L]; EigenSolve[L, 3, 0, 0];
      SetSolverOptions["-nep_tol 1e-10 -rg_type interval -rg_interval_endpoints -3,1,1,7.5"];
      GenerateSeparate[A];
      EigenSolve[A, 3, 0, 3, Keep[], { {1}, {1, 0, 0} }, { {1}, {b, 1} }];
      For k In {1:3}
        PostOperation[Values_1~{k}];
        Evaluate[ $mu~{k} = $re~{k}^2 ];
        Evaluate[ $wr~{k} = Sqrt[$mu~{k} - (b * $mu~{k})^2 / 4],
                  $wi~{k} = b * $mu~{k} / 2 ];
        PostOperation[Values_5~{k}];
      EndFor
      Call Check;
    }
  }
}

// (the systems share the function space: each post-processing names its
// system)
PostProcessing {
  { Name P_1; NameOfFormulation F_1; NameOfSystem L;
    Quantity {
      { Name re; Value { Term { [ $EigenvalueReal ]; In Domain; Jacobian J; } } }
      { Name im; Value { Term { [ $EigenvalueImag ]; In Domain; Jacobian J; } } }
    }
  }
  For f In {2:5}
    { Name P~{f}; NameOfFormulation F~{f}; NameOfSystem A;
      Quantity {
        { Name re; Value { Term { [ $EigenvalueReal ]; In Domain; Jacobian J; } } }
        { Name im; Value { Term { [ $EigenvalueImag ]; In Domain; Jacobian J; } } }
      }
    }
  EndFor
}

PostOperation {
  For f In {1:5}
    For k In {1:3}
      { Name Values~{f}~{k}; NameOfPostProcessing P~{f};
        Operation {
          Print[ re, OnPoint {0.5, 0.5, 0}, TimeStep k - 1, Format Table,
                 StoreInVariable $re~{k}, File > "re.txt" ];
          Print[ im, OnPoint {0.5, 0.5, 0}, TimeStep k - 1, Format Table,
                 StoreInVariable $im~{k}, File > "im.txt" ];
        }
      }
    EndFor
  EndFor
}
