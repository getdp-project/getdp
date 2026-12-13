# Photonics tutorial P16: modes of an open waveguide

Modes of the chalcogenide waveguide for infrared sensing of G. Demésy and G.
Renversez, "Discontinuities in photonic waveguides: rigorous Maxwell-based 3D
modeling with the finite element method", J. Opt. Soc. Am. A 37, 1025 (2020),
https://doi.org/10.1364/JOSAA.390480 (arXiv:1907.11540): a strip of Se4 glass
(14 x 2.2 micrometers) on a spacer of Se2 glass (5.3 micrometers thick), on a
silicon substrate, in air, at a wavelength of 7.7 micrometers. The modes are
computed on the 2D cross-section truncated by PMLs: they leak into the
substrate, and their effective indices are complex. The symmetry of the
waveguide splits the modes into two classes, computed on half of the
cross-section. The six modes of smallest attenuation are compared with Figure 2
of the paper, and a closed rectangular waveguide with perfectly conducting
walls, whose modes are known in closed form, serves as a second reference.

Prerequisites: GetDP tutorials 1 to 5, photonics tutorials P04, P05, P08, P11,
P12 and P15.

## Features

- Modal formulation of the vector wave equation on a cross-section: transverse
  field in edge elements (`Form1`), longitudinal field in `Form1P`
- Two forms of the eigenvalue problem, which give the same modes: quadratic in
  beta (a polynomial eigenvalue problem, as in P04), or linear in beta^2
- Leaky modes (complex effective index, attenuation in dB/cm) and PML modes;
  the six modes of smallest attenuation compared with Figure 2 of the paper
- Symmetry classes: half cross-section with a Dirichlet (PEC wall) or Neumann
  (PMC wall) condition on the axis
- Closed rectangular PEC waveguide, compared with the closed-form solution

See the comments in `guided_modes_waveguide_2p5D.pro`,
`guided_modes_waveguide_2p5D.geo` and `guided_modes_waveguide_2p5D_common.pro`
for details.

## Starting point for other models

Waveguides of any cross-section and their leaky modes:

- integrated photonics (silicon-on-insulator strip, rib and slot waveguides,
  silicon nitride): effective indices, losses and mode profiles vs the width
  and the wavelength;
- waveguides for sensing: the fraction of the energy in the core and in the
  cladding (printed by the model);
- plasmonic and hybrid plasmonic waveguides: complex permittivities, fine
  meshes near the metal;
- anisotropic waveguides (lithium niobate): tensor permittivities (the
  materials are already tensors).

## Running the tutorial

This model requires GetDP built with SLEPc (see photonics tutorial P02).

On the command line:

    > gmsh guided_modes_waveguide_2p5D.geo -2
    > getdp guided_modes_waveguide_2p5D.pro -solve Wav_Eig_beta -pos Modes_and_Eigenvalues -slepc

Interactively with Gmsh: open `guided_modes_waveguide_2p5D.pro` with
"File->Open", then press "Run".

Parameters can be overridden on the command line, with the same values for Gmsh
and GetDP, e.g. `-setnumber bc_axis 1` for the Neumann condition on the axis,
`-setnumber guide_type 1` for the closed waveguide, or `-setnumber formulation
0` for the quadratic form of the eigenvalue problem (the linear form is the
default).

With the Python driver (requires numpy and matplotlib; first set the paths to
Gmsh and GetDP at the top of `guided_modes_waveguide_2p5D_driver.py` if they are
not in your PATH):

    > python guided_modes_waveguide_2p5D_driver.py pec
    > python guided_modes_waveguide_2p5D_driver.py symmetry
    > python guided_modes_waveguide_2p5D_driver.py modes
    > python guided_modes_waveguide_2p5D_driver.py formulations

The first study compares the modes of the closed waveguide with the closed-form
solution; the second checks that the spectrum of the full cross-section of the
open waveguide is the union of the spectra of its two halves (Dirichlet and
Neumann conditions on the axis); the third compares the six modes of smallest
attenuation of the open waveguide with Figure 2 of the paper, with the
symmetry class of each one, and separates the leaky modes from the PML modes
by changing the stretching of the PMLs; the fourth compares the spectra of the
two forms of the eigenvalue problem (as in Figure 5 of the paper).
