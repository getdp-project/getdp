# Photonics tutorial P06: 2D photonic crystal

Band diagram of a square lattice of dielectric rods (the crystal of Joannopoulos
et al., *Photonic Crystals*, ch. 5), for both polarizations (E or H parallel to
the rods). The eigenmodes of the unit cell are computed with Bloch conditions in
two directions, for Bloch wavevectors along the boundary of the irreducible
Brillouin zone.

Prerequisites: GetDP tutorials 1 to 5, photonics tutorials P01, P02 and P03.

## Features

- Bloch conditions in two directions (two `LinkCplx` constraints, corners of
  the cell, periodic meshes)
- Isoparametric (curved) elements in a Bloch space
- Band diagram along Gamma-X-M-Gamma, band gaps
- Exact reference for the empty lattice (convergence study), and plane wave
  expansion for the rods, in a Python driver

See the comments in `modes_photonic_crystal_2D.pro`,
`modes_photonic_crystal_2D.geo` and `modes_photonic_crystal_2D_common.pro` for
details.

## Starting point for other models

Other 2D photonic crystals:

- other lattices (triangular, honeycomb): the lattice vectors in the Bloch
  conditions (as the skewed lattice of photonics tutorial P14) and the path in
  the Brillouin zone in the driver;
- lattices of holes (the triangular lattice of air holes of photonic crystal
  slabs and fibers): swap the permittivities;
- cavities and waveguides in photonic crystals: a supercell of several periods
  with a missing or modified rod; the defect modes appear in the band gap
  (cavity), or as a band along the line defect (waveguide dispersion);
- band-gap maps: sweeps of the rod radius and permittivity in the driver.

## Running the tutorial

This model requires GetDP built with SLEPc (see photonics tutorial P02).

On the command line:

    > gmsh modes_photonic_crystal_2D.geo -2
    > getdp modes_photonic_crystal_2D.pro -solve Wav_Eig -pos Modes_and_Eigenvalues -slepc

Interactively with Gmsh: open `modes_photonic_crystal_2D.pro` with "File->Open",
then press "Run".

Parameters can be overridden on the command line, with the same values for Gmsh
and GetDP, e.g. `-setnumber polarization 1 -setnumber k_bloch_x_norm 1` (H
parallel, at the point X).

With the Python driver (requires numpy, scipy and matplotlib; first set the
paths to Gmsh and GetDP at the top of `modes_photonic_crystal_2D_driver.py` if
they are not in your PATH):

    > python modes_photonic_crystal_2D_driver.py bands
    > python modes_photonic_crystal_2D_driver.py convergence

The first study computes the band diagram of both polarizations, compared with
the plane wave expansion method, the second the error on the eigenvalues of the
empty lattice as a function of the mesh size, for orders 1 to 3.
