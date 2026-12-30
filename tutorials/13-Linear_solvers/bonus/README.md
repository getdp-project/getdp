# GetDP tutorial 13 bonus: Linear solvers for edge elements

The iterative solvers of tutorial 13 are applied to two low-frequency problems
with edge unknowns, on the model of the tutorial with a circular coil above the
plate: magnetostatics, whose matrix is singular without a gauge, and eddy
currents in the frequency domain, a complex-valued problem. The automatic
solver gives the edge unknowns the auxiliary space Maxwell solver (AMS), which
works without gauge in magnetostatics, where the direct solver needs a tree
gauge. The complex system of eddy currents is solved in real arithmetic with
the PRESB preconditioner.

## Features

 - AMS for a matrix with or without mass term (`-getdp_solver auto`), with a
   right-hand side made compatible
 - Tree gauge for a direct solver, and no gauge for AMS
 - PRESB for complex systems in real arithmetic

See the comments in `plate.pro` and `plate.geo` for details.

AMS and PRESB require PETSc to be built with real numbers and hypre.

## Running the tutorial

On the command line (magnetostatics, direct solver):
```
> gmsh plate.geo -3
> getdp plate.pro -solve Analysis -pos Results
```

The automatic solver is selected with `-setnumber LinearSolver 2`, and eddy
currents with `-setnumber Problem 1`.

Interactively with Gmsh: open `plate.pro` with "File->Open", choose the problem
and the linear solver, then press "Run".
