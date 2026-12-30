// This bonus applies the optimized Schwarz methods of tutorial 18 to the
// time-harmonic Maxwell equations, with edge elements: the electric field e
// radiated by a small antenna in a block of ground made of three layers and a
// cavity, whose relative permittivity ranges from 16 to 1 (see ground.geo), as
// seen by a ground-penetrating radar:
//
//   curl curl e - k^2 e = source,  with k = 2 Pi Freq Sqrt(eps_r) / c0,
//
// with the absorbing (Silver-Muller) condition n x curl e = i k n x (n x e)
// on all the faces of the block. The edge elements are of second order (see
// tutorial 11), with 5 elements per wavelength: those of lowest order would
// need a much finer mesh for the same accuracy.
//
// The two methods are those of the tutorial: the optimized restricted
// additive Schwarz method (ORAS, "-getdp_mesh_overlap") and the substructured
// optimized Schwarz method ("-getdp_substructured"). The transmission
// conditions are again terms of the formulation on the boundary of the
// subdomain of each process ("SubdomainBoundary"). On these triangles an edge
// quantity like e is its tangential trace, and {d e} its surface curl. The
// best condition is now n x curl e = i k Lambda (n x (e x n)), with the
// operator Lambda = (1 + grad div / k^2)^(-1/2) (1 - curl curl / k^2), made of
// the surface gradient, divergence and curl. "Transmission" chooses its
// approximation:
//
//  - 0: none, i.e. ASM (with "-getdp_mesh_overlap" only);
//
//  - 1: first order, Lambda = 1: the absorbing condition of the domain;
//
//  - 2: second order, with the surface curl-curl term only, and the
//    coefficients of the tutorial: n x curl e = S e + dS curl curl e;
//
//  - 3: a Pade approximation of the square root with "NbrPade" terms, which
//    takes both parts of Lambda into account, with auxiliary fields on the
//    boundary of the subdomain: a tangential field r, and one tangential
//    field phi_j and one scalar field rho_j per term;
//
//  - 4: a perfectly matched layer (PML) in the overlap of the subdomain, on a
//    mesh with a few layers of overlap ("-overlap 3"), with
//    "-getdp_mesh_overlap" for both methods.
//
// As in the tutorial, the auxiliary fields are only unknowns of the matrices
// of the subdomains, and none of these terms changes the solution. What to
// expect: with an overlap the condition of first order is again enough, and
// only the PML saves iterations, at the price of much larger subdomains.
// Without overlap the conditions matter: the one of second order saves a
// quarter to a third of the iterations of the first order one, and the Pade
// condition more than half (with two terms: more do not help on these
// partitions, and each one adds a tangential and a scalar field). With a
// PETSc built with real numbers the iterations are the same with an overlap,
// and more numerous without (several times more at first order).
// See the README.md file for the command lines.

Include "ground_common.pro";

DefineConstant[
  LinearSolver = {0, Choices{0 = "Direct (MUMPS)",
                             1 = "Schwarz with overlap (ASM, ORAS)",
                             2 = "Substructured optimized Schwarz"},
    Name "Parameters/1Linear solver"},
  Transmission = {2, Choices{0 = "None (ASM)",
                             1 = "First order",
                             2 = "Second order",
                             3 = "Pade",
                             4 = "PML in the overlap"},
    Name "Parameters/1Transmission condition"},
  NbrPade = {2, Min 1, Max 8, Step 1, Visible (Transmission == 3),
    Name "Parameters/1Number of Pade terms"},
  Tolerance = {1e-6, Name "Parameters/1Relative tolerance"},
  ElementOrder = {2, Min 0, Max 3, Step 1,
    Name "Parameters/2Order of the elements"},
  MaxIt = {500, Name "Parameters/1Maximum number of iterations"},
  R_ = {"Analysis", Name "GetDP/1ResolutionChoices", Visible 0},
  P_ = {"Results", Name "GetDP/2PostOperationChoices", Visible 0}
];

Group {
  Top = Region[1];
  Middle = Region[2];
  Bottom = Region[3];
  Cavity = Region[4];
  BoundaryTop = Region[12];
  BoundaryMiddle = Region[13];
  BoundaryBottom = Region[14];
  Domain = Region[{Top, Middle, Bottom, Cavity}];
  Boundary = Region[{BoundaryTop, BoundaryMiddle, BoundaryBottom}];

  // the boundary of the subdomain of each process, in the regions of Domain
  // (see the tutorial), and its overlap, for the PML
  Sigma = SubdomainBoundary[Domain];
  Layers = Overlap[Domain];
}

