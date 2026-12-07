# Python driver for photonics tutorial P02 (1D photonic crystal).
#
# See the driver of photonics tutorial P01 for an introduction to drivers. Two
# studies are implemented here:
#
#   bands        band diagram: normalized frequencies of the eigenmodes as
#                functions of the Bloch wavenumber, compared with the analytical
#                dispersion relation;
#   convergence  relative error on the eigenvalues as a function of the element
#                size, for finite element orders 1 to 3.
#
# Usage:
#
#   python modes_photonic_crystal_1D_driver.py  (both studies)
#   python modes_photonic_crystal_1D_driver.py bands
#   python modes_photonic_crystal_1D_driver.py convergence
#
# The driver must be launched from the directory containing the model files.
# Additional ONELAB parameters can be given "ONELAB-style" after the name of
# the study, and are passed on to Gmsh and GetDP, e.g. to reproduce Fig. 5
# p. 51 of J. D. Joannopoulos et al., "Photonic Crystals: Molding the Flow of
# Light" (the backslashes continue the command on the next line):
#
#   python modes_photonic_crystal_1D_driver.py bands -setnumber epsr_a 1 \
#     -setnumber epsr_b 13 -setnumber thick_a 800 -setnumber thick_b 200 \
#     -setnumber Neig 4
#
# Requirements: Python 3 with numpy, scipy and matplotlib.

import os
import shutil
import subprocess
import sys

import matplotlib.pyplot as plt
import numpy as np
from scipy.optimize import brentq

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

MODEL = "modes_photonic_crystal_1D"

# Results written by the PostOperation "Modes_and_Eigenvalues" and read by this
# driver:
RESULTS = ("freq_norm", "h_b", "params")

# ONELAB parameters given on the command line after the name of the study:
ONELAB_PARAMS = sys.argv[2:]

# Verbosity of Gmsh and GetDP, from 0 (silent) to larger values for more
# output (see the driver of photonics tutorial P01):
GMSH_VERBOSITY = 0
GETDP_VERBOSITY = 0


def run(**params):
    """Mesh the geometry and solve the eigenvalue problem, with the given ONELAB
    parameters, e.g. run(k_bloch_norm=0.5, FE_order=3)."""
    args = list(ONELAB_PARAMS)
    for name, value in params.items():
        args += ["-setnumber", name, str(value)]
    for name in RESULTS:
        if os.path.exists(name + ".txt"):
            os.remove(name + ".txt")
    # "-slepc": use SLEPc as eigensolver (see the end of the .pro file):
    getdp_mode.run([GMSH, MODEL + ".geo", "-1", "-v",
                    str(GMSH_VERBOSITY)] + args, check=True)
    getdp_mode.run([GETDP, MODEL + ".pro", "-solve", "Wav_Eig", "-pos",
                    "Modes_and_Eigenvalues", "-slepc", "-v",
                    str(GETDP_VERBOSITY)] + args, check=True)


def read(name):
    """Read the values printed by GetDP with "Format Table" in "name.txt": one
    line per eigenmode, "time real_part imaginary_part". We return the real
    parts, as an array."""
    if not os.path.exists(name + ".txt"):
        sys.exit(f"GetDP did not write {name}.txt: check the PostOperation "
                 f"in {MODEL}.pro")
    return np.loadtxt(name + ".txt", ndmin=2)[:, 1]


def read_params():
    """Parameters of the last run (written by GetDP in "params.txt"), used for
    the analytical reference."""
    thick_a, thick_b, epsr_a, epsr_b, k_bloch_norm = np.loadtxt("params.txt")
    return dict(thick_a=thick_a, thick_b=thick_b, epsr_a=epsr_a,
                epsr_b=epsr_b, k_bloch_norm=k_bloch_norm)


def reference_dispersion(k0, p):
    """Right-hand side of the dispersion relation of the 1D photonic crystal,
    written as "cos(kB d) = reference_dispersion(k0)" (in the .pro file,
    "reference_residual[]" is the difference between both sides, which vanishes
    at the eigenvalues)."""
    n_a, n_b = np.sqrt(p["epsr_a"]), np.sqrt(p["epsr_b"])
    phi_a, phi_b = n_a * k0 * p["thick_a"], n_b * k0 * p["thick_b"]
    return (np.cos(phi_a) * np.cos(phi_b)
            - 0.5 * (n_a / n_b + n_b / n_a) * np.sin(phi_a) * np.sin(phi_b))


def exact_eigenvalues(p, k0_max):
    """Roots "k0" in (0, k0_max] of the dispersion relation for the Bloch
    wavenumber of "p": sign changes on a fine grid, refined with brentq. The
    tolerances of brentq are tightened to machine precision: its default
    absolute tolerance (2e-12) would limit the accuracy of the reference to
    about 1e-11 in relative terms, above the error of the finest meshes."""
    cos_kd = np.cos(p["k_bloch_norm"] * np.pi)
    f = lambda k0: reference_dispersion(k0, p) - cos_kd
    k0 = np.linspace(k0_max * 1e-6, k0_max, 200000)
    v = f(k0)
    roots = [brentq(f, k0[i], k0[i + 1], xtol=1e-20, rtol=1e-15)
             for i in range(len(k0) - 1) if v[i] * v[i + 1] < 0]
    return np.array(roots)


