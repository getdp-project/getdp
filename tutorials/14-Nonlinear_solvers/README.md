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
solvers of PETSc, which can do without the derivative of the material law; and
continuation, where the current is raised step by step.

All the solvers give the same solution. Their numbers of nonlinear iterations,
on the default mesh:

| Nonlinear solver                           | 300 A | 500 A |
|--------------------------------------------|-------|-------|
| Newton                                     | 42    | fails |
| Newton, relaxation factor 0.5              | 39    | 57    |
| Newton, adaptive relaxation                | 10    | 10    |
| Newton, line search                        | 9     | 10    |
| Newton, line search, inexact linear solves | 10    | 11    |
| Jacobian-free Newton (PETSc SNES)          | 18    | 17    |
| Newton, current raised in 5 steps          | 30    | 38    |

## Features

 - Convergence tests of `IterativeLoopAdvanced[]`: on the solution or the
   residual of a system, or on a `PostOperation`
 - Relaxation: fixed factor, `SolveJac_AdaptRelax[]`, `LineSearch`
 - Inexact Newton method (`LinearSolverTolerance`) with an iterative linear
   solver
 - PETSc nonlinear solvers with `SolveNL[]`, here Newton's method without the
   `JacNL` term
 - Continuation with a time loop, and `SetExtrapolationOrder[]`

See the comments in `electromagnet.pro` for details.

## Running the tutorial

On the command line:
```
> gmsh electromagnet.geo -2
> getdp electromagnet.pro -solve Mag -pos Map
```
(add e.g. `-setnumber NonlinearSolver 4` for the line search, with the solvers
numbered from 0 to 6 as in `electromagnet.pro`, `-setnumber Current 500`, or
`-setnumber NbSteps 20 -setnumber ExtrapolationOrder 1`). The numbers of
iterations are printed at the end of the resolution.

Interactively with Gmsh: open `electromagnet.pro` with "File->Open", then press
"Run".

## Bonus

The [bonus tutorial](bonus/) applies the line search to a much stiffer
nonlinearity, the power law of a superconductor, in a time loop with adaptive
time steps: the magnetization of a superconducting pellet.
