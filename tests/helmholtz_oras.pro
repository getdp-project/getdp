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
   finer (lc = 0.01), and 28 instead of 27 on this one. */

DefineConstant[ Transmission = 1, TransmissionOrder = 1, k0 = 30,
                ReBeta = 0.25, ImBeta = 0.25 ];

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
    }
  }
}

Resolution {
  { Name Helmholtz;
    System { { Name A; NameOfFormulation Helmholtz; Type Complex; } }
    Operation { Generate[A]; Solve[A]; SaveSolution[A]; }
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
