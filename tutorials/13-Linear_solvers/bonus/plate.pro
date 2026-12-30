// This bonus applies the iterative solvers of tutorial 13 to two low-frequency
// problems with edge unknowns, on the model of the tutorial with a circular
// coil above the plate (see plate.geo):
//
//  - "Magnetostatics": the magnetic vector potential of the coil, whose matrix
//    is singular without a gauge;
//
//  - "Eddy currents": the same in the frequency domain, with the currents that
//    the coil induces in the plate and the rods, a complex-valued problem.
//
// The linear solver is chosen with "LinearSolver", as in the tutorial:
//
//  - 0: the direct solver (MUMPS), with a tree gauge in magnetostatics;
//
//  - 1: GMRES with an incomplete LU factorization, which does not converge;
//
//  - 2: "-getdp_solver auto", which gives the edge unknowns the auxiliary space
//    Maxwell solver (hypre's AMS): it builds a multigrid solver from the
//    discrete gradient of the mesh (the kernel of the curl), which GetDP gives
//    it. In magnetostatics it works without gauge (and not with a tree gauge,
//    which removes the gradients from the unknowns). The complex system of
//    eddy currents gets PRESB, in a PETSc built with real numbers: the system
//    is solved in real arithmetic, as [K, -wM; wM, K] (K the curl-curl and M
//    the conductivity matrices), preconditioned with two solves of K + wM, a
//    real problem with a mass term, by AMS.
//
// The domain decomposition solvers of the tutorial are not offered: ASM
// hardly converges on these problems (the matrix is singular without gauge,
// badly conditioned with a tree gauge, and nearly singular in the air for
// eddy currents), and the coarse spaces of the tutorial do not apply to edge
// unknowns.
//
// In magnetostatics without gauge GetDP finds that the gradients are in the
// kernel of the matrix, tells AMS so, and removes from the right-hand side the
// part that is not orthogonal to them, which comes from the discretization of
// the current density of the coil. The direct solver keeps this part with its
// tree gauge: the magnetic energies of the two solvers differ a little on a
// coarse mesh, and converge to the same value as the mesh is refined. AMS and
// PRESB need a PETSc built with real numbers and hypre: otherwise GetDP warns
// and uses the direct solver without the tree gauge, whose results are wrong
// in magnetostatics.

Include "plate_common.pro";

DefineConstant[
  Problem = {0, Choices{0 = "Magnetostatics", 1 = "Eddy currents"},
    Name "Parameters/0Problem"},
  LinearSolver = {0, Choices{0 = "Direct (MUMPS)",
                             1 = "GMRES + ILU",
                             2 = "Automatic (AMS, PRESB)"},
    Name "Parameters/1Linear solver"},
  MaxIt = {1000, Name "Parameters/1Maximum number of iterations"},
  murPlate = {100, Name "Parameters/2Relative permeability of the plate"},
  sigmaPlate = {5e6, Name "Parameters/2Conductivity of the plate [S m^-1]"},
  NI = {1000, Name "Parameters/2Ampere-turns of the coil"},
  Freq = {1000, Name "Parameters/2Frequency [Hz]"},
  sigmaAir = {1e-2, Name "Parameters/2Conductivity of the air [S m^-1]"},
  // a tree gauge for the direct solver, which does not handle the singular
  // matrix of magnetostatics without gauge (see below); read-only, so that it
  // follows the choice of the solver
  TreeGauge = {(LinearSolver == 0), Choices{0, 1},
    Name "Parameters/3Tree gauge in magnetostatics", ReadOnly 1},
  R_ = {"Analysis", Name "GetDP/1ResolutionChoices", Visible 0},
  P_ = {"Results", Name "GetDP/2PostOperationChoices", Visible 0}
];

Group {
  Plate = Region[1];
  Rods = Region[2];
  Coil = Region[3];
  Air = Region[4];
  Boundary = Region[12];
  Conductors = Region[{Plate, Rods}];
  Domain = Region[{Plate, Rods, Coil, Air}];
}

Function {
  mu0 = 4e-7 * Pi;
  nu[Plate] = 1 / (murPlate * mu0);
  nu[Region[{Rods, Coil, Air}]] = 1 / mu0;

  // the electrical conductivity, small but not zero in the air by default
  // (see the eddy current formulation)
  sigma[Plate] = sigmaPlate;
  sigma[Rods] = 6e7;
  sigma[Region[{Coil, Air}]] = sigmaAir;

  // the current density in the coil, around the "z" axis
  js[] = NI / ((rCoilExt - rCoilInt) * dzCoil) *
    Vector[-Y[], X[], 0] / Sqrt[X[]^2 + Y[]^2];
}

opts = "";
If(LinearSolver == 0)
  opts = "-ksp_type preonly -pc_type lu";
ElseIf(LinearSolver == 1)
  opts = "-ksp_type gmres -pc_type bjacobi -sub_pc_type ilu -ksp_rtol 1e-8";
ElseIf(LinearSolver == 2)
  // For a matrix without mass term, like that of magnetostatics without a
  // gauge, whose kernel contains the gradients, AMS is told so, and the part
  // of the right-hand side that is not orthogonal to the gradients is removed
  // (it comes from the discretization of the current density of the coil,
  // whose divergence is not exactly zero): both are found by GetDP, which
  // checks whether the discrete gradients are in the kernel of the matrix
  // (with "-getdp_ams_zero_beta" and "-getdp_ams_clean_rhs" they would be
  // imposed)
  opts = "-getdp_solver auto";
