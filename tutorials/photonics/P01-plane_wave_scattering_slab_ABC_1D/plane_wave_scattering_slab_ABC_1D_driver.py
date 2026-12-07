# Python driver for photonics tutorial P01 (slab, exact Robin boundary
# condition).
#
# The GetDP tutorials run each model once, interactively or from the command
# line. Most studies in photonics require many runs: a spectrum is a sweep over
# the wavelength, a convergence study a sweep over the mesh size and the finite
# element order, and so on.
#
# Such sweeps can be done from within ONELAB, without writing any code: in the
# Gmsh graphical interface, the "Loop" button next to a parameter in the left
# panel runs the model for all the values of that parameter between its "Min"
# and "Max", with increment "Step" (as defined in
# "plane_wave_scattering_slab_ABC_1D_common.pro"). The values sent back by GetDP
# with "SendToServer" (here in "7Efficiencies") can then be plotted against
# the swept parameter with the graph buttons next to them (see GetDP tutorial 9
# for an example).
#
# The same can be done in a script, which gives full control over the runs and
# the plots: any sequence of parameter values, several nested sweeps, any
# processing of the results. We use Python here, and simply call Gmsh and GetDP
# as command-line programs, as in the "Running the tutorial" section of the
# README. Each ONELAB parameter defined with "DefineConstant" can be overridden
# on the command line with "-setnumber name value"; the results are read back
# from the text files written by the PostOperation.
#
# Three typical cases are implemented here as a demo: a spectrum (energy
# quantities as a function of wavelength) and two convergence studies, one in
# the mesh size and one in the finite element order.
#
# Usage:
#
#   python plane_wave_scattering_slab_ABC_1D_driver.py
#   python plane_wave_scattering_slab_ABC_1D_driver.py spectrum
#   python plane_wave_scattering_slab_ABC_1D_driver.py convergence
#   python plane_wave_scattering_slab_ABC_1D_driver.py orders
#
# The driver must be launched from the directory containing the model files.
# Additional ONELAB parameters can be given after the name of the study, and are
# passed on to Gmsh and GetDP, e.g.:
#
#  - spectrum of a lossless glass slab (permittivity 2.25), 1000 nm thick (the
#    backslashes continue the command on the next line):
#      python plane_wave_scattering_slab_ABC_1D_driver.py spectrum \
#        -setnumber epsr_slab_re 2.25 -setnumber epsr_slab_im 0 \
#        -setnumber thick_slab 1000
#
#  - convergence with the total field formulation (the default is the scattered
#    field formulation, with "FLAG_TOTAL = 0"):
#      python plane_wave_scattering_slab_ABC_1D_driver.py convergence \
#        -setnumber FLAG_TOTAL 1
#
#  - To illustrate the fact that the energy balance can be satisfied to
#    round-off with an obviously wrong field (see .pro file)
#      python plane_wave_scattering_slab_ABC_1D_driver.py spectrum \
#        -setnumber FLAG_TOTAL 1 -setnumber nb_elem_wl 3 -setnumber FE_order 1
#    with the analytical curves.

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
# installation (here, Gmsh installed in the Applications folder on macOS):
GMSH = "/Applications/Gmsh.app/Contents/MacOS/gmsh"
GETDP = "/Applications/Gmsh.app/Contents/MacOS/getdp"
# If the executables are in your PATH (i.e. if "gmsh" and "getdp" can be
# launched from a terminal by their names alone), the names are enough:
#
#   GMSH = "gmsh"
#   GETDP = "getdp"
#
# Otherwise, give the full paths to the executables, for example:
#
#   - on Windows (the "r" before the string tells Python to read the backslashes
#     literally; forward slashes "C:/Users/..." also work):
#       GMSH = r"C:\Users\me\Desktop\onelab-Windows64\gmsh.exe"
#       GETDP = r"C:\Users\me\Desktop\onelab-Windows64\getdp.exe"
#   - on Linux:
#       GMSH = "/home/me/onelab-Linux64/gmsh"
#       GETDP = "/home/me/onelab-Linux64/getdp"
#   - on macOS, with Gmsh installed in the Applications folder:
#       GMSH = "/Applications/Gmsh.app/Contents/MacOS/gmsh"
#       GETDP = "/Applications/Gmsh.app/Contents/MacOS/getdp"

# check if GMSH and GETDP are found
# (with GETDP_MODE, ../tests/getdp_mode.py runs its own Gmsh and GetDP)
for exe in (GMSH, GETDP):
    if not getdp_mode.MODE and shutil.which(exe) is None:
        sys.exit(f"Cannot run '{exe}': check GMSH and GETDP paths at the top of "
                 f"{os.path.basename(__file__)}")

