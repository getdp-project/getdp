# Photonics tutorial P04: quasi-normal modes of a 1D slab, PML and exact Robin condition

The quasi-normal modes (QNMs) of a dielectric slab are computed as the solutions
of an eigenvalue problem on a bounded domain, truncated in two ways: with the
exact 1D Robin condition, which yields a quadratic eigenvalue problem, and with
perfectly matched layers (PMLs), which keep the problem linear but add PML modes
to the spectrum. The complex eigenfrequencies are compared with their closed
form.

Prerequisites: GetDP tutorials 1 to 5, photonics tutorials P01, P02 and P03.

## Features

- Non-Hermitian eigenvalue problems: complex eigenfrequencies, quality factors
- Exact Robin condition depending on the eigenvalue: quadratic (polynomial)
  eigenvalue problem, with a term of order 1 in the eigenvalue
- Perfectly matched layers as a complex stretching of the coordinate (first
  appearance of PMLs), and the PML modes they create
- Rotation of the continuous spectrum, PML-stretch dependent
- Spectral target for linear and polynomial problems, all the eigenvalues
  kept (no filter)
- Complex-plane spectra and convergence of the eigenvalues with a Python driver

See the comments in `qnm_slab_ABC_PML_1D.pro`, `qnm_slab_ABC_PML_1D.geo` and
`qnm_slab_ABC_PML_1D_common.pro` for details.

## Starting point for other models

Layered resonators in 1D and their quasi-normal modes:

- Fabry–Perot etalons and thin-film resonances: their complex frequencies give
  the resonance frequencies and the quality factors
  `Q = Re(omega) / (2 |Im(omega)|)`;
- 1D microcavities (a layer between two Bragg mirrors, as in vertical-cavity
  lasers): more layers in the .geo.

## Running the tutorial

This model requires GetDP built with SLEPc (see photonics tutorial P02).

On the command line:

    > gmsh qnm_slab_ABC_PML_1D.geo -1
    > getdp qnm_slab_ABC_PML_1D.pro -solve Wav_Eig -pos Modes_and_Eigenvalues -slepc

Interactively with Gmsh: open `qnm_slab_ABC_PML_1D.pro` with "File->Open", then
press "Run".

Parameters can be overridden on the command line, with the same values for Gmsh
and GetDP, e.g. `-setnumber truncation 0` for the exact Robin condition.

With the Python driver (requires numpy and matplotlib; first set the paths to
Gmsh and GetDP at the top of `qnm_slab_ABC_PML_1D_driver.py` if they are not in
your PATH):

    > python qnm_slab_ABC_PML_1D_driver.py spectrum
    > python qnm_slab_ABC_PML_1D_driver.py convergence

The first study plots the eigenfrequencies in the complex plane, for the exact
Robin condition and for PMLs of increasing stretching; the second computes the
relative error on the first QNMs as a function of the mesh size, for orders 1 to
3 (expected slopes: 2, 4 and 6).
