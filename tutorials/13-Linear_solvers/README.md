# GetDP tutorial 13: Linear solvers

GetDP solves its linear systems with PETSc, by default with the direct solver
MUMPS: robust, but its time and memory grow faster than the number of
unknowns, especially in 3D. This tutorial compares it with iterative solvers on
a heat conduction problem in 3D, in the steady state and in the transient
regime: a steel plate crossed by copper rods, in a box of air, heated by the
Joule losses of a direct current in the rods. The solver can be selected at
runtime: GMRES with an incomplete factorization, algebraic multigrid, which
GetDP chooses automatically for these nodal unknowns, and domain decomposition
(additive Schwarz) preconditioners on the partitions of the mesh, with or
without a coarse space. In the transient regime the matrix or its
preconditioner is reused from one time step to the next.

## Features

 - PETSc options set by the model, with `SetSolverOptions`, and the number of
   iterations of the last solve (`$KSPIterations`)
 - Algebraic multigrid (`-getdp_solver auto`)
 - Domain decomposition on the mesh partitions with their overlap
   (`-getdp_mesh_overlap`): PCASM, and PCHPDDM with a constant per subdomain
   (`-getdp_coarse_constant`) or with GenEO
 - Time stepping with a matrix generated once (`GenerateRightHandSide`,
   `SolveAgain`), growing time steps (`SetDTime`) and the reuse of the
   preconditioner (`-getdp_reuse_preconditioner`)

See the comments in `plate.pro` and `plate.geo` for details.

The coarse spaces (PCHPDDM) require PETSc 3.25 or newer, with SLEPc.

## Running the tutorial

On the command line (steady state, algebraic multigrid):
```
> gmsh plate.geo -3
> getdp plate.pro -solve Analysis -pos Results -setnumber LinearSolver 2
```

The solver is selected with `-setnumber LinearSolver <0|1|2|3|4|5>`, and the
transient regime with `-setnumber Analysis 1` (constant time step) or
`-setnumber Analysis 2` (growing time steps).

On the command line (domain decomposition with GenEO, on 8 partitions):
```
> gmsh plate.geo -3 -part 8 -overlap 1 -save_all -o plate_8.msh
> mpirun -np 8 getdp plate.pro -msh plate_8.msh -solve Analysis \
    -pos Results -setnumber LinearSolver 5 -getdp_mesh_overlap
```

Interactively with Gmsh: open `plate.pro` with "File->Open", choose the
analysis and the linear solver, then press "Run".

## Bonus

The [bonus](bonus/) subdirectory applies the iterative solvers to low-frequency
problems with edge unknowns on the same model: magnetostatics, with AMS without
gauge, and eddy currents in the frequency domain, with PRESB.
