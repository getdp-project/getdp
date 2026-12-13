# Photonics tutorial P21: scattering of a plane wave by a cube on a substrate

A cube of 50 nm (relative permittivity 9 + i) standing on a substrate, gold by
default or a dielectric, illuminated from the air by the plane wave of
photonics tutorial P12, in 3D: scattered field formulation relative to the
field of the bare substrate (the closed-form response of P12), Cartesian PMLs
split at the interface, and an energy balance that holds up to the
integration errors. The isolated counterpart of the crossed grating of
photonics tutorial P14, as P09 is that of P10.

Prerequisites: GetDP tutorials 1 to 5, photonics tutorials P05, P09, P11, P12,
P14 and P17.

## Features

- Scattered field formulation relative to a layered background (the Fresnel
  field of P12, also for a metal), source supported by the cube
- Cartesian PMLs of P17 split at the interface, each continuing its medium;
  below the substrate, either PMLs (a dielectric) or a Dirichlet condition (a
  metal thick enough to absorb the field), the lateral PMLs being kept in both
  cases (they absorb the surface plasmons of a metal)
- Mesh graded with the depth in a metal
- Order of the mesh (`geom_order`, as in photonics tutorial P13): straight
  elements by default for the polyhedral cube, curved ones if its edges and
  corners are rounded (`Fillet`, as in photonics tutorial P14)
- Two polarizations with one factorization (as in P17)
- Energy balance with a lossy substrate: extinction, absorption in the cube,
  scattering absorbed in the substrate and by the PMLs
- No closed-form reference: energy balance (up to the integration errors),
  and agreement of the two truncations of the metallic substrate

See the comments in `plane_wave_scattering_substrate_3D.pro`,
`plane_wave_scattering_substrate_3D.geo` and
`plane_wave_scattering_substrate_3D_common.pro` for details.

## Starting point for other models

Particles on substrates in 3D, at any incidence:

- nanoparticle-on-mirror cavities (gap plasmons): a particle above the gold
  substrate, with a gap;
- particles and defects on wafers, for optical inspection and dark-field
  spectroscopy: oblique incidence, the scattering into the superstrate;
- nanoparticles on solar cells (light trapping): the power scattered into the
  substrate, computed separately here;
- plasmonic sensing on substrates: tabulated permittivities of the particle and
  the substrate.

## Running the tutorial

On the command line:

    > gmsh plane_wave_scattering_substrate_3D.geo -3
    > getdp plane_wave_scattering_substrate_3D.pro -solve Wav_polarizations

Interactively with Gmsh: open `plane_wave_scattering_substrate_3D.pro` with
"File->Open", then press "Run".

Parameters can be overridden on the command line, with the same values for Gmsh
and GetDP, e.g. `-setnumber epsr_subs_re 2.25 -setnumber epsr_subs_im 0
-setnumber FLAG_PML_BOTTOM 1` for a glass substrate.

With the Python driver (requires numpy and matplotlib; first set the paths to
Gmsh and GetDP at the top of `plane_wave_scattering_substrate_3D_driver.py` if
they are not in your PATH):

    > python plane_wave_scattering_substrate_3D_driver.py substrates
    > python plane_wave_scattering_substrate_3D_driver.py truncation

The first study computes the energy balance and the partition of the extinction
for the gold and glass substrates, at normal and oblique incidence; the second
compares the Dirichlet condition at increasing depths in the gold with PMLs
below it. Each run takes about 30 s and 12 GB of memory: without argument, the
driver only runs the study `substrates` (about 2 minutes); the study
`truncation` (about 3 minutes) is run by name.
