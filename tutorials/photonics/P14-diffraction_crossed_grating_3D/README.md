# Photonics tutorial P14: crossed grating, cubes on a substrate

A 3D plane wave of arbitrary direction and polarization is diffracted by a
crossed grating: a bi-periodic array of cubes on a substrate, on a rectangular
or skewed lattice. This is photonics tutorial P12 with a cube in the unit cell,
and the 3D counterpart of the 1D grating of photonics tutorial P10. The
diffraction efficiencies of all the orders are computed with two formulas, and
compared with the Fourier modal method of the Python package nannos.

Prerequisites: GetDP tutorials 1 to 5, photonics tutorials P01, P05, P10, P11
and P12.

## Features

- Skewed lattice: lattice vectors, Bloch conditions along both, reciprocal
  lattice and diffraction orders (n, m); parallelepiped cell built by shearing
  boxes, with faces found by their centers of mass
- Rayleigh coefficients as 2D Fourier coefficients of the field on surfaces
- Two formulas for the diffraction efficiencies: from the tangential components
  of the field only, or with its normal component, obtained with `Trace` by an
  auxiliary problem solved after the main one
- Energy balance (R + T + A = 1) with both formulas
- Cube with rounded edges and corners (`Fillet`), needed for metals, and
  curved elements of order 2 or 3 which follow them (`geom_order`, as in
  photonics tutorial P13)
- Material dispersion: silver nanocubes, with the tabulated permittivity of
  Johnson and Christy from the Python package refidx

See the comments in `diffraction_crossed_grating_3D.pro`,
`diffraction_crossed_grating_3D.geo` and
`diffraction_crossed_grating_3D_common.pro` for details.

## Starting point for other models

Crossed gratings and metasurfaces:

- dielectric metasurfaces (metalenses, beam deflectors): pillars instead of the
  cube, and the phase of the transmitted order (0, 0), from its complex
  Rayleigh coefficient (computed for the efficiencies);
- arrays of plasmonic nanoparticles and their surface lattice resonances:
  metallic particles with rounded edges (a parameter), tabulated permittivities
  (as the silver cubes of the driver), hexagonal arrays with the skew angle (30
  degrees, equal periods);
- photonic crystal slabs under illumination (guided-mode and Fano resonances,
  bound states in the continuum): a slab with a hole in the unit cell;
- anti-reflection and light-trapping textures for solar cells (pyramids,
  moth-eye cones on silicon).

## Running the tutorial

On the command line:

    > gmsh diffraction_crossed_grating_3D.geo -3
    > getdp diffraction_crossed_grating_3D.pro -solve Wav -pos Map_and_Efficiencies

Interactively with Gmsh: open `diffraction_crossed_grating_3D.pro` with
"File->Open", then press "Run".

Parameters can be overridden on the command line, with the same values for Gmsh
and GetDP, e.g. `-setnumber skew_deg 25` for a skewed lattice.

With the Python driver (requires numpy and matplotlib, and nannos and refidx for
the two studies; first set the paths to Gmsh and GetDP at the top of
`diffraction_crossed_grating_3D_driver.py` if they are not in your PATH):

    > python diffraction_crossed_grating_3D_driver.py benchFMM
    > python diffraction_crossed_grating_3D_driver.py silver

The first study compares the efficiencies of all the orders with nannos, for the
s and p polarizations; the second computes the reflectance, transmittance and
absorbance of an array of silver nanocubes as functions of the wavelength.
