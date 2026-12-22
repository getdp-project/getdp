/* The scaling of the eigenvectors of a complex system, on the unit square of
   parallel.geo:

   getdp eigen_scaling.pro -msh parallel.msh -solve Eigen

   The modes of -Laplacian(u) + 3 i x u = w^2 u, with u = 0 on the left and the
   right sides, are complex. EigenSolve scales an eigenvector so that its
   largest value has modulus 1. With PETSc in real arithmetic the real and the
   imaginary parts of a complex value are two values of the vector, and it was
   the largest of them that was 1: the eigenvectors of the three first modes
   were 1.02, 1.29 and 1.14 times larger than with PETSc in complex arithmetic
   (on the mesh of the test, gmsh parallel.geo -2 -clscale 4). The integral of
   |u|^2 of each mode (energy.txt), which does not depend on the phase of the
   mode, must be the same in real and in complex arithmetic: 0.491450, 0.248738
   and 0.468237 on that mesh (they were 0.507954, 0.415657 and 0.611644 in real
   arithmetic). */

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
      Integral { [ Complex[0, 3] * X[] * Dof{u}, {u} ]; In Domain; Jacobian J; Integration I; }
      Integral { DtDtDof[ Dof{u}, {u} ]; In Domain; Jacobian J; Integration I; }
    }
  }
}

Resolution {
  { Name Eigen;
    System { { Name A; NameOfFormulation F; Type Complex; } }
    Operation {
      SetSolverOptions["-eps_tol 1e-10"];
      GenerateSeparate[A];
      EigenSolve[A, 3, 0, 0];
      PostOperation[Energy];
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name energy; Value { Integral { [ SquNorm[{u}] ];
            In Domain; Jacobian J; Integration I; } } }
    }
  }
}

PostOperation {
  { Name Energy; NameOfPostProcessing P;
    Operation {
      Print[ energy[Domain], OnGlobal, Format Table, File "energy.txt" ];
    }
  }
}
