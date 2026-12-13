# Photonics tutorial P23: diffraction by a 1D grating with modal ports

The grating of photonics tutorial P10 (rectangular dielectric rods on a
substrate, for both polarizations), computed in one period with a Bloch
condition, but without PMLs: the domain is closed by two modal ports, on which
the exact Dirichlet-to-Neumann (DtN) maps of the superstrate and of the
substrate are imposed. These maps are the Rayleigh expansions of photonics
tutorial P10, truncated to the orders -n_dtn ... n_dtn, whose coefficients are
additional unknowns. The diffraction efficiencies and the energy balance are
computed as in P10, with the scattered field formulation (relative to the bare
substrate, as in photonics tutorial P09) or the total field formulation (as in
P10).

Prerequisites: GetDP tutorials 1 to 6, photonics tutorials P01, P02, P03, P05,
P06, P09 and P10.

## Features

- Modal ports: DtN map of a homogeneous half-space for a quasi-periodic field,
  Rayleigh coefficients as global unknowns (function spaces of `Type Scalar`
  with `BF_Region`), unknowns of the same formulation as the field; the
  efficiencies are computed from them directly (`eff_r.txt`, `eff_t.txt`), and
  checked against the Fourier coefficients of the field on the ports
  (`eff_r_check.txt`, `eff_t_check.txt`)
- Exact radiation condition at any distance from the grating, with no PML:
  grazing orders (Rayleigh anomalies) are handled exactly
- Scattered and total field formulations, with the same matrix; the incident
  wave of the total field formulation enters through the top port (the current
  sheet of photonics tutorial P10)
- Truncation of the ports: plateau of the results with the number of orders, at
  the level of the discretization error, before the Nyquist-Shannon limit of the
  mesh of the ports
- Energy balance R + T + A = 1 to round-off with the total field formulation
  (to the discretization error with the scattered field formulation)
- Layer limit (fill factor 1) compared with the analytical formulas, grating
  compared with photonics tutorial P10 (PMLs)

See the comments in `diffraction_grating_2D_modal_ports.pro`,
`diffraction_grating_2D_modal_ports.geo` and
`diffraction_grating_2D_modal_ports_common.pro` for details.

## Starting point for other models

Periodic structures where PMLs reach their limits, and other modal ports:

- gratings near Rayleigh anomalies (grazing orders), and angular or spectral
  scans across them: the radiation condition is exact at any distance;
- small domains for parametric studies and the optimization of gratings: ports
  close to the rods, and the efficiencies as unknowns of the system;
- crossed gratings (photonics tutorial P14), with the Rayleigh expansions of
  both polarizations in two directions on the ports;
- waveguide ports: the same coupling with the modes of a waveguide instead of
  the Rayleigh orders, for the reflection and transmission of junctions and
  couplers.

## Running the tutorial

On the command line:

    > gmsh diffraction_grating_2D_modal_ports.geo -2
    > getdp diffraction_grating_2D_modal_ports.pro -solve Wav -pos Map_and_Efficiencies

Interactively with Gmsh: open `diffraction_grating_2D_modal_ports.pro` with
"File->Open", then press "Run".

Parameters can be overridden on the command line, with the same values for Gmsh
and GetDP, e.g. `-setnumber FLAG_TOTAL 1` (total field), `-setnumber n_dtn 20`
(highest order of the ports) or `-setnumber fill 1` (layer).

With the Python driver (requires numpy and matplotlib; first set the paths to
Gmsh and GetDP at the top of `diffraction_grating_2D_modal_ports_driver.py` if
they are not in your PATH):

    > python diffraction_grating_2D_modal_ports_driver.py layer
    > python diffraction_grating_2D_modal_ports_driver.py convergence
    > python diffraction_grating_2D_modal_ports_driver.py angular

The first study compares the layer limit with the analytical formulas, for both
formulations and polarizations; the second shows the convergence with the
highest order of the ports and the mesh, with ports close to the rods (plateaus
at the level of the discretization error); the third compares the efficiencies
and the energy balance with those of photonics tutorial P10 (PMLs, run by the
driver) as functions of the angle of incidence, across the Rayleigh anomaly of a
transmitted order, where the PMLs of P10 fail (energy balance 2e-2) and the
modal ports do not.
