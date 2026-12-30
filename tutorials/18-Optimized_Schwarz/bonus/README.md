# GetDP tutorial 18 bonus: Optimized Schwarz methods for the Maxwell equations

The two methods of tutorial 18 are applied to the time-harmonic Maxwell
equations: the electric field radiated by a small antenna in a block of ground
made of three layers and a cavity, as seen by a ground-penetrating radar. The
field is discretized with edge elements of second order, with an absorbing
condition on all the faces of the block. The transmission conditions are again
terms of the formulation on the boundary of the subdomains, where an edge
quantity is its tangential trace and its exterior derivative its surface curl;
the Pade condition now has auxiliary tangential and scalar fields.

## Features

 - Transmission conditions for edge elements on the boundary of the
   subdomains: tangential trace and surface curl
 - Pade condition with auxiliary tangential and scalar fields that only exist
   in the subdomains
 - PML in the overlap for the Maxwell equations
 - Edge elements of second order (`BF_HcurlLegendre`)

See the comments in `ground.pro` and `ground.geo` for details.

## Running the tutorial

On the command line (direct solver):
```
> gmsh ground.geo -3
> getdp ground.pro -solve Analysis -pos Results
```

On the command line (ORAS, then the substructured method with the Pade
condition, on 8 partitions):
```
> gmsh ground.geo -3 -part 8 -overlap 1 -save_all -o ground_8.msh
> mpirun -np 8 getdp ground.pro -msh ground_8.msh -solve Analysis \
    -pos Results -setnumber LinearSolver 1 -getdp_mesh_overlap
> mpirun -np 8 getdp ground.pro -msh ground_8.msh -solve Analysis \
    -pos Results -setnumber LinearSolver 2 -getdp_substructured \
    -setnumber Transmission 3
```

The PML (`-setnumber Transmission 4`) needs a mesh made with `-overlap 3`, and
`-getdp_mesh_overlap` with both methods. The frequency is changed with
`-setnumber Freq <MHz>` in both Gmsh and GetDP.

Interactively with Gmsh: open `ground.pro` with "File->Open", then press "Run"
(with the direct solver).
