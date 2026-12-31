// This tutorial solves a time-harmonic wave problem with optimized Schwarz
// methods: the waves emitted by a point source in a section of ground made of
// three layers and a salt body, in which the speed of the waves ranges from
// 1500 to 4500 m/s (see ground.geo), in 2D or in 3D. The field u is the
// solution of the Helmholtz equation
//
//   -div(grad u) - k^2 u = source,  with k = 2 Pi Freq / c,
//
// with d_n u = 0 on the surface of the ground (a free surface, which reflects
// the waves: the natural condition of the formulation) and the absorbing
// condition d_n u = i k u on its sides and its bottom. The mesh has a given
// number of elements per wavelength, of second order (see tutorial 11): at
// first order the phase of the waves drifts over the many wavelengths of the
// domain, unless the mesh is much finer.
//
// The matrix is complex, symmetric and indefinite, and the iterative solvers
// of tutorial 13 do not work for it. Multigrid and coarse spaces are built for
// the smooth functions that elliptic problems are slow to converge on. The
// Schwarz method (ASM) solves each subdomain with u given on its boundary,
// which reflects the waves like a wall, and needs more and more iterations as
// the frequency grows. Optimized Schwarz methods replace this condition by a
// transmission condition, which lets the waves leave the subdomain.
//
// The mesh is partitioned by Gmsh, and each MPI process gets one partition:
//
//  - a partition is the set of elements of a process: the partitions do not
//    overlap;
//  - the interface between two partitions is what they share (a line in 2D, a
//    surface in 3D), with the unknowns on it. Each of these unknowns belongs
//    to one of the processes that share it;
//  - the overlap of a partition is made of the layers of elements of the
//    other partitions around it ("-overlap" in Gmsh);
//  - the subdomain of a process is what it solves: its partition, or with
//    "-getdp_mesh_overlap" its partition and its overlap. The transmission
//    condition is written on its boundary: the interfaces of the partition
//    without overlap, the outer boundary of the overlap with one.
//
// GetDP has two optimized Schwarz methods:
//
//  - The optimized restricted additive Schwarz method (ORAS,
//    "-getdp_mesh_overlap") is a preconditioner of the system: the ASM of
//    tutorial 13 on the subdomains with overlap, with the transmission
//    condition in their matrices. GMRES works on all the unknowns. At each
//    iteration a process gets the residual on the unknowns of its overlap
//    from the processes that they belong to, solves its subdomain, and only
//    keeps the solution on its own unknowns ("restricted"): nothing is sent
//    back, and no data is attached to the interfaces. See V. Dolean,
//    P. Jolivet and F. Nataf, "An introduction to domain decomposition
//    methods: algorithms, theory, and parallel implementation", SIAM, 2015.
//
//  - The substructured method ("-getdp_substructured") works on the
//    subdomains without overlap, and GMRES only works on the data that they
//    exchange on the interfaces: far fewer unknowns than those of the system,
//    and no preconditioner. With the condition d_n u = T u, this data is the
//    value of d_n u - T u of the neighbor, i.e. the right-hand side of the
//    condition: one number per unknown of the interface, for each of its two
//    sides. At each iteration a process solves its subdomain with the data
//    that it got, makes the data for its neighbors from its solution on the
//    interfaces (without computing a normal derivative), and sends it. At
//    convergence the solutions of two neighbors agree on their interface.
//    The tolerance is that of this system on the interfaces: GetDP also
//    prints the residual of the system itself at the end.
//    All the details of this formulation are in B. Thierry, A. Vion,
//    S. Tournier, M. El Bouajaji, D. Colignon, N. Marsic, X. Antoine and
//    C. Geuzaine, "GetDDM: an open framework for testing optimized Schwarz
//    methods for time-harmonic wave problems", Computer Physics
//    Communications 203, pp. 309-330, 2016.
//
// In both cases the transmission condition is written in the formulation, as
// terms on a "SubdomainBoundary" group, the boundary of the subdomain of each
// process. These terms only go in the matrices of the subdomains, not in the
// system: they change the number of iterations, not the solution. The best
// condition would be the operator that maps u to d_n u for the waves that
// leave the subdomain: in a homogeneous medium with a straight boundary,
// d_n u = i k Sqrt(1 + (tangential Laplacian) / k^2) u. It is not local, and
// "Transmission" chooses an approximation:
//
//  - 0: none, i.e. ASM (with "-getdp_mesh_overlap" only);
//  - 1: first order, d_n u = i k u (the square root replaced by 1): the
//    absorbing condition of the domain, exact for the waves that hit the
//    boundary head-on;
//  - 2: second order, d_n u = S u + dS (tangential Laplacian) u, from the
//    expansion of the square root, which also lets through most of the waves
//    that hit the boundary at an angle;
//  - 3: a Pade (rational) approximation of the square root with "NbrPade"
//    terms, accurate up to grazing incidence, at the price of one auxiliary
//    unknown field per term on the boundary of the subdomain;
//  - 4: a perfectly matched layer (PML) in the overlap, which damps the waves
//    that leave the partition, on a mesh with a few layers of overlap
//    ("-overlap 3"). The substructured method then needs the overlap as well
//    ("-getdp_substructured -getdp_mesh_overlap"): the data is still
//    exchanged on the interfaces, where the PML starts, and the layers of
//    overlap play the role of T. Their unknowns never leave the subdomain.
//
// GetDP prints the number of iterations of GMRES. What to expect: the
// iterations of ASM grow fast with the frequency, those of the optimized
// methods hardly do. With an overlap the condition of first order already
// works well, and the better ones save a few iterations; without overlap the
// condition of second order is needed. The Pade condition and the PML cost
// more per iteration (auxiliary fields, layers of overlap), which only pays
// off on straight boundaries in a homogeneous medium, unlike the partitions
// made here. In all cases the iterations grow with the number of partitions,
// as there is no coarse space. With a PETSc built with real numbers the
// system is solved as a real one of twice the size, and GMRES needs somewhat
// more iterations (about twice as many for the methods that converge slowly).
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
  NbrPade = {4, Min 1, Max 8, Step 1, Visible (Transmission == 3),
    Name "Parameters/1Number of Pade terms"},
  Tolerance = {1e-6, Name "Parameters/1Relative tolerance"},
  MaxIt = {500, Name "Parameters/1Maximum number of iterations"},
  ElementOrder = {2, Min 1, Max 4, Step 1,
    Name "Parameters/2Order of the elements"},
  R_ = {"Analysis", Name "GetDP/1ResolutionChoices", Visible 0},
  P_ = {"Results", Name "GetDP/2PostOperationChoices", Visible 0}
];

