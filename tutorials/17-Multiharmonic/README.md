# GetDP tutorial 17: Multi-harmonic analysis

A three-phase inductor with a nonlinear iron core is fed by three-phase
voltages through an electrical circuit, plus a small DC voltage on one phase.
Its periodic steady state is computed in two ways: by time stepping, over enough
periods for the transient to die out, and by the harmonic balance
(multi-harmonic) method, which computes the steady state directly. Each unknown
is then a truncated Fourier series, a DC term and the first harmonics of the
50 Hz of the source, and the amplitudes of all the harmonics are the unknowns of
a single nonlinear system, solved by Newton's method. The nonlinear material
law couples the harmonics: it is evaluated in the time domain, at a number of
instants of the period, and transformed back to harmonics.

The model is the two-dimensional inductor of J. Gyselinck, P. Dular,
C. Geuzaine and W. Legros, "Harmonic-balance finite-element modeling of
electromagnetic devices: a novel approach", IEEE Transactions on Magnetics
38(2), pp. 521-524, 2002, with the a-v formulation and the stranded coils of
[tutorial 9](../09-Template_library/), the circuit of
[tutorial 8](../08-Circuit_coupling/) and the material law and the line search
of [tutorial 14](../14-Nonlinear_solvers/).

The DC voltage makes the problem hard for time stepping: the DC current builds
up with the time constant of the inductance of the core and of the resistance of
the windings, much longer than the period. With the harmonic balance it is
just the DC term of the solution. The harmonic balance converges to the
solution of the time stepping (20 periods of 200 time steps) as harmonics are
added; with the solution with one harmonic less as initial solution, Newton's
method only needs a few iterations:

| Harmonics | Unknowns | Newton iterations, from zero | from the previous solution | Largest difference with time stepping |
|-----------|----------|------------------------------|----------------------------|---------------------------------------|
| 1         | 6540     | 12                           | -                          | 46% of the peak current               |
| 3         | 13080    | 11                           | 6                          | 26%                                   |
| 5         | 19620    | 11                           | 5                          | 12%                                   |
| 7         | 26160    | 11                           | 4                          | 5.2%                                  |
| 9         | 32700    | 11                           | 4                          | 3.5%                                  |

## Features

 - Multi-harmonic systems (`Frequency` with several frequencies), including a
   DC term
 - Harmonic balance of a nonlinear material law with `MHFromTime` (residual)
   and `MHCouplingFromTime` (Jacobian matrix)
 - Sources given by their spectrum (`Complex_MH`), or by time functions for the
   time stepping
 - Initial solution from a computation with fewer harmonics, and time stepping
   from the steady state of the harmonic balance (`-restart`)
 - Multi-harmonic results as spectra (`Format Table`), per frequency
   (`FrequencyLegend`) or in time (`HarmonicToTime`)

See the comments in `inductor.pro` for details.

## Running the tutorial

Multi-harmonic systems require a version of GetDP built with multi-harmonic
support, in real arithmetic, as are the binaries on https://getdp.info (with
CMake: `-DENABLE_MULTIHARMONIC=1` and PETSc in real arithmetic).

On the command line:
```
> gmsh inductor.geo -2
> getdp inductor.pro -solve Mag -pos Map
```
(add `-setnumber NbHarmonics 5` for 5 harmonics, or `-setnumber Analysis 0` for
the time stepping, which takes a minute). A computation can start from the
solution of one with fewer harmonics, in `inductor.res`, e.g.
```
> getdp inductor.pro -solve Mag -pos Map -setnumber NbHarmonics 1
> getdp inductor.pro -solve Mag -pos Map -setnumber NbHarmonics 2 -restart -res inductor.res
> getdp inductor.pro -solve Mag -pos Map -setnumber NbHarmonics 3 -restart -res inductor.res
```
The time stepping can also start from the steady state given by the harmonic
balance (without the ramp of the source), and then remains periodic: with 9
harmonics and 1000 time steps per period, the currents at the end of the first
period are within 0.1% of those at its start.
```
> getdp inductor.pro -solve Mag -pos Map -setnumber NbHarmonics 9
> getdp inductor.pro -solve Mag -pos Map -setnumber Analysis 0 -setnumber NbPeriods 1 -setnumber Ramp 0 -setnumber NbStepsPerPeriod 1000 -restart -res inductor.res
```
The currents of the three phases are in `I.txt` (time stepping), or in
`I_<n>.txt` in time and `I_spectrum_<n>.txt` by frequency (harmonic balance with
`<n>` harmonics).

Interactively with Gmsh: open `inductor.pro` with "File->Open", then press
"Run".
