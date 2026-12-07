# Python driver for photonics tutorial P25 (QNMs of a grating made of a Drude
# material, nonlinear eigenvalue problems).
#
# See the driver of photonics tutorial P04 for QNMs and PML modes, and that of
# photonics tutorial P06 for band diagrams. Two studies are implemented, after
# Figs. 4 and 5 of the paper of the .pro file:
#
#   convergence  the fundamental eigenfrequency for "alpha = 3 Pi / (4 a)" (the
#                default target), computed with the five formulations at the
#                finite element orders 1 and 2, as a function of the number of
#                elements per period;
#   dispersion   the dispersion relation of the grating: the normalized
#                eigenfrequencies as functions of the Bloch wavenumber
#                "alpha", with an electric (NEP-E) and the magnetic (PEP-h)
#                formulation, the QNMs being told from the PML modes.
#
# Usage:
#
#   python qnm_dispersive_grating_2D_driver.py  (both studies)
#   python qnm_dispersive_grating_2D_driver.py convergence
#   python qnm_dispersive_grating_2D_driver.py dispersion
#
# The driver must be launched from the directory containing the model files.
# Additional ONELAB parameters can be given after the name of the study, and are
# passed on to Gmsh and GetDP, e.g.:
#
#   python qnm_dispersive_grating_2D_driver.py dispersion -setnumber pml_sigma 2
#
# Requirements: Python 3 with numpy and matplotlib, and GetDP built with SLEPc
# (see photonics tutorial P02).

import os
import shutil
import subprocess
import sys
import time

import matplotlib.pyplot as plt
import numpy as np
from matplotlib.ticker import NullLocator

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

MODEL = "qnm_dispersive_grating_2D"

# Results written by the PostOperation "Modes_and_Eigenvalues" and read by this
# driver:
RESULTS = ("freq_norm", "norm_phys", "norm_pml")

# ONELAB parameters given on the command line after the name of the study:
ONELAB_PARAMS = sys.argv[2:]

# Verbosity of Gmsh and GetDP, from 0 (silent) to larger values for more
# output (see the driver of photonics tutorial P01):
GMSH_VERBOSITY = 0
GETDP_VERBOSITY = 0

# The five formulations of the .pro file (values of "formulation"):
FORMULATIONS = {0: "Aux-E", 1: "PEP-E", 2: "NEP-E", 3: "Lag-E", 4: "PEP-h"}


def run(**params):
    """Mesh the geometry and solve the eigenvalue problem, with the given ONELAB
    parameters, e.g. run(formulation=4, nb_elem_period=10)."""
    args = list(ONELAB_PARAMS)
    for name, value in params.items():
        args += ["-setnumber", name, str(value)]
    for name in RESULTS:
        if os.path.exists(name + ".txt"):
            os.remove(name + ".txt")
    getdp_mode.run([GMSH, MODEL + ".geo", "-2", "-v",
                    str(GMSH_VERBOSITY)] + args, check=True)
    getdp_mode.run([GETDP, MODEL + ".pro", "-solve", "Wav_Eig", "-pos",
                    "Modes_and_Eigenvalues", "-slepc", "-v",
                    str(GETDP_VERBOSITY)] + args, check=True)


def read(name):
    """Values printed by GetDP in "name.txt", one line per eigenmode (the real
    and imaginary parts are the last two columns), as complex numbers."""
    if not os.path.exists(name + ".txt"):
        sys.exit(f"GetDP did not write {name}.txt: check the PostOperation "
                 f"in {MODEL}.pro")
    data = np.loadtxt(name + ".txt", ndmin=2)
    return data[:, -2] + 1j * data[:, -1]


# Study "convergence": numbers of elements per period "N", from 7 to 32 by
# steps of 5. The structured symmetric mesh is used, and, for comparison, the
# unstructured one with PEP-h at order 2 (the thin red line of the figure).
N_CONV = [7, 12, 17, 22, 27, 32]