MODEL = "plane_wave_scattering_slab_ABC_1D"

# Global values written by the PostOperation "Map_and_Energy" and read by this
# driver:
RESULTS = ("R", "R_ana", "T", "T_ana", "A", "err_L2", "h_slab")

# ONELAB parameters given on the command line after the name of the study:
ONELAB_PARAMS = sys.argv[2:]

# We can tune the verbosity of Gmsh and GetDP (from 0 = silent to larger values
# for more output, see the documentation of each program), passed on the
# command line built in the run() function:
GMSH_VERBOSITY = 0
GETDP_VERBOSITY = 0


def run(**params):
    """Mesh the geometry and solve the problem, with the given ONELAB
    parameters, e.g. run(lambda0=600, FE_order=3)."""
    # Gmsh and GetDP both read "plane_wave_scattering_slab_ABC_1D_common.pro":
    # the same parameters must be passed to both. The swept parameters come
    # last, so that they take precedence over ONELAB_PARAMS:
    args = list(ONELAB_PARAMS)
    for name, value in params.items():
        args += ["-setnumber", name, str(value)]
    # Remove the results of the previous run, so that a result that GetDP fails
    # to write is reported by "read()" instead of being silently read from an
    # old file:
    for name in RESULTS:
        if os.path.exists(name + ".txt"):
            os.remove(name + ".txt")
    # "check=True" stops the script if Gmsh or GetDP fails:
    getdp_mode.run([GMSH, MODEL + ".geo", "-1", "-v",
                    str(GMSH_VERBOSITY)] + args, check=True)
    getdp_mode.run([GETDP, MODEL + ".pro", "-solve", "Wav", "-pos",
                    "Map_and_Energy", "-v", str(GETDP_VERBOSITY)] + args,
                   check=True)


def read(name):
    """Read a global value printed by GetDP with "Format Table" in "name.txt".
    The file contains one line, "0 real_part imaginary_part" (the "0" is the
    time step, unused here): we return the real part, in the next-to-last
    column. (The values printed at a point with "Format ValueOnly", in later
    tutorials, have no time step: the real part is also the next-to-last
    column.)"""
    if not os.path.exists(name + ".txt"):
        sys.exit(f"GetDP did not write {name}.txt: check the PostOperation "
                 f"in {MODEL}.pro")
    return np.loadtxt(name + ".txt", ndmin=2)[0, -2]


def spectrum():
    """Reflection, transmission and absorption as functions of the wavelength,
    compared with the analytical solution.

    The energy balance R + T + A is also plotted. R, T and A are computed from
    the FEM solution on distinct parts of the domain (the left boundary, the
    right boundary and the slab), and their sum should be 1. With the scattered
    field formulation (default), this holds up to the discretization error. With
    the total field formulation, it holds exactly, whatever the mesh (see the
    comments on the energy balance in "plane_wave_scattering_slab_ABC_1D.pro"):
    the energy balance is a necessary condition, not a measure of accuracy."""
    wavelengths = np.linspace(300, 750, 46)
    keys = ("R", "R_ana", "T", "T_ana", "A")
    res = {key: [] for key in keys}
    for wl in wavelengths:
        print(f"wavelength = {wl:.1f} nm")
        run(lambda0=wl)
        for key in keys:
            res[key].append(read(key))
    res = {key: np.array(val) for key, val in res.items()}

    fig, axs = plt.subplots(nrows=1, ncols=2, figsize=(12, 4))
    # Loop over pairs: at the first pass "key" is "R" and "color" is "C0", at
    # the second pass "key" is "T" and "color" is "C1". This is the same as
    # writing the two calls to "plot" one after the other, with the values
    # written out:
    for key, color in (("R", "C0"), ("T", "C1")):
        axs[0].plot(wavelengths, res[key + "_ana"], color=color,
                    label=f"${key}$ (analytical)")
        axs[0].plot(wavelengths, res[key], "o", color=color, mfc="none",
                    label=f"${key}$ (FEM)")
    axs[0].plot(wavelengths, 1 - res["R_ana"] - res["T_ana"], color="C2",
                label="$A$ (analytical)")
    axs[0].plot(wavelengths, res["A"], "o", color="C2", mfc="none",
                label="$A$ (FEM)")
    # Energy conservation: R + T + A = 1 (see the docstring):
    axs[0].plot(wavelengths, res["R"] + res["T"] + res["A"], "k--",
                label="$R + T + A$ (FEM)")
    axs[0].set_xlabel("wavelength in vacuum [nm]")
    axs[0].set_ylabel("energy balance")
    axs[0].legend()
    axs[1].plot(wavelengths, 1 - res["R"] - res["T"] - res["A"], "k")
    axs[1].set_xlabel("wavelength in vacuum [nm]")
    axs[1].set_ylabel("$1 - R - T - A$")
    plt.tight_layout()
    fig.savefig("fig_spectrum.png", dpi=150)


