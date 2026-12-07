# Photonics tutorial P01: slab with an exact absorbing boundary condition

A plane wave at normal incidence is diffracted by a possibly lossy slab (e.g.
glass, semiconductor, metal...) embedded in a homogeneous background (e.g. air,
water...). The 1D domain is truncated with an absorbing (Robin) boundary
condition, which is exact in 1D. The reflection, transmission and absorption
coefficients and the field are compared with the analytical solution.

Prerequisites: GetDP tutorials 1 to 5
(https://getdp.info/dev/doc/texinfo/getdp.html). The photonics tutorials use
the automatic Jacobian and integration of GetDP tutorial 5, and hierarchical
basis functions given by their order, which GetDP tutorial 11 (high order
basis functions) introduces: they require GetDP 4.0 or later, built with the
HierarchicalBasis module of Gmsh.

## Features

- 1D Helmholtz equation for the electric field, time convention exp(-iωt)
- Scattered field and total field formulations
- Absorbing boundary conditions, which are exact in 1D (Robin)
- Hierarchical elements of order 1 to 8 (GetDP tutorial 11), automatic
  Jacobian and integration (GetDP tutorial 5)
- Energy balance (R, T, A) and comparison with the analytical solution
- Spectrum and convergence studies (in the mesh size and in the order) with a
  Python driver

See the comments in `plane_wave_scattering_slab_ABC_1D.pro`,
`plane_wave_scattering_slab_ABC_1D.geo` and
`plane_wave_scattering_slab_ABC_1D_common.pro` for details.

## Starting point for other models

Any stack of layers at normal incidence, by adding regions to the .geo and
their permittivities to the Function block:

- anti-reflection coatings, Bragg mirrors and thin-film filters (photonics
  tutorial P02 gives the band gaps of the periodic stacks);
- absorption in thin films (photovoltaic absorbers, metallic films): a
  tabulated permittivity at each wavelength, from refidx as in the drivers of
  photonics tutorials P14 and P17;
- graded-index layers (gradual anti-reflection coatings, holographic notch
  filters): a permittivity that depends on `X[]` in the Function block;
- oblique incidence: the layer limit of photonics tutorial P10 (2D), and
  photonics tutorial P12 (3D, any polarization).

## Running the tutorial

On the command line:

    > gmsh plane_wave_scattering_slab_ABC_1D.geo -1
    > getdp plane_wave_scattering_slab_ABC_1D.pro -solve Wav -pos Map_and_Energy

Interactively with Gmsh: open `plane_wave_scattering_slab_ABC_1D.pro` with
"File->Open", then press "Run".

Parameters can be overridden on the command line, with the same values for Gmsh
and GetDP, e.g. `-setnumber lambda0 600`.

With the Python driver (requires numpy and matplotlib; first set the paths to
Gmsh and GetDP at the top of `plane_wave_scattering_slab_ABC_1D_driver.py` if
they are not in your PATH):

    > python plane_wave_scattering_slab_ABC_1D_driver.py spectrum
    > python plane_wave_scattering_slab_ABC_1D_driver.py convergence
    > python plane_wave_scattering_slab_ABC_1D_driver.py orders

The first command computes R, T and A as functions of the wavelength; the second
computes the relative L2 error in the slab as a function of the element size,
for orders 1 to 3 (expected slopes: 2, 3 and 4); the third computes it as a
function of the order, from 1 to 8, on coarse meshes (exponential convergence).
Additional parameters can be passed on, e.g. `python
plane_wave_scattering_slab_ABC_1D_driver.py spectrum -setnumber epsr_slab_re 9`.
