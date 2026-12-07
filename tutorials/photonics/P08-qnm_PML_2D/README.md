# Photonics tutorial P08: quasi-normal modes of a 2D cylinder, PMLs, symmetries

The quasi-normal modes (QNMs) of a dielectric circular cylinder (the cylinder of
photonics tutorials P03 and P05), for both polarizations, are computed as the
solutions of an eigenvalue problem on a bounded domain truncated with Cartesian
or cylindrical perfectly matched layers (PMLs). The symmetries of the problem
are used to compute them on a half or a quarter of the domain, and the complex
eigenfrequencies are compared with their closed form, the roots of the
denominator of the Mie coefficients.

Prerequisites: GetDP tutorials 1 to 5, photonics tutorials P02, P03, P04 and
P05.

## Features

- QNMs and PML modes in 2D, quality factors spanning many decades
- Only PMLs: in 2D, there is no exact outgoing condition on a bounded domain
  (photonics tutorial P04 compares the PMLs with one in 1D)
- Symmetry reduction: half (2 eigenvalue problems) or quarter (4 eigenvalue
  problems) of the domain, with Dirichlet (odd modes) or Neumann (even modes)
  conditions on the symmetry axes, and the symmetry class of each QNM
- Closed form of the QNMs of the cylinder (whispering gallery modes), in a
  Python driver
- Convergence of the eigenfrequencies with the mesh size, for orders 1 to 3 with
  curved elements
- Curved (isoparametric, the default) or straight elements, as in photonics
  tutorial P03 (`FLAG_CURVED`): on the straight elements, the eigenfrequencies
  stall at the error of the polygonal circle
- Spectrum plotted in a graph of the ONELAB GUI (optional): double-clicking on
  an eigenvalue shows its eigenmode

See the comments in `qnm_PML_2D.pro`, `qnm_PML_2D.geo` and
`qnm_PML_2D_common.pro` for details.

## Starting point for other models

Resonators in 2D and their quasi-normal modes:

- whispering-gallery modes of microdisks and microrings (2D approximation):
  larger radii, high azimuthal orders, high quality factors;
- coupled resonators (dimers, photonic molecules): mode splitting, the symmetry
  classes used here separating the modes;
- resonators of other shapes (e.g. rectangular rods): just change the shape in
  the .geo (the "Half" and "Quarter" symmetries only hold for shapes symmetric
  with respect to the x- and y-axes; otherwise, use the "Full domain").

## Running the tutorial

This model requires GetDP built with SLEPc (see photonics tutorial P02).

On the command line:

    > gmsh qnm_PML_2D.geo -2
    > getdp qnm_PML_2D.pro -solve Wav_Eig -pos Modes_and_Eigenvalues -slepc

Interactively with Gmsh: open `qnm_PML_2D.pro` with "File->Open", then press
"Run".

Parameters can be overridden on the command line, with the same values for Gmsh
and GetDP, e.g. `-setnumber symmetry 2 -setnumber bc_axis_x 1` (quarter of the
domain, Neumann condition on the x-axis).

With the Python driver (requires numpy, scipy and matplotlib; first set the
paths to Gmsh and GetDP at the top of `qnm_PML_2D_driver.py` if they are not in
your PATH):

    > python qnm_PML_2D_driver.py symmetries
    > python qnm_PML_2D_driver.py pml
    > python qnm_PML_2D_driver.py convergence

The first study compares the eigenfrequencies of the full domain and of its 4
quarters with the exact QNMs; the second those computed with the Cartesian and
the cylindrical PMLs, which separates the QNMs from the PML modes; the third the
relative error on the QNMs as a function of the mesh size, for orders 1 to 3
(expected slopes: 2, 4 and 6).
