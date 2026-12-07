# Python driver for photonics tutorial P11 (fundamental mode of a PEC cavity,
# convergence of the edge elements).
#
# See the driver of photonics tutorial P01 for an introduction to drivers. One
# study is implemented:
#
#   convergence  relative L2 errors on E and H and relative error on the
#                eigenfrequency of the fundamental mode vs the size of the
#                elements, for the orders 0 to 3 of the edge elements.
#
# Usage:
#
#   python modes_PEC_cavity_3D_driver.py
#   python modes_PEC_cavity_3D_driver.py convergence
#
# The driver must be launched from the directory containing the model files.
# Additional ONELAB parameters can be given after the name of the study, and are
# passed on to Gmsh and GetDP, e.g.:
#
#   python modes_PEC_cavity_3D_driver.py convergence -setnumber c 200
#
# Requirements: Python 3 with numpy and matplotlib, and GetDP built with SLEPc.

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

MODEL = "modes_PEC_cavity_3D"

# Results written by the PostOperation "Mode_and_Errors" and read by this
# driver:
RESULTS = ("err_E", "err_H", "err_k0", "params")

# ONELAB parameters given on the command line after the name of the study:
ONELAB_PARAMS = sys.argv[2:]

# Verbosity of Gmsh and GetDP, from 0 (silent) to larger values for more
# output (see the driver of photonics tutorial P01):
GMSH_VERBOSITY = 0
GETDP_VERBOSITY = 0


def run(**params):
    """Mesh the geometry and solve the eigenvalue problem, with the given ONELAB
    parameters, e.g. run(nb_div=8, FE_order=2)."""
    args = list(ONELAB_PARAMS)
    for name, value in params.items():
        args += ["-setnumber", name, str(value)]
    for name in RESULTS:
        if os.path.exists(name + ".txt"):
            os.remove(name + ".txt")
    getdp_mode.run([GMSH, MODEL + ".geo", "-3", "-v",
                    str(GMSH_VERBOSITY)] + args, check=True)
    getdp_mode.run([GETDP, MODEL + ".pro", "-solve", "Wav_Eig", "-pos",
                    "Mode_and_Errors", "-slepc", "-v",
                    str(GETDP_VERBOSITY)] + args, check=True)


def read(name):
    """Read a global value printed by GetDP in "name.txt" (see photonics
    tutorial P01): its real and imaginary parts are the last two columns, and
    we return the real part."""
    if not os.path.exists(name + ".txt"):
        sys.exit(f"GetDP did not write {name}.txt: check the PostOperation "
                 f"in {MODEL}.pro")
    return np.loadtxt(name + ".txt", ndmin=2)[0, -2]


def convergence():
    """Relative L2 errors on E and H (normalized as in the .pro file) and
    relative error on the eigenfrequency of the fundamental mode, as functions
    of the size "h" of the cubes of the structured mesh, for the orders 0 to 3
    of the edge elements of the .pro file. The slopes are fitted on the
    three finest meshes.

    For the orders 0, 1, 2 and 3, the error on E is expected to decrease as
    "h", "h^2", "h^3" and "h^4", and that on H, computed from the curl of E,
    as "h", "h", "h^2" and "h^3": the order 1 improves the field but not its
    curl, which is constant for the orders 0 and 1. The eigenfrequency
    converges as the square of the error on the curl, "h^2", "h^2", "h^4" and
    "h^6".

    On the structured mesh, the measured slopes are these exactly (within a
    few hundredths): on E, 0.99, 1.99, 3.01 and 4.04 for the orders 0 to 3; on
    H, 1.01, 1.02, 2.00 and 3.01; on the eigenfrequency, 1.93, 2.01, 3.98 and
    6.02. The whole study runs in less than a minute."""
    nb_div = np.array([4, 8, 12, 16])
    keys = ("err_E", "err_H", "err_k0")
    titles = (r"relative $L^2$ error on $\mathbf{E}$",
              r"relative $L^2$ error on $\mathbf{H}$",
              "relative error on the eigenfrequency")
    fig, axes = plt.subplots(1, 3, figsize=(15, 4.5))
    for order in range(0, 4):
        err = {key: [] for key in keys}
        h = []
        for n in nb_div:
            print(f"FE_order = {order}, nb_div = {n}")
            run(FE_order=order, nb_div=n)
            for key in keys:
                err[key].append(read(key))
            h.append(np.loadtxt("params.txt")[-1])
        for ax, key in zip(axes, keys):
            slope = np.polyfit(np.log(h[-3:]), np.log(err[key][-3:]), 1)[0]
            ax.loglog(h, err[key], "o-", label=f"order {order} (slope {slope:.2f})")
    for ax, title in zip(axes, titles):
        ax.set_xlabel("size of the cubes of the mesh $h$ [nm]")
        ax.set_title(title)
        ax.legend(fontsize="small")
    fig.tight_layout()
    fig.savefig("fig_convergence.png", dpi=150)


# The code below is executed when the file is run as a script (see the driver of
# photonics tutorial P01):
if __name__ == "__main__":
    if len(sys.argv) > 1:
        study = sys.argv[1]
    else:
        study = "convergence"

    if study == "convergence":
        convergence()
    else:
        sys.exit("usage: python modes_PEC_cavity_3D_driver.py [convergence] "
                 "[-setnumber name value ...]")

    # Display the figures (they are also saved as PNG files):
    plt.show()