def bands():
    """Band diagram: for each Bloch wavenumber, the normalized frequencies of
    the eigenmodes (FEM, dots), compared with the analytical bands (lines);
    the band gaps are shaded."""
    k_bloch_norms = np.linspace(0, 1, 21)
    fig, ax = plt.subplots()
    f_max = 0
    for kbn in k_bloch_norms:
        print(f"k_bloch_norm = {kbn:.2f}")
        run(k_bloch_norm=kbn)
        f = read("freq_norm")
        ax.plot([kbn] * len(f), f, "o", color="C0", mfc="none",
                label="FEM" if kbn == 0 else None)
        f_max = max(f_max, f.max())

    # Analytical bands: for each normalized frequency, the normalized Bloch
    # wavenumber is "arccos(reference_dispersion(k0)) / Pi", where
    # "|reference_dispersion(k0)| <= 1"; in the band gaps
    # ("|reference_dispersion(k0)| > 1"), there is no real Bloch wavenumber:
    p = read_params()
    period = p["thick_a"] + p["thick_b"]
    f = np.linspace(0, 1.02 * f_max, 20001)
    r = reference_dispersion(2 * np.pi * f / period, p)
    in_band = np.abs(r) <= 1
    kbn = np.full_like(f, np.nan)
    kbn[in_band] = np.arccos(r[in_band]) / np.pi
    ax.plot(kbn, f, "k-", lw=1, label="analytical")
    # Shade the band gaps:
    edges = np.flatnonzero(np.diff(in_band.astype(int)))
    starts = [0] if not in_band[0] else []
    for i in edges:
        if in_band[i]:
            starts.append(i + 1)
        else:
            ax.axhspan(f[starts.pop()], f[i], color="0.85", zorder=0)
    ax.set_xlim(0, 1)
    ax.set_ylim(0, 1.02 * f_max)
    ax.set_xlabel(r"normalized Bloch wavenumber $k_\mathrm{B} d / \pi$")
    ax.set_ylabel(r"normalized frequency $\omega d / (2 \pi c)$")
    ax.legend(loc="lower center", bbox_to_anchor=(0.5, 1), ncol=2,
              frameon=False)
    fig.tight_layout()
    fig.savefig("fig_bands.png", dpi=150)


def convergence():
    """Relative error on the first eigenvalues as a function of the element
    size, for finite element orders 1 to 3, at a fixed Bloch wavenumber.

    The error is the largest relative error on the first "nb_modes" eigenvalues,
    compared with the exact roots of the dispersion relation. It is plotted
    against the element size "h" in layer B, computed by GetDP (as in
    photonics tutorial P01). The slopes are estimated from the two finest
    meshes whose error is above round-off (about 1e-13 here)."""
    k_bloch_norm = 0.5
    nb_modes = 4
    nb_elem = [4, 8, 12, 16, 24]
    fig, ax = plt.subplots()
    exact = None
    for order in (1, 2, 3):
        h, err = [], []
        for n in nb_elem:
            print(f"order = {order}, nb_elem_wl = {n}")
            run(k_bloch_norm=k_bloch_norm, nb_elem_wl=n, FE_order=order)
            f_fem = np.sort(read("freq_norm"))[:nb_modes]
            if exact is None:
                p = read_params()
                period = p["thick_a"] + p["thick_b"]
                k0_max = 2 * np.pi * 1.5 * f_fem[-1] / period
                exact = exact_eigenvalues(p, k0_max)[:nb_modes]
                exact = exact * period / (2 * np.pi)
            h.append(read("h_b")[0])
            err.append(np.max(np.abs(f_fem - exact) / exact))
        h, err = np.array(h), np.array(err)
        filter = np.flatnonzero(err > 1e-13)
        i, j = filter[-2], filter[-1]
        slope = np.log(err[i] / err[j]) / np.log(h[i] / h[j])
        ax.loglog(h, err, "o-",
                  label=f"order {order} (slope {slope:.2f}, expected {2 * order})")
    ax.set_xlabel("element size in layer B $h$ [nm]")
    ax.set_ylabel(f"relative error on the first {nb_modes} eigenvalues")
    ax.legend()
    fig.savefig("fig_convergence.png", dpi=150)


# The code below is executed when the file is run as a script (see the driver of
# photonics tutorial P01):
if __name__ == "__main__":
    if len(sys.argv) > 1:
        study = sys.argv[1]
    else:
        study = "all"

    if study == "bands":
        bands()
    elif study == "convergence":
        convergence()
    elif study == "all":
        bands()
        convergence()
    else:
        sys.exit("usage: python modes_photonic_crystal_1D_driver.py [bands|convergence] "
                 "[-setnumber name value ...]")

    plt.show()
