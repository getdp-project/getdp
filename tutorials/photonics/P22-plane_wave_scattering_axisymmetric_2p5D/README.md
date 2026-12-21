# Photonics tutorial P22: axisymmetric scattering by a sphere

The sphere of photonics tutorial P17 (in water, illuminated by a plane wave),
computed on a meridian half-plane: the 3D problem splits into independent 2D
problems, one per azimuthal order m, solved with the conical formulation of
photonics tutorial P15 (the invariant direction replaced by the azimuth,
"k1z" by "m / rho"). The y-axis is the axis of revolution, and the plane wave
of P15 is expanded on the azimuthal modes. The efficiencies, sums over the
modes, depend neither on the incidence nor on the type of PML (spherical or
cylindrical), and agree with P17 and the Mie series, at a fraction of the cost.

Prerequisites: GetDP tutorials 1 to 5 and 10, photonics tutorials P03, P05,
P15, P17 and P19.

## Features

- Azimuthal decomposition: one 2D problem per order m, axisymmetric Jacobian
  `VolAxi`, meridian part of the field in edge elements (`Form1`) and azimuthal
  part in `Form1P` (the unknown is "rho E_psi"), formulation of P15 with
  "k1z = m / rho"
- Conditions on the axis depending on m (one function space for m = 0, one for
  m != 0)
- Plane wave of P15 expanded on the azimuthal modes (Jacobi-Anger expansion,
  Bessel functions `Jn`): modes m = -1 and 1 only at normal incidence, |m| up
  to "k_bg r_sph + 5" otherwise
- Spherical PML of P17, or cylindrical PMLs stretching rho and y (compared
  in the driver)
- Loop over the modes in the Resolution, two polarizations per factorization
  (`GenerateRightHandSide` and `SolveAgain`), efficiencies summed in runtime
  variables, energy balance to round-off
- Curved elements (`geom_order`, mesh of order 2 or 3, for any order of the
  elements, see P13); Gauss rule of the order of the elements
  (`GaussLegendre`), the integrands being singular on the axis
- 3D field rebuilt from the modes in the driver (GetDP solves one mode at a
  time), along a line and in three planes (maps, and a file for a 3D view in
  Gmsh)
- References: Mie series (efficiencies and 3D field) of the driver of P17; gold
  spectra with the permittivity from refidx

See the comments in `plane_wave_scattering_axisymmetric_2p5D.pro`,
`plane_wave_scattering_axisymmetric_2p5D.geo` and
`plane_wave_scattering_axisymmetric_2p5D_common.pro` for details.

## Starting point for other models

Bodies of revolution at a fraction of the cost of 3D:

- spheroids, cylinders (pillars of metasurfaces), cones and tips (tip-enhanced
  spectroscopy), core-shell particles, rings: the meridian cross-section in the
  .geo;
- spectra of such particles over many wavelengths (as the gold sphere of the
  driver);
- their resonances (whispering-gallery modes of microspheres and microtoroids,
  per azimuthal order m): an eigenvalue problem per m instead of the source, as
  photonics tutorial P08 does in 2D.

## Running the tutorial

On the command line:

    > gmsh plane_wave_scattering_axisymmetric_2p5D.geo -2
    > getdp plane_wave_scattering_axisymmetric_2p5D.pro -solve Wav_azimuthal_modes

Interactively with Gmsh: open `plane_wave_scattering_axisymmetric_2p5D.pro` with
"File->Open", then press "Run" (the total field of each mode and polarization
is displayed at the end, in the order of `modes.txt`).

Parameters can be overridden on the command line, with the same values for Gmsh
and GetDP, e.g. `-setnumber pml_type 0` for the cylindrical PMLs, or
`-setnumber theta_i_deg 40` for an oblique incidence.

With the Python driver (requires numpy, matplotlib and scipy 1.15 or later, and
refidx for the gold spectra; first set the paths to Gmsh and GetDP at the top of
`plane_wave_scattering_axisymmetric_2p5D_driver.py` if they are not in your
PATH):

    > python plane_wave_scattering_axisymmetric_2p5D_driver.py mie
    > python plane_wave_scattering_axisymmetric_2p5D_driver.py convergence
    > python plane_wave_scattering_axisymmetric_2p5D_driver.py pml
    > python plane_wave_scattering_axisymmetric_2p5D_driver.py gold
    > python plane_wave_scattering_axisymmetric_2p5D_driver.py maps

The first study compares the efficiencies and the 3D field along a line with
the Mie series, for both types of PMLs, at normal and oblique incidence, and
shows the contributions of the modes; the second shows the convergence with the
mesh size; the third compares the spherical and cylindrical PMLs, for PML
thicknesses from a quarter of a wavelength to two wavelengths; the fourth
computes the efficiency spectra of a gold sphere; the fifth draws the 3D field
rebuilt from the modes in the planes xy, yz and xz, compares it with the Mie
series, and writes it to `E_planes.pos` for a 3D view in Gmsh (`gmsh
E_planes.pos`).
