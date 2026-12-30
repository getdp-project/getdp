# GetDP tutorial 17: Multi-harmonic analysis

A three-phase inductor with a nonlinear iron core is fed by three-phase
voltages through an electrical circuit, plus a small DC voltage on one phase.
Its periodic steady state is computed in two ways, which can be selected at
runtime: by time stepping, over enough periods for the transient to die out,
and by the harmonic balance (multi-harmonic) method, which computes the steady
state directly. Each unknown is then a truncated Fourier series, a DC term and
the first harmonics of the 50 Hz of the source, and the amplitudes of all the
harmonics are the unknowns of a single nonlinear system, solved by Newton's
method. The nonlinear material law couples the harmonics: it is evaluated in
the time domain, and transformed back to harmonics.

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

See the comments in `inductor.pro` and `inductor.geo` for details.

This tutorial requires GetDP to be built with multi-harmonic support
(`-DENABLE_MULTIHARMONIC=1`) and PETSc in real arithmetic.

## Running the tutorial

On the command line (harmonic balance):
```
> gmsh inductor.geo -2
> getdp inductor.pro -solve Mag -pos Map
```

The number of harmonics is changed with `-setnumber NbHarmonics <n>`, and the
time stepping is selected with `-setnumber Analysis 0`.

On the command line (harmonic balance started from the solution with fewer
harmonics):
```
> getdp inductor.pro -solve Mag -pos Map -setnumber NbHarmonics 1
> getdp inductor.pro -solve Mag -pos Map -setnumber NbHarmonics 2 \
    -restart -res inductor.res
```

Interactively with Gmsh: open `inductor.pro` with "File->Open", then press
"Run".