Function {
  // the relative permittivity, also on the boundary of the layers, for the
  // absorbing condition
  epsr[Region[{Top, BoundaryTop}]] = epsTop;
  epsr[Region[{Middle, BoundaryMiddle}]] = epsMiddle;
  epsr[Region[{Bottom, BoundaryBottom}]] = epsBottom;
  epsr[Cavity] = epsCavity;

  // the wave number (Freq is in MHz)
  k[] = 2 * Pi * Freq * 1e6 * Sqrt[epsr[]] / c0;
  i[] = Complex[0, 1];

  // the current density of the antenna, along "x"
  j[] = Vector[1, 0, 0] *
    Exp[-SquNorm[XYZ[] - Vector[xAntenna, yAntenna, zAntenna]] /
        (2 * rAntenna^2)];

  // The coefficients of the condition of second order, those of the tutorial
  a = Pi / 2;
  S[] = i[] * k[] * Cos[a / 2];
  dS[] = i[] * Complex[Cos[a / 2], -Sin[a / 2]] / (2 * k[]);

  // The Pade condition: the coefficients of the tutorial, and a wave number
  // with an imaginary part in the surface operators, which regularizes them
  // for the waves that travel along the boundary
  kEps[] = Complex[1, 0.4] * k[];
  C0[] = OSRC_C0[]{NbrPade, Pi / 4};
  For j In {1:NbrPade}
    A~{j}[] = OSRC_Aj[]{j, NbrPade, Pi / 4};
    B~{j}[] = OSRC_Bj[]{j, NbrPade, Pi / 4};
  EndFor

  // The PML (see the tutorial): the coordinate along n[] is stretched by s[]
  v[] = VectorFromPartition[];
  n[] = Unit[v[]];
  pmlStart[] = (LinearSolver == 1) ?
    c0 / Sqrt[epsr[]] / (Freq * 1e6) / ElementsPerWavelength : 0;
  s[] = (Norm[v[]] > pmlStart[]) ?
    1 + i[] / (k[] * Norm[VectorToSubdomainBoundary[]]) : 1;
}

// The PETSc options of each choice of linear solver, as in the tutorial
opts = "";
If(LinearSolver == 0)
  opts = "-ksp_type preonly -pc_type lu";
ElseIf(LinearSolver == 1)
  opts = "-ksp_type gmres -pc_type asm -sub_pc_type lu";
ElseIf(LinearSolver == 2)
  opts = "-ksp_type gmres";
EndIf
If(LinearSolver)
  opts = StrCat[opts, Sprintf(
    " -ksp_rtol %g -ksp_max_it %g -ksp_gmres_restart %g", Tolerance, MaxIt,
    MaxIt)];
EndIf

FunctionSpace {
  { Name H_e; Type Form1;
    BasisFunction {
      // the functions of order "ElementOrder" on the edges, the facets and the
      // elements of the mesh (0 for the Whitney edge elements, see tutorial
      // 11)
      { Name se; NameOfCoef ee; Function BF_HcurlLegendre;
        Order ElementOrder;
        Support Region[{Domain, Boundary}]; }
    }
  }
  // The auxiliary fields of the Pade condition, tangential fields like e and
  // scalar fields of one order more: they only appear in terms on Sigma,
  // where GetDP keeps their unknowns, in the matrices of the subdomains
  If(Transmission == 3)
    { Name H_r; Type Form1;
      BasisFunction {
        { Name se; NameOfCoef ee; Function BF_HcurlLegendre;
          Order ElementOrder; Support Domain; }
      }
    }
    For j In {1:NbrPade}
      { Name H_phi~{j}; Type Form1;
        BasisFunction {
          { Name se; NameOfCoef ee; Function BF_HcurlLegendre;
            Order ElementOrder; Support Domain; }
        }
      }
      { Name H_rho~{j}; Type Form0;
        BasisFunction {
          { Name sn; NameOfCoef un; Function BF_H1Legendre;
            Order ElementOrder + 1; Support Domain; }
        }
      }
    EndFor
  EndIf
}

