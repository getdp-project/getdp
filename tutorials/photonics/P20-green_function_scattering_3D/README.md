# Photonics tutorial P20: electric dipole near spheres, dyadic Green function

Field radiated by an electric dipole near a single sphere, a dimer or an
L-shaped trimer of spheres in water, in 3D, with Cartesian or spherical PMLs
(those of photonics tutorial P17), with the total field formulation (the dipole
as a short current element) and the scattered field formulation (the dyadic
Green function of the background as the incident field): columns of the dyadic
Green function, emitted, radiated and absorbed powers (local density of optical
states, LDOS), far field with the Gmsh plugin `NearToFarField`. The free-space
field is compared with the dyadic Green function of GetDP, the single sphere
with the Mie series.

Prerequisites: GetDP tutorials 1 to 5, photonics tutorials P01, P05, P07, P11,
P17 and P19.

## Features

- Total field formulation with a current element (source on line elements) and
  scattered field formulation with `DyadGreenHom` and `CurlDyadGreenHom`
- Three dipole orientations solved with one factorization
- Emitted power (LDOS), radiated power (PML absorption or weighted volume
  flux) and absorbed power, with an exact energy balance in the total field
  formulation
- Mesh graded around the source
- Far field of the dipole and the spheres with the plugin `NearToFarField`
- References: dyadic Green function in free space; Mie series for a dipole near
  a sphere written in the driver, with the vector spherical wave functions of
  photonics tutorial P17; gold spectra with the permittivity from refidx

See the comments in `green_function_scattering_3D.pro`,
`green_function_scattering_3D.geo`, `green_function_scattering_3D_common.pro`
and `green_function_scattering_3D_far_field.geo` for details.

## Starting point for other models

Emitters near 3D nanostructures:

- Purcell factor and quantum emitters in the gaps of nanoantennas (the dimers
  and trimers of the model, bowties): the position and orientation of the
  dipole;
- fluorescence enhancement and quenching: the radiated and absorbed powers
  computed here (quantum efficiency), with tabulated permittivities;
- directional single-photon sources (Yagi–Uda antennas, emitters near Mie
  resonators): the far field already computed;
- energy transfer and resonant dipole–dipole interaction between two emitters
  (Förster): the Green tensor between the source and another point, from the
  field computed here.

## Running the tutorial

On the command line:

    > gmsh green_function_scattering_3D.geo -3
    > getdp green_function_scattering_3D.pro -solve Wav_dipoles
    > gmsh green_function_scattering_3D_far_field.geo

Interactively with Gmsh: open `green_function_scattering_3D.pro` with
"File->Open", then press "Run" (the far field is displayed at the end).

Parameters can be overridden on the command line, with the same values for Gmsh
and GetDP, e.g. `-setnumber FLAG_TOTAL 0` for the scattered field formulation,
`-setnumber FLAG_FREE_SPACE 1` for the dipole alone, or `-setnumber cluster 1`
for the dimer.

With the Python driver (requires numpy, matplotlib and scipy 1.15 or later, and
refidx for the gold spectra; first set the paths to Gmsh and GetDP at the top of
`green_function_scattering_3D_driver.py` if they are not in your PATH):

    > python green_function_scattering_3D_driver.py free_space
    > python green_function_scattering_3D_driver.py mie
    > python green_function_scattering_3D_driver.py gold

The first study compares the free-space field with the dyadic Green function;
the second compares the powers of the three dipoles near a single sphere with
the Mie series, for both formulations; the third computes the LDOS spectra of a
dipole near gold spheres (single sphere, dimer, trimer). A finite element
solution takes about a minute: without argument, the driver only runs the study
`mie`; the other studies are run by name.
