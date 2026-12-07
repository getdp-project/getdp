# Python driver for photonics tutorial P21 (scattering of a plane wave by a
# cube on a substrate).
#
# See the driver of photonics tutorial P01 for the general structure. Two
# studies are implemented:
#
#   substrates  energy balance and partition of the extinction (absorption in
#               the cube, scattering absorbed in the substrate or by the PMLs)
#               for the gold substrate (Dirichlet condition below) and a glass
#               substrate (PMLs below), at normal and oblique incidence;
#   truncation  gold substrate truncated by a Dirichlet condition at increasing
#               depths, compared with PMLs below the substrate.
#
# There is no closed-form reference for this problem: the energy balance holds
# up to the integration errors (see the .pro file), and the two truncations of
# the metallic substrate must agree.
#
# Usage:
#
#   python plane_wave_scattering_substrate_3D_driver.py  (the study substrates)
#   python plane_wave_scattering_substrate_3D_driver.py substrates
#   python plane_wave_scattering_substrate_3D_driver.py truncation
#   python plane_wave_scattering_substrate_3D_driver.py all
#
# The driver must be launched from the directory containing the model files.
# Additional ONELAB parameters can be given after the name of the study, and are
# passed on to Gmsh and GetDP, e.g.:
#
#   python plane_wave_scattering_substrate_3D_driver.py substrates -setnumber nb_elem_wl 7
#
# Requirements: Python 3 with numpy and matplotlib. Each run takes about 30 s
# and 12 GB of memory with the default parameters (the run with PMLs below the
# gold, finer, about 75 s and 24 GB): the study "substrates" takes about 2
# minutes, the study "truncation" about 3 minutes.

import os
import shutil
import subprocess
import sys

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

MODEL = "plane_wave_scattering_substrate_3D"

# ONELAB parameters given on the command line after the name of the study:
ONELAB_PARAMS = sys.argv[2:]

# Verbosity of Gmsh and GetDP, from 0 (silent) to larger values for more
# output (see the driver of photonics tutorial P01):
GMSH_VERBOSITY = 0
GETDP_VERBOSITY = 0

# Default wavelength and permittivity of gold (see
# "plane_wave_scattering_substrate_3D_common.pro"), and the glass substrate:
LAMBDA0 = 600
EPSR_GOLD = -9.39 + 1.53j
GLASS = dict(epsr_subs_re=2.25, epsr_subs_im=0, FLAG_PML_BOTTOM=1)

POLS = ("p", "s")
QUANTITIES = ("Q_ext", "Q_abs", "Q_subs", "Q_pml_super", "Q_pml_subs", "Q_sca",
              "balance")


def run(**params):
    """Mesh the geometry and solve for both polarizations, with the given ONELAB
    parameters, e.g. run(FLAG_PML_BOTTOM=1)."""
    args = list(ONELAB_PARAMS)
    for name, value in params.items():
        args += ["-setnumber", name, str(value)]
    for pol in POLS:
        for name in QUANTITIES:
            if os.path.exists(f"{name}_{pol}.txt"):
                os.remove(f"{name}_{pol}.txt")
    getdp_mode.run([GMSH, MODEL + ".geo", "-3", "-v",
                    str(GMSH_VERBOSITY)] + args, check=True)
    getdp_mode.run([GETDP, MODEL + ".pro", "-solve", "Wav_polarizations", "-v",
                    str(GETDP_VERBOSITY)] + args, check=True)


def read_value(name):
    """Value printed by GetDP in "name.txt" (real part in the next-to-last
    column, see photonics tutorial P01)."""
    if not os.path.exists(name + ".txt"):
        sys.exit(f"GetDP did not write {name}.txt: check the PostOperation in "
                 f"{MODEL}.pro")
    return np.loadtxt(name + ".txt", ndmin=2)[0, -2]


def read_efficiencies():
    """Efficiencies of both polarizations, as a dictionary indexed by "p" and
    "s" of dictionaries indexed by the names of QUANTITIES."""
    return {pol: {q: read_value(f"{q}_{pol}") for q in QUANTITIES}
            for pol in POLS}


