/* Helmholtz equation in two materials with different wave numbers, with an
   absorbing condition on the boundary, for the optimized restricted additive
   Schwarz method (ORAS) on a mesh partitioned with an overlap, e.g.

     gmsh helmholtz_oras.geo -2 -part 4 -overlap 1 -save_all -o oras.msh
     mpiexec -n 4 getdp helmholtz_oras.pro -msh oras.msh -solve Helmholtz
       -ksp_type gmres -pc_type asm -sub_pc_type lu -getdp_mesh_overlap

   The transmission condition on the boundary of each subdomain is the
   absorbing condition of the boundary, with the wave number of the material of
   the subdomain along it (OverlapBoundary[Domain]: k[] takes the region of the
   element of the subdomain); Transmission = 0 leaves it out, for the plain
   restricted additive Schwarz method (RAS). With TransmissionOrder = 2 the
   condition has a second-order term in the tangential derivatives of u (the
   term [ Beta / k * Dof{d u}, {d u} ], {d u} being the tangential gradient on
   the elements of OverlapBoundary), whose coefficient depends on the problem,
   the mesh and the overlap. With one layer of overlap, the second-order Taylor
   coefficient (Beta = i/2) does not help here; on 8 ranks, 0.25 (1 + i), the
   best of a few values, takes 31 iterations instead of 33 on a mesh twice
   finer (lc = 0.01), and 28 instead of 27 on this one.

   With PCHPDDM (-pc_type hpddm), GenEO = 1 gives the right-hand side of the
   GenEO eigenproblems of its coarse space, the positive operator -Delta + k^2
   on each subdomain (H-GenEO), and GenEO = 2 gives the Laplacian for both of
   their sides (Delta-GenEO): the terms of the block GenEOBlock are kept apart
   from the system by SetSolverMatrix, and only assembled on the subdomains.
   Neither does better than the default here (the local Neumann matrices and the
   restriction of the system matrix): with ORAS on 4 and 8 ranks (lc = 0.02,
   rtol 1e-8) and 20 to 300 eigenvectors per subdomain, 16-17 and 25-26
   iterations by default, 19-31 and 29-39 with H-GenEO (eigenvalues of smallest
   real part, -pc_hpddm_levels_1_eps_target -1
   -pc_hpddm_levels_1_eps_target_real), 32-35 and 49-52 with Delta-GenEO. */

DefineConstant[ Transmission = 1, TransmissionOrder = 1, k0 = 30,
                ReBeta = 0.25, ImBeta = 0.25, GenEO = 0 ];

// The block (MatrixIndex) of the operator of the GenEO eigenproblems, which
// SetSolverMatrix keeps apart from the system: 4 is the first number that is not
// a block of GenerateOnly (0 to 3)
GenEOBlock = 4;

Group {
  Left = Region[1]; Right = Region[2];
  BoundaryLeft = Region[3]; BoundaryRight = Region[4];
  Boundary = Region[{BoundaryLeft, BoundaryRight}];
  Domain = Region[{Left, Right}];
  // the boundaries of the subdomains, in the regions of Domain
  Sigma = OverlapBoundary[Domain];
}

Function {
  k[Region[{Left, BoundaryLeft}]] = k0;
  k[Region[{Right, BoundaryRight}]] = 2 * k0;
  i[] = Complex[0, 1];
  beta[] = Complex[ReBeta, ImBeta] / k[];
  // a source on a small disk on the left
  f[] = (SquNorm[XYZ[] - Vector[0.25, 0.4, 0]] < 0.05^2) ? 1 : 0;
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Vol; } } }
  { Name Sur; Case { { Region All; Jacobian Sur; } } }
}

Integration {
  { Name I; Case { { Type Gauss; Case {
    { GeoElement Line; NumberOfPoints 2; }
    { GeoElement Triangle; NumberOfPoints 3; } } } } }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node;
        Support Region[{Domain, Boundary}]; Entity NodesOf[All]; }
    }
  }
}

Formulation {
  { Name Helmholtz; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{d u}, {d u} ]; In Domain; Jacobian Vol; Integration I; }
      Integral { [ -k[]^2 * Dof{u}, {u} ]; In Domain; Jacobian Vol;
        Integration I; }
      Integral { [ -f[], {u} ]; In Domain; Jacobian Vol; Integration I; }
      // absorbing condition: d_n u - i k u = 0
      Integral { [ -i[] * k[] * Dof{u}, {u} ]; In Boundary; Jacobian Sur;
        Integration I; }
      // the same on the boundaries of the subdomains, in the local matrices of
      // ORAS only
      If(Transmission)
        Integral { [ -i[] * k[] * Dof{u}, {u} ]; In Sigma; Jacobian Sur;
          Integration I; }
        If(TransmissionOrder == 2)
          Integral { [ beta[] * Dof{d u}, {d u} ]; In Sigma; Jacobian Sur;
            Integration I; }
        EndIf
      EndIf
      // the positive operator of the GenEO eigenproblems
      If(GenEO)
        Integral { [ Dof{d u}, {d u} ]; In Domain; Jacobian Vol;
          Integration I; MatrixIndex[GenEOBlock]; }
      EndIf
      If(GenEO == 1)
        Integral { [ k[]^2 * Dof{u}, {u} ]; In Domain; Jacobian Vol;
          Integration I; MatrixIndex[GenEOBlock]; }
      EndIf
    }
  }
}

Resolution {
  { Name Helmholtz;
    System { { Name A; NameOfFormulation Helmholtz; Type Complex; } }
    Operation {
      If(GenEO)
        SetSolverMatrix[A, GenEOBlock, "GenEO"];
      EndIf
      If(GenEO == 2)
        SetSolverMatrix[A, GenEOBlock, "Neumann"];
      EndIf
      Generate[A]; Solve[A]; SaveSolution[A];
    }
  }
}

PostProcessing {
  { Name Helmholtz; NameOfFormulation Helmholtz;
    Quantity {
      { Name u; Value { Term { [ {u} ]; In Domain; Jacobian Vol; } } }
      { Name norm; Value { Integral { [ SquNorm[{u}] ]; In Domain;
        Jacobian Vol; Integration I; } } }
    }
  }
}

PostOperation {
  { Name Helmholtz; NameOfPostProcessing Helmholtz;
    Operation {
      Print[ norm[Domain], OnGlobal, Format Table, File "helmholtz_norm.txt" ];
      Print[ u, OnLine {{0.05, 0.5, 0} {0.95, 0.5, 0}} {50}, Format Table,
        File "helmholtz_line.txt" ];
    }
  }
}
