# Photonics tutorial P19: T-matrix of an isolated scatterer

Transition matrix (T-matrix) of an ellipsoid, or of a cylinder of elliptic
cross-section, in a homogeneous background, computed with finite elements: one
scattering problem per incident vector spherical wave function (VSWF), all
sharing the same factorized matrix, and three formulas for the coefficients of
the scattered field (projection on a sphere, volume integral over the scatterer,
average of the projection over the radii, a volume integral over the
background). The validation case is the sphere (equal radii), whose T-matrix is
given by the Mie coefficients; the T-matrix of an ellipsoid is also compared
with the null-field method.

Adapted from the model `scattererTmatrix.pro` of the ONELAB models
(`ElectromagneticScattering`), after Demésy, Auger and Stout, J. Opt. Soc. Am. A
35, 1401 (2018), arXiv:1802.00596.

Prerequisites: GetDP tutorials 1 to 5 and 10, photonics tutorials P01, P03, P05,
P11, P13, P14 and P17 (spherical PML, vector spherical wave functions and
multipole expansion).

## Features

- The T-matrix: what it is, what it contains, what it is used for
- Regular vector spherical wave functions (stationary spherical waves) as
  incident fields
- Loop over the right-hand sides with a single factorization (`Generate` and
  `Solve`, then `GenerateRightHandSide` and `SolveAgain`), incident field
  selected by runtime variables
- Three formulas for the T-matrix: projection of the scattered field on a
  sphere, volume integral of the polarization currents over the scatterer, and
  average of the projection over the radii between the circumscribed sphere and
  the PML (a weighted volume integral over the background, for any shape)
- Orientation-averaged extinction and scattering efficiencies, from the
  T-matrix alone (in the driver)
- References: Mie coefficients (sphere), null-field method (ellipsoid, in the
  driver), reciprocity and energy conservation

See the comments in `tmatrix_scattering_3D.pro`, `tmatrix_scattering_3D.geo`
and `tmatrix_scattering_3D_common.pro` for details.

## Starting point for other models

T-matrices of single particles, for multiple scattering:

- particles of any shape (cylinders, cones, helices, clusters): the scatterer
  in the .geo, its T-matrix then used by multiple-scattering codes (e.g.
  treams) for arrays, metasurfaces or random media;
- orientation-averaged cross-sections of non-spherical particles (aerosols,
  colloids, ice crystals): from the T-matrix, as in the driver;
- chiral particles (helices, twisted particles): circular dichroism from the
  T-matrix, averaged over orientations.

## Running the tutorial

On the command line:

    > gmsh tmatrix_scattering_3D.geo -3
    > getdp tmatrix_scattering_3D.pro -solve Wav_T_matrix

Interactively with Gmsh: open `tmatrix_scattering_3D.pro` with "File->Open",
then press "Run".

The T-matrix is written in `T_matrix_surf.txt` (projection on the sphere),
`T_matrix_vol.txt` (volume integral over the scatterer) and `T_matrix_vol2.txt`
(average over the radii), one entry per line, column after column.

Parameters can be overridden on the command line, with the same values for Gmsh
and GetDP, e.g. `-setnumber n_max 3`, `-setnumber ell_rz 40` for an oblate
spheroid, or `-setnumber shape 1` for a cylinder along z (radii `ell_rx` and
`ell_ry`, length `2 ell_rz`).

With the Python driver (requires numpy, matplotlib and scipy 1.15 or later;
first set the paths to Gmsh and GetDP at the top of
`tmatrix_scattering_3D_driver.py` if they are not in your PATH):

    > python tmatrix_scattering_3D_driver.py sphere
    > python tmatrix_scattering_3D_driver.py ellipsoid
    > python tmatrix_scattering_3D_driver.py convergence

The first study compares the T-matrix of a sphere with the Mie coefficients; the
second compares that of a triaxial ellipsoid with the null-field method and
checks its reciprocity and energy conservation; the last one shows the
convergence of the three formulas with the mesh size.
