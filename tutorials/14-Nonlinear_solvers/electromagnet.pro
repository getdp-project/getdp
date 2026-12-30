// This tutorial solves the nonlinear magnetostatic model of tutorial 3, in the
// form of its bonus (quarter model, Newton-Raphson method with a "JacNL" term,
// "GenerateJac" and "SolveJac"), with currents that saturate the core so hard
// that the Newton-Raphson iteration becomes slow (300 A, the default), and
// then fails (500 A). It presents the tools that make the iteration converge,
// and converge faster:
//
//  - the convergence tests of "IterativeLoopAdvanced": on the solution, on the
//    residual or on a post-processed quantity;
//  - relaxation: with a given factor, with the best of several factors
//    ("SolveJac_AdaptRelax") or with a line search ("LineSearch");
//  - iterative linear solves whose accuracy follows that of the nonlinear
//    iteration ("LinearSolverTolerance");
//  - the nonlinear solvers of PETSc ("SolveNL"), which can do without the
//    Jacobian matrix, i.e. without the derivative of the material law;
//  - continuation: the current is raised step by step, each step starting
//    from the solution of the previous one, or from an extrapolation of the
//    previous ones ("SetExtrapolationOrder").
//
// All of them lead to the same solution: what changes is the number of
// iterations, printed at the end of the computation. What to expect: the
// plain Newton-Raphson iteration needs tens of iterations at 300 A and fails
// at 500 A; a fixed relaxation factor makes it converge, slowly; the adaptive
// relaxation and the line search bring it down to about ten iterations for
// both currents, also with inexact linear solves. The Jacobian-free solver
// and the continuation need more iterations, and also converge for both.

Include "electromagnet_common.pro";

Group {
  Core = Region[ 1 ];
  Air = Region[ 2 ];
  AirInf = Region[ 3 ];
  CoilRight = Region[ 4 ];
  Bottom = Region[ 10 ];
  Left = Region[ 11 ];
  Inf = Region[ 12 ];

  // Abstract regions (see tutorial 3):
  Vol_Mag = Region[ {Air, AirInf, Core, CoilRight} ];
  Vol_S_Mag = Region[ CoilRight ];
  Vol_Inf_Mag = Region[ AirInf ];
  Vol_NL_Mag = Region[ Core ];
  Vol_L_Mag = Region[ {Vol_Mag, -Vol_NL_Mag} ];
}

