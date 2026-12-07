# Python driver for photonics tutorial P16 (modes of an open waveguide).
#
# See the drivers of photonics tutorials P04 and P08 for eigenvalue problems
# with PMLs and symmetries. Four studies are implemented:
#
#   pec           closed waveguide (rectangular, PEC walls): effective indices
#                 of the modes of both symmetry classes (Dirichlet and Neumann
#                 conditions on the axis x = 0), compared with the closed-form
#                 solution;
#   symmetry      open waveguide: spectrum of the full cross-section, compared
#                 with the union of the spectra of the two halves;
#   modes         open waveguide (the chalcogenide waveguide of Demésy and
#                 Renversez, see the .pro file): the six modes of smallest
#                 attenuation compared with Figure 2 of the paper, with their
#                 symmetry classes, and effect of the stretching of the PMLs
#                 on the leaky modes and the PML modes;
#   formulations  open waveguide: spectra of the two forms of the eigenvalue
#                 problem, quadratic in beta and linear in beta^2.
#
# Usage:
#
#   python guided_modes_waveguide_2p5D_driver.py  (all the studies)
#   python guided_modes_waveguide_2p5D_driver.py pec
#   python guided_modes_waveguide_2p5D_driver.py symmetry
#   python guided_modes_waveguide_2p5D_driver.py modes
#   python guided_modes_waveguide_2p5D_driver.py formulations
#
# The driver must be launched from the directory containing the model files.
# Additional ONELAB parameters can be given after the name of the study, and are
# passed on to Gmsh and GetDP, e.g.:
#
#   python guided_modes_waveguide_2p5D_driver.py modes -setnumber nb_elem_wl 15
#
# Requirements: Python 3 with numpy and matplotlib, and GetDP built with SLEPc.

import os
import shutil
import subprocess
import sys
import time

import matplotlib.pyplot as plt
import numpy as np

# Branch performance-improvements: GetDP in serial or on MPI ranks, according
# to the environment variable GETDP_MODE (see ../tests/getdp_mode.py):
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                os.pardir, "tests"))
import getdp_mode  # noqa: E402

# Location of the Gmsh and GetDP executables: adapt these two lines to your
# installation (see the driver of photonics tutorial P01 for examples):
GMSH = "/Applications/Gmsh.app/Contents/MacOS/gmsh"
GETDP = "/Applications/Gmsh.app/Contents/MacOS/getdp"

# (with GETDP_MODE, ../tests/getdp_mode.py runs its own Gmsh and GetDP)
for exe in (GMSH, GETDP):
    if not getdp_mode.MODE and shutil.which(exe) is None:
        sys.exit(f"Cannot run '{exe}': check GMSH and GETDP paths at the top of "
                 f"{os.path.basename(__file__)}")

MODEL = "guided_modes_waveguide_2p5D"

# Results written by the PostOperation "Modes_and_Eigenvalues" and read by this
# driver:
RESULTS = ("neff", "loss_dB_cm", "E2_core", "E2_phys", "Ex2", "Ey2", "params")

# ONELAB parameters given on the command line after the name of the study:
ONELAB_PARAMS = sys.argv[2:]

# Verbosity of Gmsh and GetDP, from 0 (silent) to larger values for more
# output (see the driver of photonics tutorial P01):
GMSH_VERBOSITY = 0
GETDP_VERBOSITY = 0

# Attenuations (dB/cm) of the six modes of smallest attenuation of the open
# waveguide, from Figure 2 of Demésy and Renversez (see the .pro file):
PAPER_LOSS = (54, 86, 259, 376, 377, 968)


def run(**params):
    """Mesh the geometry and solve the eigenvalue problem, with the given ONELAB
    parameters, e.g. run(symmetry=1, bc_axis=1)."""
    args = list(ONELAB_PARAMS)
    for name, value in params.items():
        args += ["-setnumber", name, str(value)]
    for name in RESULTS:
        if os.path.exists(name + ".txt"):
            os.remove(name + ".txt")
    getdp_mode.run([GMSH, MODEL + ".geo", "-2", "-v",
                    str(GMSH_VERBOSITY)] + args, check=True)
    getdp_mode.run([GETDP, MODEL + ".pro", "-solve", "Wav_Eig_beta", "-pos",
                    "Modes_and_Eigenvalues", "-slepc", "-v",
                    str(GETDP_VERBOSITY)] + args, check=True)


def read(name):
    """Values printed by GetDP in "name.txt", one line per mode, as complex
    numbers (real and imaginary parts in the last two columns, see photonics
    tutorial P01)."""
    if not os.path.exists(name + ".txt"):
        sys.exit(f"GetDP did not write {name}.txt: check the PostOperation "
                 f"in {MODEL}.pro")
    data = np.loadtxt(name + ".txt", ndmin=2)
    return data[:, -2] + 1j * data[:, -1]


