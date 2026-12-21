# Photonics tutorial P17: scattering of a plane wave by a sphere

Scattering of a plane wave by a sphere in water, in 3D, with Cartesian or
spherical PMLs: scattered field formulation with edge elements, both
polarizations with a single factorization, extinction, absorption and
scattering efficiencies (energy balance to round-off), and far field with the
Gmsh plugin `NearToFarField`. The sphere, for which the Mie series gives the
solution easily, is the validation case; the interest of the finite element
model is that replacing it by any other scatterer (a cylinder, a cube, ...) or
by several scatterers is straightforward: only the geometry changes (see "Other
scatterers" in the comments of `plane_wave_scattering_3D.pro`).

Prerequisites: GetDP tutorials 1 to 5, photonics tutorials P01, P03, P05, P11,
P12, P13 and P14.

## Features

- Vector scattered field formulation with hierarchical edge elements
  (`BF_HcurlLegendre`) on a curved mesh, whose order is a parameter of its own
  (GetDP tutorial 11)
- Cartesian PMLs around a cube (26 boxes in a single region) or a spherical
  PML around a ball
- Plane wave of photonics tutorials P12 and P14, two polarizations solved with
  one factorization (`Generate` and `Solve`, then `GenerateRightHandSide` and
  `SolveAgain`)
- Extinction (optical theorem), absorption and scattering (PML absorption)
  efficiencies
- Far field: fields printed in the volume of a shell around the sphere of the
  projection (subdivided with `Depth`), cut by a sphere with the Gmsh plugin
  `CutSphere`, then plugin `NearToFarField`, run by a script merged at the end
  of the resolution
- Vector spherical wave functions and vector spherical harmonics of GetDP
  (`Mnm`, `Nnm`, `Xnm`, `Ynm`, `Znm`): multipole expansion of the scattered
  field, its coefficients obtained by projection on the harmonics (on a sphere
  of the mesh), and the scattering efficiency from them
- The Mie expansion at work: a silicon sphere in air (permittivity from
  refidx) and its two Kerker conditions (almost no backward scattering, then
  mostly backward scattering), shown by the Mie coefficients recovered from
  the computed multipole coefficients (contributions of the electric and
  magnetic dipoles and quadrupoles, forward and backward scattering, far
  field)
- References: Mie series (efficiencies, near field, multipole coefficients and
  far field) written in the driver, with the same vector spherical wave
  functions (see also photonics tutorial P19)
- Other scatterers (other shapes, or several scatterers): a few steps,
  described in the comments (the domain, the PMLs, the far field and the
  multipoles follow from the radius of the sphere that contains the
  scatterers)

See the comments in `plane_wave_scattering_3D.pro`,
`plane_wave_scattering_3D.geo`, `plane_wave_scattering_3D_common.pro` and
`plane_wave_scattering_3D_far_field.geo` for details.

## Starting point for other models

Single and coupled scatterers in 3D (see "Other scatterers" in the comments of
`plane_wave_scattering_3D.pro`):

- nanoantennas (dimers, bowties, Yagi–Uda arrays) under plane-wave
  illumination: the geometry, refined in the gaps;
- all-dielectric nanophotonics: the multipole content of any particle
  (cylinders, cubes, disks) and its directional scattering (Huygens particles,
  the Kerker conditions of the driver);
- extinction and scattering spectra of nanoparticles (sizing, colorimetry,
  plasmonic sensing): tabulated permittivities at each wavelength, as in the
  driver;
- optical forces and torques: the Maxwell stress tensor on a sphere around the
  scatterers, from the fields printed for the far field.

## Running the tutorial

On the command line:

    > gmsh plane_wave_scattering_3D.geo -3
    > getdp plane_wave_scattering_3D.pro -solve Wav_polarizations
    > gmsh plane_wave_scattering_3D_far_field.geo

Interactively with Gmsh: open `plane_wave_scattering_3D.pro` with "File->Open",
then press "Run" (the far field is displayed at the end).

Parameters can be overridden on the command line, with the same values for Gmsh
and GetDP, e.g. `-setnumber pml_type 0` for the Cartesian PMLs.

With the Python driver (requires numpy, matplotlib and scipy 1.15 or later, and
refidx for the silicon sphere; first set the paths to Gmsh and GetDP at the
top of `plane_wave_scattering_3D_driver.py` if they are not in your PATH):

    > python plane_wave_scattering_3D_driver.py mie
    > python plane_wave_scattering_3D_driver.py multipoles
    > python plane_wave_scattering_3D_driver.py convergence
    > python plane_wave_scattering_3D_driver.py kerker

Without argument, the driver runs the four studies (about 8 minutes). The
first study compares the sphere with the Mie series (efficiencies and field
along a line) for both types of PMLs; the second compares the coefficients of
the multipole expansion of its scattered field with those of the Mie series,
one by one; the third shows the convergence with the mesh size; the fourth
follows a silicon sphere in air (diameter 150 nm) across its electric and
magnetic dipole resonances, where the two Kerker conditions appear in the Mie
coefficients recovered from the multipole expansion.
