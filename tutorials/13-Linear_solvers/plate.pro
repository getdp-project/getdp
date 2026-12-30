// This tutorial compares the linear solvers that GetDP gets from PETSc on a
// heat conduction problem in 3D: a steel plate crossed by copper rods, in a box
// of air (see plate.geo), heated by the Joule losses of a direct current in the
// rods. It is a scalar problem (nodal unknowns), elliptic in the steady state
// and parabolic in the transient regime, with large jumps of the thermal
// conductivity, from 0.026 W/m/K (air) to 400 W/m/K (copper).
//
// All the systems are solved with "Solve", whose solver is chosen with PETSc
// options, given by the "SetSolverOptions" operation from the choice of
// "LinearSolver" (they could also be given on the command line or in a
// ".petscrc" file):
//
//  - 0: a direct solver (the sparse LU factorization of MUMPS), the default of
//    GetDP, robust but whose time and memory grow faster than the number of
//    unknowns, especially in 3D;
//
//  - 1: GMRES with an incomplete LU factorization as preconditioner (on the
//    block of each MPI process): the default of PETSc, cheap but which needs
//    more and more iterations as the mesh is refined, or does not converge;
//
//  - 2: "-getdp_solver auto", which chooses a preconditioner from the unknowns
//    of the system, here algebraic multigrid (PETSc's GAMG), whose number of
//    iterations hardly depends on the size of the mesh (see the bonus for edge
//    unknowns);
//
//  - 3, 4 and 5: domain decomposition preconditioners, in parallel, whose
//    subdomains are the partitions of the mesh extended by an overlap of one
//    layer of elements: restricted additive Schwarz (ASM), with a direct
//    solver in each subdomain, whose number of iterations grows with the
//    number of subdomains, as information only travels from one subdomain to
//    its neighbors at each iteration; ASM with a coarse space of one constant
//    per subdomain, which removes most of this growth; and ASM with the GenEO
//    coarse space, computed from local eigenproblems, which also handles the
//    jumps of the conductivity. The partitions and their overlap are made by
//    Gmsh, and GetDP must be told to use them, with "-getdp_mesh_overlap" on
//    its command line:
//
//      gmsh plate.geo -3 -part 8 -overlap 1 -save_all -o plate_8.msh
//      mpirun -np 8 getdp plate.pro -msh plate_8.msh -getdp_mesh_overlap
//        -setnumber LinearSolver 5 -solve Analysis -pos Results
//
//    With fewer processes than partitions (a divisor of their number), each
//    process takes several partitions as its subdomain. For large meshes Gmsh
//    can write one file per partition, with the elements of its overlap and
//    those around it ("-part_split -part_ghosts", with Gmsh 5.0.1 or newer):
//    GetDP is run in the same way, on as many processes as partitions, and
//    each one only reads the file of its partition.
//
// In the transient regime, each time step solves a system with the matrix
// M/dt + K (implicit Euler, with M the heat capacity and K the conductivity
// matrices). With a constant time step this matrix does not change: it is
// generated and factorized (or its preconditioner set up) once, and the next
// steps only generate the right-hand side ("GenerateRightHandSide") and solve
// again with it ("SolveAgain"). With time steps that grow, the matrix changes
// at each step, and the preconditioner of an iterative solver is kept as long
// as it still converges fast enough ("-getdp_reuse_preconditioner"). The mass
// term M/dt also makes the problem easier for the iterative solvers, the more
// so as the time step is small: heat then only diffuses over a short distance
// during a step, and ASM needs few iterations even without coarse space.
// Reusing the preconditioner pays off most for GenEO, whose setup solves the
// local eigenproblems.
//
// GetDP prints the number of iterations of each solve. These solvers are
// those of elliptic and parabolic problems: time-harmonic waves need other
// ones, with subdomains that exchange waves through their boundaries (see
// tutorial 18).

Include "plate_common.pro";

