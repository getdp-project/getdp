# GetDP tutorial 18: Optimized Schwarz methods for time-harmonic waves

A point source emits waves in a section of ground made of three layers and a
salt body, in 2D or in 3D. The field is the solution of the Helmholtz
equation, with a free surface and an absorbing condition on the sides and the
bottom. The iterative solvers of [tutorial 13](../13-Linear_solvers/) do not
work for this indefinite problem: the subdomains of the Schwarz method reflect
the waves on their boundary, and the method needs more and more iterations as
the frequency grows. Optimized Schwarz methods give the subdomains a
transmission condition instead, which lets the waves through. Two of them can
be selected at runtime, on a mesh partitioned by Gmsh, with one MPI process per
partition: the optimized restricted additive Schwarz preconditioner (ORAS), on
the partitions with their overlap, and the substructured method, whose unknowns
are the data that the partitions exchange on their interfaces. The
transmission condition is written in the formulation, and can be of first or
second order, a Pade approximation or a perfectly matched layer (PML).

## Features

 - Optimized restricted additive Schwarz method (`-getdp_mesh_overlap`)
 - Substructured optimized Schwarz method (`-getdp_substructured`)
 - Transmission conditions as terms of the formulation on the boundary of the
   subdomains (`SubdomainBoundary`) and on their overlap (`Overlap`)
 - Conditions of first and second order, Pade condition with auxiliary fields
   on the boundary, PML in the overlap
 - The same formulation in 2D and in 3D, with a point source and elements of
   second order

See the comments in `ground.pro` and `ground.geo` for details.

## Running the tutorial

On the command line (2D analysis, direct solver):
```
> gmsh ground.geo -2
> getdp ground.pro -solve Analysis -pos Results
```

On the command line (ORAS, then the substructured method, on 8 partitions):
```
> gmsh ground.geo -2 -part 8 -overlap 1 -save_all -o ground_8.msh
> mpirun -np 8 getdp ground.pro -msh ground_8.msh -solve Analysis \
    -pos Results -setnumber LinearSolver 1 -getdp_mesh_overlap
> mpirun -np 8 getdp ground.pro -msh ground_8.msh -solve Analysis \
    -pos Results -setnumber LinearSolver 2 -getdp_substructured
```

The transmission condition is selected with `-setnumber Transmission
<0|1|2|3|4>` (none, first order, second order, Pade, PML). The PML needs a mesh
made with `-overlap 3`, and `-getdp_mesh_overlap` with both methods. For a 3D
analysis, mesh with `-3` and add `-setnumber Dim 3` to both Gmsh and GetDP; the
frequency is changed with `-setnumber Freq <Hz>` in both.

Interactively with Gmsh: open `ground.pro` with "File->Open", then press "Run"
(with the direct solver).

## Bonus

The [bonus](bonus/) subdirectory applies the same methods and transmission
conditions to the time-harmonic Maxwell equations, with edge elements.