Function {
  DefineConstant[
    Current = {300, Min 10, Max 500, Step 10,
      Name "Parameters/0Current [A]"}
    NbSteps = {1, Min 1, Max 50, Step 1,
      Name "Parameters/1Number of current steps"}
    ExtrapolationOrder = {0, Choices {0, 1, 2}, Visible NbSteps > 1,
      Name "Parameters/2Order of the extrapolation"}
    NonlinearSolver = {0, Choices {
        0="Newton, test on the solution",
        1="Newton, test on the residual",
        2="Newton, test on the flux",
        3="Newton, adaptive relaxation",
        4="Newton, line search",
        5="Newton, line search, inexact linear solves",
        6="Jacobian-free Newton (PETSc SNES)"},
      Name "Parameters/3Nonlinear solver"}
    Relaxation = {1, Min 0.1, Max 1, Step 0.1, Visible NonlinearSolver < 3,
      Name "Parameters/4Relaxation factor"}
  ];

  mu0 = 4.e-7 * Pi;
  nu0 = 1 / mu0;
  nu [ Region[{Air, AirInf, CoilRight}] ] = nu0;

  // The b-h curve of tutorial 3 was sampled from the analytic law "nu(|b|^2)
  // = 100 + 10 exp(1.8 |b|^2)", which is used directly here. Its reluctivity
  // grows exponentially with the square of the flux density: by a factor 2000
  // between 1 T and 2.4 T (it exceeds "nu0" above 2.5 T, where the law has no
  // meaning anymore). This is what makes the problem hard: the first
  // Newton-Raphson iteration, from "a = 0", sees the reluctivity of the
  // unsaturated core and overestimates the flux density by far; the reluctivity
  // of the second iteration is then huge, and so on.
  nu [ Core ] = 100 + 10 * Exp[1.8 * SquNorm[$1]];
  dnudb2 [ Core ] = 18 * Exp[1.8 * SquNorm[$1]];
  dhdb_NL [ Core ] = 2 * dnudb2[$1#1] * SquDyadicProduct[#1];

  // The current of the coil is the "time" of the time loop of the Resolution,
  // which goes from 0 to "Current" in "NbSteps" steps. With a single step (the
  // default) the whole current is applied at once.
  NbTurns = 1000;
  js [ CoilRight ] = Vector[0, 0, -NbTurns * $Time / (dxCoil * dyCoil)];

  NLIterMax = 100;
}

Constraint {
  { Name a_Mag_2D;
    Case {
      { Region Left; Value 0.; }
      { Region Inf; Value 0.; }
    }
  }
}

FunctionSpace {
  { Name Hcurl_a_Mag_2D; Type Form1P;
    BasisFunction {
      { Name se; NameOfCoef ae; Function BF_PerpendicularEdge;
        Support Vol_Mag; Entity NodesOf[ All ]; }
    }
    Constraint {
      { NameOfCoef ae; EntityType NodesOf; NameOfConstraint a_Mag_2D; }
    }
  }
}

Jacobian {
  { Name Vol;
    Case {
      { Region Vol_Inf_Mag; Jacobian VolSphShell {rInt, rExt}; }
      { Region All; Jacobian Vol; }
    }
  }
}

Integration {
  { Name Int;
    Case {
      { Type Gauss;
        Case {
          { GeoElement Triangle; NumberOfPoints 1; }
        }
      }
    }
  }
}

// The formulation is that of the bonus of tutorial 3. With "x" the vector of
// the unknowns, the terms without "JacNL" make the matrix "A(x)" and the
// right-hand side "b" of the system "A(x) x = b", and the "JacNL" term
// completes "A(x)" into the Jacobian matrix "J(x)" of "A(x) x". "GenerateJac"
// assembles "J" and the residual "r = b - A(x) x" at the current iterate;
// "SolveJac" solves "J dx = r" and adds "dx", multiplied by the relaxation
// factor, to the iterate.

Formulation {
  { Name Magnetostatics_a_2D; Type FemEquation;
    Quantity {
      { Name a; Type Local; NameOfSpace Hcurl_a_Mag_2D; }
    }
    Equation {
      Integral { [ nu[] * Dof{d a} , {d a} ];
        In Vol_L_Mag; Jacobian Vol; Integration Int; }
      Integral { [ nu[{d a}] * Dof{d a} , {d a} ];
        In Vol_NL_Mag; Jacobian Vol; Integration Int; }
      // (the last nonlinear solver does without this term: see below)
      If(NonlinearSolver != 6)
        Integral { JacNL [ dhdb_NL[{d a}] * Dof{d a} , {d a} ];
          In Vol_NL_Mag; Jacobian Vol; Integration Int; }
      EndIf
      Integral { [ - js[] , {a} ];
        In Vol_S_Mag; Jacobian Vol; Integration Int; }
    }
  }
}

Resolution {
  { Name Mag;
    System {
      { Name Sys_Mag; NameOfFormulation Magnetostatics_a_2D; }
    }
    Operation {
      InitSolution[Sys_Mag];
      Evaluate[ $iterations = 0, $linear = 0 ];

      // Continuation. The solution of a current step is the starting point of
      // the iterations of the next one, which is thus much closer to its
      // solution than "a = 0" is to the solution for the whole current: a few
      // steps make the plain Newton-Raphson iteration converge where it fails
      // in one step, and in fewer iterations overall where it converges. They
      // also give the flux of the coil as a function of its current.
      //
      // With "SetExtrapolationOrder[n]", "n > 0", the starting point is the
      // polynomial of degree "n" in time through the "n + 1" previous
      // solutions, evaluated at the new time. It saves iterations when the
      // steps are small enough for the solution to vary smoothly from one to
      // the next (here, 20 steps or more); with a few large steps it does worse
      // than the previous solution.
      SetExtrapolationOrder[ExtrapolationOrder];

      If(NonlinearSolver == 5)
        // An iterative linear solver (a direct solver is used by default): the
        // conjugate gradient method, preconditioned by SSOR.
        SetSolverOptions["-ksp_type cg -pc_type sor"];
      ElseIf(NonlinearSolver == 6)
        // The Jacobian matrix of the Newton method of PETSc is applied by
        // finite differences of the residual (see below).
        SetSolverOptions["-snes_mf_operator"];
      EndIf

      // The time loop: "theta = 1" has no effect here, as the formulation has
      // no time derivative.
      TimeLoopTheta[0, Current, Current / NbSteps, 1] {

        // "IterativeLoopAdvanced" takes the maximum number of iterations, the
        // relaxation factor, and one or several convergence tests, on systems
        // ("System") or on post-operations ("PostOperation"). The loop ends
        // when all the tests are satisfied. The relaxation factor is an
        // expression, evaluated at each iteration: it can e.g. depend on
        // "$Iteration". A factor of 0.5 to 0.7 makes the iteration converge at
        // 500 A, but slowly, as the convergence is not quadratic anymore.

        If(NonlinearSolver == 0)
          // Test on the solution: with "dx_i" the change of the unknown "x_i"
          // during the iteration, the ratios "|dx_i| / (tol_abs + tol_rel
          // |x_i|)", here with "tol_rel = 1e-6" and "tol_abs = 1e-12", must all
          // be smaller than 1 ("LinfNorm": the largest ratio is tested;
          // "L2Norm" and "L1Norm" test their Euclidean norm and their sum,
          // "MeanL2Norm" and "MeanL1Norm" their quadratic and arithmetic
          // means). This costs nothing, but a small change does not prove that
          // the equations are satisfied, in particular with a small relaxation
          // factor.
          IterativeLoopAdvanced[NLIterMax, Relaxation,
            System { {Sys_Mag, 1e-6, 1e-12, Solution LinfNorm} } ] {
            GenerateJac[Sys_Mag]; SolveJac[Sys_Mag];
            Evaluate[ $iterations = $iterations + 1 ];
          }

        ElseIf(NonlinearSolver == 1)
          // Test on the residual, with the ratios "|r_i| / (tol_abs + tol_rel
          // |b_i|)". Here "r_i" is the error on the current through the dual
          // cell of node "i" (Ampere's law), and "b_i" is not zero in the coil
          // only: the test is thus absolute, and asks that the Euclidean norm
          // of the residual be smaller than 1e-8 times the ampere-turns of the
          // coil. "RecalcResidual" assembles the system once more per
          // iteration, to test the residual of the new iterate; "Residual"
          // tests the residual from which the iteration started instead, which
          // costs nothing but one more iteration at the end.
          IterativeLoopAdvanced[NLIterMax, Relaxation,
            System { {Sys_Mag, 0, 1e-8 * NbTurns * Current,
                RecalcResidual L2Norm} } ] {
            GenerateJac[Sys_Mag]; SolveJac[Sys_Mag];
            Evaluate[ $iterations = $iterations + 1 ];
          }

        ElseIf(NonlinearSolver == 2)
          // Test on what a PostOperation prints, here the flux of the coil,
          // in the same way as on the solution: the PostOperation is run after
          // each iteration, and the change of each of its values is tested.
          // This lets the quantities of interest decide, in their own units.
          IterativeLoopAdvanced[NLIterMax, Relaxation,
            PostOperation { {Flux, 1e-6, 0, LinfNorm} } ] {
            GenerateJac[Sys_Mag]; SolveJac[Sys_Mag];
            Evaluate[ $iterations = $iterations + 1 ];
          }

        ElseIf(NonlinearSolver == 3)
          // Adaptive relaxation: "SolveJac_AdaptRelax" computes "dx" like
          // "SolveJac", and then assembles the residual of "x + f dx" for the
          // factors "f" of the list, one after the other as long as the
          // residual decreases (with 1 instead of 0 as last argument: for all
          // the factors); it keeps the factor with the smallest residual. Each
          // iteration thus assembles the system at least twice more.
          IterativeLoopAdvanced[NLIterMax, 1,
            System { {Sys_Mag, 1e-6, 1e-12, Solution LinfNorm} } ] {
            GenerateJac[Sys_Mag];
            SolveJac_AdaptRelax[Sys_Mag, {1, 1/2, 1/4, 1/8, 1/16, 1/32}, 0];
            Evaluate[ $iterations = $iterations + 1 ];
          }

        ElseIf(NonlinearSolver == 4)
          // Line search: "SolveJac" first checks that the residual, which
          // "GenerateJac" has just assembled, is smaller than that of the
          // previous iteration. If it is not, the last increment is halved
          // and the system is assembled again, down to the factor given (here
          // 1/32). An iteration whose full increment decreases the residual
          // thus costs nothing more than without line search: this option can
          // be left on as a safeguard.
          IterativeLoopAdvanced[NLIterMax, 1,
            System { {Sys_Mag, 1e-6, 1e-12, Solution LinfNorm} },
            LineSearch { 1/32 } ] {
            GenerateJac[Sys_Mag]; SolveJac[Sys_Mag];
            Evaluate[ $iterations = $iterations + 1 ];
          }

        ElseIf(NonlinearSolver == 5)
          // Inexact Newton method. With an iterative linear solver, solving
          // the first linear systems accurately is a waste, as the iterate is
          // still far from the solution. With "LinearSolverTolerance" the loop
          // sets the relative tolerance of the linear solves: 1e-2 for the
          // first one, then smaller and smaller as the residual decreases,
          // down to 1e-10. The total number of iterations of the linear solver
          // ("$KSPIterations" for the last solve) is halved, for one more
          // nonlinear iteration.
          IterativeLoopAdvanced[NLIterMax, 1,
            System { {Sys_Mag, 1e-6, 1e-12, Solution LinfNorm} },
            LineSearch { 1/32 }, LinearSolverTolerance { 1e-2, 1e-10 } ] {
            GenerateJac[Sys_Mag]; SolveJac[Sys_Mag];
            Evaluate[ $iterations = $iterations + 1,
                      $linear = $linear + $KSPIterations ];
          }

        Else
          // Jacobian-free Newton method. "SolveNL" hands the whole iteration
          // over to the nonlinear solvers of PETSc (SNES), which call GetDP
          // for the residual "A(x) x - b" and for the Jacobian matrix: by
          // default Newton's method with a backtracking line search, until
          // the residual is 1e-8 times the initial one. With the "JacNL"
          // term this does what the loops above do. What SNES adds is that it
          // can do without that term, which requires the derivative of the
          // material law and is the part of a nonlinear model that is the
          // easiest to get wrong: here it is left out of the formulation.
          // With "-snes_mf_operator" (see above) the linear systems of
          // Newton's method are solved by GMRES, where the product of the
          // Jacobian matrix by a vector "v" is a finite difference of two
          // residuals, "(r(x + eps v) - r(x)) / eps", and the matrix
          // assembled by GetDP, here "A(x)", only makes the preconditioner.
          // The iteration converges as with the exact Jacobian matrix, in
          // exchange for one more evaluation of the residual per iteration of
          // GMRES (about 15 per nonlinear iteration here). Without the
          // option, the iteration with "A(x)" as Jacobian matrix, a fixed
          // point iteration with a line search, fails.
          //
          // The other options of PETSc can be given in the same way, or on
          // the command line. Worth trying:
          //  - "-snes_fd_color" instead of "-snes_mf_operator": the Jacobian
          //    matrix is assembled, by finite differences of the residual
          //    with one residual per color of a coloring of the unknowns
          //    (about 10 here);
          //  - "-snes_type newtontrdc" with "-snes_fd_color": a trust region
          //    (dogleg) method instead of the line search;
          //  - "-snes_linesearch_type bisection": another line search;
          //  - "-snes_test_jacobian", with the "JacNL" term back in the
          //    formulation: the Jacobian matrix of GetDP is compared with
          //    finite differences, which tells at once whether the "JacNL"
          //    term is right;
          //  - "-snes_rtol 1e-10", "-snes_converged_reason", "-snes_view".
          SolveNL[Sys_Mag];
        EndIf

        SaveSolution[Sys_Mag];
      }

      If(NonlinearSolver < 6)
        Print[ {$iterations}, Format "Nonlinear iterations: %g" ];
      EndIf
      If(NonlinearSolver == 5)
        Print[ {$linear}, Format "Linear solver iterations: %g" ];
      EndIf
    }
  }
}

PostProcessing {
  { Name Mag; NameOfFormulation Magnetostatics_a_2D;
    Quantity {
      { Name az;
        Value {
          Term { [ CompZ[{a}] ]; In Vol_Mag; Jacobian Vol; }
        }
      }
      { Name b;
        Value {
          Term { [ {d a} ]; In Vol_Mag; Jacobian Vol; }
        }
      }
      { Name h;
        Value {
          Term { [ nu[] * {d a} ]; In Vol_L_Mag; Jacobian Vol; }
          Term { [ nu[{d a}] * {d a} ]; In Vol_NL_Mag; Jacobian Vol; }
        }
      }
      // Flux linked by the turns of the coil, per unit length along z (the
      // quarter model has half of one of the two sides of the coil):
      { Name Flux;
        Value {
          Integral { [ -4 * NbTurns / (dxCoil * dyCoil) * CompZ[{a}] ];
            In Vol_S_Mag; Jacobian Vol; Integration Int; }
        }
      }
    }
  }
}

PostOperation {
  { Name Map; NameOfPostProcessing Mag;
    Operation {
      Print[ az, OnElementsOf Vol_Mag, LastTimeStepOnly, File "az.pos" ];
      Print[ b, OnElementsOf Region[ {Vol_Mag, -AirInf} ], LastTimeStepOnly,
        File "b.pos" ];
      Print[ h, OnElementsOf Region[ {Vol_Mag, -AirInf} ], LastTimeStepOnly,
        File "h.pos" ];
      // The flux [Wb/m] as a function of the current [A], for all the steps:
      Print[ Flux[Vol_S_Mag], OnGlobal, Format Table, File "flux.txt" ];
    }
  }
  // The flux tested by the nonlinear solver 2:
  { Name Flux; NameOfPostProcessing Mag;
    Operation {
      Print[ Flux[Vol_S_Mag], OnGlobal ];
    }
  }
}