Group {
  Top = Region[1];
  Middle = Region[2];
  Bottom = Region[3];
  Salt = Region[4];
  SidesTop = Region[12];
  SidesMiddle = Region[13];
  SidesBottom = Region[14];
  Source = Region[20];
  Domain = Region[{Top, Middle, Bottom, Salt}];
  Sides = Region[{SidesTop, SidesMiddle, SidesBottom}];

  // The boundary of the subdomain of each process, in the regions of Domain:
  // the outer boundary of the overlap of its partition
  // ("-getdp_mesh_overlap"), or the interfaces of its partition with the
  // others ("-getdp_substructured" alone). Its elements (lines in 2D,
  // triangles in 3D) are not in the mesh file: GetDP makes them, and gives
  // each one the region of the element of the subdomain that it bounds, so
  // that functions defined by region, like k[] below, can be evaluated on
  // them
  Sigma = SubdomainBoundary[Domain];

  // The ends of this boundary on the sides of the domain (points in 2D, lines
  // in 3D), in the regions of Sides, for the Pade condition
  EndsOfSigma = SubdomainBoundary[Sides];

  // The overlap of the subdomain, in the regions of Domain, for the PML
  Layers = Overlap[Domain];
}

Function {
  // the speed of the waves, also on the sides of the layers, for the absorbing
  // condition
  c[Region[{Top, SidesTop}]] = cTop;
  c[Region[{Middle, SidesMiddle}]] = cMiddle;
  c[Region[{Bottom, SidesBottom}]] = cBottom;
  c[Salt] = cSalt;

  // the wave number
  k[] = 2 * Pi * Freq / c[];
  i[] = Complex[0, 1];

  // The coefficients of the condition of second order: those of the expansion
  // of the square root about a wave number rotated by the angle "a" in the
  // complex plane, which also damps the waves that travel along the boundary
  // (a = 0 is the plain expansion, with which the substructured solver needs
  // far more iterations)
  a = Pi / 2;
  S[] = i[] * k[] * Cos[a / 2];
  dS[] = i[] * Complex[Cos[a / 2], -Sin[a / 2]] / (2 * k[]);

  // The coefficients of the Pade condition, for a branch cut of the square
  // root rotated by Pi/4:
  //   Sqrt(1 + X) ~ C0 + sum_j A_j X / (1 + B_j X)
  C0[] = OSRC_C0[]{NbrPade, Pi / 4};
  For j In {1:NbrPade}
    A~{j}[] = OSRC_Aj[]{j, NbrPade, Pi / 4};
    B~{j}[] = OSRC_Bj[]{j, NbrPade, Pi / 4};
  EndFor

  // The PML: in the overlap, the coordinate along n[], the direction from the
  // partition, is stretched by the complex factor s[], whose imaginary part
  // (the damping) grows to infinity on the boundary of the subdomain. For the
  // substructured solver it starts on the interfaces, where the data is
  // exchanged. With ORAS a process keeps its solution on the unknowns that it
  // owns, some of which are on the interfaces: their basis functions reach
  // into the first layer of elements of the overlap, where there must be no
  // damping, hence the start of the PML one element further
  v[] = VectorFromPartition[];
  n[] = Unit[v[]];
  pmlStart[] = (LinearSolver == 1) ? c[] / Freq / ElementsPerWavelength : 0;
  s[] = (Norm[v[]] > pmlStart[]) ?
    1 + i[] / (k[] * Norm[VectorToSubdomainBoundary[]]) : 1;
}

