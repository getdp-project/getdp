# GetDP tutorial 14: Nonlinear solvers

The nonlinear magnetostatic model of [tutorial 3](../03-Magnetostatics/) is
solved with currents that saturate the core of the electromagnet hard. The
reluctivity of the core grows exponentially with the square of the flux
density, and the Newton-Raphson iteration of the
[bonus of tutorial 3](../03-Magnetostatics/bonus/), started from zero, then
overestimates the flux density by far: it needs many iterations at 300 A, and
does not converge anymore at 500 A.

The tutorial goes through the tools that make such an iteration converge, and
converge faster: convergence tests on the solution, on the residual or on a
post-processed quantity; relaxation, with a given factor, with the best of
several factors or with a line search; iterative linear solves whose accuracy
follows that of the nonlinear iteration (inexact Newton method); the nonlinear
solvers of PETSc, which can do without the Jacobian matrix, i.e. without the
derivative of the material law; and continuation, where the current is raised
step by step,
each step starting from the solution of the previous one or from an
extrapolation of the previous ones.

All the solvers give the same solution. Their numbers of nonlinear iterations,
on the default mesh:

| Nonlinear solver                         | 300 A | 500 A |
|------------------------------------------|-------|-------|
| Newton                                   | 42    | fails |
| Newton, relaxation factor 0.5            | 39    | 57    |
| Newton, adaptive relaxation              | 10    | 10    |
| Newton, line search                      | 9     | 10    |
| Newton, line search, inexact linear solves | 10  | 11    |
| Jacobian-free Newton (PETSc SNES)        | 18    | 17    |
| Newton, current raised in 5 steps        | 30    | 38    |

At 300 A the inexact Newton method needs 423 iterations of the linear solver
(conjugate gradients preconditioned by SSOR) in all, instead of 850 with a
tolerance of 1e-10 for all the linear solves. With the current raised to 300 A
in 20 steps, the plain Newton iteration needs 81 iterations in all when each
step starts from the solution of the previous one, and 65 and 64 when it
starts from a linear and from a quadratic extrapolation of the previous ones;
in 5 steps the extrapolations do worse (33 and 41 iterations instead of 30).

The Jacobian-free Newton method solves the formulation without its `JacNL`
term: PETSc applies the Jacobian matrix by finite differences of the residual
(`-snes_mf_operator`), with the matrix assembled by GetDP as preconditioner,
at the price of about 15 more evaluations of the residual per iteration.
Without the option the iteration fails; with `-snes_fd_color` PETSc assembles
the Jacobian matrix by finite differences instead (about 10 evaluations of the
residual per iteration), and a trust region method (`-snes_type newtontrdc`)
then needs 14 and 15 iterations.

## Features

 - Convergence tests of `IterativeLoopAdvanced[]` on a system (`Solution`,
   `Residual`, `RecalcResidual`) or on a `PostOperation`, with relative and
   absolute tolerances and a choice of norms
 - Relaxation factor, adaptive relaxation with `SolveJac_AdaptRelax[]`
 - Line search with the `LineSearch` option of `IterativeLoopAdvanced[]`
 - Inexact Newton method with the `LinearSolverTolerance` option, and an
   iterative linear solver chosen with `SetGlobalSolverOptions[]`
 - PETSc nonlinear solvers (SNES) with `SolveNL[]`: Newton's method without
   `JacNL` term (matrix-free or finite-difference Jacobian matrix), check of
   a `JacNL` term, line searches and trust regions
 - Continuation with a time loop, and extrapolated initial guess with
   `SetExtrapolationOrder[]`
 - Run-time variables to count the iterations (`$KSPIterations`)

See the comments in `electromagnet.pro` for details.

## Running the tutorial

On the command line:
```
> gmsh electromagnet.geo -2
> getdp electromagnet.pro -solve Mag -pos Map
```
(add e.g. `-setnumber NonlinearSolver 4` for the line search, with the solvers
numbered from 0 to 6 as in `electromagnet.pro`, `-setnumber Current 500`,
`-setnumber Relaxation 0.5`, or `-setnumber NbSteps 20 -setnumber
ExtrapolationOrder 1`). The numbers of iterations are printed at the end of
the resolution, and the flux of the coil as a function of its current is
written in `flux.txt`.

Interactively with Gmsh: open `electromagnet.pro` with "File->Open", then press
"Run".
