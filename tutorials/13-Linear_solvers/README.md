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
| 2 | `-getdp_solver auto`: here algebraic multigrid (PETSc's GAMG) |
| 3 | Restricted additive Schwarz (ASM) on the mesh partitions with their overlap |
| 4 | ASM with a coarse space of one constant per subdomain |
| 5 | ASM with the GenEO coarse space |

The number of iterations of multigrid hardly depends on the mesh, while GMRES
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

These solvers are those of elliptic and parabolic problems. Time-harmonic
waves need other ones: algebraic multigrid and these coarse spaces do not work
for them, and the subdomains of a domain decomposition method must exchange
waves through their boundaries, with transmission conditions written in the
formulation (see tutorial 18).

The [bonus](bonus/) applies the iterative solvers to low-frequency problems
with edge unknowns on the same model: magnetostatics, with AMS without gauge,
and eddy currents in the frequency domain, with PRESB.

## Results

The numbers below were obtained on a laptop; the numbers of unknowns and of
iterations change a little with the version of Gmsh, which makes the mesh and
its partitions.

Wall time and memory of the whole run in the steady state, on 8 processes,
with the mesh refined by `-setnumber s 0.6`, `0.3` and `0.2`:

| Unknowns | 28,033 | 197,696 | 648,918 |
| --- | --- | --- | --- |
| MUMPS | 0.5 s, 0.9 GB | 6.7 s, 5.7 GB | 36.0 s, 24.2 GB |
| Multigrid | 0.3 s, 0.6 GB | 1.9 s, 1.9 GB | 6.1 s, 5.3 GB |
| Multigrid, iterations | 20 | 23 | 23 |

Iterations to decrease the residual by a factor 1e8, with 28,033 unknowns
(`-setnumber s 0.6`), in the steady state and per time step with a time step
of 10 s, with one process per subdomain:

| Subdomains | 4 | 8 | 16 | 32 |
| --- | --- | --- | --- | --- |
| ASM, steady state | 27 | 52 | 84 | 98 |
| ASM + one constant per subdomain | 21 | 26 | 27 | 28 |
| ASM + GenEO | 8 | 12 | 11 | 15 |
| Multigrid | 21 | 20 | 21 | 21 |
| ASM, time step of 10 s | | 16 | | 19 |
| ASM + one constant per subdomain | | 15 | | 15 |
| ASM + GenEO | | 8 | | 8 |
| Multigrid | | 14 | | 14 |

With 36 time steps growing by a factor 1.25, from 10 s to 2e4 s, on 8
processes (total iterations, setups of the preconditioner and wall time):

| | Setup at each step | Reused preconditioner |
| --- | --- | --- |
| Multigrid | 611, 36, 4.5 s | 709, 2, 3.2 s |
| ASM | 1065, 36, 6.4 s | 1201, 2, 5.4 s |
| ASM + GenEO | 288, 36, 15.9 s | 400, 3, 7.1 s |

The number of iterations of ASM grows with the time step, from 16 to 50 per
step, while that of GenEO stays at 8 (between 8 and 17 with the reused
preconditioner). Reusing the preconditioner pays off most for GenEO, whose
setup solves the local eigenproblems. All the solvers give the same
temperatures, e.g. a mean temperature rise of the plate of 129.64 K in the
steady state on the default mesh.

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
With fewer processes than partitions, each process takes several partitions
as its subdomain. For large meshes, Gmsh can write one file per partition, with
the elements of its overlap and those around it (`-part_split -part_ghosts`,
with Gmsh 5.0.1 or newer). GetDP is run in the same way, on as many
processes as partitions, and each one only reads the file of its partition
(`plate_8_1.msh` to `plate_8_8.msh` here):
```
> gmsh plate.geo -3 -setnumber s 0.6 -part 8 -overlap 1 -part_split -part_ghosts -save_all -o plate_8.msh
```
The automatic solver works here with any PETSc (GAMG is part of it; hypre's
BoomerAMG is used instead with `-pc_type hypre`, if PETSc has hypre in real
arithmetic), and PCHPDDM needs PETSc 3.25 or newer with SLEPc.

Interactively with Gmsh: open `plate.pro` with "File->Open", choose the
analysis and the linear solver, then press "Run".
