# Python driver for photonics tutorial P04 (quasi-normal modes of a 1D slab).
#
# See the driver of photonics tutorial P01 for an introduction to drivers. Two
# studies are implemented:
#
#   spectrum     eigenfrequencies in the complex plane, computed with the exact
#                Robin condition and with PMLs of increasing stretching,
#                compared with the exact QNMs: the QNMs do not depend on the
#                truncation, whereas the PML modes move with the stretching;
#   convergence  relative error on the first QNMs (exact Robin condition) as a
#                function of the number of elements per wavelength, for finite
#                element orders 1 to 3.
#
# Usage:
#
#   python qnm_slab_ABC_PML_1D_driver.py  (both studies)
#   python qnm_slab_ABC_PML_1D_driver.py spectrum
#   python qnm_slab_ABC_PML_1D_driver.py convergence
#
# The driver must be launched from the directory containing the model files.
# Additional ONELAB parameters can be given after the name of the study, and are
# passed on to Gmsh and GetDP, e.g.:
#
#   python qnm_slab_ABC_PML_1D_driver.py spectrum -setnumber epsr_slab_re 9
#
# Requirements: Python 3 with numpy and matplotlib.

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

MODEL = "qnm_slab_ABC_PML_1D"

# Results written by the PostOperation "Modes_and_Eigenvalues" and read by this
# driver:
RESULTS = ("freq_norm", "params")

# ONELAB parameters given on the command line after the name of the study:
ONELAB_PARAMS = sys.argv[2:]

# Verbosity of Gmsh and GetDP, from 0 (silent) to larger values for more
# output (see the driver of photonics tutorial P01):
GMSH_VERBOSITY = 0
GETDP_VERBOSITY = 0


def run(**params):
    """Mesh the geometry and solve the eigenvalue problem, with the given ONELAB
    parameters, e.g. run(truncation=0, FE_order=3)."""
    args = list(ONELAB_PARAMS)
    for name, value in params.items():
        args += ["-setnumber", name, str(value)]
    for name in RESULTS:
        if os.path.exists(name + ".txt"):
            os.remove(name + ".txt")
    getdp_mode.run([GMSH, MODEL + ".geo", "-1", "-v",
                    str(GMSH_VERBOSITY)] + args, check=True)
    getdp_mode.run([GETDP, MODEL + ".pro", "-solve", "Wav_Eig", "-pos",
                    "Modes_and_Eigenvalues", "-slepc", "-v",
                    str(GETDP_VERBOSITY)] + args, check=True)


def read_eigenvalues():
    """Normalized eigenfrequencies printed by GetDP in "freq_norm.txt" (one line
    per eigenmode, "time real_part imaginary_part"), as complex numbers."""
    if not os.path.exists("freq_norm.txt"):
        sys.exit(f"GetDP did not write freq_norm.txt: check the PostOperation "
                 f"in {MODEL}.pro")
    data = np.loadtxt("freq_norm.txt", ndmin=2)
    return data[:, 1] + 1j * data[:, 2]


def read_params():
    """Parameters of the last run (written by GetDP in "params.txt")."""
    names = ("thick_slab", "epsr_bg", "epsr_slab_re", "epsr_slab_im",
             "truncation", "pml_sigma")
    # "zip" and "dict": see the driver of photonics tutorial P03.
    return dict(zip(names, np.loadtxt("params.txt").ravel()))


def exact_qnms(p, m_max):
    """Normalized eigenfrequencies of the QNMs "k0 n_s L = m Pi + i ln(r)", for
    m = 0, ..., m_max (see the .pro file); also valid for a lossy slab, with
    complex "n_s" and "r"."""
    n_s = np.sqrt(complex(p["epsr_slab_re"], p["epsr_slab_im"]))
    n_b = np.sqrt(p["epsr_bg"])
    r = (n_s - n_b) / (n_s + n_b)
    m = np.arange(m_max + 1)
    k0_L = (m * np.pi + 1j * np.log(r)) / n_s
    return k0_L / (2 * np.pi)


