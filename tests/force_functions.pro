/* The force functions of F_Misc.cpp (VirtualWork, NodeForceDensity, Felec,
   dF{x,y,z}du{x,y,z}, dF{x,y,z}dv, dWed{x,y,z}dv), to check that their values
   do not change (the results are compared with the references), on the mesh
   of force_functions.geo:

   getdp force_functions.pro -msh force_functions.msh -solve R

   They are applied to the Dofs of a term (each one to the basis function of
   its node), and VirtualWork, NodeForceDensity and Felec assemble the diagonal
   of the elementary matrices only. Each function is assembled in a term of its
   own, with its own factor, added to a mass matrix: the solution, printed at
   the nodes, depends on all of them. */

Group { Box = Region[1]; }

Jacobian { { Name J; Case { { Region All; Jacobian Vol; } } } }

Integration {
  { Name I; Case { { Type Gauss; Case { { GeoElement Tetrahedron; NumberOfPoints 4; } } } } }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef vn; Function BF_Node; Support Box;
        Entity NodesOf[All]; }
    }
  }
}

Function {
  c = 1e-4;
  // a vector field for the arguments (the force functions use the gradients
  // of the basis functions of the Dofs)
  w[] = Vector[1 + X[], 2 - Y[], 3 + Z[]];
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name v; Type Local; NameOfSpace H; } }
    Equation {
      Galerkin { [ Dof{v}, {v} ]; In Box; Jacobian J; Integration I; }
      Galerkin { [ -1, {v} ]; In Box; Jacobian J; Integration I; }
      Galerkin { [ c * w[] * VirtualWork[Dof{d v}], {v} ]; In Box; Jacobian J; Integration I; }
      Galerkin { [ 2 * c * w[] * Felec[Dof{d v}], {v} ]; In Box; Jacobian J; Integration I; }
      Galerkin { [ 3 * c * w[] * NodeForceDensity[TensorSym[1, 0.5, 0.2, 2, 0.3, 3] * CompX[Dof{d v}]], {v} ];
        In Box; Jacobian J; Integration I; }
      Galerkin { [ 5 * c * w[] * dFxdux[Dof{d v}], {v} ]; In Box; Jacobian J; Integration I; }
      Galerkin { [ 7 * c * w[] * dFydux[Dof{d v}], {v} ]; In Box; Jacobian J; Integration I; }
      Galerkin { [ 11 * c * w[] * dFzdux[Dof{d v}], {v} ]; In Box; Jacobian J; Integration I; }
      Galerkin { [ 13 * c * w[] * dFxduy[Dof{d v}], {v} ]; In Box; Jacobian J; Integration I; }
      Galerkin { [ 17 * c * w[] * dFyduy[Dof{d v}], {v} ]; In Box; Jacobian J; Integration I; }
      Galerkin { [ 19 * c * w[] * dFzduy[Dof{d v}], {v} ]; In Box; Jacobian J; Integration I; }
      Galerkin { [ 23 * c * w[] * dFxduz[Dof{d v}], {v} ]; In Box; Jacobian J; Integration I; }
      Galerkin { [ 29 * c * w[] * dFyduz[Dof{d v}], {v} ]; In Box; Jacobian J; Integration I; }
      Galerkin { [ 31 * c * w[] * dFzduz[Dof{d v}], {v} ]; In Box; Jacobian J; Integration I; }
      Galerkin { [ 37 * c * w[] * dFxdv[Dof{d v}], {v} ]; In Box; Jacobian J; Integration I; }
      Galerkin { [ 41 * c * w[] * dFydv[Dof{d v}], {v} ]; In Box; Jacobian J; Integration I; }
      Galerkin { [ 43 * c * w[] * dFzdv[Dof{d v}], {v} ]; In Box; Jacobian J; Integration I; }
      Galerkin { [ 47 * c * w[] * dWedxdv[Dof{d v}], {v} ]; In Box; Jacobian J; Integration I; }
      Galerkin { [ 53 * c * w[] * dWedydv[Dof{d v}], {v} ]; In Box; Jacobian J; Integration I; }
      Galerkin { [ 59 * c * w[] * dWedzdv[Dof{d v}], {v} ]; In Box; Jacobian J; Integration I; }
    }
  }
}

Resolution {
  { Name R; System { { Name A; NameOfFormulation F; } }
    Operation { Generate[A]; Solve[A]; SaveSolution[A]; PostOperation[P]; }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity { { Name v; Value { Local { [ {v} ]; In Box; Jacobian J; } } } }
  }
}

PostOperation {
  { Name P; NameOfPostProcessing P;
    Operation { Print[ v, OnElementsOf Box, Format NodeTable, File "v.txt" ]; }
  }
}