// The PETSc options of each choice of linear solver. The Krylov method is
// GMRES, which stops when the norm of the residual has decreased by the factor
// "Tolerance", and keeps all its vectors (no restart before MaxIt iterations)
opts = "";
If(LinearSolver == 0)
  opts = "-ksp_type preonly -pc_type lu";
ElseIf(LinearSolver == 1)
  // ASM with a direct solver in each subdomain; with "-getdp_mesh_overlap" the
  // subdomains are the partitions with their overlap, and their matrices have
  // the terms on SubdomainBoundary and Overlap
  opts = "-ksp_type gmres -pc_type asm -sub_pc_type lu";
ElseIf(LinearSolver == 2)
  // with "-getdp_substructured" the Krylov method solves the system on the
  // interfaces, without preconditioner; each iteration solves a system in each
  // subdomain, with a direct solver by default
  opts = "-ksp_type gmres";
EndIf
If(LinearSolver)
  opts = StrCat[opts, Sprintf(
    " -ksp_rtol %g -ksp_max_it %g -ksp_gmres_restart %g", Tolerance, MaxIt,
    MaxIt)];
EndIf

FunctionSpace {
  { Name H_u; Type Form0;
    BasisFunction {
      // the functions of order "ElementOrder", on the nodes, the edges and the
      // elements of the mesh (see tutorial 11)
      { Name sn; NameOfCoef un; Function BF_H1Legendre;
        Order ElementOrder;
        Support Region[{Domain, Sides, Source}]; }
    }
  }
  // The auxiliary fields of the Pade condition. They are written like u, but
  // only appear in terms on Sigma and on its ends: GetDP then only keeps their
  // unknowns on the boundary of each subdomain, in the matrix of the
  // subdomain. They are not unknowns of the system
  If(Transmission == 3)
    For j In {1:NbrPade}
      { Name H_phi~{j}; Type Form0;
        BasisFunction {
          { Name sn; NameOfCoef un; Function BF_H1Legendre;
            Order ElementOrder;
            Support Region[{Domain, Sides}]; }
        }
      }
    EndFor
  EndIf
}

