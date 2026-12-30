# GetDP tutorial 18: Optimized Schwarz methods for time-harmonic waves

The iterative solvers of tutorial 13 are those of elliptic and parabolic
problems. This tutorial solves a time-harmonic wave problem, for which they do
not work, with domain decomposition methods whose subdomains exchange waves
through their boundaries: the waves emitted by a point source in a section of
ground, 4 km wide and 2 km deep (and 1 km thick in 3D), made of three layers
and a salt body in which the speed of the waves ranges from 1500 to 4500 m/s.
The field is the solution of the Helmholtz equation, with a free surface
(`d_n u = 0`, which reflects the waves) and an absorbing condition on the
sides and the bottom. The mesh follows the frequency, with 8 elements of
second order per wavelength in each material.

The matrix is complex, symmetric and indefinite. Algebraic multigrid and the
coarse spaces of tutorial 13 are built for the smooth functions that elliptic
problems are slow to converge on, and do not help here; and the Schwarz method
(ASM), whose subdomains are solved with the unknown given on their boundary, a
wall that reflects the waves, needs more and more iterations as the frequency
grows. In the optimized Schwarz methods the subdomains instead get a
transmission condition on their boundary, of the same kind as the absorbing
condition of the domain. GetDP has two of them, both on the partitions of the
mesh made by Gmsh, with one MPI process per partition:

| Command line option | Method |
| --- | --- |
| `-getdp_mesh_overlap` | Optimized restricted additive Schwarz (ORAS): the ASM preconditioner of tutorial 13 on the partitions with their overlap, with the transmission condition in the matrices of the subdomains |
| `-getdp_substructured` | Substructured optimized Schwarz, on the partitions without overlap: the unknowns of the Krylov method are the data that the subdomains exchange through their interfaces |

## Partitions, subdomains and interfaces

Three sets of the mesh play a role in these methods, and they are not the same:

 - A *partition* is the set of elements that Gmsh gives to a process. The
   partitions do not overlap, and cover the mesh.
 - The *interface* between two partitions is what they share: the nodes, edges
   and faces between an element of one and an element of the other (a line in
   2D, a surface in 3D), with the unknowns on them. An interface belongs to a
   pair of partitions and has two sides. The boundary of a partition is made
   of its interfaces with each of its neighbors (and of a part of the boundary
   of the domain); an unknown where three partitions or more meet is on
   several interfaces.
 - The *subdomain* of a process is what it solves: its partition, or with
   `-getdp_mesh_overlap` its partition and its overlap, the layers of elements
   of the neighboring partitions around it (`-overlap` in Gmsh). The *boundary
   of the subdomain* is where the transmission condition is written. Without
   overlap it is the boundary of the partition, i.e. its interfaces. With an
   overlap it is the outer boundary of the overlap: it lies inside the
   neighbors, one layer of elements or more away from the interfaces.

The two methods do not exchange the same data:

 - ORAS has no interface. GMRES works on the unknowns of the whole system. At
   each iteration every process gets the residual on the unknowns of its
   overlap from the processes that own them, solves the problem of its
   subdomain with this residual as right-hand side (and the transmission
   condition on its boundary), and only keeps the result on the unknowns that
   it owns, those of its partition (an unknown on an interface is owned by one
   of the processes that share it). Nothing is sent back from the overlap,
   hence "restricted". What travels is the residual in the overlaps, as for
   ASM.
 - The substructured solver exchanges data on the interfaces, and this data is
   the unknown of GMRES: for each interface and each of its two sides, one
   number per unknown of the interface. It is the right-hand side that the
   subdomain on this side gets from its neighbor in the equations of these
   unknowns: in the continuous problem, with the condition `d_n u = T u`, the
   value of `d_n u - T u` of the neighbor on the interface. At each iteration
   every process solves the problem of its subdomain with the data it has got,
   then makes the data of the other side of each interface from its own
   solution there (minus what it has got, plus the transmission terms of both
   sides applied to its solution: no normal derivative is computed), and sends
   it to the neighbor. When the data no longer changes, the solutions of two
   neighbors are the same on their interface, and together they are the
   solution of the system. GMRES thus has 2,106 unknowns instead of 59,293 in
   2D at 10 Hz on 8 subdomains, and 37,310 instead of 417,398 in 3D at 5 Hz.