Formulation {
  { Name Maxwell; Type FemEquation;
    Quantity {
      { Name e; Type Local; NameOfSpace H_e; }
      If(Transmission == 3)
        { Name r; Type Local; NameOfSpace H_r; }
        For j In {1:NbrPade}
          { Name phi~{j}; Type Local; NameOfSpace H_phi~{j}; }
          { Name rho~{j}; Type Local; NameOfSpace H_rho~{j}; }
        EndFor
      EndIf
    }
    Equation {
      Integral { [ Dof{d e}, {d e} ]; In Domain; }
      Integral { [ -k[]^2 * Dof{e}, {e} ]; In Domain; }
      // the absorbing condition (on a surface an edge quantity is its
      // tangential trace)
      Integral { [ -i[] * k[] * Dof{e}, {e} ]; In Boundary; }
      // the current of the antenna
      Integral { [ -j[], {e} ]; In Top; }

      // The transmission conditions, on the boundaries of the subdomains, in
      // the matrices of the subdomains only
      If(Transmission == 1 || Transmission == 4)
        // first order (also at the end of the PML)
        Integral { [ -i[] * k[] * Dof{e}, {e} ]; In Sigma; }
      ElseIf(Transmission == 2)
        Integral { [ -S[] * Dof{e}, {e} ]; In Sigma; }
        Integral { [ dS[] * Dof{d e}, {d e} ]; In Sigma; }
      ElseIf(Transmission == 3)
        // n x curl e = i k r, with
        //   C0 r + sum_j A_j (grad rho_j - curl curl phi_j / kEps^2)
        //     = e - curl curl e / kEps^2,
        //   phi_j + B_j (grad rho_j - curl curl phi_j / kEps^2) = r,
        //   rho_j = div phi_j / kEps^2
        Integral { [ -i[] * k[] * Dof{r}, {e} ]; In Sigma; }
        Integral { [ -Dof{e}, {r} ]; In Sigma; }
        Integral { [ 1 / kEps[]^2 * Dof{d e}, {d r} ]; In Sigma; }
        Integral { [ C0[] * Dof{r}, {r} ]; In Sigma; }
        For j In {1:NbrPade}
          Integral { [ A~{j}[] * Dof{d rho~{j}}, {r} ]; In Sigma; }
          Integral { [ -A~{j}[] / kEps[]^2 * Dof{d phi~{j}}, {d r} ];
            In Sigma; }
          Integral { [ Dof{phi~{j}}, {phi~{j}} ]; In Sigma; }
          Integral { [ B~{j}[] * Dof{d rho~{j}}, {phi~{j}} ]; In Sigma; }
          Integral { [ -B~{j}[] / kEps[]^2 * Dof{d phi~{j}}, {d phi~{j}} ];
            In Sigma; }
          Integral { [ -Dof{r}, {phi~{j}} ]; In Sigma; }
          Integral { [ Dof{rho~{j}}, {rho~{j}} ]; In Sigma; }
          Integral { [ 1 / kEps[]^2 * Dof{phi~{j}}, {d rho~{j}} ]; In Sigma; }
        EndFor
      EndIf
      // The PML, as the difference with the terms of the system on the
      // overlap: the curl-curl term gets the tensor T^-1 and the mass term
      // the tensor T = s + (1 / s - s) n n^T
      If(Transmission == 4)
        Integral { [ ((s[] - 1 / s[]) * SquDyadicProduct[n[]]) * Dof{d e},
            {d e} ]; In Layers; }
        Integral { [ (1 / s[] - 1) * Dof{d e}, {d e} ]; In Layers; }
        Integral { [ -k[]^2 * ((1 / s[] - s[]) * SquDyadicProduct[n[]]) *
            Dof{e}, {e} ]; In Layers; }
        Integral { [ -k[]^2 * (s[] - 1) * Dof{e}, {e} ]; In Layers; }
      EndIf
    }
  }
}

Resolution {
  { Name Analysis;
    System {
      { Name A; NameOfFormulation Maxwell; Type Complex; }
    }
    Operation {
      SetSolverOptions[ opts ];
      Generate[A];
      Solve[A];
      SaveSolution[A];
      Print[ {$KSPIterations}, Format "Linear solver: %g iteration(s)" ];
    }
  }
}

PostProcessing {
  { Name Maxwell; NameOfFormulation Maxwell;
    Quantity {
      { Name e; Value { Term { [ {e} ]; In Domain; } } }
      { Name epsr; Value { Term { [ epsr[] ]; In Domain; } } }
    }
  }
}

PostOperation {
  { Name Results; NameOfPostProcessing Maxwell;
    Operation {
      Print[ epsr, OnElementsOf Domain, File "epsr.pos" ];
      Print[ e, OnElementsOf Domain, File "e.pos" ];
      // the electric field along a line of receivers below the surface
      Print[ e, OnLine {{0, yAntenna, zAntenna} {L, yAntenna, zAntenna}} {200},
        Format Table, File "receivers.txt" ];
    }
  }
}
