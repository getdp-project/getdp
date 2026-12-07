# Photonics tutorial P12: 3D plane wave on a plane interface, bi-periodic cell

A 3D plane wave of arbitrary direction and polarization (linear or circular)
illuminates a plane interface between two media. The problem is solved in a
bi-periodic unit cell, with Bloch conditions along x and y and PMLs along z: it
is photonics tutorial P01 in 3D. The fields and the Poynting balance
(reflectance, transmittance, absorbance) are compared with the Fresnel formulas.

Prerequisites: GetDP tutorials 1 to 5, photonics tutorials P01, P02, P05,
P06 and P11.

## Features

- Vector wave equation with materials and a source, and the hierarchical edge
  elements (`Form1`) of photonics tutorial P11, here with Bloch conditions
- 3D plane wave: direction (theta0, phi0), s/p basis, linear or circular
  polarization, Fresnel coefficients
- Bloch conditions in two directions on the edges and the facets of the mesh
- Total field formulation with a current sheet, PMLs along z
- Poynting balance (R + T + A = 1) and relative L2 errors on E and H in the
  substrate, as functions of the mesh size

See the comments in `plane_wave_biperiodic_3D.pro`,
`plane_wave_biperiodic_3D.geo` and `plane_wave_biperiodic_3D_common.pro` for
details.

## Starting point for other models

Bi-periodic structures in 3D, at any incidence and polarization (linear or
circular):

- unit cells with a scatterer (crossed gratings, metasurfaces): this is
  photonics tutorial P14, a cube on the substrate;
- multilayer stacks at oblique incidence (thin-film filters): more layers in
  the .geo, compared with the transfer matrix;
- anisotropic layers (liquid crystals, birefringent films): a tensor
  permittivity;
- geometrically chiral unit cells (circular dichroism of metasurfaces): the
  circular polarizations are already available.

## Running the tutorial

On the command line:

    > gmsh plane_wave_biperiodic_3D.geo -3
    > getdp plane_wave_biperiodic_3D.pro -solve Wav -pos Map_and_Energy

Interactively with Gmsh: open `plane_wave_biperiodic_3D.pro` with
"File->Open", then press "Run".

Parameters can be overridden on the command line, with the same values for Gmsh
and GetDP, e.g. `-setnumber FLAG_CIRCPOL 0 -setnumber psi0_deg 0` (linear p
polarization).

With the Python driver (requires numpy and matplotlib; first set the paths to
Gmsh and GetDP at the top of `plane_wave_biperiodic_3D_driver.py` if they are
not in your PATH):

    > python plane_wave_biperiodic_3D_driver.py angles
    > python plane_wave_biperiodic_3D_driver.py convergence

The first study computes the reflectance and transmittance as functions of the
angle of incidence for the s and p polarizations (Brewster angle), the second
the errors on E and H as functions of the mesh size for the orders 0 to 3 of the
edge elements.
