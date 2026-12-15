# Photonics tutorial P18: modes of a twisted microstructured fiber

Modes of a microstructured optical fiber (six air holes around a silica core,
at a wavelength of 1550 nm) twisted along its axis: in helicoidal coordinates,
which turn with the fiber, the twisted fiber is invariant, and its modes are
computed on the cross-section, as those of the straight waveguide of photonics
tutorial P16, with equivalent anisotropic materials. The twist splits the
fundamental mode into two circularly polarized modes and increases their
leakage. The configuration and the reference are those of A. Nicolet, F.
Zolla, Y. O. Agha and S. Guenneau, "Leaky modes in twisted microstructured
optical fibers", Waves in Random and Complex Media 17, 559-570 (2007),
https://doi.org/10.1080/17455030701481849. By default, the fiber is strongly
twisted (50 rad/mm, a twist period of 126 micrometers), as in the field map of
Fig. 4 of the paper: its strongly leaky mode (n_eff = 1.43465 + 9.70e-4 i in
Table 1 of the paper, 1.43464 + 9.49e-4 i on the default mesh) radiates six
spiral arms into the cladding. The driver studies the weak twists, from 0 to 3
rad/mm.

Prerequisites: GetDP tutorials 1 to 5, photonics tutorials P04, P05, P06, P11,
P12, P15 and P16.

## Features

- Change of coordinates and equivalent materials: helicoidal coordinates,
  "epsr T^-1" and "mur T^-1" with "T = J^T J / det(J)"
- Twisted cylindrical PML: the cylindrical PML of P05 combined with the twist
- Quadratic eigenvalue problem in the propagation constant (`Eig` terms of
  orders 1 and 2, solved by SLEPc), full tensors coupling the transverse and
  longitudinal parts of the field
- Curved mesh following the holes (`geom_order`, of order 2 or 3, for any order
  of the elements, see P13)
- Leaky modes, losses in dB/m, circular polarization of the modes
- Covariant components of the field in the helicoidal coordinates, and its
  Cartesian components (`E_xyz`, whose z component is the map of Fig. 4 of
  the paper)
- Following a mode along a parameter sweep: difficult when the spectrum is rich
  (strong twist)
- References: the results of the paper (the straight fiber, with finite
  elements and with the multipole method; Table 1, effective indices vs the
  twist rate on a fine mesh, up to the strongly leaky mode at 50 rad/mm, and
  its field map), and the splitting "+- alpha / k0" of a circular fiber

See the comments in `guided_modes_twisted_waveguide_2p5D.pro`,
`guided_modes_twisted_waveguide_2p5D.geo` and
`guided_modes_twisted_waveguide_2p5D_common.pro` for details.

## Starting point for other models

Fibers and changes of coordinates:

- twisted and chiral fibers (helically twisted photonic crystal fibers, orbital
  angular momentum modes): the twist rate and the cross-section in the .geo;
- straight microstructured fibers (twist rate 0): solid-core photonic crystal
  fibers with more rings of holes, anti-resonant hollow-core fibers (tubes
  around an air core).

## Running the tutorial

This model requires GetDP built with SLEPc (see photonics tutorial P02).

On the command line:

    > gmsh guided_modes_twisted_waveguide_2p5D.geo -2
    > getdp guided_modes_twisted_waveguide_2p5D.pro -solve Wav_Eig_beta -pos Modes_and_Eigenvalues -slepc

Interactively with Gmsh: open `guided_modes_twisted_waveguide_2p5D.pro` with
"File->Open", then press "Run".

Parameters can be overridden on the command line, with the same values for Gmsh
and GetDP, e.g. `-setnumber alpha_mm 3 -setnumber neff_target_re 1.4388
-setnumber neff_target_im 0` for the weak twist of the driver (`-setnumber
alpha_mm 0` with this target for the straight fiber). The default target is
complex, at the strongly leaky mode of the default twist, which then comes
first.

The map of Fig. 4 of the paper: in Gmsh, the modulus of the z component of the
first mode of the view `E_xyz` (two steps per mode, real and imaginary parts).

With the Python driver (requires numpy and matplotlib; first set the paths to
Gmsh and GetDP at the top of `guided_modes_twisted_waveguide_2p5D_driver.py` if
they are not in your PATH):

    > python guided_modes_twisted_waveguide_2p5D_driver.py twist
    > python guided_modes_twisted_waveguide_2p5D_driver.py convergence

The first study computes the effective indices and losses of the two
fundamental modes for twist rates from 0 to 3 rad/mm, compared with a reference
finite element model and with the results of the paper; the second shows the
convergence with the mesh size, compared with Table 1 of the paper (on its fine
mesh).
