# Photonics tutorial P15: 1D grating under conical incidence

The grating of photonics tutorial P10 (rectangular rods on a substrate),
illuminated by a 3D plane wave from any direction: when the plane of incidence
is oblique to the rods (conical incidence), the two polarizations are coupled.
As in P10, the cross-section lies in the plane xy (y normal to the layers, rods
along z), and the angles (theta_i, phi_i, psi_i) are measured from the y-axis
and the z-axis; the .pro file gives their mapping with the 3D angles (theta0,
phi0, psi0) of photonics tutorials P12 and P14 ("theta_i = theta0", "phi_i =
phi0 + 90 degrees", "psi_i = psi0"). The diffraction efficiencies are compared
with the analytical formulas (fill factor 1) and with the Fourier modal method
of the Python package nannos.

Prerequisites: GetDP tutorials 1 to 5, photonics tutorials P05, P09, P10, P11,
P12 and P14.

## Features

- Conical formulation: the field is "(Et + El) exp(i k1z z)", with the
  transverse part in edge elements (`Form1`) and the longitudinal part in
  `Form1P`, on a 2D mesh
- Mapping between the 2.5D angles of the cross-section and the 3D angles of
  P12 and P14
- Scattered field formulation, relative to the Fresnel field of the substrate
- Rayleigh coefficients and diffraction efficiencies of the orders on the cone,
  energy balance (R + T + A = 1)

See the comments in `diffraction_conical_grating_2p5D.pro`,
`diffraction_conical_grating_2p5D.geo` and
`diffraction_conical_grating_2p5D_common.pro` for details.

## Starting point for other models

Any structure invariant along one direction, under a 3D plane wave, at the cost
of a 2D model:

- gratings in conical mounts, and the conversion between the s and p
  polarizations (their coupling is computed here);
- wire-grid polarizers and resonant gratings (guided-mode resonance filters) at
  any incidence: their angular tolerance;
- all the structures of photonics tutorial P10, when the plane of incidence is
  not normal to the rods.

## Running the tutorial

On the command line:

    > gmsh diffraction_conical_grating_2p5D.geo -2
    > getdp diffraction_conical_grating_2p5D.pro -solve Wav -pos Map_and_Efficiencies

Interactively with Gmsh: open `diffraction_conical_grating_2p5D.pro` with
"File->Open", then press "Run".

Parameters can be overridden on the command line, with the same values for Gmsh
and GetDP, e.g. `-setnumber phi_i_deg 90` for the classical incidence of P10.

With the Python driver (requires numpy and matplotlib, and nannos for the second
study; first set the paths to Gmsh and GetDP at the top of
`diffraction_conical_grating_2p5D_driver.py` if they are not in your PATH):

    > python diffraction_conical_grating_2p5D_driver.py layer
    > python diffraction_conical_grating_2p5D_driver.py benchFMM

The first study checks the layer (fill factor 1) against the analytical
formulas for all azimuthal angles; the second compares the efficiencies of all
the orders with nannos as functions of the azimuthal angle, for the s and p
polarizations.