The interfaces do not move when the substructured solver is given an overlap
(`-getdp_substructured -getdp_mesh_overlap`, for the PML): the data is still
exchanged between the partitions, where the PML starts, not on the boundary
of the subdomains, where it ends. The layers of overlap, with the terms of
the PML and the condition on their outer boundary, are then the transmission
operator `T` of the interface. Their unknowns are auxiliary unknowns of the
subdomain, like the fields of the Pade condition: they are eliminated when the
subdomain is solved and their values never leave it. GMRES has the same number
of unknowns with the four conditions.

## Transmission conditions

In both cases the transmission condition is written in the formulation, as
`Integral` terms on a `SubdomainBoundary` group, the boundary of the subdomain
of each process (or on an `Overlap` group, its overlap). GetDP makes the
elements of the boundary, and gives each one the region of the element of the
subdomain that it bounds: the wave number of the condition, defined by region,
is thus that of the material along the boundary. These terms only go in the
matrices of the subdomains: they change the number of iterations, not the
solution. The best condition would be the operator that gives the normal
derivative of the waves that leave the subdomain, `d_n u = i k Sqrt(1 +
(tangential Laplacian) / k^2) u` in a homogeneous medium with a straight
boundary, which is not local. `Transmission` chooses its approximation:

| `Transmission` | Condition |
| --- | --- |
| 0 | None: ASM (with `-getdp_mesh_overlap`) |
| 1 | First order, `d_n u = i k u`: the absorbing condition of the domain |
| 2 | Second order, with a term in the tangential derivatives of the unknown on the boundary |
| 3 | Pade approximation of the square root, with auxiliary unknown fields on the boundary, which only exist in the matrices of the subdomains |
| 4 | Perfectly matched layer (PML) in the overlap, on a mesh with a few layers of overlap (`-overlap 3`); the substructured solver then uses the overlap too (`-getdp_substructured -getdp_mesh_overlap`) |

The [bonus](bonus/) applies the same methods and conditions to the
time-harmonic Maxwell equations, with edge elements.

## Results

Iterations of GMRES to decrease the residual by a factor 1e6 (obtained on a
laptop; the numbers change a little with the version of Gmsh, which makes the
mesh and its partitions).

In 2D, on 2, 4 and 8 subdomains:

| Frequency (unknowns) | 5 Hz (15,273) | 10 Hz (59,293) | 20 Hz (233,288) |
| --- | --- | --- | --- |
| ASM | 24, 54, 84 | 41, 90, 162 | 53, 156, 240 |
| ORAS, first order | 14, 25, 39 | 17, 29, 48 | 19, 34, 47 |
| ORAS, second order | 12, 21, 37 | 14, 24, 45 | 14, 28, 43 |
| ORAS, Pade | 13, 23, 38 | 15, 25, 45 | 17, 29, 42 |
| ORAS, PML | 10, 20, 35 | 12, 22, 42 | 13, 24, 41 |
| Substructured, first order | 64, 89, 115 | 83, 108, 130 | 90, 120, 129 |
| Substructured, second order | 20, 27, 42 | 23, 28, 48 | 23, 31, 46 |
| Substructured, Pade | 19, 29, 45 | 25, 34, 52 | 27, 41, 51 |
| Substructured, PML | 12, 21, 37 | 13, 22, 43 | 15, 26, 39 |

In 3D, at 3 Hz on 2, 4 and 8 subdomains, and at 5 Hz on 8 subdomains with the
wall time and the memory of the whole run:

| Frequency (unknowns) | 3 Hz (101,505) | 5 Hz (417,398) |
| --- | --- | --- |
| Direct solver (MUMPS), 8 processes | 3.6 s, 4.7 GB | 33.5 s, 24.9 GB |
| ASM | 25, 55, 110 | 304, 72.6 s, 13.7 GB |
| ORAS, first order | 11, 18, 27 | 33, 13.7 s, 14.0 GB |
| ORAS, second order | 9, 15, 24 | 29, 13.1 s, 14.1 GB |
| ORAS, Pade | 10, 18, 26 | 31, 19.0 s, 18.8 GB |
| ORAS, PML | 8, 16, 20 | 26, 25.5 s, 21.7 GB |
| Substructured, first order | 90, 107, 134 | 149, 24.9 s, 10.7 GB |
| Substructured, second order | 21, 22, 34 | 37, 10.7 s, 10.7 GB |
| Substructured, Pade | 24, 26, 39 | 44, 17.7 s, 15.4 GB |
| Substructured, PML | 8, 14, 27 | 30, 27.1 s, 21.2 GB |

