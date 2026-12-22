// EigenSolve of a complex system after MPI_SetCommSelf, each rank asking for
// another number of eigenvalues: in real arithmetic the eigenpairs of the
// complex system are selected with scalar products, which must be those of
// the rank alone (the run used to hang). Mesh: post_regions.geo.

Group { Domain = Region[1]; Left = Region[2]; Right = Region[3]; Bot = Region[4]; }
Constraint { { Name D; Case { { Region Region[{Left, Right}]; Value 0; } } } }
Integration { { Name I; Case { { Type Gauss; Case {
  { GeoElement Triangle; NumberOfPoints 3; }
  { GeoElement Line; NumberOfPoints 2; } } } } } }
Jacobian { { Name J; Case { { Region Bot; Jacobian Sur; }
                            { Region All; Jacobian Vol; } } } }
FunctionSpace {
  { Name H; Type Form0;
    BasisFunction { { Name s; NameOfCoef u; Function BF_Node;
        Support Region[{Domain, Bot}]; Entity NodesOf[All]; } }
    Constraint { { NameOfCoef u; EntityType NodesOf; NameOfConstraint D; } }
  }
}
Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{d u}, {d u} ]; In Domain; Jacobian J; Integration I; }
      Integral { [ Complex[0, 3] * Dof{u}, {u} ]; In Bot; Jacobian J;
        Integration I; }
      Integral { DtDtDof[ Dof{u}, {u} ]; In Domain; Jacobian J; Integration I; }
    }
  }
}
Resolution {
  { Name Eigen;
    System { { Name A; NameOfFormulation F; Type Complex; } }
    Operation {
      MPI_SetCommSelf[];
      GenerateSeparate[A];
      EigenSolve[A, 2 + 2 * MPI_Rank, 0, 0];
      // (the first rank, which asks for 2 eigenvalues on any number of ranks)
      If(MPI_Rank == 0)
        PostOperation[P];
      EndIf
    }
  }
}
PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name w; Value { Term { [ Complex[$EigenvalueReal, $EigenvalueImag] ];
            In Domain; Jacobian J; } } }
    }
  }
}
PostOperation {
  { Name P; NameOfPostProcessing P;
    Operation {
      Print[ w, OnPoint{0.5, 0.5, 0}, Format Table,
        File "eigen_comm_self.txt" ];
    }
  }
}
