# GetDP tutorial 13, bonus: Linear solvers for edge elements

This bonus applies the iterative solvers of tutorial 13 to two low-frequency
problems with edge unknowns, on the model of the tutorial with a circular coil
above the plate:

 - Magnetostatics, with the magnetic vector potential of the coil, whose matrix
   is singular without a gauge.
 - Eddy currents in the frequency domain, with the currents the coil induces in
   the plate and the rods: a complex-valued problem.

With `-getdp_solver auto` (`LinearSolver` 2), the edge unknowns get the
auxiliary space Maxwell solver (hypre's AMS), a multigrid solver built from the
discrete gradient of the mesh, which GetDP gives it. In magnetostatics it works
without gauge: GetDP finds that the gradients are in the kernel of the matrix,
tells AMS so, and removes from the right-hand side the part that is not
orthogonal to them, which comes from the discretization of the current density
of the coil. The direct solver (`LinearSolver` 0), on the contrary, needs a
tree gauge, while AMS cannot work with one. The complex system of eddy currents
is solved in real arithmetic with the PRESB preconditioner, whose two real
solves, with a mass term, get AMS.

The domain decomposition solvers of the tutorial are not offered: ASM hardly
converges on these problems (the matrix is singular without gauge, badly
conditioned with a tree gauge, and nearly singular in the air for eddy
currents), and the coarse spaces of the tutorial do not apply to edge
unknowns.

## Results

Iterations to decrease the residual by a factor 1e8, and wall time of the
whole run on 8 processes of a laptop (`-setnumber s 0.6`):

| Problem (unknowns) | MUMPS | Automatic |
| --- | --- | --- |
| Magnetostatics (220,592) | 3.7 s (tree gauge) | AMS, 25, 1.1 s |
| Eddy currents (441,184 real) | 20.4 s | PRESB, 38, 2.2 s |

GMRES with ILU does not converge in 1000 iterations. On the default mesh, the
Joule losses in the plate are 39.24 W with both solvers. The magnetic energy is
0.04379 J with AMS without gauge, and 0.04381 J with MUMPS and the tree gauge,
which keeps the part of the right-hand side that is not orthogonal to the
gradients (both converge to the same value as the mesh is refined).

## Features

 - AMS for a matrix with or without mass term (`-getdp_solver auto`), with a
   right-hand side made compatible
 - Tree gauge for a direct solver, and no gauge for AMS
 - PRESB for complex systems in real arithmetic

See the comments in `plate.pro` for details.

## Running the tutorial

On the command line:
```
> gmsh plate.geo -3
> getdp plate.pro -solve Analysis -pos Results
```
Add `-setnumber Problem 1` for eddy currents, and `-setnumber LinearSolver 2`
for the automatic solver (the direct solver is used by default). AMS and PRESB
need PETSc built with real numbers and hypre: otherwise GetDP warns and uses
the direct solver without the tree gauge, whose results are wrong in
magnetostatics.
