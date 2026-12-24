/* Helmholtz equation in two materials with different wave numbers, with an
   absorbing condition on the boundary, for the optimized restricted additive
   Schwarz method (ORAS) on a mesh partitioned with an overlap, e.g.

     gmsh helmholtz_oras.geo -2 -part 4 -overlap 1 -save_all -o oras.msh
     mpiexec -n 4 getdp helmholtz_oras.pro -msh oras.msh -solve Helmholtz
       -ksp_type gmres -pc_type asm -sub_pc_type lu -getdp_mesh_overlap

   The transmission condition on the boundary of each subdomain is the
   absorbing condition of the boundary, with the wave number of the material of
   the subdomain along it (SubdomainBoundary[Domain]: k[] takes the region of
   the element of the subdomain); Transmission = 0 leaves it out, for the plain
   restricted additive Schwarz method (RAS). With TransmissionOrder = 2 the
   condition has a second-order term in the tangential derivatives of u (the
   term [ Beta / k * Dof{d u}, {d u} ], {d u} being the tangential gradient on
   the elements of SubdomainBoundary), whose coefficient depends on the problem,
   the mesh and the overlap. With one layer of overlap, the second-order Taylor
   coefficient (Beta = i/2) does not help here; on 8 ranks, 0.25 (1 + i), the
   best of a few values, takes 31 iterations instead of 33 on a mesh twice
   finer (lc = 0.01), and 28 instead of 27 on this one.

   With NbrPade > 0 the condition is instead a Pade approximation, with this
   number of terms, of the square root of 1 + (tangential Laplacian) / k^2. Its
   auxiliary unknowns phi are on the boundaries of the subdomains, and only in
   their matrices: they are not unknowns of the system. With Pml = 1 the overlap
   of the subdomains is a perfectly matched layer: the terms on Overlap[Domain]
   are added to those of the system there (the overlap must have a few layers,
   e.g. -overlap 3; with ORAS the solution of the subdomains is also used next to
   the partitions, hence the distance PmlStart without damping).

   The same terms are used by the substructured solver (-getdp_substructured), on
   the interfaces of the partitions, or with their overlap as part of the
   transmission operator (with -getdp_mesh_overlap in addition; see the tests in
   CMakeLists.txt).

   Sheet = 1 adds a surface term between the materials (see helmholtz_oras.geo).
   PeriodicY = 1 links the top of the domain to its bottom, also for the
   auxiliary unknowns of the Pade condition. The same problem is solved in 3D on
   the mesh of helmholtz_oras_3d.geo, where the ends of the boundaries of the
   subdomains (EndsOfSigma) are lines.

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
                ReBeta = 0.25, ImBeta = 0.25, GenEO = 0, NbrPade = 0,
                Pml = 0, PmlStart = 0, Sheet = 0, PeriodicY = 0 ];

// The block (MatrixIndex) of the operator of the GenEO eigenproblems, which
// SetSolverMatrix keeps apart from the system: 4 is the first number that is not
// a block of GenerateOnly (0 to 3)
GenEOBlock = 4;

Group {
  Left = Region[1]; Right = Region[2];
  BoundaryLeft = Region[3]; BoundaryRight = Region[4];
  Boundary = Region[{BoundaryLeft, BoundaryRight}];
  Domain = Region[{Left, Right}];
  // the sheet between the materials (Sheet = 1)
  Middle = Region[5];
  // the sides that are linked (PeriodicY = 1)
  Bottom = Region[6]; Top = Region[7];
  // the boundaries of the subdomains, in the regions of Domain
  Sigma = SubdomainBoundary[Domain];
  // and their ends on the boundary, in the regions of Boundary
  EndsOfSigma = SubdomainBoundary[Boundary];
  // the overlap of the subdomains, in the regions of Domain
  Layers = Overlap[Domain];
}

Function {
  k[Region[{Left, BoundaryLeft}]] = k0;
  k[Region[{Right, BoundaryRight}]] = 2 * k0;
  i[] = Complex[0, 1];
  beta[] = Complex[ReBeta, ImBeta] / k[];
  // the PML in the overlap of the subdomains: n is the direction from the
  // partition, and the coordinate along it is stretched by s, beyond the
  // distance PmlStart, with a damping that is infinite on the boundary
  v[] = VectorFromPartition[];
  n[] = Unit[v[]];
  s[] = (Norm[v[]] > PmlStart) ?
    1 + i[] / (k[] * Norm[VectorToSubdomainBoundary[]]) : 1;
  // a source on a small disk on the left
  f[] = (SquNorm[XYZ[] - Vector[0.25, 0.4, 0]] < 0.05^2) ? 1 : 0;
}

Constraint {
  { Name Periodicity;
    Case {
      If(PeriodicY)
        { Region Top; Type Link; RegionRef Bottom; Coefficient 1;
          Function Vector[X[], Y[] - 1, Z[]]; }
      EndIf
    }
  }
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Vol; } } }
  { Name Sur; Case { { Region All; Jacobian Sur; } } }
  { Name Lin; Case { { Region All; Jacobian Lin; } } }
}

Integration {
  { Name I; Case { { Type Gauss; Case {
    { GeoElement Point; NumberOfPoints 1; }
    { GeoElement Line; NumberOfPoints 2; }
    { GeoElement Triangle; NumberOfPoints 3; }
    { GeoElement Tetrahedron; NumberOfPoints 4; } } } } }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node;
        Support Region[{Domain, Boundary, Middle, Bottom, Top}];
        Entity NodesOf[All]; }
    }
    Constraint {
      { NameOfCoef un; EntityType NodesOf; NameOfConstraint Periodicity; }
    }
  }
  // the auxiliary unknowns of the Pade condition
  For h In {1:NbrPade}
    { Name H~{h}; Type Form0;
      BasisFunction {
        { Name sn; NameOfCoef un; Function BF_Node;
          Support Region[{Domain, Boundary, Bottom, Top}];
          Entity NodesOf[Sigma]; }
      }
      Constraint {
        { NameOfCoef un; EntityType NodesOf; NameOfConstraint Periodicity; }
      }
    }
  EndFor
}

Formulation {
  { Name Helmholtz; Type FemEquation;
    Quantity {
      { Name u; Type Local; NameOfSpace H; }
      For h In {1:NbrPade}
        { Name phi~{h}; Type Local; NameOfSpace H~{h}; }
      EndFor
    }
    Equation {
      Integral { [ Dof{d u}, {d u} ]; In Domain; Jacobian Vol; Integration I; }
      Integral { [ -k[]^2 * Dof{u}, {u} ]; In Domain; Jacobian Vol;
        Integration I; }
      Integral { [ -f[], {u} ]; In Domain; Jacobian Vol; Integration I; }
      // absorbing condition: d_n u - i k u = 0
      Integral { [ -i[] * k[] * Dof{u}, {u} ]; In Boundary; Jacobian Sur;
        Integration I; }
      If(Sheet)
        Integral { [ (0.4 - 0.7 * i[]) * k0 * Dof{u}, {u} ]; In Middle;
          Jacobian Sur; Integration I; }
      EndIf
      // the same on the boundaries of the subdomains, in the local matrices of
      // ORAS only
      If(Transmission && !NbrPade)
        Integral { [ -i[] * k[] * Dof{u}, {u} ]; In Sigma; Jacobian Sur;
          Integration I; }
        If(TransmissionOrder == 2)
          Integral { [ beta[] * Dof{d u}, {d u} ]; In Sigma; Jacobian Sur;
            Integration I; }
        EndIf
      EndIf
      // the Pade condition, a rational approximation of the square root of
      // 1 + (tangential Laplacian) / k^2 with auxiliary unknowns phi, which are
      // only in the local matrices
      If(Transmission && NbrPade)
        Integral { [ -i[] * k[] * OSRC_C0[]{NbrPade, Pi/4} * Dof{u}, {u} ];
          In Sigma; Jacobian Sur; Integration I; }
        For h In {1:NbrPade}
          Integral { [ i[] * OSRC_Aj[]{h, NbrPade, Pi/4} / k[] *
              Dof{d phi~{h}}, {d u} ]; In Sigma; Jacobian Sur; Integration I; }
          Integral { [ -Dof{u}, {phi~{h}} ]; In Sigma; Jacobian Sur;
            Integration I; }
          Integral { [ -OSRC_Bj[]{h, NbrPade, Pi/4} / k[]^2 *
              Dof{d phi~{h}}, {d phi~{h}} ]; In Sigma; Jacobian Sur;
            Integration I; }
          Integral { [ Dof{phi~{h}}, {phi~{h}} ]; In Sigma; Jacobian Sur;
            Integration I; }
          // absorbing condition of phi at the ends of the boundaries
          Integral { [ OSRC_Aj[]{h, NbrPade, Pi/4} * Dof{phi~{h}}, {u} ];
            In EndsOfSigma; Jacobian Lin; Integration I; }
          Integral { [ OSRC_Bj[]{h, NbrPade, Pi/4} * i[] / k[] *
              Dof{phi~{h}}, {phi~{h}} ]; In EndsOfSigma; Jacobian Lin;
            Integration I; }
        EndFor
      EndIf
      // the PML: the difference with the terms of the system on the overlap
      If(Pml)
        Integral { [ ((1 / s[] - s[]) * SquDyadicProduct[n[]]) * Dof{d u},
            {d u} ]; In Layers; Jacobian Vol; Integration I; }
        Integral { [ (s[] - 1) * Dof{d u}, {d u} ]; In Layers; Jacobian Vol;
          Integration I; }
        Integral { [ -k[]^2 * (s[] - 1) * Dof{u}, {u} ]; In Layers;
          Jacobian Vol; Integration I; }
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
