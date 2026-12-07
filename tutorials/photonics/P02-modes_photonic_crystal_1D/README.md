# Photonics tutorial P02: band structure of a 1D photonic crystal

The band structure of a 1D photonic crystal, made of the periodic repetition of
two dielectric layers, is computed by solving an eigenvalue problem on one
period (the unit cell), with Bloch (quasi-periodicity) conditions. The
eigenfrequencies are compared with the analytical dispersion relation. One can
refer to "Foundations of Photonic Crystal Fibres" by F. Zolla et al. and
"Photonic Crystals: Molding the Flow of Light" by J. D. Joannopoulos et al.

Prerequisites: GetDP tutorials 1 to 5, photonics tutorial P01.

## Features

- Bloch conditions with complex-valued link constraints (`LinkCplx`)
- Eigenvalue problems in GetDP (`Eig`, `GenerateSeparate`, `EigenSolve`), solved
  with SLEPc
- Band diagram and band gaps, compared with the analytical dispersion relation
- Convergence of the eigenvalues (expected order 2p for elements of order p)
- Band diagram and convergence studies with a Python driver

See the comments in `modes_photonic_crystal_1D.pro`,
`modes_photonic_crystal_1D.geo` and `modes_photonic_crystal_1D_common.pro` for
details.

## Starting point for other models

Any 1D periodic medium, by changing the layers of the unit cell:

- distributed Bragg reflectors and dielectric mirrors: the band gap moves with
  the thicknesses and the index contrast;
- periods of more than two layers: more regions in the .geo;
- defect modes of 1D microcavities (a layer between two mirrors): a supercell
  of several periods with one modified layer, whose eigenfrequency lies in the
  gap;
- graded-index periods (rugate and holographic notch filters): a permittivity
  that depends on `X[]` in the Function block;
- oblique propagation (omnidirectional mirrors): the in-plane wavenumber adds a
  term in `k_par^2` to the equation (divided by `epsr` for H parallel, the two
  polarizations of photonics tutorial P03).

## Running the tutorial

This model requires GetDP built with SLEPc (see the end of
`modes_photonic_crystal_1D.pro`).

On the command line:

    > gmsh modes_photonic_crystal_1D.geo -1
    > getdp modes_photonic_crystal_1D.pro -solve Wav_Eig -pos Modes_and_Eigenvalues -slepc

Interactively with Gmsh: open `modes_photonic_crystal_1D.pro` with "File->Open",
then press "Run".

Parameters can be overridden on the command line, with the same values for Gmsh
and GetDP, e.g. `-setnumber k_bloch_norm 0.5`.

With the Python driver (requires numpy, scipy and matplotlib; first set the
paths to Gmsh and GetDP at the top of `modes_photonic_crystal_1D_driver.py` if
they are not in your PATH):

    > python modes_photonic_crystal_1D_driver.py bands
    > python modes_photonic_crystal_1D_driver.py convergence

The first command computes the band diagram (normalized frequencies as functions
of the Bloch wavenumber); the second computes the relative error on the first
eigenvalues as a function of the element size, for orders 1 to 3 (expected
slopes: 2, 4 and 6).
