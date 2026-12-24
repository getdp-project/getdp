/* Time-harmonic Maxwell equations (electric field, edge elements) in two
   materials with different wave numbers, with an absorbing condition on the
   boundary, for the optimized restricted additive Schwarz method (ORAS) on a
   mesh partitioned with an overlap, e.g.

     gmsh maxwell_oras.geo -3 -part 4 -overlap 1 -save_all -o oras.msh
     mpiexec -n 4 getdp maxwell_oras.pro -msh oras.msh -solve Maxwell
       -ksp_type gmres -pc_type asm -sub_pc_type lu -getdp_mesh_overlap

   The transmission condition on the boundary of each subdomain is the
   impedance condition of the boundary (on the tangential trace of e, which is
   what an edge quantity is on a surface), with the wave number of the material
   of the subdomain along it (see helmholtz_oras.pro); Transmission = 0 leaves
   it out, for the plain restricted additive Schwarz method (RAS). With
   TransmissionOrder = 2 the condition has a second-order term in the surface
   curl of e (the term [ Beta / k * Dof{d e}, {d e} ], {d e} being the surface
   curl on the elements of SubdomainBoundary), whose coefficient depends on the
   problem, the mesh and the overlap: here, with one layer of overlap, none of
   a few values helps (25 iterations or more on 8 ranks).

   With Lee = 1 the condition is that of J.-F. Lee, of order 2, with auxiliary
   unknowns r (on edges) and rho (on nodes) that are only in the matrices of the
   subdomains (lc being the size of the mesh).

   With PCHPDDM (-pc_type hpddm), GenEO = 1 gives the right-hand side of the
   GenEO eigenproblems of its coarse space, the positive operator curl curl +
   k^2 on each subdomain (H-GenEO, see helmholtz_oras.pro): with ORAS and 40
   eigenvectors per subdomain, 18 iterations instead of 21 on 4 ranks, 25
   instead of 28 on 8, with the eigenvalues of smallest real part
   (-pc_hpddm_levels_1_eps_target -1 -pc_hpddm_levels_1_eps_target_real). */

DefineConstant[ Transmission = 1, TransmissionOrder = 1, k0 = 10,
                ReBeta = 0.25, ImBeta = 0.25, GenEO = 0, Lee = 0, lc = 0.07 ];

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
  Sigma = SubdomainBoundary[Domain];
}

Function {
  k[Region[{Left, BoundaryLeft}]] = k0;
  k[Region[{Right, BoundaryRight}]] = 2 * k0;
  i[] = Complex[0, 1];
  beta[] = Complex[ReBeta, ImBeta] / k[];
  a[] = 1 / (1 + i[] * Sqrt[(Pi / lc)^2 - k[]^2] / k[]);
  // a current in a small ball on the left
  j[] = (SquNorm[XYZ[] - Vector[0.25, 0.4, 0.5]] < 0.1^2) ?
    Vector[0, 0, 1] : Vector[0, 0, 0];
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Vol; } } }
  { Name Sur; Case { { Region All; Jacobian Sur; } } }
}

Integration {
  { Name I; Case { { Type Gauss; Case {
    { GeoElement Triangle; NumberOfPoints 3; }
    { GeoElement Tetrahedron; NumberOfPoints 4; } } } } }
}

FunctionSpace {
  { Name Hcurl; Type Form1;
    BasisFunction {
      { Name se; NameOfCoef ee; Function BF_Edge;
        Support Region[{Domain, Boundary}]; Entity EdgesOf[All]; }
    }
  }
  // the auxiliary unknowns of the condition of J.-F. Lee
  { Name Hcurl_r; Type Form1;
    BasisFunction {
      { Name se; NameOfCoef ee; Function BF_Edge;
        Support Domain; Entity EdgesOf[Sigma]; }
    }
  }
  { Name Hgrad_rho; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node;
        Support Domain; Entity NodesOf[Sigma]; }
    }
  }
}

Formulation {
  { Name Maxwell; Type FemEquation;
    Quantity {
      { Name e; Type Local; NameOfSpace Hcurl; }
      If(Lee)
        { Name r; Type Local; NameOfSpace Hcurl_r; }
        { Name rho; Type Local; NameOfSpace Hgrad_rho; }
      EndIf
    }
    Equation {
      Integral { [ Dof{d e}, {d e} ]; In Domain; Jacobian Vol; Integration I; }
      Integral { [ -k[]^2 * Dof{e}, {e} ]; In Domain; Jacobian Vol;
        Integration I; }
      Integral { [ -j[], {e} ]; In Domain; Jacobian Vol; Integration I; }
      // absorbing condition: n x curl e - i k n x (n x e) = 0
      Integral { [ -i[] * k[] * Dof{e}, {e} ]; In Boundary; Jacobian Sur;
        Integration I; }
      // the same on the boundaries of the subdomains, in the local matrices of
      // ORAS only
      If(Transmission && !Lee)
        Integral { [ -i[] * k[] * Dof{e}, {e} ]; In Sigma; Jacobian Sur;
          Integration I; }
        If(TransmissionOrder == 2)
          Integral { [ beta[] * Dof{d e}, {d e} ]; In Sigma; Jacobian Sur;
            Integration I; }
        EndIf
      EndIf
      // the condition of J.-F. Lee
      If(Transmission && Lee)
        Integral { [ -i[] * k[] * Dof{r}, {e} ]; In Sigma; Jacobian Sur;
          Integration I; }
        Integral { [ -Dof{e}, {r} ]; In Sigma; Jacobian Sur; Integration I; }
        Integral { [ Dof{r}, {r} ]; In Sigma; Jacobian Sur; Integration I; }
        Integral { [ a[] / k[]^2 * Dof{d e}, {d r} ]; In Sigma; Jacobian Sur;
          Integration I; }
        Integral { [ a[] / k[]^2 * Dof{d rho}, {r} ]; In Sigma; Jacobian Sur;
          Integration I; }
        Integral { [ Dof{rho}, {rho} ]; In Sigma; Jacobian Sur;
          Integration I; }
        Integral { [ Dof{r}, {d rho} ]; In Sigma; Jacobian Sur;
          Integration I; }
      EndIf
      // the positive operator of the GenEO eigenproblems
      If(GenEO)
        Integral { [ Dof{d e}, {d e} ]; In Domain; Jacobian Vol;
          Integration I; MatrixIndex[GenEOBlock]; }
        Integral { [ k[]^2 * Dof{e}, {e} ]; In Domain; Jacobian Vol;
          Integration I; MatrixIndex[GenEOBlock]; }
      EndIf
    }
  }
}

Resolution {
  { Name Maxwell;
    System { { Name A; NameOfFormulation Maxwell; Type Complex; } }
    Operation {
      If(GenEO)
        SetSolverMatrix[A, GenEOBlock, "GenEO"];
      EndIf
      Generate[A]; Solve[A]; SaveSolution[A];
    }
  }
}

PostProcessing {
  { Name Maxwell; NameOfFormulation Maxwell;
    Quantity {
      { Name e; Value { Term { [ {e} ]; In Domain; Jacobian Vol; } } }
      { Name norm; Value { Integral { [ SquNorm[{e}] ]; In Domain;
        Jacobian Vol; Integration I; } } }
    }
  }
}

PostOperation {
  { Name Maxwell; NameOfPostProcessing Maxwell;
    Operation {
      Print[ norm[Domain], OnGlobal, Format Table, File "maxwell_norm.txt" ];
      Print[ e, OnLine {{0.05, 0.5, 0.5} {0.95, 0.5, 0.5}} {40}, Format Table,
        File "maxwell_line.txt" ];
    }
  }
}