EndIf
If(LinearSolver)
  opts = StrCat[opts, Sprintf(" -ksp_max_it %g", MaxIt)];
EndIf

Constraint {
  // zero tangential vector potential on the boundary of the box
  { Name Wall; Case { { Region Boundary; Value 0; } } }
  // the tree gauge, a spanning tree of the edges of the mesh that starts on
  // the boundary (see tutorial 10)
  { Name Gauge; Case { { Region Domain; SubRegion Boundary; Value 0; } } }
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
  { Name H_a; Type Form1;
    BasisFunction {
      { Name se; NameOfCoef ae; Function BF_Edge;
        Support Domain; Entity EdgesOf[All]; }
    }
    Constraint {
      { NameOfCoef ae; EntityType EdgesOf; NameOfConstraint Wall; }
      If(TreeGauge && Problem == 0)
        { NameOfCoef ae; EntityType EdgesOfTreeIn; EntitySubType StartingOn;
          NameOfConstraint Gauge; }
      EndIf
    }
  }
}

Formulation {
  // curl(nu curl a) = js: without the tree gauge, "a" is only defined up to a
  // gradient, and the matrix is singular; an iterative solver still converges
  // to a solution (all have the same curl), if the right-hand side is in the
  // range of the matrix, while a direct solver can give a wrong one
  { Name Magnetostatics; Type FemEquation;
    Quantity {
      { Name a; Type Local; NameOfSpace H_a; }
    }
    Equation {
      Integral { [ nu[] * Dof{d a}, {d a} ]; In Domain;
        Jacobian Vol; Integration Int; }
      Integral { [ -js[], {a} ]; In Coil;
        Jacobian Vol; Integration Int; }
    }
  }

  // curl(nu curl a) + sigma da/dt = js in the frequency domain: in the plate
  // and the rods, which carry no imposed current or voltage, "e = -da/dt" (the
  // "modified vector potential", see tutorial 4); in the air, a small
  // conductivity makes the matrix regular, without gauge, and changes the
  // results by much less than the discretization error (by about 1e-5 for
  // 0.01 S/m). With "-getdp_solver auto" it can also be zero: AMS is then
  // given the nodes of the air and of the coil, and the part of the
  // right-hand side on their gradients (and on the gradients of a potential
  // equal to 1 on each floating conductor) is removed, as in magnetostatics.
  { Name EddyCurrents; Type FemEquation;
    Quantity {
      { Name a; Type Local; NameOfSpace H_a; }
    }
    Equation {
      Integral { [ nu[] * Dof{d a}, {d a} ]; In Domain;
        Jacobian Vol; Integration Int; }
      Integral { DtDof [ sigma[] * Dof{a}, {a} ]; In Domain;
        Jacobian Vol; Integration Int; }
      Integral { [ -js[], {a} ]; In Coil;
        Jacobian Vol; Integration Int; }
    }
  }
}

Resolution {
  { Name Analysis;
    System {
      If(Problem == 0)
        { Name A; NameOfFormulation Magnetostatics; }
      Else
        { Name A; NameOfFormulation EddyCurrents; Type Complex;
          Frequency Freq; }
      EndIf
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
  { Name Magnetostatics; NameOfFormulation Magnetostatics;
    Quantity {
      { Name b; Value {
          Term { [ {d a} ]; In Domain; Jacobian Vol; } } }
      { Name W; Value {
          Integral { [ 0.5 * nu[] * SquNorm[{d a}] ]; In Domain;
            Jacobian Vol; Integration Int; } } }
    }
  }
  { Name EddyCurrents; NameOfFormulation EddyCurrents;
    Quantity {
      { Name j; Value {
          Term { [ -sigma[] * Dt[{a}] ]; In Conductors; Jacobian Vol; } } }
      { Name P; Value {
          Integral { [ 0.5 * sigma[] * SquNorm[Dt[{a}]] ]; In Conductors;
            Jacobian Vol; Integration Int; } } }
    }
  }
}

// Hide the mesh, which would hide the fields, and look at the plate from
// closer, unless the view has already been zoomed (see tutorial 6 for the
// options merged by Gmsh):
Macro ShowResults
  Echo[ Str["Mesh.SurfaceEdges = 0; Mesh.VolumeEdges = 0;",
      "If(General.ScaleX == 1)",
      "  General.ScaleX = 3; General.ScaleY = 3; General.ScaleZ = 3;",
      "  General.TrackballQuaternion0 = 0.483;",
      "  General.TrackballQuaternion1 = 0.129;",
      "  General.TrackballQuaternion2 = 0.224;",
      "  General.TrackballQuaternion3 = 0.837;",
      "EndIf"],
    File "view.opt" ];
Return

PostOperation {
  If(Problem == 0)
    { Name Results; NameOfPostProcessing Magnetostatics;
      Operation {
        Print[ b, OnElementsOf Plate, File "b.pos" ];
        Call ShowResults;
        Print[ W[Domain], OnGlobal, Format Table, File "W.txt",
          SendToServer "Output/Magnetic energy [J]" ];
      }
    }
  Else
    { Name Results; NameOfPostProcessing EddyCurrents;
      Operation {
        Print[ j, OnElementsOf Conductors, File "j.pos" ];
        Call ShowResults;
        Print[ P[Plate], OnGlobal, Format Table, File "P_plate.txt",
          SendToServer "Output/Joule losses in the plate [W]" ];
        Print[ P[Rods], OnGlobal, Format Table, File "P_rods.txt",
          SendToServer "Output/Joule losses in the rods [W]" ];
      }
    }
  EndIf
}
