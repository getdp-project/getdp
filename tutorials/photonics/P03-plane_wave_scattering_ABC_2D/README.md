# Photonics tutorial P03: 2D scattering by a cylinder, Robin boundary condition

A circular cylinder is illuminated by a plane wave, for both polarizations (E or
H parallel to the cylinder axis). The domain is truncated by a circle with a
Robin (absorbing) boundary condition, which is no longer exact in 2D. The
scattered field and the scattering, absorption and extinction efficiencies are
compared with the Mie series of the cylinder.

Prerequisites: GetDP tutorials 1 to 5, photonics tutorial P01.

## Features

- Decoupling of the two polarizations in 2D: a single scalar formulation for
  E parallel and H parallel polarization cases
- Scattered field formulation in 2D
- Robin boundary condition in 2D, with and without the curvature term; its error
  as a function of the domain radius
- Hierarchical basis functions of orders 1 to 8 (`BF_H1Legendre`), on
  straight elements vs curved (isoparametric) elements; automatic Jacobian
  and integration (GetDP tutorial 5)
- Scattering, absorption and extinction efficiencies, the extinction from a
  volume form of the optical theorem: the energy balance holds to round-off
  (consistency check), and the three efficiencies are compared with the Mie
  series in a Python driver

See the comments in `plane_wave_scattering_ABC_2D.pro`,
`plane_wave_scattering_ABC_2D.geo` and `plane_wave_scattering_ABC_2D_common.pro`
for details.

## Starting point for other models

For new scattering models, start from photonics tutorial P05, the same cylinder
with PMLs: the Robin condition of this tutorial needs a large domain. This one
remains the starting point for:

- other absorbing boundary conditions on the circle (higher-order
  Bayliss–Turkel conditions), compared with the Mie series as here;
- quick estimates in a large domain, e.g. the scattering of fibers or
  nanowires, magnetic materials included (the permeability is a parameter).

## Running the tutorial

On the command line:

    > gmsh plane_wave_scattering_ABC_2D.geo -2
    > getdp plane_wave_scattering_ABC_2D.pro -solve Wav -pos Map_and_Cross_sections

Interactively with Gmsh: open `plane_wave_scattering_ABC_2D.pro` with
"File->Open", then press "Run".

Parameters can be overridden on the command line, with the same values for Gmsh
and GetDP, e.g. `-setnumber polarization 1`.

With the Python driver (requires numpy, scipy and matplotlib; first set the
paths to Gmsh and GetDP at the top of `plane_wave_scattering_ABC_2D_driver.py`
if they are not in your PATH):

    > python plane_wave_scattering_ABC_2D_driver.py robin
    > python plane_wave_scattering_ABC_2D_driver.py spectrum
    > python plane_wave_scattering_ABC_2D_driver.py convergence
    > python plane_wave_scattering_ABC_2D_driver.py orders

The first study computes the error of the Robin condition as a function of the
domain radius (expected slopes: -1 without and -2 with the curvature term), the
second the efficiencies as functions of the wavelength, and the third the error
as a function of the mesh size for straight and curved elements (expected
slopes: 2 for all straight elements, p + 1 for curved elements of order p). The
fourth computes the error as a function of the order, from 1 to 8, on coarse
meshes: it decreases exponentially with curved elements, and stops at the error
of the polygons with straight ones.
