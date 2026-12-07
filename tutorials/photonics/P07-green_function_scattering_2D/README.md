# Photonics tutorial P07: point source near a cylinder, 2D Green function, PMLs

A point (line) source radiates near a circular cylinder, for both polarizations,
in a domain truncated with the Cartesian or cylindrical PMLs of photonics
tutorial P05. The problem is solved with the total field formulation (point
load at the source) and with the scattered field formulation (2D Green function
as the incident field): both must agree. The scattered field and the power
emitted by the source are compared with a series solution.

Prerequisites: GetDP tutorials 1 to 5, photonics tutorials P01, P03 and P05.

## Features

- 2D Green function, with its logarithmic singularity at the source
- Point source as a point load on a mesh node (integral on a point)
- Total and scattered field formulations of the same problem, and their
  agreement as a self-consistency check
- Power emitted by the source, normalized by its value in the background (2D
  local density of states), and its balance with the power absorbed in the
  cylinder and the PMLs, which holds to round-off with the total field
  formulation
- Fourier-Bessel coefficients of the total field on a circle containing the
  source and the cylinder, as in photonics tutorial P05
- Series solution (Mie coefficients and Graf's addition theorem) in a Python
  driver, giving the reference field and coefficients

See the comments in `green_function_scattering_2D.pro`,
`green_function_scattering_2D.geo` and `green_function_scattering_2D_common.pro`
for details.

## Starting point for other models

As in photonics tutorial P05, one or several scatterers are added by modifying
the .geo only:

- Purcell effect and local density of states near nanowires, in gaps or in
  front of a mirror: the position of the source and the scatterers in the .geo;
- emission inhibited in a band gap: a finite photonic crystal (rods of
  photonics tutorial P06) around the source;
- 2D antennas: the radiation pattern, from the coefficients of the scattered
  field (driver);
- the 2D Green function of any environment (the field at any point for a source
  at another), as input to other methods.

## Running the tutorial

On the command line:

    > gmsh green_function_scattering_2D.geo -2
    > getdp green_function_scattering_2D.pro -solve Wav -pos Map_and_LDOS

Interactively with Gmsh: open `green_function_scattering_2D.pro` with
"File->Open", then press "Run".

Parameters can be overridden on the command line, with the same values for Gmsh
and GetDP, e.g. `-setnumber FLAG_TOTAL 0` for the scattered field formulation.

With the Python driver (requires numpy, scipy and matplotlib; first set the
paths to Gmsh and GetDP at the top of `green_function_scattering_2D_driver.py`
if they are not in your PATH):

    > python green_function_scattering_2D_driver.py formulations
    > python green_function_scattering_2D_driver.py power
    > python green_function_scattering_2D_driver.py radiation_pattern

The first study computes the error on the Fourier-Bessel coefficients of the
total field as a function of the mesh size, for both formulations and finite
element orders 1 to 3, the second the emitted power as a function of the
wavelength, the third the far-field radiation pattern of the source near the
cylinder (one realization of the parameters), from the Fourier-Bessel
coefficients of the finite element solution and of the series.