def convergence():
    """Fundamental eigenfrequency "Omega_N" for "alpha = 3 Pi / (4 a)", with
    the five formulations at the orders 1 and 2, as a function of the number of
    elements per period "N": (a) "||Omega_N| - |Omega_(N-5)||", the change
    between two successive meshes, (b) "|Omega_N|". The study takes about 1.5
    minutes.

    The four electric formulations give the same eigenvalue, to 4e-14: their
    curves coincide, as in the paper, although SLEPc solves very different
    systems (see the .pro file). The electric and the magnetic formulations
    converge towards the same value from below and from above (at order 2 and
    "N = 32", "|Omega| = 0.259846" and 0.259903), slowly, and not much faster
    at order 2 than at order 1: the field is singular at the corners of the
    rod, which limits the benefit of higher orders. On the unstructured mesh,
    the convergence is less regular."""
    cases = [(f, order, 1) for order in (1, 2) for f in FORMULATIONS]
    cases.append((4, 2, 0))
    omega = {}
    for f, order, structured in cases:
        omega[f, order, structured] = []
        for n in N_CONV:
            t = time.time()
            run(nb_elem_period=n, FE_order=order, formulation=f,
                FLAG_MESH_STRUCTURED=structured, FLAG_PRINT_MODES=0)
            omega[f, order, structured].append(read("freq_norm")[0])
            print(f"{FORMULATIONS[f]}, order {order}, "
                  f"{'structured' if structured else 'unstructured'}, N = "
                  f"{n}: Omega = {omega[f, order, structured][-1]:.10f} "
                  f"({time.time() - t:.1f} s)", flush=True)
    n = np.array(N_CONV)
    for order in (1, 2):
        e = np.array([omega[f, order, 1] for f in range(4)])
        print(f"Order {order}: largest difference between the electric "
              f"formulations {np.max(np.abs(e - e[2])):.1e}")

    fig, (ax_a, ax_b) = plt.subplots(1, 2, figsize=(12, 4.8))
    colors = {(1, "E"): "C1", (2, "E"): "C0", (1, "h"): "#b19cd9",
              (2, "h"): "#5ad45a"}
    markers = {0: "o", 1: "s", 2: "^", 3: "v", 4: "o"}
    for f, order, structured in cases:
        mod = np.abs(np.array(omega[f, order, structured]))
        diff = np.abs(mod[1:] - mod[:-1])
        if not structured:
            style = dict(color="#f06060", lw=1, marker=".",
                         label="PEP-h, order 2 (unstructured mesh)")
        else:
            kind = "h" if f == 4 else "E"
            style = dict(color=colors[order, kind], lw=2.5 if kind == "h" else
                         1.5, marker=markers[f], ms=7 - f,
                         label=f"{FORMULATIONS[f]}, order {order}")
        ax_a.loglog(n[1:], diff, **style)
        if order == 2 and f in (2, 4) and structured:
            ax_b.semilogx(n[1:], mod[1:], **style)
    for ax in (ax_a, ax_b):
        ax.set_xlabel("number of elements per period N")
        ax.set_xticks(N_CONV[1:], [str(m) for m in N_CONV[1:]])
        ax.xaxis.set_minor_locator(NullLocator())
        ax.grid(True, which="both", lw=0.3)
    ax_a.set_ylabel(r"$||\Omega_N| - |\Omega_{N-5}||$")
    ax_a.set_title("(a) convergence of the fundamental eigenfrequency",
                   fontsize="medium")
    ax_a.legend(fontsize="x-small", ncol=2)
    ax_b.set_ylabel(r"$|\Omega_N|$")
    ax_b.set_title("(b) electric and magnetic formulations, order 2",
                   fontsize="medium")
    ax_b.legend(fontsize="small")
    fig.tight_layout()
    fig.savefig("fig_convergence.png", dpi=150)


# Study "dispersion": Bloch wavenumbers "alpha a / Pi" from 0 to 1, and the
# "NEIG_DISP" eigenvalues closest to the target "0.3 - 0.02 i", on a mesh of 6
# elements per period at order 2 (the paper: 8 elements per period, and 500
# eigenvalues for 60 values of "alpha", up to higher frequencies).
ALPHAS = np.linspace(0, 1, 21)
NEIG_DISP = 40
DISPERSION = dict(nb_elem_period=6, FE_order=2, Neig=NEIG_DISP,
                  freq_norm_target_re=0.3, freq_norm_target_im=-0.02,
                  eig_tol=1e-8, FLAG_PRINT_MODES=0)
