# GetDP tutorial 14 bonus: Magnetization of a superconducting pellet

A pellet of high-temperature superconductor is placed in a magnetic field along
its axis, which is raised to 1 T and brought back to zero. The currents that
the variation of the field induces in the pellet do not decay: the pellet is
left magnetized. The superconductor follows a power law, with an electric field
proportional to the power `n` (20 to 50) of the current density. This is a much
stiffer nonlinearity than the saturation of the electromagnet of
[tutorial 14](../), and it is solved at each step of a time loop, with the
magnetic field as unknown (h-phi formulation, see
[tutorial 12](../../12-Cohomology/)).

The model combines the line search of `IterativeLoopAdvanced[]` with the
adaptive time steps of `TimeLoopAdaptive[]`, which solves a step again with a
smaller time step when the nonlinear iteration fails, and starts each nonlinear
iteration from the solution of the previous time step. The numbers of time
steps and of nonlinear iterations, on the default mesh:

| Time steps | Nonlinear iteration                      | n = 20    | n = 50     |
|------------|------------------------------------------|-----------|------------|
| Fixed      | Newton                                   | 40, 707   | fails      |
| Fixed      | Newton, line search                      | 40, 460   | 40, 571    |
| Adaptive   | Newton                                   | 33, 976   | 106, 2808  |
| Adaptive   | Newton, line search, from the predictor  | 25, 571   | 105, 2950  |
| Adaptive   | Newton, line search                      | 20, 276   | 23, 431    |

Without line search an iterate with too much current makes the electric field
explode, and Newton's method takes many iterations to recover, or overflows.
With the adaptive time steps, the starting point matters as much as the line
search: the extrapolation of the previous solutions that `TimeLoopAdaptive[]`
starts from (the predictor) is a worse starting point than the previous
solution.

## Features

 - h-phi formulation of an axisymmetric problem, without cut
 - Power law of a superconductor, with its `JacNL` term
 - `IterativeLoopAdvanced[]` with `LineSearch` in `TimeLoopAdaptive[]`
 - Starting point of the nonlinear iteration, with `CopySolution[]`
 - `Macro` and `Call`, to write the nonlinear iteration once for two time loops

See the comments in `bulk.pro` for details.

## Running the tutorial

On the command line:
```
> gmsh bulk.geo -2
> getdp bulk.pro -solve Mag -pos Map
```
(add `-setnumber n 50` for the exponent of the power law, `-setnumber
NonlinearSolver 0` for Newton's method without line search, or `-setnumber
TimeStepping 0` for fixed time steps). The numbers of time steps and of
nonlinear iterations are printed at the end of the resolution, and the
magnetization of the pellet is written in `m.txt` as a function of time.

Interactively with Gmsh: open `bulk.pro` with "File->Open", then press "Run".
