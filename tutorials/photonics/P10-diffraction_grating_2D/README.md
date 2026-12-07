# Photonics tutorial P10: diffraction by a 1D grating

A plane wave illuminates a grating of rectangular dielectric rods on a
substrate, for both polarizations (E or H parallel to the rods). The problem is
solved in one period, with a Bloch condition and PMLs, using the total field
formulation. The diffraction efficiencies of the reflected and transmitted
orders and the energy balance are computed. With a fill factor of 1, the rods
form a layer, and the results are compared with the analytical formulas
(photonics tutorial P01 at oblique incidence).

Prerequisites: GetDP tutorials 1 to 5, photonics tutorials P01, P02, P03, P05,
P06 and P09.

## Features

- Plane wave at oblique incidence, Bloch condition imposed by the incident wave
- Total field formulation with a surface source (a current sheet)
- Rayleigh expansion: diffraction orders, Rayleigh coefficients as Fourier
  coefficients on a line, diffraction efficiencies, Rayleigh anomalies
- Energy balance R + T + A = 1
- Layer limit (fill factor 1) compared with the analytical formulas, and grating
  compared with an independent method (Fourier modal method, nannos)

See the comments in `diffraction_grating_2D.pro`, `diffraction_grating_2D.geo`
and `diffraction_grating_2D_common.pro` for details.

## Starting point for other models

1D-periodic structures, at the cost of a 2D model:

- diffraction gratings of any profile (lamellar, blazed, sinusoidal): the
  profile in the .geo;
- resonant gratings: guided-mode resonance filters (a grating on a thin
  waveguide layer) and high-contrast grating mirrors;
- metallic gratings: wire-grid polarizers, plasmonic gratings and slits
  (rounded corners, tabulated permittivities);
- anti-reflection and light-trapping textures.

## Running the tutorial

On the command line:

    > gmsh diffraction_grating_2D.geo -2
    > getdp diffraction_grating_2D.pro -solve Wav -pos Map_and_Efficiencies

Interactively with Gmsh: open `diffraction_grating_2D.pro` with "File->Open",
then press "Run".

Parameters can be overridden on the command line, with the same values for Gmsh
and GetDP, e.g. `-setnumber fill 1` (layer).

With the Python driver (requires numpy and matplotlib; first set the paths to
Gmsh and GetDP at the top of `diffraction_grating_2D_driver.py` if they are not
in your PATH):

    > python diffraction_grating_2D_driver.py layer
    > python diffraction_grating_2D_driver.py grating_spectrum
    > python diffraction_grating_2D_driver.py angular
    > python diffraction_grating_2D_driver.py benchFMM

The first study compares the layer limit with the analytical formulas as a
function of the wavelength, the second computes the diffraction efficiencies of
the grating as functions of the wavelength, the third as functions of the angle
of incidence across a Rayleigh anomaly (a grazing transmitted order, poorly
absorbed by the PMLs), the last one compares them with the Fourier modal method
of the Python package nannos (if installed: `pip install nannos`).
