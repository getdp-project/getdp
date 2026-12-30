# GetDP tutorial 14: Nonlinear solvers

The nonlinear magnetostatic model of [tutorial 3](../03-Magnetostatics/) is
solved with currents that saturate the core of the electromagnet so hard that
the Newton-Raphson iteration becomes slow, and then fails. The tutorial goes
through the tools that make such an iteration converge, and converge faster,
which can be selected at runtime: convergence tests on the solution, on the
residual or on a post-processed quantity, relaxation, inexact linear solves,
the nonlinear solvers of PETSc and continuation, where the current is raised
step by step.

## Features

 - Convergence tests of `IterativeLoopAdvanced[]`: on the solution or the
   residual of a system, or on a `PostOperation`
 - Relaxation: fixed factor, `SolveJac_AdaptRelax[]`, `LineSearch`
 - Inexact Newton method (`LinearSolverTolerance`) with an iterative linear
   solver
 - PETSc nonlinear solvers with `SolveNL[]`, here Newton's method without the
   `JacNL` term
 - Continuation with a time loop, and `SetExtrapolationOrder[]`

See the comments in `electromagnet.pro` and `electromagnet.geo` for details.

## Running the tutorial

On the command line:
```
> gmsh electromagnet.geo -2
> getdp electromagnet.pro -solve Mag -pos Map
```

The nonlinear solver is selected with `-setnumber NonlinearSolver <0|...|6>`,
the current with `-setnumber Current <A>`, and the continuation is tuned with
`-setnumber NbSteps <n>` and `-setnumber ExtrapolationOrder <0|1|2>`.

Interactively with Gmsh: open `electromagnet.pro` with "File->Open", then press
"Run".

## Bonus

The [bonus tutorial](bonus/) applies the line search to a much stiffer
nonlinearity, the power law of a superconductor, in a time loop with adaptive
time steps: the magnetization of a superconducting pellet.
