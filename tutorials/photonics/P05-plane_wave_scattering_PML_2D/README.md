# Photonics tutorial P05: 2D scattering by a cylinder, PMLs

The scattering problem of photonics tutorial P03 (a circular cylinder
illuminated by a plane wave, for both polarizations), in a domain truncated with
perfectly matched layers (PMLs), Cartesian or cylindrical. The scattered field
and the scattering, absorption and extinction efficiencies are compared with the
Mie series of the cylinder.

Prerequisites: GetDP tutorials 1 to 5, photonics tutorials P01, P03 and P04.

## Features

- Cartesian PMLs (stretching of x, y or both in the corners) and cylindrical PML
  (radial stretching): both are equivalent to anisotropic absorbing materials,
  with a tensor coefficient (diagonal for the Cartesian PMLs, with off-diagonal
  components and depending on the position for the cylindrical PML)
- Why the plane wave requires the scattered field formulation with PMLs
- Scattering efficiency computed in three ways: flux of the normal derivative
  through a circle surrounding the cylinder (the inner boundary of the
  cylindrical PML, or a curve inside the background with the Cartesian PMLs),
  obtained with `Trace` by an auxiliary problem solved after the main one;
  Fourier-Bessel coefficients of the scattered field, computed by integrals on
  the same circle and compared with the Mie coefficients; power absorbed in the
  PMLs, which satisfies the energy balance with the extinction (optical
  theorem, as in P03) to round-off
- Error of the PMLs as a function of their type, thickness and stretching, and
  convergence of the Fourier-Bessel coefficients of the scattered field and of
  the three scattering efficiencies, compared with the Mie series in a Python
  driver

See the comments in `plane_wave_scattering_PML_2D.pro`,
`plane_wave_scattering_PML_2D.geo` and `plane_wave_scattering_PML_2D_common.pro`
for details.

## Starting point for other models

Any 2D scattering problem in a homogeneous background: only the geometry
changes, the PMLs and the efficiencies follow:

- nanowires of any cross-section, or several of them (dimers, photonic
  molecules, small arrays): all in the region "Cylinder" of the .geo if they
  share the material, inside the circle of radius `r_dom` where the
  cross-sections are computed;
- plasmonic nanowires, as the silver one of the driver: a tabulated
  permittivity at each wavelength, and rounded edges (the fields are singular
  at sharp metal corners);
- high-index (Mie) resonators and their directional scattering: the
  Fourier–Bessel coefficients `a_n` computed here give the multipole content
  (photonics tutorial P17 does it in 3D);
- anisotropic materials (2D transformation optics, cloaks): tensors in the
  Function block, as the PMLs already are.

## Running the tutorial

On the command line:

    > gmsh plane_wave_scattering_PML_2D.geo -2
    > getdp plane_wave_scattering_PML_2D.pro -solve Wav -pos Map_and_Cross_sections

Interactively with Gmsh: open `plane_wave_scattering_PML_2D.pro` with
"File->Open", then press "Run".

Parameters can be overridden on the command line, with the same values for Gmsh
and GetDP, e.g. `-setnumber pml_type 1` for the cylindrical PML.

With the Python driver (requires numpy, scipy, matplotlib and refidx; first set
the paths to Gmsh and GetDP at the top of
`plane_wave_scattering_PML_2D_driver.py` if they are not in your PATH):

    > python plane_wave_scattering_PML_2D_driver.py pml
    > python plane_wave_scattering_PML_2D_driver.py convergence
    > python plane_wave_scattering_PML_2D_driver.py spectrum

The first study computes the error on the scattered field as a function of the
thickness of the PMLs, for both types of PMLs and several stretchings
(exponential decrease, down to the discretization error). The second computes
the errors on the Fourier-Bessel coefficients of the scattered field (compared
with the Mie coefficients) and on the three scattering efficiencies, as
functions of the number of elements per wavelength: the coefficients, the
efficiency computed from them and the power absorbed in the PMLs converge as
h^2p, the flux of the normal derivative much more slowly. The third computes the
efficiencies as functions of the wavelength for a silver nanowire of radius 25
nm (permittivity of Johnson and Christy), whose plasmon resonance near 340 nm is
the reference case of Kottmann et al., Phys. Rev. B 64, 235402 (2001).
