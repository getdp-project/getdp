# Photonics tutorial P13: 3D photonic crystals, simple cubic and diamond lattices of spheres

Band diagrams of 3D photonic crystals of dielectric spheres (epsilon = 11.56),
computed with the finite element method and compared with MPB:

- the simple cubic lattice (the default): a cube with one sphere, no complete
  band gap, validated on the empty lattice in closed form; its files explain
  the model in detail;
- the diamond lattice of the MPB tutorial "Diamond Lattice of Spheres"
  (https://mpb.readthedocs.io), which has a complete band gap, for any
  direction of propagation and any polarization; its files only explain what
  changes from the cubic lattice.

Prerequisites: GetDP tutorials 1 to 5, photonics tutorials P02, P06, P11 and
P12.

## Features

- Bravais lattice, unit cell, lattice coordinates; simple cubic lattice (a
  cube) and face-centered cubic lattice (primitive cell spanned by three
  lattice vectors, built from a cube with `Affine`, spheres and their periodic
  images cut by the cell, faces found by their lattice coordinates), periodic
  meshes
- Bloch conditions in three directions on edge elements, with the Bloch
  wavevector given in the basis of the reciprocal lattice (as in MPB);
  reciprocal lattice and first Brillouin zone (a cube, or a truncated
  octahedron for the fcc lattice) and their high-symmetry points
- Eigenvalue problem for the vector wave equation: null space of the gradients
  (eigenvalue 0), excluded with a region of interest of SLEPc, and choice of
  the spectral target
- Band diagrams along Gamma-X-M-Gamma-R-X (cubic) and X-U-L-Gamma-X-W-K
  (diamond, complete band gap)

See the comments in `modes_photonic_crystal_cubic_3D.pro`,
`modes_photonic_crystal_cubic_3D.geo` and
`modes_photonic_crystal_cubic_3D_common.pro`, then in the files
`modes_photonic_crystal_diamond_3D.*` of the diamond lattice, for details.

## Starting point for other models

3D photonic crystals and band-gap materials:

- other lattices (fcc opals, inverse opals of air spheres in a dielectric,
  woodpiles): the unit cell in the .geo and its lattice vectors, as the files
  of the diamond lattice do;
- photonic crystal slabs (a 2D-periodic slab with air above and below): a
  supercell tall along z, the bands below the light line;
- defect cavities in a 3D crystal: a supercell of several cells with a modified
  sphere (costly in 3D, see the mesh sizes of the driver).

## Running the tutorial

This model requires GetDP built with SLEPc (see photonics tutorial P02).

On the command line:

    > gmsh modes_photonic_crystal_cubic_3D.geo -3
    > getdp modes_photonic_crystal_cubic_3D.pro -solve Wav_Eig -pos Modes_and_Eigenvalues -slepc

and the same with `modes_photonic_crystal_diamond_3D` for the diamond lattice.

Interactively with Gmsh: open `modes_photonic_crystal_cubic_3D.pro` (or
`modes_photonic_crystal_diamond_3D.pro`) with "File->Open", then press "Run".

Parameters can be overridden on the command line, with the same values for Gmsh
and GetDP, e.g. `-setnumber kappa_1 0.5 -setnumber kappa_2 0.5 -setnumber
kappa_3 0.5` for the point R of the cubic lattice, or `-setnumber epsr_sph 1`
for its empty lattice.

With the Python driver (requires numpy and matplotlib, and optionally the Python
interface of MPB, from the conda-forge package `pymeep`, see the top of
`modes_photonic_crystal_3D_driver.py`; first set the paths to Gmsh and GetDP
there if they are not in your PATH):

    > python modes_photonic_crystal_3D_driver.py
    > python modes_photonic_crystal_3D_driver.py diamond

It computes the band diagram of the cubic lattice (the default) along
Gamma-X-M-Gamma-R-X, or of the diamond lattice along the path of the MPB
tutorial, with the finite element model, then with MPB, and plots both (only
the finite element bands if MPB is not installed).
