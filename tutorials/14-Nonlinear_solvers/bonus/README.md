# GetDP tutorial 14 bonus: Magnetization of a superconducting pellet

A pellet of high-temperature superconductor is placed in a magnetic field along
its axis, which is raised to 1 T and brought back to zero: the currents that
the variation of the field induces in the pellet do not decay, and leave it
magnetized. The superconductor follows a power law, a much stiffer nonlinearity
than the saturation of the electromagnet of [tutorial 14](../), which is solved
at each step of a time loop, with the magnetic field as unknown (h-phi
formulation, see [tutorial 12](../../12-Cohomology/)). The line search of the
tutorial is combined with adaptive time steps, and with the choice of the
starting point of the nonlinear iteration.

## Features

 - h-phi formulation of an axisymmetric problem, without cut
 - Power law of a superconductor, with its `JacNL` term
 - `IterativeLoopAdvanced[]` with `LineSearch` in `TimeLoopAdaptive[]`
 - Starting point of the nonlinear iteration, with `CopySolution[]`
 - `Macro` and `Call`, to write the nonlinear iteration once for two time loops

See the comments in `bulk.pro` and `bulk.geo` for details.

## Running the tutorial

On the command line:
```
> gmsh bulk.geo -2
> getdp bulk.pro -solve Mag -pos Map
```

The exponent of the power law is changed with `-setnumber n <n>`, Newton's
method without line search is selected with `-setnumber NonlinearSolver 0`, and
fixed time steps with `-setnumber TimeStepping 0`.

Interactively with Gmsh: open `bulk.pro` with "File->Open", then press "Run".