DefineConstant[
  Analysis = {0, Choices{0 = "Steady state",
                         1 = "Transient, constant time step",
                         2 = "Transient, growing time steps"},
    Name "Parameters/0Analysis"},
  LinearSolver = {0, Choices{0 = "Direct (MUMPS)",
                             1 = "GMRES + ILU",
                             2 = "Automatic (algebraic multigrid)",
                             3 = "Schwarz (ASM)",
                             4 = "ASM + one constant per subdomain",
                             5 = "ASM + GenEO"},
    Name "Parameters/1Linear solver"},
  MaxIt = {1000, Name "Parameters/1Maximum number of iterations"},
  kPlate = {50, Name "Parameters/2Thermal conductivity of the plate [W m^-1 K^-1]"},
  IRod = {100, Name "Parameters/2Current in each rod [A]"},
  tMax = {(Analysis == 2) ? 1e5 : 600, Visible (Analysis > 0),
    Name "Parameters/3Final time [s]"},
  dt = {10, Visible (Analysis > 0), Name "Parameters/3Time step [s]"},
  Growth = {1.25, Visible (Analysis == 2),
    Name "Parameters/3Growth of the time step"},
  ReusePreconditioner = {1, Choices{0, 1}, Visible (Analysis == 2),
    Name "Parameters/3Reuse the preconditioner"},
  R_ = {"Analysis", Name "GetDP/1ResolutionChoices", Visible 0},
  P_ = {"Results", Name "GetDP/2PostOperationChoices", Visible 0}
];

Group {
  Plate = Region[1];
  Rods = Region[2];
  Air = Region[3];
  Boundary = Region[12];
  Domain = Region[{Plate, Rods, Air}];
}

Function {
  // the thermal conductivity [W/m/K] and the heat capacity per unit volume
  // [J/m^3/K]
  k[Plate] = kPlate;
  k[Rods] = 400;
  k[Air] = 0.026;
  rhoc[Plate] = 3.8e6;
  rhoc[Rods] = 3.45e6;
  rhoc[Air] = 1.2e3;

  // the Joule losses of the direct current in each rod, I^2 / (sigma S^2),
  // with sigma the electrical conductivity of copper and S the area of the
  // section of the rod [W/m^3]
  q[] = (IRod / (Pi * rRod^2))^2 / 6e7;
}

// The PETSc options of each choice of linear solver. The iterative solvers
// stop when the norm of the residual has decreased by a factor 1e8 (the
// tolerance that "-getdp_solver auto" sets, and which is 1e-5 by default in
// PETSc), or after MaxIt iterations
opts = "";
If(LinearSolver == 0)
  opts = "-ksp_type preonly -pc_type lu";
ElseIf(LinearSolver == 1)
  opts = "-ksp_type gmres -pc_type bjacobi -sub_pc_type ilu";
ElseIf(LinearSolver == 2)
  opts = "-getdp_solver auto";
ElseIf(LinearSolver == 3)
  opts = "-ksp_type gmres -pc_type asm -sub_pc_type lu";
ElseIf(LinearSolver == 4)
  // the coarse space of one constant per subdomain is given to PCHPDDM,
  // PETSc's multilevel domain decomposition preconditioner, whose first level
  // is ASM
  opts = "-ksp_type gmres -pc_type hpddm -getdp_coarse_constant
          -pc_hpddm_levels_1_sub_pc_type lu -pc_hpddm_coarse_pc_type lu";
ElseIf(LinearSolver == 5)
  // the GenEO coarse space of PCHPDDM: the 10 eigenvectors of the local
  // eigenproblems of each subdomain with the smallest eigenvalues, from the
  // matrix of the subdomain with natural (Neumann) boundary conditions, which
  // GetDP assembles with the system when it is asked for PCHPDDM with the mesh
  // overlap
  opts = "-ksp_type gmres -pc_type hpddm -pc_hpddm_levels_1_eps_nev 10
          -pc_hpddm_levels_1_sub_pc_type lu -pc_hpddm_coarse_pc_type lu";
EndIf
If(LinearSolver)
  opts = StrCat[opts, Sprintf(" -ksp_rtol 1e-8 -ksp_max_it %g", MaxIt)];
  If(Analysis == 2 && ReusePreconditioner)
    // the preconditioner is set up again when a solve converges more than 2
    // times slower (in digits of the residual per iteration) than the solve
    // that followed its last setup
    opts = StrCat[opts, " -getdp_reuse_preconditioner 2"];
  EndIf