def substrates():
    """Gold substrate (Dirichlet condition 150 nm below the surface) and glass
    substrate (index 1.5, PMLs below), at normal incidence and at theta0 = 40,
    phi0 = 30 degrees: efficiencies and energy balance (up to the integration
    errors), and partition of the extinction. On gold, the cube absorbs about
    14 times more than on glass, and the substrate absorbs most of the
    scattered field: the interface between the cube and the gold is close to
    the condition of the surface plasmons ("epsr_cube + epsr_gold = -0.39 +
    2.53 i" is small), which concentrates the field under the cube; only
    about 5 % of the extinction is radiated in the air. At oblique incidence,
    the p polarization, with a component of the electric field normal to the
    surface, launches surface plasmons, absorbed by the lateral PMLs of the
    substrate. On glass, the extinction is about 20 times smaller, and most of
    the scattered power goes into the substrate, of higher index."""
    cases = [("gold", {}), ("glass", GLASS)]
    incidences = [(0, 0), (40, 30)]
    labels, rows = [], []
    for name, params in cases:
        for theta, phi in incidences:
            run(theta0_deg=theta, phi0_deg=phi, **params)
            q = read_efficiencies()
            for pol in POLS:
                labels.append(f"{name}\n$\\theta_0 = {theta}$ deg, {pol}")
                rows.append(q[pol])
                print(f"{name}, theta0 = {theta}, phi0 = {phi}, {pol} polarization: "
                      f"Q_ext {q[pol]['Q_ext']:.4f} = Q_abs {q[pol]['Q_abs']:.4f} + "
                      f"Q_sca {q[pol]['Q_sca']:.4f} (substrate "
                      f"{q[pol]['Q_subs']:.4f}, PMLs of the superstrate "
                      f"{q[pol]['Q_pml_super']:.4f}, PMLs of the substrate "
                      f"{q[pol]['Q_pml_subs']:.4f}), balance {q[pol]['balance']:.1e}")
    fig, ax = plt.subplots(figsize=(10, 4.5))
    x = np.arange(len(rows))
    bottom = np.zeros(len(rows))
    for key, label in (("Q_abs", "absorbed in the cube"),
                       ("Q_subs", "scattered, absorbed in the substrate"),
                       ("Q_pml_super", "scattered, PMLs of the superstrate"),
                       ("Q_pml_subs", "scattered, PMLs of the substrate")):
        v = np.array([r[key] for r in rows]) / np.array([r["Q_ext"] for r in rows])
        ax.bar(x, v, bottom=bottom, label=label)
        bottom += v
    for i, r in enumerate(rows):
        ax.text(x[i], 1.02, f"$Q_\\mathrm{{ext}}$\n{r['Q_ext']:.3g}", ha="center",
                fontsize="small")
    ax.set_xticks(x, labels, fontsize="small")
    ax.set_ylim(0, 1.25)
    ax.set_ylabel("fraction of the extinction")
    ax.legend(fontsize="small", loc="lower right")
    fig.tight_layout()
    fig.savefig("fig_substrates.png", dpi=150)


def truncation():
    """Gold substrate, normal incidence: efficiencies with the Dirichlet
    condition at depths from 10 to 100 nm, compared with PMLs below 100 nm of
    gold. The Dirichlet condition, a mirror, sends back the field that reaches
    it: with 10 nm of gold, the extinction is three times too small; the
    difference decreases as "exp(-2 h_subs / delta)" (dashed line), with the
    decay length "delta = lambda0 / (2 Pi Im[n_gold])" = 31 nm of the field in
    gold, down to the discretization error (about 1e-2, see the comparison of
    the two polarizations, equal by symmetry) from about 100 nm. PMLs right
    below the surface are not a better choice: in a metal, their stretching
    hardly increases the decay and adds to it an oscillation of short
    wavelength, which the mesh must resolve as well."""
    depths = (10, 30, 60, 100)
    dirichlet = []
    for h in depths:
        run(h_subs=h)
        dirichlet.append(read_efficiencies())
    run(h_subs=100, FLAG_PML_BOTTOM=1)
    pml = read_efficiencies()
    delta = LAMBDA0 / (2 * np.pi * np.sqrt(EPSR_GOLD).imag)
    fig, axes = plt.subplots(1, 2, figsize=(11, 4.5))
    for i, (key, color) in enumerate((("Q_ext", "C0"), ("Q_abs", "C1"),
                                      ("Q_sca", "C2"))):
        tex = rf"$Q_\mathrm{{{key[2:]}}}$"  # e.g. "$Q_\mathrm{ext}$"
        for pol, marker in (("p", "o"), ("s", "s")):
            v = np.array([d[pol][key] for d in dirichlet])
            ref = pml[pol][key]
            axes[0].plot(depths, v, marker + "-", color=color, mfc="none",
                         label=f"{tex}, {pol}, Dirichlet")
            axes[1].semilogy(depths, np.abs(v / ref - 1), marker + "-", color=color,
                             mfc="none", label=f"{tex}, {pol}")
            if pol == "p":
                axes[0].axhline(ref, color=color, ls=":", label=f"{tex}, PMLs below")
        print(f"{key}: PMLs below {pml['p'][key]:.4f} (p), {pml['s'][key]:.4f} (s); "
              "Dirichlet at " + ", ".join(
                  f"{h} nm {d['p'][key]:.4f}" for h, d in zip(depths, dirichlet))
              + " (p)")
    h = np.linspace(depths[0], depths[-1], 100)
    axes[1].semilogy(h, np.exp(-2 * h / delta), "k--",
                     label=rf"$\exp(-2 h / \delta)$, $\delta = {delta:.0f}$ nm")
    axes[0].set_ylabel("efficiency")
    axes[1].set_ylabel("relative difference with the PMLs below")
    for ax in axes:
        ax.set_xlabel(r"depth of the Dirichlet condition $h_\mathrm{subs}$ [nm]")
        ax.legend(fontsize="x-small")
    fig.tight_layout()
    fig.savefig("fig_truncation.png", dpi=150)


# The code below is executed when the file is run as a script (see the driver of
# photonics tutorial P01):
if __name__ == "__main__":
    # Without argument, only the study "substrates" (the study "truncation",
    # longer, is run by name, or with "all"):
    if len(sys.argv) > 1:
        study = sys.argv[1]
    else:
        study = "substrates"

    studies = {"substrates": substrates, "truncation": truncation}
    if study == "all":
        for f in studies.values():
            f()
    elif study in studies:
        studies[study]()
    else:
        sys.exit("usage: python plane_wave_scattering_substrate_3D_driver.py "
                 "[substrates|truncation|all] [-setnumber name value ...]")

    # Display the figures (they are also saved as PNG files):
    plt.show()