def convergence():
    """Relative L2 error in the slab as a function of the element size, for
    finite element orders 1 to 3.

    The mesh is refined through the number of elements per wavelength, but the
    error is plotted against the actual element size "h" in the slab, computed
    by GetDP: Gmsh rounds the number of elements to an integer, so "h" is only
    approximately proportional to the inverse of "nb_elem_wl". In log-log scale,
    the error should then follow a straight line of slope "p + 1" for order "p".

    This only holds in the asymptotic regime, i.e. on fine enough meshes. On
    coarse meshes the error decreases at a different rate: for wave problems the
    numerical wavenumber differs from the exact one, and this phase error
    accumulates over the domain. The slopes are therefore estimated from the two
    finest meshes only."""
    nb_elem = [2, 4, 8, 16, 32, 64]
    fig, ax = plt.subplots()
    for order in (1, 2, 3):
        h, err = [], []
        for n in nb_elem:
            print(f"order = {order}, nb_elem_wl = {n}")
            run(nb_elem_wl=n, FE_order=order)
            h.append(read("h_slab"))
            err.append(read("err_L2"))
        slope = np.log(err[-2] / err[-1]) / np.log(h[-2] / h[-1])
        ax.loglog(h, err, "o-",
                  label=f"order {order} (slope {slope:.2f}, expected {order + 1})")
    ax.set_xlabel("element size in the slab $h$ [nm]")
    ax.set_ylabel("relative field $L^2$ error in the slab")
    ax.legend()
    fig.savefig("fig_convergence.png", dpi=150)


def orders():
    """Relative L2 error in the slab as a function of the finite element order,
    from 1 to 8, on three coarse meshes.

    In the "convergence" study the order "p" is fixed and the mesh is refined:
    the error decreases as a power of the element size, "h^(p+1)". Here the
    mesh is fixed and the order is raised. The solution is smooth in each layer
    (a sum of two exponentials) and the mesh follows the faces of the slab: the
    error then decreases exponentially with the order, i.e. roughly along a
    straight line in this semi-log plot, by a factor of about 10 per order with
    2 elements per wavelength and 20 with 4.

    A high order thus reaches a given accuracy on a much coarser mesh, and with
    fewer unknowns (in 1D, "p" per element: one per node and "p - 1" per
    edge): with 2 elements per wavelength, the order 8 gives an error of 3e-7
    with 16 unknowns per wavelength, which the order 2 only reaches with 170
    elements per wavelength, i.e. 340 unknowns (the matrix has more nonzero
    entries per unknown at high order, though). The Robin condition is exact in
    1D, so that only round-off limits the accuracy here (2e-12 is reached at
    order 8 with 8 elements per wavelength). With the approximate boundary
    conditions and the PMLs of the next tutorials, the error stops at that of
    the truncation of the domain: the gain of a high order is then the coarser
    mesh, not more digits."""
    nb_elem = [2, 4, 8]
    fe_orders = np.arange(1, 9)
    fig, ax = plt.subplots()
    for n in nb_elem:
        err = []
        for order in fe_orders:
            print(f"nb_elem_wl = {n}, order = {order}")
            run(nb_elem_wl=n, FE_order=order)
            err.append(read("err_L2"))
        ax.semilogy(fe_orders, err, "o-", label=f"{n} elements per wavelength")
    ax.set_xlabel("finite element order $p$")
    ax.set_ylabel("relative field $L^2$ error in the slab")
    ax.legend()
    fig.savefig("fig_orders.png", dpi=150)


# The code below is executed when the file is run as a script, e.g. "python
# plane_wave_scattering_slab_ABC_1D_driver.py convergence" (and not when it is
# imported as a module).
if __name__ == "__main__":
    # The first command-line argument selects the study ("all" if none is
    # given):
    if len(sys.argv) > 1:
        study = sys.argv[1]
    else:
        study = "all"

    if study == "spectrum":
        spectrum()
    elif study == "convergence":
        convergence()
    elif study == "orders":
        orders()
    elif study == "all":
        spectrum()
        convergence()
        orders()
    else:
        sys.exit("usage: python plane_wave_scattering_slab_ABC_1D_driver.py "
                 "[spectrum|convergence|orders] [-setnumber name value ...]")

    # Display the figures (they are also saved as PNG files):
    plt.show()