EndIf

Constraint {
  // zero temperature rise on the boundary of the box
  { Name Wall; Case { { Region Boundary; Value 0; } } }
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Vol; } } }
}

Integration {
  { Name Int;
    Case {
      { Type Gauss;
        Case {
          { GeoElement Triangle; NumberOfPoints 3; }
          { GeoElement Tetrahedron; NumberOfPoints 4; }
        }
      }
    }
  }
}

FunctionSpace {
  { Name H_T; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef Tn; Function BF_Node;
        Support Domain; Entity NodesOf[All]; }
    }
    Constraint {
      { NameOfCoef Tn; EntityType NodesOf; NameOfConstraint Wall; }
    }
  }
}

Formulation {
  // rhoc dT/dt - div(k grad T) = q, with T the temperature rise (the first term
  // is zero in the steady state)
  { Name HeatConduction; Type FemEquation;
    Quantity {
      { Name T; Type Local; NameOfSpace H_T; }
    }
    Equation {
      Integral { [ k[] * Dof{d T}, {d T} ]; In Domain;
        Jacobian Vol; Integration Int; }
      If(Analysis)
        Integral { DtDof [ rhoc[] * Dof{T}, {T} ]; In Domain;
          Jacobian Vol; Integration Int; }
      EndIf
      Integral { [ -q[], {T} ]; In Rods;
        Jacobian Vol; Integration Int; }
    }
  }
}

Resolution {
  { Name Analysis;
    System {
      { Name A; NameOfFormulation HeatConduction; }
    }
    Operation {
      SetSolverOptions[ opts ];
      // the total number of iterations ($KSPIterations is that of the last
      // solve, 1 for a direct solver)
      Evaluate[ $Iterations = 0 ];
      If(Analysis == 0)
        Generate[A];
        Solve[A];
        SaveSolution[A];
        Evaluate[ $Iterations = $KSPIterations ];
      Else
        InitSolution[A];
        TimeLoopTheta[0, tMax, dt, 1] {
          If(Analysis == 1)
            // the matrix is that of the first step
            Test[ $TimeStep == 1 ] {
              Generate[A];
              Solve[A];
            }
            {
              GenerateRightHandSide[A];
              SolveAgain[A];
            }
          Else
            Generate[A];
            Solve[A];
          EndIf
          SaveSolution[A];
          Evaluate[ $Iterations = $Iterations + $KSPIterations ];
          Print[ {$TimeStep, $Time, $DTime, $KSPIterations},
            Format "Step %g: time %g s (time step %g s), %g iteration(s)" ];
          If(Analysis == 2)
            SetDTime[ $DTime * Growth ];
          EndIf
        }
      EndIf
      Print[ {$Iterations}, Format "Linear solver: %g iteration(s) in all" ];
    }
  }
}

PostProcessing {
  { Name HeatConduction; NameOfFormulation HeatConduction;
    Quantity {
      { Name T; Value {
          Term { [ {T} ]; In Domain; Jacobian Vol; } } }
      // the volume of the plate (without the rods that cross it), and the mean
      // of the temperature over it
      { Name Volume; Value {
          Integral { [ 1 ]; In Plate; Jacobian Vol; Integration Int; } } }
      { Name Tmean; Value {
          Integral { [ {T} / $volume ]; In Plate;
            Jacobian Vol; Integration Int; } } }
    }
  }
}

PostOperation {
  { Name Results; NameOfPostProcessing HeatConduction;
    Operation {
      Print[ T, OnElementsOf Domain, LastTimeStepOnly,
        File "T.pos" ];
      Print[ Volume[Plate], OnGlobal, Format Table, LastTimeStepOnly,
        StoreInVariable $volume, File "volume.txt" ];
      Print[ Tmean[Plate], OnGlobal, Format Table, File "Tmean.txt",
        SendToServer "Output/Mean temperature rise of the plate [K]" ];
    }
  }
}
