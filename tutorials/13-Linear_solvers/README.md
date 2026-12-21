# GetDP tutorial 13: Linear solvers

GetDP solves its linear systems with PETSc, by default with the direct solver
MUMPS: robust, but its time and memory grow faster than the number of
unknowns, especially in 3D. This tutorial compares it with iterative solvers on
a heat conduction problem in 3D: a steel plate crossed by copper rods, in a box
of air, heated by the Joule losses of a direct current in the rods. The
unknowns are nodal, the problem is elliptic in the steady state and parabolic
in the transient regime, and the thermal conductivity ranges from 0.026 W/m/K
(air) to 400 W/m/K (copper).

The linear solver is chosen with `LinearSolver`, which gives the PETSc options
of the system with `SetSolverOptions`:

| `LinearSolver` | Solver |
| --- | --- |
| 0 | Direct (MUMPS) |
| 1 | GMRES with incomplete LU (ILU), the default of PETSc |
| 2 | `-getdp_solver auto`: here algebraic multigrid (hypre's BoomerAMG) |
| 3 | Restricted additive Schwarz (ASM) on the mesh partitions with their overlap |
| 4 | ASM with a coarse space of one constant per subdomain |
| 5 | ASM with the GenEO coarse space |

The number of iterations of BoomerAMG hardly depends on the mesh, while GMRES
with ILU does not converge in 1000 iterations, even on the default mesh. ASM
needs more and more iterations as the number of subdomains grows, as each
iteration only exchanges information between neighboring subdomains: the
coarse space of one constant per subdomain removes most of this growth, and
GenEO, built from local eigenproblems, also handles the jumps of the
conductivity.

In the transient regime (implicit Euler), the matrix of each time step is
M/dt + K. With a constant time step it does not change: it is generated and
factorized (or its preconditioner set up) once, and the next steps only
generate the right-hand side (`GenerateRightHandSide`) and solve with it again
(`SolveAgain`). With growing time steps, the preconditioner is kept from one
step to the next as long as it converges fast enough
(`-getdp_reuse_preconditioner`). The mass term M/dt makes the problem easier
for the iterative solvers, the more so as the time step is small: heat only
diffuses over a short distance during a step, and ASM needs few iterations
even without coarse space.

The [bonus](bonus/) applies the iterative solvers to low-frequency problems
with edge unknowns on the same model: magnetostatics, with AMS without gauge,
and eddy currents in the frequency domain, with PRESB.

## Results

Iterations to decrease the residual by a factor 1e8, with 27,894 unknowns
(`-setnumber s 0.6`), in the steady state and per time step with a time step
of 10 s:

| Subdomains | 4 | 8 | 16 | 32 |
| --- | --- | --- | --- | --- |
| ASM, steady state | 27 | 52 | 65 | 119 |
| ASM + one constant per subdomain | 20 | 25 | 27 | 26 |
| ASM + GenEO | 7 | 8 | 11 | 12 |
| BoomerAMG | 20 | 19 | 20 | 21 |
| ASM, time step of 10 s | | 15 | | 20 |
| ASM + one constant per subdomain | | 13 | | 14 |
| ASM + GenEO | | 8 | | 7 |
| BoomerAMG | | 14 | | 15 |

With 36 time steps growing by a factor 1.25, from 10 s to 2e4 s, on 8
processes (total iterations, setups of the preconditioner and wall time):

| | Setup at each step | Reused preconditioner |
| --- | --- | --- |
| BoomerAMG | 610, 36, 2.9 s | 708, 2, 2.7 s |
| ASM | 1012, 36, 5.2 s | 1162, 2, 4.6 s |
| ASM + GenEO | 288, 36, 12.1 s | 396, 3, 6.5 s |

The number of iterations of ASM grows with the time step, from 15 to 50 per
step, while that of GenEO stays between 8 and 15. Reusing the preconditioner
pays off most for GenEO, whose setup solves the local eigenproblems. All the
solvers give the same temperatures, e.g. a mean temperature rise of the plate
of 129.61 K in the steady state on the default mesh.

## Features

 - PETSc options set by the model, with `SetSolverOptions`, and the
   number of iterations of the last solve (`$KSPIterations`)
 - Algebraic multigrid (`-getdp_solver auto`)
 - Domain decomposition on the mesh partitions with their overlap
   (`-getdp_mesh_overlap`): PCASM, and PCHPDDM with a constant per subdomain
   (`-getdp_coarse_constant`) or with GenEO
 - Time stepping with a matrix generated once (`GenerateRightHandSide`,
   `SolveAgain`), growing time steps (`SetDTime`) and the reuse of the
   preconditioner (`-getdp_reuse_preconditioner`)

See the comments in `plate.pro` for details.

## Running the tutorial

On the command line:
```
> gmsh plate.geo -3
> getdp plate.pro -setnumber LinearSolver 2 -solve Analysis -pos Results
```
Add `-setnumber Analysis 1` for the transient regime with a constant time step,
or `-setnumber Analysis 2` with growing time steps. The domain decomposition
solvers need a mesh partitioned with an overlap, and as many MPI processes as
partitions (or a divisor of their number):
```
> gmsh plate.geo -3 -setnumber s 0.6 -part 8 -overlap 1 -save_all -o plate_8.msh
> mpirun -np 8 getdp plate.pro -msh plate_8.msh -getdp_mesh_overlap -setnumber LinearSolver 5 -solve Analysis -pos Results
```
BoomerAMG needs PETSc built with real numbers and hypre (otherwise GetDP warns
and uses MUMPS), and PCHPDDM PETSc 3.25 or newer with SLEPc.

Interactively with Gmsh: open `plate.pro` with "File->Open", choose the
analysis and the linear solver, then press "Run".