# A mode is a PML mode if the integral of the norm of its field in the PMLs is
# larger than in the physical domain (the second criterion of the paper):
PML_RATIO = 1


def dispersion():
    """Dispersion relation of the grating: real parts (ordinate) and imaginary
    parts (color) of the normalized eigenfrequencies as functions of the Bloch
    wavenumber "alpha", with NEP-E (horizontal dashes) and PEP-h (vertical
    dashes), as in Fig. 5 of the paper. The PML modes (in gray) are those
    whose field lies mostly in the PMLs; the folded light line is dashed. The
    study takes about 2 minutes.

    As in the paper: the fundamental band lies below the light line, for
    "alpha a / Pi > 0.45", and flattens towards 0.27 at the edge of the zone;
    a flat band at 0.31, more lossy ("Im[Omega]" about -0.04), ends at the
    light line; another one lies at 0.50. On these bands, the electric and
    magnetic formulations agree. Above 0.55, the bands accumulate towards the
    frequencies where "eps_1" lies in the critical interval of the corners,
    where both formulations fail, differently (see the .pro file). The PML
    modes follow the folded light line, as in photonics tutorial P04.

    The criterion of the norms is enough here: the eigenfrequencies of the
    modes it selects as QNMs do not change when the stretching of the PMLs is
    doubled ("pml_sigma = 2"), apart from the accumulation near the critical
    interval, whereas those of the PML modes do (the first criterion of the
    paper, which doubles the cost)."""
    fig, ax = plt.subplots(figsize=(10, 6))
    for f, marker in ((2, "_"), (4, "|")):
        for a in ALPHAS:
            t = time.time()
            run(alpha_norm=a, formulation=f, **DISPERSION)
            omega = read("freq_norm")
            ratio = read("norm_pml").real / read("norm_phys").real
            qnm = ratio < PML_RATIO
            print(f"{FORMULATIONS[f]}, alpha a / Pi = {a:.2f}: {len(omega)} "
                  f"eigenvalues, {np.sum(qnm)} QNMs ({time.time() - t:.1f} s)",
                  flush=True)
            ax.scatter(np.full(np.sum(~qnm), a), omega[~qnm].real,
                       marker=marker, s=60, c="0.75", lw=1)
            sc = ax.scatter(np.full(np.sum(qnm), a), omega[qnm].real,
                            marker=marker, s=80, c=omega[qnm].imag,
                            cmap="jet", vmin=-0.1, vmax=0, lw=1.5)
    # Folded light line, "Omega = |alpha a / (2 Pi) + m| / n_bg" for the
    # default background (vacuum):
    a = np.linspace(0, 1, 101)
    for m in (-2, -1, 0, 1):
        ax.plot(a, np.abs(a / 2 + m), "k--", lw=1.5,
                label="light line" if m == 0 else None)
    for f, marker in ((2, "_"), (4, "|")):
        ax.scatter([], [], marker=marker, c="r", s=80,
                   label=f"QNMs, {FORMULATIONS[f]}")
        ax.scatter([], [], marker=marker, c="0.75", s=60,
                   label=f"PML modes, {FORMULATIONS[f]}")
    fig.colorbar(sc, ax=ax, label=r"Im($\Omega$)")
    ax.set_xlim(0, 1)
    ax.set_ylim(0, 0.8)
    ax.set_xlabel(r"normalized Bloch wavenumber $\alpha a / \pi$")
    ax.set_ylabel(r"Re($\Omega$) = Re($\omega$) $a / (2 \pi c)$")
    ax.legend(fontsize="small", loc="upper left")
    fig.tight_layout()
    fig.savefig("fig_dispersion.png", dpi=150)


# The code below is executed when the file is run as a script (see the driver of
# photonics tutorial P01):
if __name__ == "__main__":
    if len(sys.argv) > 1:
        study = sys.argv[1]
    else:
        study = "all"

    if study in ("convergence", "all"):
        convergence()
    if study in ("dispersion", "all"):
        dispersion()
    if study not in ("convergence", "dispersion", "all"):
        sys.exit("usage: python qnm_dispersive_grating_2D_driver.py "
                 "[convergence|dispersion] [-setnumber name value ...]")

    # Display the figures (they are also saved as PNG files):
    plt.show()