def read_modes():
    """Effective indices, attenuations (dB/cm), fractions of the energy density
    in the core, and fractions of the transverse field polarized along x, of
    the computed modes."""
    neff = read("neff")
    loss = read("loss_dB_cm").real
    core = (read("E2_core") / read("E2_phys")).real
    xpol = (read("Ex2") / (read("Ex2") + read("Ey2"))).real
    return neff, loss, core, xpol


def pec_modes(lambda0, n_core, a, b, n_max=12):
    """Closed-form modes of the rectangular PEC waveguide of sides a (along x)
    and b (along y), filled with the index n_core: "n_eff^2 = n_core^2 -
    (m lambda0 / (2 a))^2 - (n lambda0 / (2 b))^2", for the TE_mn (m, n >= 0,
    not both zero) and TM_mn (m, n >= 1) modes. The modes with m even belong to
    the class of the Dirichlet condition on the axis x = 0, those with m odd to
    that of the Neumann condition (see the .pro file)."""
    modes = []
    for m in range(n_max):
        for n in range(n_max):
            if m == 0 and n == 0:
                continue
            neff2 = n_core**2 - (m * lambda0 / (2 * a))**2 - (n * lambda0 / (2 * b))**2
            for kind in ("TE", "TM"):
                if kind == "TM" and (m == 0 or n == 0):
                    continue
                modes.append((neff2, f"{kind}{m}{n}", m % 2))
    return sorted(modes, reverse=True)


def pec():
    """Closed waveguide, the core of the open waveguide alone (14 x 2.2
    micrometers, index 2.68, at 7.7 micrometers), half cross-section with the
    Dirichlet and the Neumann conditions on the axis: squared effective
    indices of the modes closest to the target, compared with the closed-form
    solution (with the parameters of the run, read in "params.txt"). The two
    conditions select the modes with m even and m odd; the TE_mn and TM_mn
    modes with m, n >= 1 are degenerate (the discretization splits them
    slightly). The relative differences on "n_eff^2" are between 1e-10 and
    4e-5, increasing with the order of the mode (the field of the closed
    waveguide is smooth)."""
    fig, ax = plt.subplots()
    for bc, name, tex, color in (
            (0, "Dirichlet (m even)", "Dirichlet ($m$ even)", "C0"),
            (1, "Neumann (m odd)", "Neumann ($m$ odd)", "C1")):
        run(guide_type=1, symmetry=1, bc_axis=bc, Neig=8)
        neff2 = np.sort((read("neff")**2).real)[::-1]
        # Parameters written by GetDP (see the PostOperation): "guide_type
        # symmetry bc_axis lambda0 n_core w_core h_core pml_sigma":
        lambda0, n_core, a, b = np.loadtxt("params.txt").ravel()[3:7]
        # Closed-form modes of the class, the degenerate ones being grouped:
        ref_bc = {}
        for v, label, parity in pec_modes(lambda0, n_core, a, b):
            if parity == bc:
                ref_bc.setdefault(round(v, 9), []).append(label)
        print(f"{name}:")
        for v in neff2:
            r = min(ref_bc, key=lambda x: abs(x - v))
            print(f"   n_eff^2 = {v:.6f}, closed form {r:.6f} "
                  f"({'/'.join(ref_bc[r])}), relative difference {abs(v / r - 1):.1e}")
        ax.plot(neff2, np.zeros_like(neff2) + bc, "o", color=color, mfc="none",
                ms=10, label=f"FEM, {tex}")
        refs = np.array([v for v in ref_bc if v > neff2.min() - 0.1])
        ax.plot(refs, np.zeros_like(refs) + bc, "x", color=color,
                label=f"closed form, {tex}")
    ax.set_yticks([0, 1])
    ax.set_yticklabels(["Dirichlet", "Neumann"])
    ax.set_ylim(-0.5, 1.5)
    ax.set_xlabel(r"squared effective index $n_\mathrm{eff}^2$")
    ax.legend(fontsize="small")
    fig.tight_layout()
    fig.savefig("fig_pec.png", dpi=150)


