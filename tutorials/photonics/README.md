# GetDP Photonics tutorials

A series of finite element models of electromagnetic wave problems in photonics,
and written as tutorials: scattering by isolated objects, gratings, photonic
crystals, quasi-normal modes, modes of waveguides and fibers, Green functions
and T-matrices, in 1D, 2D and 3D.

The series continues the GetDP tutorials
(https://getdp.info/dev/doc/texinfo/getdp.html) in the same style: the comments
of the `.pro` files are the tutorial. Each tutorial adds a few concepts to the
previous ones, in the simplest model where they appear, and is checked against
a reference solution (a closed form, a series, a published result or an
independent code). Nothing is explained twice: a tutorial refers to the GetDP
tutorial or to the photonics tutorial (e.g. "P05") that introduces what it
uses. The tutorials are therefore best read in order, or after the
prerequisites listed in their README.

All the models use the time dependence exp(-iωt) (see photonics tutorial P01).

## Requirements

- Gmsh 5.0 and GetDP 4.0 or later built with the HierarchicalBasis module of Gmsh
  (the basis functions are given by their order, see photonics tutorial P01).
  The eigenvalue problems also require GetDP built with SLEPc.
- GetDP general tutorials 1 to 5 before P01. GetDP tutorial 11 introduces the 
  high order basis functions used from P01 on; tutorial 6 is needed for P23, and
  tutorial 10 for P19 and P22.
- For the Python drivers: numpy and matplotlib, and scipy for many of them.
  Some studies also use nannos (Fourier modal method: P10, P14, P15), refidx
  (tabulated permittivities: P05, P14, P17, P20, P22) or the Python interface
  of MPB (P13). Each README says what its driver needs.

## What is in a tutorial

One folder per tutorial, with the same files in each:

| File | Content |
|---|---|
| `README.md` | the model, its prerequisites, its features, the models it is a starting point for, and how to run it |
| `<model>.geo` | geometry and mesh (Gmsh) |
| `<model>.pro` | finite element model (GetDP), with the tutorial in its comments |
| `<model>_common.pro` | ONELAB parameters shared by Gmsh and GetDP |
| `<model>_driver.py` | Python driver: parameter studies (spectra, band diagrams, convergence) and comparison with the reference solution |

## Running a tutorial

Each README gives the commands of its model. They follow the same pattern,
here for P01:

    > gmsh plane_wave_scattering_slab_ABC_1D.geo -1
    > getdp plane_wave_scattering_slab_ABC_1D.pro -solve Wav -pos Map_and_Energy

Interactively with Gmsh: open the `.pro` file with "File->Open", then press
"Run". The parameters of the model are in the menu on the left; on the command
line they are overridden with the same values for Gmsh and GetDP, e.g.
`-setnumber lambda0 600`.

With the Python driver (first set the paths to Gmsh and GetDP at the top of the
driver if they are not in your PATH):

    > python plane_wave_scattering_slab_ABC_1D_driver.py spectrum

## The tutorials

"Direct" problems have a given source or incident field; "eigenvalue" problems
compute modes. "2.5D" models compute the three components of the field on a 2D
mesh, for structures that are invariant along one direction or axisymmetric.

### Scalar problems in 1D and 2D

| | Model | Problem | Introduces | Reference solution |
|---|---|---|---|---|
| [P01](P01-plane_wave_scattering_slab_ABC_1D/) | Slab at normal incidence, 1D | direct | Helmholtz equation, scattered and total field formulations, exact absorbing (Robin) condition, energy balance, high order elements | analytical solution |
| [P02](P02-modes_photonic_crystal_1D/) | 1D photonic crystal | eigenvalue | eigenvalue problems, Bloch conditions, band diagram | analytical dispersion relation |
| [P03](P03-plane_wave_scattering_ABC_2D/) | Cylinder, Robin condition, 2D | direct | the two polarizations in 2D, curved elements, scattering, absorption and extinction efficiencies | Mie series |
| [P04](P04-qnm_slab_ABC_PML_1D/) | Quasi-normal modes of a slab, 1D | eigenvalue | quasi-normal modes, perfectly matched layers (PMLs), quadratic eigenvalue problem | closed form |
| [P05](P05-plane_wave_scattering_PML_2D/) | Cylinder, PMLs, 2D | direct | Cartesian and cylindrical PMLs, scattering efficiency computed in three ways | Mie series |
| [P06](P06-modes_photonic_crystal_2D/) | 2D photonic crystal | eigenvalue | Bloch conditions in two directions | empty lattice (exact), plane wave expansion |
| [P07](P07-green_function_scattering_2D/) | Point source near a cylinder, 2D | direct | point source, Green function as the incident field, emitted power | series solution |
| [P08](P08-qnm_PML_2D/) | Quasi-normal modes of a cylinder, 2D | eigenvalue | quasi-normal modes and PML modes in 2D, symmetries (half or quarter of the domain) | closed form |
| [P09](P09-plane_wave_scattering_substrate_2D/) | Rod on a substrate, 2D | direct | oblique incidence, scattered field relative to a layered background, PMLs in a layered medium | energy balance, convergence |
| [P10](P10-diffraction_grating_2D/) | 1D grating, 2D | direct | diffraction orders and efficiencies, current sheet as the source | analytical formulas (layer), Fourier modal method |

### Vector problems in 3D and 2.5D

| | Model | Problem | Introduces | Reference solution |
|---|---|---|---|---|
| [P11](P11-modes_PEC_cavity_3D/) | Modes of a perfectly conducting cavity, 3D | eigenvalue | vector wave equation, edge elements of orders 0 to 3 and their convergence rates | closed-form mode |
| [P12](P12-plane_wave_biperiodic_3D/) | Plane wave on a plane interface, bi-periodic cell, 3D | direct | 3D plane wave of any direction and polarization, Bloch conditions on edge elements, PMLs in 3D | Fresnel formulas |
| [P13](P13-modes_photonic_crystal_3D/) | 3D photonic crystals: simple cubic and diamond lattices | eigenvalue | lattices and Brillouin zones, Bloch conditions in three directions, null space of the gradients | MPB, empty lattice (exact) |
| [P14](P14-diffraction_crossed_grating_3D/) | Crossed grating: cubes on a substrate, 3D | direct | skewed lattice, diffraction orders in 2D, rounded metallic cubes, tabulated permittivity | Fourier modal method |
| [P15](P15-diffraction_conical_grating_2p5D/) | 1D grating under conical incidence, 2.5D | direct | conical formulation: transverse and longitudinal parts of the field on a 2D mesh | analytical formulas (layer), Fourier modal method |
| [P16](P16-guided_modes_waveguide_2p5D/) | Modes of an open waveguide, 2.5D | eigenvalue | modal formulation on a cross-section, leaky modes, symmetry classes | published results, closed waveguide (closed form) |
| [P17](P17-plane_wave_scattering_3D/) | Scattering by a sphere, 3D | direct | Cartesian and spherical PMLs, two polarizations with one factorization, far field, multipole expansion | Mie series |
| [P18](P18-guided_modes_twisted_waveguide_2p5D/) | Modes of a twisted microstructured fiber, 2.5D | eigenvalue | change of coordinates (helicoidal) and equivalent materials | published results |
| [P19](P19-tmatrix_scattering_3D/) | T-matrix of an ellipsoid, 3D | direct | T-matrix, vector spherical waves as incident fields, many right-hand sides with one factorization | Mie coefficients (sphere), null-field method |
| [P20](P20-green_function_scattering_3D/) | Electric dipole near spheres, 3D | direct | dipole source, dyadic Green function, emitted, radiated and absorbed powers (LDOS) | free-space dyadic Green function, Mie series |
| [P21](P21-plane_wave_scattering_substrate_3D/) | Cube on a substrate, 3D | direct | scattered field relative to a layered background in 3D, metallic substrate | energy balance (no closed form) |
| [P22](P22-plane_wave_scattering_axisymmetric_2p5D/) | Scattering by a sphere, axisymmetric, 2.5D | direct | azimuthal decomposition: one 2D problem per azimuthal order | Mie series, P17 |

### Further models

P01 to P22 form a progression. The following models are built on it, in no
particular order:

| | Model | Problem | Introduces | Reference solution |
|---|---|---|---|---|
| [P23](P23-diffraction_grating_2D_modal_ports/) | 1D grating with modal ports, 2D | direct | modal ports (exact Dirichlet-to-Neumann maps) instead of PMLs | analytical formulas (layer), P10 |
| [P24](P24-plane_wave_current_sheet_2D_3D/) | Plane wave created by a current sheet, 2D and 3D | direct | total field formulation in a bounded domain without periodicity | the plane wave itself, Mie series |
| [P25](P25-qnm_dispersive_grating_2D/) | Quasi-normal modes of a dispersive grating, 2D | eigenvalue | nonlinear (rational and polynomial) eigenvalue problems | published results |

### By topic

- Scattering by an isolated object: P01 (slab), P03 and P05 (cylinder), P09
  (rod on a substrate), P17 (sphere), P21 (cube on a substrate), P22
  (axisymmetric), P24 (total field)
- Gratings and periodic structures: P10, P12, P14, P15, P23
- Photonic crystals (band diagrams): P02, P06, P13
- Quasi-normal modes: P04, P08, P25
- Modes of waveguides and fibers: P16, P18
- Modes of a closed cavity: P11
- Point sources, Green functions, emitted power: P07, P20
- T-matrix: P19

The section "Starting point for other models" of each README lists the
structures and devices that its model can be adapted to.