def spectrum():
    """Eigenfrequencies in the complex plane: exact Robin condition, PMLs with
    stretchings "s = 1 + i sigma", and exact QNMs. The PML modes lie roughly
    along the half-line of angle "-arctan(sigma)" (the continuous spectrum,
    rotated by the stretching), and move with "sigma"; the QNMs do not. The
    PML modes are all the more numerous as the PML is thick: 50 eigenvalues are
    computed to reach the QNMs beyond them."""
    fig, ax = plt.subplots()
    run(truncation=0, Neig=12)
    f = read_eigenvalues()
    ax.plot(f.real, f.imag, "ko", mfc="none", ms=10, label="exact Robin condition")
    for sigma, color in ((1, "C0"), (2, "C1"), (4, "C2")):
        print(f"PML, sigma = {sigma}")
        run(truncation=1, pml_sigma=sigma, Neig=50)
        f = read_eigenvalues()
        ax.plot(f.real, f.imag, "x", color=color, label=rf"PML, $\sigma = {sigma}$")
        t = np.linspace(0, 2, 2)
        ax.plot(t, -sigma * t, ":", color=color, lw=0.8)
    p = read_params()
    f_exact = exact_qnms(p, 12)
    ax.plot(f_exact.real, f_exact.imag, "k+", ms=12, label="exact QNMs")
    ax.set_xlim(-0.05, 2)
    ax.set_ylim(-0.6, 0.05)
    ax.set_xlabel(r"$\mathrm{Re}(\omega L / (2 \pi c))$")
    ax.set_ylabel(r"$\mathrm{Im}(\omega L / (2 \pi c))$")
    ax.legend(loc="lower right")
    fig.savefig("fig_spectrum.png", dpi=150)


def convergence():
    """Relative error on the QNMs m = 1 to 4 (exact Robin condition, i.e.
    without any truncation error) as a function of the number of elements per
    wavelength, for orders 1 to 3. As for the eigenvalues of photonics tutorial
    P02, the expected slope is "2 p"."""
    nb_elem = np.array([3, 4, 6, 8, 12, 16, 24])
    fig, ax = plt.subplots()
    for order in (1, 2, 3):
        err = []
        for n in nb_elem:
            print(f"order = {order}, nb_elem_wl = {n}")
            run(truncation=0, nb_elem_wl=n, FE_order=order, Neig=10)
            f = read_eigenvalues()
            f_exact = exact_qnms(read_params(), 4)[1:]
            # Relative error on each exact QNM, with the closest computed one:
            e = [np.min(np.abs(f - fe)) / np.abs(fe) for fe in f_exact]
            err.append(max(e))
        err = np.array(err)
        ok = np.flatnonzero(err > 1e-10)
        i, j = ok[-2], ok[-1]
        slope = -np.log(err[i] / err[j]) / np.log(nb_elem[i] / nb_elem[j])
        ax.loglog(nb_elem, err, "o-",
                  label=f"order {order} (slope {slope:.2f}, expected {2 * order})")
    ax.set_xlabel("number of elements per wavelength")
    ax.set_ylabel("relative error on the QNMs $m = 1$ to 4")
    ax.legend()
    fig.savefig("fig_convergence.png", dpi=150)


# The code below is executed when the file is run as a script (see the driver of
# photonics tutorial P01):
if __name__ == "__main__":
    if len(sys.argv) > 1:
        study = sys.argv[1]
    else:
        study = "all"

    if study == "spectrum":
        spectrum()
    elif study == "convergence":
        convergence()
    elif study == "all":
        spectrum()
        convergence()
    else:
        sys.exit("usage: python qnm_slab_ABC_PML_1D_driver.py [spectrum|convergence] "
                 "[-setnumber name value ...]")

    # Display the figures (they are also saved as PNG files):
    plt.show()
