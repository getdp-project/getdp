# Photonics tutorial P25: QNMs of a dispersive grating (nonlinear eigenvalue problems)

The quasi-normal modes of a grating of square rods made of a Drude material,
in 2D (H parallel, Bloch condition, PMLs above and below). The permittivity of
the rods depends on the frequency, which is the unknown of the eigenvalue
problem: the problem is nonlinear in the eigenvalue. Five finite element
formulations are implemented and compared, as in the paper that this tutorial
accompanies: G. Demésy, A. Nicolet, B. Gralak, C. Geuzaine, C. Campos and J. E.
Roman, "Non-linear eigenvalue problems with GetDP and SLEPc: eigenmode
computations of frequency-dispersive photonic open structures", Computer
Physics Communications 257, 107509 (2020),
[arXiv:1802.02363](https://arxiv.org/abs/1802.02363). The driver reproduces its
convergence study (Fig. 4) and the dispersion relation of the grating (Fig. 5).

Prerequisites: GetDP tutorials 1 to 5, photonics tutorials P02, P03, P04, P06,
P08, P10 and P11.

## Features

- Rational eigenvalue problem (NEP-E): terms `Eig[...]; Rational n`, with the
  numerators and denominators of their functions given to `EigenSolve`, solved
  by the NLEIGS method of SLEPc
- Polynomial eigenvalue problems of degrees 3 (PEP-E), 3 with a Lagrange
  multiplier on the boundary of the rod (Lag-E) and 4 (PEP-h, magnetic field,
  nodal elements): terms `Eig[...]; Order n`, solved by the TOAR method of
  SLEPc
- Physical linearization with an auxiliary field (Aux-E), the current density
  of the free electrons, in the rod: a quadratic eigenvalue problem
- Eigenvalue chosen as the normalized frequency "omega a / (2 Pi c)", which
  keeps the polynomials of degree 4 well scaled; region of interest of the
  complex plane and tolerance of SLEPc set in the model
  (`SetGlobalSolverOptions`)
- One system and one PostProcessing for the five formulations, chosen in the
  menu (`If` in the `Resolution` and the `PostProcessing`)
- Structured mesh, symmetric with respect to the boundary of the rod (where
  the permittivity changes sign), built with transfinite curves and surfaces
  and a fan of triangles around each corner; an unstructured mesh for
  comparison
- Sign-changing permittivity: corner modes, surface plasmons and the zero of
  the permittivity, discussed in the comments
- QNMs told from the PML modes by the norm of their field in the PMLs
- References: the four electric formulations agree to the tolerance of the
  eigensolver; the fundamental eigenfrequency and the dispersion relation of
  the paper

See the comments in `qnm_dispersive_grating_2D.pro`,
`qnm_dispersive_grating_2D.geo` and `qnm_dispersive_grating_2D_common.pro` for
details.

## Starting point for other models

Any QNM problem with frequency-dispersive materials:

- realistic permittivities (several Drude and Lorentz poles, fitted on
  tabulated data), and several dispersive materials: one more rational term
  per material in NEP-E, one more auxiliary field per pole in Aux-E;
- plasmonic and metamaterial gratings and metasurfaces (complex band
  structures, quality factors), photonic crystals made of dispersive
  materials;
- isolated resonators (nanoantennas) with the PMLs of photonics tutorial P08,
  and the 3D case with the edge elements of photonics tutorial P11.

## Running the tutorial

This model requires GetDP built with SLEPc (see photonics tutorial P02).

On the command line:

    > gmsh qnm_dispersive_grating_2D.geo -2
    > getdp qnm_dispersive_grating_2D.pro -solve Wav_Eig -pos Modes_and_Eigenvalues -slepc

Interactively with Gmsh: open `qnm_dispersive_grating_2D.pro` with
"File->Open", then press "Run".

Parameters can be overridden on the command line, with the same values for Gmsh
and GetDP, e.g. `-setnumber formulation 4` (PEP-h), `-setnumber
nb_elem_period 12` (finer mesh), or `-setnumber Neig 20 -setnumber
freq_norm_target_re 0.3` (more eigenvalues, around another target).

With the Python driver (requires numpy and matplotlib; first set the paths to
Gmsh and GetDP at the top of `qnm_dispersive_grating_2D_driver.py` if they are
not in your PATH):

    > python qnm_dispersive_grating_2D_driver.py convergence
    > python qnm_dispersive_grating_2D_driver.py dispersion

Without argument, the driver runs the two studies (about 4 minutes). The
first computes the fundamental eigenfrequency with the five formulations, at
the orders 1 and 2, on finer and finer meshes: the four electric formulations
give the same eigenvalue to the tolerance of the eigensolver, and the electric
and magnetic formulations converge towards the same value, from below and from
above. The second computes the dispersion relation of the grating with NEP-E
and PEP-h, the QNMs colored by their imaginary part and the PML modes in gray.
