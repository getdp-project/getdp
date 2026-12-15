# Photonics tutorial P24: plane wave created by a current sheet

A plane wave in a bounded domain without periodicity, in the total field
formulation, in 3D (and its 2D counterpart). A plane wave cannot enter through
a PML: it is created inside the domain by an electric current sheet on a
sphere (a circle in 2D), the inner boundary of a spherical (cylindrical) PML,
as the plane current sheet of photonics tutorial P12 creates it in a periodic
cell. The current is a sum of vector spherical harmonics, given by the
expansion of the plane wave on the vector spherical wave functions of
photonics tutorial P17: inside the sphere, the field is the plane wave; outside,
an outgoing wave, absorbed by the PML. The empty ball is the validation case
(the answer is the plane wave itself); a sphere or a cylinder can be placed
inside, and is compared with the Mie series. The total field formulation is
useful, for instance, when the response of the scatterer is nonlinear.

Prerequisites: GetDP tutorials 1 to 5, photonics tutorials P01, P03, P05, P11,
P12, P13 and P17.

## Features

- Total field formulation in a bounded domain, the incident wave being created
  by a surface current (source term on the sheet, as in P12)
- Current sheet on a sphere: vector spherical harmonics of GetDP (`Xnm`,
  `Znm`) and spherical Hankel functions (`JnSph`, `YnSph`), with coefficients
  computed once as complex runtime variables (`Evaluate` after `InitSolution`)
- Why the current "-2 n /\ H_inc" of P12 fails on a closed surface, and what
  the exact current is: the Dirichlet-to-Neumann map of the outside of the
  sphere; its generalizations (current induced on a perfectly conducting body,
  Huygens surface, total-field/scattered-field formulations) are discussed in
  the comments
- Truncation of the expansion at n_max (the rule of Bohren and Huffman for the
  Mie series, after Wiscombe, with a warning)
- 2D counterpart (H parallel to z, unknowns Ex and Ey with edge elements on
  triangles): cylindrical harmonics, Hankel functions (`Jn`, `Yn`), cylindrical
  PML of P05 written as the tensors of the 3D model
- Spherical PML of P17, starting at the sheet
- Hierarchical edge elements of orders 0 to 3 on curved meshes, relative L2
  errors on E and H against the plane wave, mesh size measured with
  `GetNumElements`
- Optional scatterer (the sphere of P17, the cylinder of P05): extinction
  (optical theorem in the volume of the scatterer), absorption and scattering
  efficiencies from the total field
- References: the plane wave (empty ball), the Mie series of the sphere and of
  the cylinder (efficiencies and field along a line), written in the driver

See the comments in `plane_wave_current_sheet_2D_3D.pro`,
`plane_wave_current_sheet_2D_3D.geo` and
`plane_wave_current_sheet_2D_3D_common.pro` for details.

## Starting point for other models

Problems where the incident field must be part of the unknown:

- nonlinear scatterers (Kerr effect, harmonic generation): the scattered field
  formulation relies on the linearity of the problem;
- other incident fields known by their multipole expansion (focused or
  Gaussian beams, vector beams, sums of plane waves): only the coefficients of
  the current change;
- scatterers of any shape, or several of them, inside the sheet: only the
  geometry changes, as in photonics tutorial P17;
- sheets of other shapes (a box around an elongated scatterer): the current
  induced on a perfectly conducting body of the shape of the sheet, from an
  exterior problem solved first (see the comments).

## Running the tutorial

On the command line, in 2D (the default):

    > gmsh plane_wave_current_sheet_2D_3D.geo -2
    > getdp plane_wave_current_sheet_2D_3D.pro -solve Wav -pos Map_and_Errors

and in 3D:

    > gmsh plane_wave_current_sheet_2D_3D.geo -3 -setnumber dim 3
    > getdp plane_wave_current_sheet_2D_3D.pro -solve Wav -pos Map_and_Errors -setnumber dim 3

Interactively with Gmsh: open `plane_wave_current_sheet_2D_3D.pro` with
"File->Open", then press "Run". The relative errors on E and H are shown in
the menu "9Errors"; with a scatterer, the efficiencies in "7Efficiencies".

Parameters can be overridden on the command line, with the same values for Gmsh
and GetDP, e.g. `-setnumber scatterer 1` (a cylinder in 2D, a sphere in 3D),
or `-setnumber FE_order 3` (edge elements of order 3).

With the Python driver (requires numpy and matplotlib, and scipy 1.15 or later
for the study "scatterer"; first set the paths to Gmsh and GetDP at the top of
`plane_wave_current_sheet_2D_3D_driver.py` if they are not in your PATH):

    > python plane_wave_current_sheet_2D_3D_driver.py convergence
    > python plane_wave_current_sheet_2D_3D_driver.py scatterer

Without argument, the driver runs the two studies (about 4 minutes). The first
shows the convergence of the errors on E and H with the mesh size, in 3D and in
2D, for the edge elements of orders 0, 1 and 2: the current sheet does not
change the rates of photonics tutorial P12. The second places the sphere of
P17 and the cylinder of P05, with the parameters of these tutorials, inside the
sheet, and compares the efficiencies and the field along a line with the Mie
series: within 4e-4 in 2D, and within 3.4e-3 in 3D, as the scattered field
formulation of P17 on the same mesh sizes, with the default edge elements of
order 2 (the total field formulation discretizes the incident wave itself,
which the lower orders resolve much less accurately).
