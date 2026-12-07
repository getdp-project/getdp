# Photonics tutorial P11: fundamental mode of a PEC cavity, convergence of edge elements

Resonant modes of a closed cavity with perfectly conducting walls, a rectangular
box, computed with hierarchical edge elements of orders 0 to 3 on a structured
mesh. This tutorial introduces the vector wave equation and the edge elements
used in all the 3D tutorials that follow. The fundamental mode is known in
closed form: the driver measures the convergence rates of the electric field, of
the magnetic field (from the curl of the electric field) and of the
eigenfrequency, as functions of the size of the elements.

Prerequisites: GetDP tutorials 1 to 5, photonics tutorial P02.

## Features

- Vector wave equation, and hierarchical edge elements (`Form1`,
  `BF_HcurlLegendre`, see GetDP tutorial 11) of orders 0 to 3, with their
  convergence rates
- PEC walls: homogeneous Dirichlet condition on the edge and facet functions
- Eigenvalue problem for the vector wave equation in a closed cavity: null space
  of the gradients and spectral target, analytical modes of the box
- Structured mesh (transfinite box cut into tetrahedra), whose element size h is
  exact
- Normalization of the eigenvector (arbitrary amplitude and phase) by
  projection on the analytical mode, relative L2 errors on E and H
- Convergence rates of the edge elements of orders 0 to 3: on E, on its curl
  and on the eigenfrequency

See the comments in `modes_PEC_cavity_3D.pro`, `modes_PEC_cavity_3D.geo` and
`modes_PEC_cavity_3D_common.pro` for details.

## Starting point for other models

Closed 3D cavities:

- microwave cavities and filters (rectangular, cylindrical, with irises): the
  geometry in the .geo, on an unstructured mesh;
- dielectric-loaded cavities: regions of permittivity `epsr`, a factor of the
  mass term (`curl curl E = k0^2 epsr E`);
- convergence studies of the edge elements on other geometries (the order is a
  parameter).

## Running the tutorial

This model requires GetDP built with SLEPc (see photonics tutorial P02).

On the command line:

    > gmsh modes_PEC_cavity_3D.geo -3
    > getdp modes_PEC_cavity_3D.pro -solve Wav_Eig -pos Mode_and_Errors -slepc

Interactively with Gmsh: open `modes_PEC_cavity_3D.pro` with "File->Open", then
press "Run".

Parameters can be overridden on the command line, with the same values for Gmsh
and GetDP, e.g. `-setnumber FE_order 3 -setnumber nb_div 12`.

With the Python driver (requires numpy and matplotlib; first set the paths to
Gmsh and GetDP at the top of `modes_PEC_cavity_3D_driver.py` if they are not in
your PATH):

    > python modes_PEC_cavity_3D_driver.py convergence

The study computes the errors on E, H and the eigenfrequency of the fundamental
mode for the orders 0 to 3 of the edge elements and four meshes, and fits their
convergence rates: h, h^2, h^3, h^4 on E and h, h, h^2, h^3 on H for the orders
0, 1, 2 and 3, and twice the rate on H for the eigenfrequency (its error
decreases as the square of that on H).