Formulation {
  { Name Helmholtz; Type FemEquation;
    Quantity {
      { Name u; Type Local; NameOfSpace H_u; }
      If(Transmission == 3)
        For j In {1:NbrPade}
          { Name phi~{j}; Type Local; NameOfSpace H_phi~{j}; }
        EndFor
      EndIf
    }
    Equation {
      Integral { [ Dof{d u}, {d u} ]; In Domain; }
      Integral { [ -k[]^2 * Dof{u}, {u} ]; In Domain; }
      // the absorbing condition d_n u = i k u on the sides and the bottom
      Integral { [ -i[] * k[] * Dof{u}, {u} ]; In Sides; }
      // the point source
      Integral { [ -1, {u} ]; In Source; }

      // The transmission conditions, on the boundaries of the subdomains.
      // These terms are in the matrices of the subdomains only: the solution
      // is that of the system without them, whatever they are, and they only
      // change the number of iterations. On these elements {d u} is the
      // tangential gradient of u, so that the tangential Laplacian becomes,
      // in weak form, minus a product of tangential gradients
      If(Transmission == 1 || Transmission == 4)
        // first order (also at the end of the PML)
        Integral { [ -i[] * k[] * Dof{u}, {u} ]; In Sigma; }
      ElseIf(Transmission == 2)
        Integral { [ -S[] * Dof{u}, {u} ]; In Sigma; }
        Integral { [ dS[] * Dof{d u}, {d u} ]; In Sigma; }
      ElseIf(Transmission == 3)
        // d_n u = i k (C0 u + sum_j A_j / k^2 (tangential Laplacian) phi_j),
        // with phi_j + B_j / k^2 (tangential Laplacian) phi_j = u on Sigma,
        // and the absorbing condition for phi_j at the ends of Sigma on the
        // sides of the domain
        Integral { [ -i[] * k[] * C0[] * Dof{u}, {u} ]; In Sigma; }
        For j In {1:NbrPade}
          Integral { [ i[] * A~{j}[] / k[] * Dof{d phi~{j}}, {d u} ];
            In Sigma; }
          Integral { [ A~{j}[] * Dof{phi~{j}}, {u} ]; In EndsOfSigma; }
          Integral { [ -Dof{u}, {phi~{j}} ]; In Sigma; }
          Integral { [ Dof{phi~{j}}, {phi~{j}} ]; In Sigma; }
          Integral { [ -B~{j}[] / k[]^2 * Dof{d phi~{j}}, {d phi~{j}} ];
            In Sigma; }
          Integral { [ i[] * B~{j}[] / k[] * Dof{phi~{j}}, {phi~{j}} ];
            In EndsOfSigma; }
        EndFor
      EndIf
      // The PML: terms on the overlap are added to those of the system in the
      // matrices of the subdomains, and are thus the difference between the
      // Helmholtz equation in the stretched coordinate and the plain one
      If(Transmission == 4)
        Integral { [ ((1 / s[] - s[]) * SquDyadicProduct[n[]]) * Dof{d u},
            {d u} ]; In Layers; }
        Integral { [ (s[] - 1) * Dof{d u}, {d u} ]; In Layers; }
        Integral { [ -k[]^2 * (s[] - 1) * Dof{u}, {u} ]; In Layers; }
      EndIf
    }
  }
}

Resolution {
  { Name Analysis;
    System {
      { Name A; NameOfFormulation Helmholtz; Type Complex; }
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
  { Name Helmholtz; NameOfFormulation Helmholtz;
    Quantity {
      { Name u; Value { Term { [ {u} ]; In Domain; } } }
      { Name c; Value { Term { [ c[] ]; In Domain; } } }
    }
  }
}

PostOperation {
  { Name Results; NameOfPostProcessing Helmholtz;
    Operation {
      Print[ c, OnElementsOf Domain, File "c.pos" ];
      Print[ u, OnElementsOf Domain, File "u.pos" ];
      // the field along a line of receivers below the surface
      Print[ u, OnLine {{0, ySource, zSource} {L, ySource, zSource}} {200},
        Format Table, File "receivers.txt" ];
    }
  }
}
