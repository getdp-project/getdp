# Python driver for photonics tutorial P08 (QNMs of a 2D dielectric cylinder,
# PMLs, symmetries).
#
# See the driver of photonics tutorial P04 for QNMs and PML modes, and that of
# photonics tutorial P03 for the Mie coefficients of the cylinder, whose
# denominator gives the exact QNMs (see "exact_qnms" below). Three studies are
# implemented:
#
#   symmetries   eigenfrequencies of the full domain and of its 4 quarters
#                (cylindrical PML), with the exact QNMs;
#   pml          eigenfrequencies with the Cartesian and the cylindrical PMLs,
#                with the exact QNMs: the QNMs do not depend on the PMLs, the
#                PML modes do;
#   convergence  relative error on the QNMs as a function of the number of
#                elements per wavelength, for finite element orders 1 to 3.
#
# Usage:
#
#   python qnm_PML_2D_driver.py  (all studies)
#   python qnm_PML_2D_driver.py symmetries
#   python qnm_PML_2D_driver.py pml
#   python qnm_PML_2D_driver.py convergence
#
# The driver must be launched from the directory containing the model files.
# Additional ONELAB parameters can be given after the name of the study, and are
# passed on to Gmsh and GetDP, e.g.:
#
#   python qnm_PML_2D_driver.py pml -setnumber polarization 1
#
# Requirements: Python 3 with numpy, scipy and matplotlib.

import os
import shutil
import subprocess
import sys
import warnings

import matplotlib.pyplot as plt
import numpy as np
from scipy.optimize import root
from scipy.special import h1vp, hankel1, jv, jvp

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

MODEL = "qnm_PML_2D"

# Results written by the PostOperation "Modes_and_Eigenvalues" and read by this
# driver:
RESULTS = ("freq_norm", "params")

# ONELAB parameters given on the command line after the name of the study:
ONELAB_PARAMS = sys.argv[2:]

# Verbosity of Gmsh and GetDP, from 0 (silent) to larger values for more
# output (see the driver of photonics tutorial P01):
GMSH_VERBOSITY = 0
GETDP_VERBOSITY = 0

# Highest normalized frequency shown in the figures, above the default target
# 0.3 of the eigensolver:
F_MAX = 0.42


def run(**params):
    """Mesh the geometry and solve the eigenvalue problem, with the given ONELAB
    parameters, e.g. run(symmetry=2, bc_axis_x=1)."""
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
    names = ("r_scat", "epsr_bg", "epsr_scat_re", "epsr_scat_im",
             "polarization", "pml_type", "symmetry", "bc_axis_x", "bc_axis_y",
             "pml_sigma")
    # "zip" and "dict": see the driver of photonics tutorial P03.
    return dict(zip(names, np.loadtxt("params.txt").ravel()))


def mie_denominator(z, n, p):
    """Denominator of the Mie coefficients of the cylinder (see the driver of
    photonics tutorial P03), as a function of "z = k0 r_scat" (complex), and
    normalized so that its modulus is of order 1 at a root. The QNMs of angular
    order "n" are its roots (see the .pro file)."""
    n_b = np.sqrt(p["epsr_bg"])
    n_s = np.sqrt(complex(p["epsr_scat_re"], p["epsr_scat_im"]))
    if p["polarization"] == 0:
        xi_b, xi_s = 1, 1
    else:
        xi_b, xi_s = 1 / n_b**2, 1 / n_s**2
    x, xs = z * n_b, z * n_s
    term_1 = xi_b * x * jv(n, xs) * h1vp(n, x)
    term_2 = xi_s * xs * jvp(n, xs) * hankel1(n, x)
    return (term_1 - term_2) / (abs(term_1) + abs(term_2))


def exact_qnms(p, f_min, f_max, n_max=10):
    """Exact QNMs of the cylinder of angular orders "n = 0, ..., n_max", as a
    list of (n, f), with "f = k0 r_scat / (2 Pi)" the complex normalized
    frequency, such that "f_min < Re f < f_max" and "-0.05 < Im f < 0" (quality
    factors above about 2). The roots of the Mie denominator are found with a
    Newton method started from a grid of points of the complex plane."""
    qnms = []
    # The Newton iterations may wander where the Bessel functions overflow:
    # the warnings are not informative, only the converged roots are kept.
    with warnings.catch_warnings(), np.errstate(all="ignore"):
        warnings.simplefilter("ignore")
        for n in range(n_max + 1):
            def equation(v):
                d = mie_denominator(v[0] + 1j * v[1], n, p)
                return [d.real, d.imag]
            for re_z in np.linspace(2 * np.pi * f_min, 2 * np.pi * f_max, 40):
                for im_z in (-0.01, -0.05, -0.2, -0.5):
                    sol = root(equation, [re_z, im_z], tol=1e-13)
                    z = sol.x[0] + 1j * sol.x[1]
                    f = z / (2 * np.pi)
                    if (sol.success and abs(mie_denominator(z, n, p)) < 1e-9
                            and f_min < f.real < f_max and -0.05 < f.imag < 0
                            and all(abs(f - g) > 1e-7
                                    for m, g in qnms if m == n)):
                        qnms.append((n, f))
    return qnms