def symmetry():
    """Open waveguide: eigenvalues of the full cross-section (black crosses),
    compared with those of the two halves, with the Dirichlet (blue circles)
    and the Neumann (orange circles) conditions on the axis, in the complex
    plane of the effective index, with the marker size given by the fraction of
    the energy density in the core. Each mode of the full cross-section belongs
    to one of the two symmetry classes (see the .pro file): its spectrum is the
    union of those of the halves. Each half gives its 20 eigenvalues closest to
    the target, and the full cross-section its 30 closest, so that the
    eigenvalues of the full cross-section are among those of the halves (the
    circles without a cross lie farther from the target). All 30 are found,
    15 in each half, within 3e-6 on the effective index: the discretization
    error, the meshes being different. The study takes about 30 seconds."""
    fig, ax = plt.subplots()
    halves = {}
    for bc, name, color in ((0, "Dirichlet", "C0"), (1, "Neumann", "C1")):
        run(guide_type=0, symmetry=1, bc_axis=bc, Neig=20)
        neff, _, core, _ = read_modes()
        halves[name] = neff
        ax.scatter(neff.real, neff.imag, s=20 + 300 * core, facecolors="none",
                   edgecolors=color,
                   label=f"half, {name} ({len(neff)} eigenvalues)")
    run(guide_type=0, symmetry=0, Neig=30)
    neff, _, core, _ = read_modes()
    ax.scatter(neff.real, neff.imag, s=20 + 300 * core, c="k", marker="x",
               label=f"full ({len(neff)} eigenvalues)")
    # For each eigenvalue of the full cross-section, the closest eigenvalue of
    # the halves, and its class; the eigenvalues found are those at a distance
    # much smaller than the spacing of the spectrum (about 1e-2):
    found = {name: 0 for name in halves}
    dist = []
    for v in neff:
        name = min(halves, key=lambda h: np.min(np.abs(halves[h] - v)))
        dist.append(np.min(np.abs(halves[name] - v)))
        if dist[-1] < 1e-3:
            found[name] += 1
    dist = np.array(dist)
    print(f"full cross-section: {np.sum(dist < 1e-3)} of {len(dist)} eigenvalues "
          f"found in a half ({found['Dirichlet']} Dirichlet, {found['Neumann']} "
          f"Neumann), max distance {dist.max():.1e} (on the effective index)")
    ax.set_xlabel(r"$\mathrm{Re}(n_\mathrm{eff})$")
    ax.set_ylabel(r"$\mathrm{Im}(n_\mathrm{eff})$")
    ax.set_title("symmetry: full cross-section vs halves (size: energy in the core)")
    ax.legend(fontsize="small")
    fig.tight_layout()
    fig.savefig("fig_symmetry.png", dpi=150)


def modes():
    """Open waveguide (the chalcogenide waveguide of Demésy and Renversez, see
    the .pro file): eigenvalues of the full cross-section in the complex plane
    of the effective index, with the marker size given by the fraction of the
    energy density in the core, for two stretchings of the PMLs. The symmetry
    class of each mode is that of the closest eigenvalue of the two halves
    (Dirichlet and Neumann conditions on the axis, see the study "symmetry").

    - The six modes of smallest attenuation are those of Figure 2 of the
      paper, in the same order and with the same polarizations (along x for
      the modes 1, 2, 5 and 6, along y for the modes 3 and 4); the modes 1, 4
      and 5 belong to the Dirichlet half, the modes 2, 3 and 6 to the Neumann
      half. Their attenuations agree with the paper within 1.5 %, except that of
      the mode 5, 407 dB/cm instead of 377 dB/cm: this value is converged
      (406.7 to 408.5 dB/cm with a mesh twice as fine, a lateral distance to
      the PMLs twice as large, thicker layers of air and substrate, or a
      stronger stretching of the PMLs), and it is the mode most sensitive to
      the PMLs.
    - The other eigenvalues are PML modes: with a stronger stretching (sigma =
      2 instead of 1), they move, whereas the six leaky modes move by at most
      5e-5 (the mode 5; with a still stronger stretching, the PML modes come
      closer to the target and the mode 6 is no longer among the 30
      eigenvalues computed)."""
    fig, ax = plt.subplots()
    halves = {}
    for bc, name in ((0, "Dirichlet"), (1, "Neumann")):
        run(guide_type=0, symmetry=1, bc_axis=bc, Neig=30)
        halves[name] = read_modes()[0]
    run(guide_type=0, symmetry=0, bc_axis=0, Neig=30)
    neff, loss, core, xpol = read_modes()
    # The modes of smallest attenuation of the full cross-section, compared
    # with Figure 2 of the paper, with the half to which each one belongs:
    leaky = np.argsort(loss)[:len(PAPER_LOSS)]
    print("modes of smallest attenuation (full cross-section):")
    for i, k in enumerate(leaky):
        half = min(halves, key=lambda bc: np.min(np.abs(halves[bc] - neff[k])))
        print(f"   mode {i + 1}: n_eff = {neff[k].real:.5f} {neff[k].imag:+.3e}i, "
              f"{loss[k]:.1f} dB/cm (paper: {PAPER_LOSS[i]}), x-polarized "
              f"fraction {xpol[k]:.2f}, {half} half")
    # Stronger stretching of the PMLs (full cross-section, sigma = 1 being the
    # default, computed above):
    ax.scatter(neff.real, neff.imag, marker='x', s=20 + 300 * core,
               color="C0", label=r"full, $\sigma = 1$")
    run(guide_type=0, symmetry=0, bc_axis=0, Neig=30, pml_sigma=2)
    neff2, _, core2, _ = read_modes()
    ax.scatter(neff2.real, neff2.imag, marker='+', s=20 + 300 * core2,
               color="C3", label=r"full, $\sigma = 2$")
    shift = [np.min(np.abs(neff2 - neff[k])) for k in leaky]
    print(f"sigma = 2 vs 1: the six modes move by at most {max(shift):.1e}")
    ax.set_xlabel(r"$\mathrm{Re}(n_\mathrm{eff})$")
    ax.set_ylabel(r"$\mathrm{Im}(n_\mathrm{eff})$")
    ax.set_title("leaky modes vs PML modes (size: energy in the core)")
    ax.legend(fontsize="small")
    fig.tight_layout()
    fig.savefig("fig_modes.png", dpi=150)


