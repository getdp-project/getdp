# GetDP tutorial 18, bonus: Optimized Schwarz methods for the Maxwell equations

This bonus applies the two methods of tutorial 18 to the time-harmonic Maxwell
equations: the electric field radiated by a small antenna in a block of
ground, 4 m wide, 2 m deep and 1 m thick, made of three layers and a cavity
whose relative permittivity ranges from 16 to 1, as seen by a
ground-penetrating radar. The field is discretized with edge elements of
second order, with 5 elements per wavelength in each material, and an
absorbing condition on all the faces of the block.

The transmission conditions are again terms of the formulation on the
boundaries of the subdomains (`SubdomainBoundary`), where an edge quantity is
its tangential trace and its exterior derivative its surface curl. The best
condition now involves the surface gradient, divergence and curl, `n x curl e
= i k (1 + grad div / k^2)^(-1/2) (1 - curl curl / k^2) e`:

| `Transmission` | Condition |
| --- | --- |
| 0 | None: ASM (with `-getdp_mesh_overlap`) |
| 1 | First order, `n x curl e = i k e`: the absorbing condition of the domain |
| 2 | Second order, with the surface curl-curl term only and the coefficients of the tutorial |
| 3 | Pade approximation of the square root, with auxiliary tangential fields (edges) and scalar fields (nodes) on the boundary, which only exist in the matrices of the subdomains |
| 4 | Perfectly matched layer (PML) in the overlap, on a mesh with a few layers of overlap (`-overlap 3`), with `-getdp_mesh_overlap` for both methods |

## Results

Iterations of GMRES to decrease the residual by a factor 1e6, at 100 MHz
(79,908 unknowns) on 2, 4 and 8 subdomains, and at 150 MHz (229,533 unknowns)
on 8 subdomains with the wall time and the memory of the whole run (obtained on
a laptop):

| | 100 MHz | 150 MHz |
| --- | --- | --- |
| Direct solver (MUMPS), 8 processes | 1.8 s, 3.6 GB | 7.9 s, 12.3 GB |
| ASM | 19, 30, 54 | 107, 15.0 s, 9.0 GB |
| ORAS, first order | 7, 11, 15 | 17, 5.8 s, 10.4 GB |
| ORAS, second order | 7, 12, 16 | 19, 5.7 s, 10.4 GB |
| ORAS, Pade | 8, 11, 15 | 17, 8.6 s, 13.6 GB |
| ORAS, PML | 6, 9, 10 | 13, 16.0 s, 21.4 GB |
| Substructured, first order | 66, 73, 91 | 98, 6.5 s, 6.0 GB |
| Substructured, second order | 52, 52, 61 | 73, 5.4 s, 6.0 GB |
| Substructured, Pade | 28, 31, 37 | 37, 6.6 s, 9.0 GB |
| Substructured, PML | 6, 17, 31 | 37, 21.8 s, 18.6 GB |

With an overlap the condition of first order is again enough, and only the PML
saves iterations, at a high price with elements of second order: its three
layers of overlap take two to three times the memory. Without overlap the
conditions matter: the one of second order, which only improves on the part of
the field that the surface curl sees, saves a quarter to a third of the
iterations, and the Pade condition, which treats both parts, more than half.
Two Pade terms are used; more do not help on these partitions (35, 37 and 42
iterations with 1, 2 and 4 terms at 100 MHz on 8 subdomains), and each one
adds a tangential and a scalar field on the boundaries. With the conditions
of first and second order the substructured solver needs half the memory of
the direct solver at 150 MHz, in about the same time (5.4 to 6.5 s against
7.9 s).

The residual of the system that the substructured solver prints at the end is
7e-7 to 6e-5 here.

These results are those of a PETSc built with complex numbers. With real
numbers (see the tutorial) the numbers of iterations are the same with an
overlap, and higher for the substructured solver: at 100 MHz on 4 subdomains,
266 and 89 instead of 73 and 52 with the conditions of first and second
order, 35 and 18 instead of 31 and 17 with Pade and the PML.

## Features

 - Transmission conditions for edge elements on the boundaries of the
   subdomains: tangential trace and surface curl
 - Pade condition with auxiliary tangential and scalar fields, of the order
   of the elements, that are only unknowns of the subdomains
 - PML in the overlap for the Maxwell equations
 - Edge elements of second order (`BF_HcurlLegendre`)

See the comments in `ground.pro` for details.

## Running the tutorial

On the command line, with the direct solver:
```
> gmsh ground.geo -3
> getdp ground.pro -solve Analysis -pos Results
```
With ORAS and with the substructured solver, on 8 subdomains:
```
> gmsh ground.geo -3 -part 8 -overlap 1 -save_all -o ground_8.msh
> mpirun -np 8 getdp ground.pro -msh ground_8.msh -getdp_mesh_overlap -setnumber LinearSolver 1 -solve Analysis -pos Results
> mpirun -np 8 getdp ground.pro -msh ground_8.msh -getdp_substructured -setnumber LinearSolver 2 -setnumber Transmission 3 -solve Analysis -pos Results
```
Choose the condition with `-setnumber Transmission`; the PML needs a mesh made
with `-overlap 3`, and `-getdp_mesh_overlap` with both solvers (see the
tutorial). Add `-setnumber Freq 150` to both Gmsh and GetDP for another
frequency (in MHz).