The iterations of ASM grow fast with the frequency, while those of the
optimized methods hardly do. With an overlap the condition of first order
already works well, and the better conditions save a few iterations; without
overlap the condition of first order is not enough. On these partitions, whose
boundaries zigzag through an unstructured mesh and cross the materials, the
Pade condition does not do better than the one of second order, at a higher
cost (4 auxiliary fields here); it pays off on straight boundaries in a
homogeneous medium. The PML needs the fewest iterations, but its three layers
of overlap make the subdomains larger, which costs time and memory in 3D. In
all cases the number of iterations grows with the number of subdomains, as a
wave must cross them one after the other: these methods have no coarse space.

In 2D a direct solver is hard to beat: at 20 Hz on 8 processes the whole run
takes 1.9 s with MUMPS, 1.3 s with ORAS and 1.2 s with the substructured
solver (second order). In 3D the factorization of the whole matrix grows much
faster than those of the subdomains: at 5 Hz the optimized methods of second
order take 11 to 13 s and 11 to 14 GB, against 34 s and 25 GB for the direct
solver.

All the solvers give the same field, up to the tolerance of the iterative
ones. The tolerance of the substructured solver is that of its system on the
interfaces; it prints the residual of the system itself at the end (2e-7 to
4e-5 here).

## Features

 - Transmission conditions as terms of the formulation on the boundaries of
   the subdomains (`SubdomainBoundary`) and on their overlap (`Overlap`), with
   functions defined by region evaluated on them
 - Optimized restricted additive Schwarz method (`-getdp_mesh_overlap`, PCASM)
 - Substructured optimized Schwarz method (`-getdp_substructured`)
 - Conditions of first and second order, with the tangential gradient on the
   boundary of the subdomains
 - Pade condition, with auxiliary fields that are only unknowns of the
   subdomains (`OSRC_C0`, `OSRC_Aj`, `OSRC_Bj`)
 - PML in the overlap (`VectorFromPartition`, `VectorToSubdomainBoundary`)
 - The same formulation in 2D and in 3D; point source; elements of second
   order

See the comments in `ground.pro` for details.

## Running the tutorial

On the command line, with the direct solver:
```
> gmsh ground.geo -2
> getdp ground.pro -solve Analysis -pos Results
```
The domain decomposition methods need a partitioned mesh, with an overlap for
ORAS (which the substructured solver does not use without
`-getdp_mesh_overlap`), and as many MPI processes as partitions:
```
> gmsh ground.geo -2 -part 8 -overlap 1 -save_all -o ground_8.msh
> mpirun -np 8 getdp ground.pro -msh ground_8.msh -getdp_mesh_overlap -setnumber LinearSolver 1 -solve Analysis -pos Results
> mpirun -np 8 getdp ground.pro -msh ground_8.msh -getdp_substructured -setnumber LinearSolver 2 -solve Analysis -pos Results
```
Add `-setnumber Transmission 1` for the condition of first order (`0` for ASM,
with `-getdp_mesh_overlap`; `3` for Pade). The PML needs more layers of
overlap, and `-getdp_mesh_overlap` with both solvers:
```
> gmsh ground.geo -2 -part 8 -overlap 3 -save_all -o ground_8_3.msh
> mpirun -np 8 getdp ground.pro -msh ground_8_3.msh -getdp_mesh_overlap -setnumber LinearSolver 1 -setnumber Transmission 4 -solve Analysis -pos Results
> mpirun -np 8 getdp ground.pro -msh ground_8_3.msh -getdp_substructured -getdp_mesh_overlap -setnumber LinearSolver 2 -setnumber Transmission 4 -solve Analysis -pos Results
```
In 3D, mesh with `-3` and add `-setnumber Dim 3` to both Gmsh and GetDP; add
`-setnumber Freq 20` (`5` in 3D) to both for another frequency:
```
> gmsh ground.geo -3 -setnumber Dim 3 -part 8 -overlap 1 -save_all -o ground_8.msh
> mpirun -np 8 getdp ground.pro -msh ground_8.msh -setnumber Dim 3 -getdp_substructured -setnumber LinearSolver 2 -solve Analysis -pos Results
```
The results above are those of a PETSc built with complex numbers. With real
numbers the system is solved as a real one of twice the size, and GMRES needs
more iterations: a few more for the conditions that converge fast (in 2D at
10 Hz on 8 subdomains, 50 instead of 45 for ORAS and 53 instead of 48 for the
substructured solver, both with the condition of second order), about twice
as many for those that converge slowly (309 instead of 162 for ASM, 281
instead of 130 for the substructured solver with the condition of first
order).

Interactively with Gmsh: open `ground.pro` with "File->Open", choose the
dimension and the frequency, then press "Run" (with the direct solver).