def formulations():
    """Open waveguide, half cross-section with the Dirichlet condition: the
    eigenvalues of the quadratic form (in beta) and of the linear form (in
    beta^2) of the eigenvalue problem, in the complex plane of the effective
    index, with the marker size given by the fraction of the energy density in
    the core. The change of variable "Ez = i beta El" being exact, the two
    forms give the same modes (as in Figure 5 of the paper, see the .pro
    file): the eigenvalues closest to the target agree to about 1e-15, the
    others to 2e-7 at most, the convergence of the eigensolver decreasing away
    from the target (with a tighter tolerance of SLEPc, "-setnumber eig_tol
    1e-13" on the command line, all agree to 5e-12). The sets of eigenvalues
    differ at their edge: each form returns the Neig eigenvalues closest to its
    own target, "i beta_target" or "beta_target^2", i.e. the closest in "beta"
    or in "beta^2". The computation times are similar."""
    fig, ax = plt.subplots()
    spectra = {}
    for form, name, tex, color, marker in (
            (1, "linear in beta^2", r"linear in $\beta^2$", "C0", "o"),
            (0, "quadratic in beta", r"quadratic in $\beta$", "C3", "+")):
        start = time.perf_counter()
        run(guide_type=0, formulation=form, Neig=30)
        duration = time.perf_counter() - start
        neff, loss, core, xpol = read_modes()
        spectra[form] = neff
        size = 20 + 300 * core
        if marker == "o":
            ax.scatter(neff.real, neff.imag, s=size, facecolors="none",
                       edgecolors=color, label=tex)
        else:
            ax.scatter(neff.real, neff.imag, s=size, c=color, marker=marker,
                       label=tex)
        k = np.argmax(core)
        print(f"{name}: fundamental mode n_eff = {neff[k].real:.12f} "
              f"{neff[k].imag:+.12e}i ({duration:.1f} s, mesh and solve)")
    # Distance from each eigenvalue of the quadratic form to the closest one of
    # the linear form; the eigenvalues found by both are those at a distance
    # much smaller than the spacing of the spectrum (about 1e-2):
    dist = np.array([np.min(np.abs(spectra[1] - v)) for v in spectra[0]])
    common = dist < 1e-3
    print(f"{common.sum()} eigenvalues found by both forms (out of "
          f"{len(dist)}), max difference {dist[common].max():.1e}")
    ax.set_xlabel(r"$\mathrm{Re}(n_\mathrm{eff})$")
    ax.set_ylabel(r"$\mathrm{Im}(n_\mathrm{eff})$")
    ax.set_title("forms of the eigenvalue problem (size: energy in the core)")
    ax.legend(fontsize="small")
    fig.tight_layout()
    fig.savefig("fig_formulations.png", dpi=150)


# The code below is executed when the file is run as a script (see the driver of
# photonics tutorial P01):
if __name__ == "__main__":
    if len(sys.argv) > 1:
        study = sys.argv[1]
    else:
        study = "all"

    if study == "pec":
        pec()
    elif study == "symmetry":
        symmetry()
    elif study == "modes":
        modes()
    elif study == "formulations":
        formulations()
    elif study == "all":
        pec()
        symmetry()
        modes()
        formulations()
    else:
        sys.exit("usage: python guided_modes_waveguide_2p5D_driver.py "
                 "[pec|symmetry|modes|formulations] [-setnumber name value ...]")

    # Display the figures (they are also saved as PNG files):
    plt.show()
