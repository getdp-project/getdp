# GetDP Tutorial

The following tutorials provide a progressive introduction to GetDP. Each
tutorial builds on the previous ones, introducing new modelling concepts,
formulation techniques and solver features. They are designed to be studied in
order (a second series, on wave problems in photonics, follows the same
approach, see "Photonics tutorials" below):

1. **Electrostatics**: Scalar potential formulation, Lagrange elements,
   Dirichlet boundary conditions.
2. **Thermal**: Heat equation with conduction and convection, Neumann and
   Robin boundary conditions, steady-state and transient analyses, periodic
   constraints.
3. **Magnetostatics**: Vector potential formulation, infinite elements,
   nonlinear materials with Newton-Raphson and Picard iterations.
4. **Magneto-quasistatics**: Eddy currents, frequency- and time-domain
   analyses, axisymmetric models.
5. **Full wave**: Edge elements, absorbing boundary conditions,
   Dirichlet constraint through an auxiliary resolution.
6. **Global quantities**: Global basis functions, floating potentials,
   electrode charges and capacitances.
7. **Coupled problems**: a-v formulation with global currents and voltages,
   magneto-thermal coupling, staggered resolution.
8. **Circuit coupling**: Lumped circuit elements, network constraints,
   Kirchhoff's laws, tree-cotree gauging in 3D.
9. **Template library**: Generic formulation library, transformer with
   magnetically coupled circuits, stranded coils, ferromagnetic laminations.
10. **Gauging**: Tree-cotree vs. Coulomb gauge, 3D transformer model with
   global coil basis functions.
11. **High order**: Hierarchical basis functions of arbitrary order, defined
   automatically, by type of entity or function by function; error with
   respect to an exact solution; curved meshes; gauging at high order.
12. **Cuts and cohomology**: h-phi and a-v formulations of an induction heating
   device, cuts drawn by hand or computed by Gmsh, currents and voltages of
   massive conductors.


<!-- (tutorial 13, on linear solvers, is in preparation) -->

14. **Nonlinear solvers**: convergence tests, relaxation, line search, inexact
   Newton method, PETSc nonlinear solvers, continuation with an extrapolated
   initial guess, on a hard-saturated electromagnet.

<!-- (tutorials 15 and 16, on forces and movement, are in preparation) -->

17. **Multi-harmonic analysis**: harmonic balance of a nonlinear three-phase
   inductor fed through a circuit, compared with time stepping; sources and
   results as spectra, per frequency or in time; initial solution from fewer
   harmonics.

Each [tutorial directory](https://gitlab.onelab.info/getdp/getdp/tree/master/tutorials/)
contains a `.geo` file (geometry and mesh), a `.pro` file (finite element model)
and a `README.md` with instructions. The `.pro` and `.geo` files are heavily
commented -- the comments are the tutorial.

All tutorials can be run interactively with Gmsh (open the `.pro` file, then
press "Run") or from the command line (see the `README.md` in each directory).

## Photonics tutorials

The [photonics](photonics/) directory contains a second series of 25
tutorials, P01 to P25, on electromagnetic wave problems in photonics:
scattering by isolated objects, gratings, photonic crystals, quasi-normal
modes, modes of waveguides and fibers, Green functions and T-matrices, in 1D,
2D, 2.5D and 3D. They are written in the same style, with the comments of the
`.pro` files as the tutorial; each one is checked against a reference solution
(a closed form, a series, a published result or an independent code), and comes
with a Python driver for parameter studies.

The series starts after tutorials 1 to 5 and uses the high order basis
functions of tutorial 11 throughout (tutorial 6 is also needed for P23, and
tutorial 10 for P19 and P22). Many of its techniques are useful beyond
photonics: perfectly matched layers (P04, P05, P12, P17), Bloch conditions
(P02, P06, P12, P13), linear, quadratic and nonlinear eigenvalue problems (P02,
P04, P25), modal formulations on a cross-section (P16) and changes of
coordinates (P18).

## Further reading

The tutorials cover a fair amount of the underlying mathematics of the finite
element method and of the physics of the problems they address, but they do not
aim to be a self-contained treatise on either. The following references are
useful companions, grouped from most directly relevant to the tutorials' main
topic to more general background.

- **J.-M. Jin**, *The Finite Element Method in Electromagnetics*, 3rd edition,
  Wiley-IEEE Press, 2014 (ISBN 978-1-118-57136-1).  Practitioner-oriented survey
  of the whole field; mirrors the tutorial progression.

- **G. Meunier (ed.)**, *The Finite Element Method for Electromagnetic
  Modeling*, Wiley-ISTE, 2008 (ISBN 978-1-84821-030-1). Low-frequency
  applications, circuit coupling, motion, magneto-thermal coupling; relevant to
  tutorials 1, 3, 4, 7, 8 and 9.

- **A. Bossavit**, *Computational Electromagnetism: Variational Formulations,
  Complementarity, Edge Elements*, Academic Press, 1998 (ISBN
  0-12-118710-1). Geometric / differential-forms view of electromagnetism;
  relevant to tutorials 3, 4, 5, 7 and 10.

- **P. Monk**, *Finite Element Methods for Maxwell's Equations*, Oxford
  University Press, 2003 (ISBN 0-19-850888-3). Mathematical reference for
  H(curl) elements and absorbing boundary conditions; relevant to tutorial 5.

- **D. Boffi, F. Brezzi, M. Fortin**, *Mixed Finite Element Methods and
  Applications*, Springer Series in Computational Mathematics vol. 44, Springer,
  2013 (ISBN 978-3-642-36518-8;
  [doi:10.1007/978-3-642-36519-5](https://doi.org/10.1007/978-3-642-36519-5)).
  Theory of mixed methods and the de Rham complex underlying tutorials 5, 6, 7
  and 10.

- **M. Pellikka, S. Suuriniemi, L. Kettunen, C. Geuzaine**, *Homology and
  cohomology computation in finite element modeling*, SIAM Journal on
  Scientific Computing 35(5), pp. 1195-1214, 2013. Computation of the cuts
  of tutorial 12, and their use in the h-phi and a-v formulations.

- **P. Dular, C. Geuzaine, W. Legros**, *A natural method for coupling
  magnetodynamic h-formulations and circuit equations*, and **P. Dular,
  F. Henrotte, W. Legros**, *A general and natural method to define circuit
  relations associated with magnetic vector potential formulations*, IEEE
  Transactions on Magnetics 35(3), pp. 1626-1629 and 1630-1633, 1999. Global
  basis functions of the currents and voltages of tutorials 8, 10 and 12, and
  the functions of the cuts drawn by hand of tutorial 12.

- **A. Ern, J.-L. Guermond**, *Theory and Practice of Finite Elements*, Applied
  Mathematical Sciences vol. 159, Springer, 2004 (ISBN 0-387-20574-8;
  [doi:10.1007/978-1-4757-4355-5](https://doi.org/10.1007/978-1-4757-4355-5)).
  General-purpose graduate FE textbook; useful companion for the underlying FE
  machinery.