def plot(spectra, exact, filename):
    """Eigenfrequencies in the complex plane of the normalized frequency, as a
    list of (label, marker, array), with the exact QNMs (array)."""
    fig, ax = plt.subplots()
    for label, marker, f in spectra:
        ax.plot(f.real, f.imag, marker, mfc="none", label=label)
    ax.plot(exact.real, exact.imag, "k+", ms=12, label="exact QNMs")
    ax.set_xlim(0, F_MAX)
    ax.set_ylim(-0.15, 0.005)
    ax.set_xlabel(r"$\mathrm{Re}[\omega r_\mathrm{scat} / (2 \pi c)]$")
    ax.set_ylabel(r"$\mathrm{Im}[\omega r_\mathrm{scat} / (2 \pi c)]$")
    ax.legend(fontsize="small")
    fig.savefig(filename, dpi=150)


def symmetries():
    """Eigenfrequencies of the full domain and of its 4 quarters (cylindrical
    PML), with the exact QNMs. The 4 quarters, with a Dirichlet ("D", odd field)
    or a Neumann ("N", even field) condition on each axis, give together the
    eigenfrequencies of the full domain, with eigenvalue problems about 4 times
    smaller (see the .pro file). A QNM of angular order "n > 0" is a double
    eigenvalue of the full domain ("cos(n phi)" and "sin(n phi)"), and is found
    in two of the quarters. The quarters "DN" and "ND" have the same
    eigenvalues, the problem being also symmetric under the exchange of x and
    y. Each QNM of order "n > 0" appears in two quarters with the same
    eigenvalue, "n" odd in DN and ND, "n" even in DD and NN (the rotational
    invariance of the cylinder, see the .pro file): each quarter has its own
    marker, so that coinciding eigenvalues remain visible (a star for DN and
    ND, a crossed square for DD and NN). The eigenvalues near the origin are
    PML modes."""
    print("full domain")
    run(pml_type=1, symmetry=0, Neig=30)
    spectra = [("full domain", "ko", read_eigenvalues())]
    markers = {"DD": "s", "DN": "^", "ND": "v", "NN": "x"}
    for bcx in (0, 1):
        for bcy in (0, 1):
            bc = "DN"[bcx] + "DN"[bcy]
            print("quarter " + bc)
            run(pml_type=1, symmetry=2, bc_axis_x=bcx, bc_axis_y=bcy, Neig=30)
            spectra.append(("quarter " + bc, markers[bc], read_eigenvalues()))
    exact = np.array([f for n, f in exact_qnms(read_params(), 0, F_MAX)])
    plot(spectra, exact, "fig_symmetries.png")


def pml():
    """Eigenfrequencies of the quarter "NN" with the Cartesian PMLs and with the
    cylindrical PML, with the exact QNMs of even angular order "n" (the modes
    "cos(n phi)", even with respect to both axes, those of the quarter "NN").
    The QNMs do not depend on the PMLs, whereas the PML modes, near the origin,
    do (see photonics tutorial P04)."""
    spectra = []
    for pml_type, label, marker in ((0, "Cartesian PMLs", "o"),
                                    (1, "cylindrical PML", "x")):
        print(label)
        run(pml_type=pml_type, symmetry=2, bc_axis_x=1, bc_axis_y=1, Neig=30)
        spectra.append((label, marker, read_eigenvalues()))
    exact = np.array([f for n, f in exact_qnms(read_params(), 0, F_MAX)
                      if n % 2 == 0])
    plot(spectra, exact, "fig_pml.png")


def convergence():
    """Largest relative error on the QNMs of the quarter "NN" (see the study
    "pml") with normalized frequencies between 0.15 and 0.42, as a function of
    the number of elements per wavelength, for finite element orders 1 to 3
    (curved elements, Cartesian PMLs). The eigenfrequencies converge as "h^2p"
    with elements of order "p" (expected slopes: 2, 4 and 6); the error of the
    PMLs, a few 1e-11 (see the _common.pro file), remains below. The slopes are
    estimated from the three finest meshes whose error is above 1e-9."""
    nb_elem = np.array([4, 6, 8, 12, 16])
    exact = None
    fig, ax = plt.subplots()
    for order in (1, 2, 3):
        err = []
        for n in nb_elem:
            print(f"order = {order}, nb_elem_wl = {n}")
            run(symmetry=2, bc_axis_x=1, bc_axis_y=1, FE_order=order,
                nb_elem_wl=n, Neig=30)
            if exact is None:
                exact = [f for m, f in exact_qnms(read_params(), 0.15, F_MAX)
                         if m % 2 == 0]
            f = read_eigenvalues()
            err.append(max(np.min(np.abs(f - fe)) / abs(fe) for fe in exact))
        err = np.array(err)
        k = np.flatnonzero(err > 1e-9)[-3:]
        slope = -np.polyfit(np.log(nb_elem[k]), np.log(err[k]), 1)[0]
        ax.loglog(nb_elem, err, "o-",
                  label=f"order {order} (slope {slope:.1f}, expected {2 * order})")
    ax.set_xlabel("number of elements per wavelength")
    ax.set_ylabel("relative error on the QNMs")
    ax.legend()
    fig.savefig("fig_convergence.png", dpi=150)


# The code below is executed when the file is run as a script (see the driver of
# photonics tutorial P01):
if __name__ == "__main__":
    if len(sys.argv) > 1:
        study = sys.argv[1]
    else:
        study = "all"

    if study == "symmetries":
        symmetries()
    elif study == "pml":
        pml()
    elif study == "convergence":
        convergence()
    elif study == "all":
        symmetries()
        pml()
        convergence()
    else:
        sys.exit("usage: python qnm_PML_2D_driver.py "
                 "[symmetries|pml|convergence] [-setnumber name value ...]")

    # Display the figures (they are also saved as PNG files):
    plt.show()
