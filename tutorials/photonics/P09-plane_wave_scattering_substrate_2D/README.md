# Photonics tutorial P09: scattering by a rod on a substrate, PMLs

A plane wave illuminates a rectangular rod lying on a substrate, for both
polarizations (s: E parallel to the rod; p: H parallel), at oblique incidence.
The scattered field is computed relative to the field of the bare substrate
(the response of the plane interface, known in closed form), in a domain
truncated with Cartesian PMLs that continue each medium. The scattering,
absorption and extinction efficiencies are computed, and the energy balance is
checked.

Prerequisites: GetDP tutorials 1 to 5, photonics tutorials P01, P03 and P05.

## Features

- Plane wave at oblique incidence, with the angle convention of the following
  tutorials (the angle gives the direction the wave comes from)
- Reference field of a layered background (Fresnel), computed first
- Scattered field formulation relative to the layered background, with a source
  supported by the rod only
- Cartesian PMLs in a layered medium
- Extinction from the reference and total fields in the rod (optical theorem),
  scattering from the power absorbed by the PMLs (split into the power
  scattered into the superstrate and into the substrate), energy balance
- Effect of the substrate and convergence study in a Python driver

See the comments in `plane_wave_scattering_substrate_2D.pro`,
`plane_wave_scattering_substrate_2D.geo` and
`plane_wave_scattering_substrate_2D_common.pro` for details.

## Starting point for other models

Particles on or in a substrate, in 2D, at any incidence:

- nanowires on substrates (plasmonic or high-index), and their scattering into
  the substrate and the superstrate (computed separately here);
- surface defects for optical inspection and scatterometry: particles, bumps or
  grooves (a rod below the interface), the scattered field being always
  relative to the bare substrate;
- light trapping by nanowires on solar cells: the absorption in the rod, with
  tabulated permittivities;
- layered substrates (a film on a substrate): the reference field becomes that
  of the stack (transfer matrix, from photonics tutorial P01).

## Running the tutorial

On the command line:

    > gmsh plane_wave_scattering_substrate_2D.geo -2
    > getdp plane_wave_scattering_substrate_2D.pro -solve Wav -pos Map_and_Cross_sections

Interactively with Gmsh: open `plane_wave_scattering_substrate_2D.pro` with
"File->Open", then press "Run".

Parameters can be overridden on the command line, with the same values for Gmsh
and GetDP, e.g. `-setnumber polarization 1` (p polarization).

With the Python driver (requires numpy and matplotlib; first set the paths to
Gmsh and GetDP at the top of `plane_wave_scattering_substrate_2D_driver.py` if
they are not in your PATH):

    > python plane_wave_scattering_substrate_2D_driver.py spectrum
    > python plane_wave_scattering_substrate_2D_driver.py convergence

The first study computes the efficiencies as functions of the wavelength, with
and without the substrate, the second the convergence of the efficiencies with
the mesh size.
