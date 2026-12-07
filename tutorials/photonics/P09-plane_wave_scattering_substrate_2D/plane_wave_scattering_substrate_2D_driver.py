# Python driver for photonics tutorial P09 (scattering by a rod on a
# substrate).
#
# See the driver of photonics tutorial P01 for an introduction to drivers.
# There is no closed-form reference for the rod: the energy balance is checked
# (it holds to round-off, see the .pro file), and the accuracy is estimated by
# refining the mesh. Two studies are implemented:
#
#   spectrum     scattering, absorption and extinction efficiencies as
#                functions of the wavelength, for both polarizations, with and
#                without the substrate;
#   convergence  relative error on the extinction and scattering efficiencies
#                as a function of the number of elements per wavelength, for
#                finite element orders 1 to 3, compared with a computation on a
#                fine mesh, and effect of the thickness of the PMLs.
#
# Usage:
#
#   python plane_wave_scattering_substrate_2D_driver.py  (all studies)
#   python plane_wave_scattering_substrate_2D_driver.py spectrum
#   python plane_wave_scattering_substrate_2D_driver.py convergence
#
# The driver must be launched from the directory containing the model files.
# Additional ONELAB parameters can be given after the name of the study, and are
# passed on to Gmsh and GetDP, e.g.:
#
#   python plane_wave_scattering_substrate_2D_driver.py spectrum -setnumber theta0_deg 0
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

MODEL = "plane_wave_scattering_substrate_2D"

# Results written by the PostOperation "Map_and_Cross_sections" and read by
# this driver:
RESULTS = ("Q_sca", "Q_sca_super", "Q_sca_subs", "Q_abs", "Q_ext", "balance",
           "params")

# Names of the efficiencies on the plots, in LaTeX (between "$" signs,
# matplotlib typesets them as mathematical expressions; the "r" prefix keeps the
# backslashes of LaTeX commands, if any, in the Python string):
TEX = {"Q_ext": r"$Q_\mathrm{ext}$", "Q_sca": r"$Q_\mathrm{sca}$",
       "Q_abs": r"$Q_\mathrm{abs}$", "Q_sca_super": r"$Q_\mathrm{sca,super}$",
       "Q_sca_subs": r"$Q_\mathrm{sca,subs}$"}

# ONELAB parameters given on the command line after the name of the study:
ONELAB_PARAMS = sys.argv[2:]

# Verbosity of Gmsh and GetDP, from 0 (silent) to larger values for more
# output (see the driver of photonics tutorial P01):
GMSH_VERBOSITY = 0
GETDP_VERBOSITY = 0


def run(**params):
    """Mesh the geometry and solve the problem, with the given ONELAB
    parameters, e.g. run(lambda0=500, polarization=1)."""
    args = list(ONELAB_PARAMS)
    for name, value in params.items():
        args += ["-setnumber", name, str(value)]
    for name in RESULTS:
        if os.path.exists(name + ".txt"):
            os.remove(name + ".txt")
    getdp_mode.run([GMSH, MODEL + ".geo", "-2", "-v",
                    str(GMSH_VERBOSITY)] + args, check=True)
    getdp_mode.run([GETDP, MODEL + ".pro", "-solve", "Wav", "-pos",
                    "Map_and_Cross_sections", "-v",
                    str(GETDP_VERBOSITY)] + args, check=True)


def read(name):
    """Read a global value printed by GetDP in "name.txt" (see photonics
    tutorial P01): its real and imaginary parts are the last two columns, and
    we return the real part."""
    if not os.path.exists(name + ".txt"):
        sys.exit(f"GetDP did not write {name}.txt: check the PostOperation "
                 f"in {MODEL}.pro")
    return np.loadtxt(name + ".txt", ndmin=2)[0, -2]


def spectrum():
    """Scattering, absorption and extinction efficiencies as functions of the
    wavelength, for both polarizations, on the substrate (solid lines) and in
    vacuum (dashed lines, "epsr_subs = 1", the default superstrate): the
    substrate changes the field that illuminates the rod (incident and
    reflected waves), and the medium into which it scatters. The energy balance
    "Q_ext = Q_sca + Q_abs" is checked at each wavelength. On the substrate, the
    scattering efficiency is also split into the power scattered into the
    superstrate and into the substrate (dotted lines, "Q_sca = Q_sca_super +
    Q_sca_subs", see the .pro file): most of the scattered power goes into the
    substrate, whose higher index attracts the radiation of the rod."""
    wavelengths = np.linspace(360, 780, 22)
    fig, axes = plt.subplots(1, 2, figsize=(11, 4.5), sharey=True)
    for pol, ax, name, title in ((0, axes[0], "s (E parallel)",
                                  r"s ($\mathbf{E}$ parallel)"),
                                 (1, axes[1], "p (H parallel)",
                                  r"p ($\mathbf{H}$ parallel)")):
        for with_subs, style in ((True, "-"), (False, "--")):
            label = "" if with_subs else ", no substrate"
            q = {"Q_sca": [], "Q_sca_super": [], "Q_sca_subs": [], "Q_abs": [],
                 "Q_ext": []}
            balance = []
            for wl in wavelengths:
                print(f"{name}, lambda0 = {wl:.0f} nm{label}")
                params = dict(polarization=pol, lambda0=wl, FE_order=2,
                              nb_elem_wl=8)
                if not with_subs:
                    params["epsr_subs"] = 1  # vacuum: no substrate
                run(**params)
                for key in q:
                    q[key].append(read(key))
                balance.append(read("balance"))
            print(f"{name}: max |Q_sca + Q_abs - Q_ext| = "
                  f"{np.max(np.abs(balance)):.1e}")
            for key, color in (("Q_ext", "C2"), ("Q_sca", "C0"), ("Q_abs", "C1")):
                ax.plot(wavelengths, q[key], style, color=color,
                        label=TEX[key] + label)
            if with_subs:
                for key, ls in (("Q_sca_super", ":"), ("Q_sca_subs", "-.")):
                    ax.plot(wavelengths, q[key], ls, color="C0", label=TEX[key])
        ax.set_title(title)
        ax.set_xlabel("wavelength in vacuum [nm]")
    axes[0].set_ylabel("efficiency")
    axes[0].legend(fontsize="small")
    fig.tight_layout()
    fig.savefig("fig_spectrum.png", dpi=150)


def convergence():
    """Relative errors on the extinction and scattering efficiencies as
    functions of the number of elements per wavelength, for orders 1 to 3,
    compared with a computation on a fine mesh (order 3, 40 elements per
    wavelength). The efficiencies are quadratic quantities of the field: their
    errors decrease about twice as fast as that of the field, with slopes close
    to "2p" (about 1.9, 3.7 and 5.0 here; the field is singular at the corners
    of the rod, which slows down the highest order slightly). The effect of the
    PMLs is estimated by doubling their thickness on the fine mesh (relative
    change below 1e-6 here)."""
    print("reference: FE_order = 3, nb_elem_wl = 40")
    run(FE_order=3, nb_elem_wl=40)
    ref_ext, ref_sca = read("Q_ext"), read("Q_sca")
    run(FE_order=3, nb_elem_wl=40, h_pml_wl=2)
    print(f"doubling the thickness of the PMLs changes Q_ext by "
          f"{abs(read('Q_ext') / ref_ext - 1):.1e} and Q_sca by "
          f"{abs(read('Q_sca') / ref_sca - 1):.1e} (relative)")
    nb_elem = np.array([4, 6, 8, 12, 16])
    fig, ax = plt.subplots()
    for order in (1, 2, 3):
        err_ext, err_sca = [], []
        for n in nb_elem:
            print(f"order = {order}, nb_elem_wl = {n}")
            run(FE_order=order, nb_elem_wl=n)
            err_ext.append(abs(read("Q_ext") / ref_ext - 1))
            err_sca.append(abs(read("Q_sca") / ref_sca - 1))
        slope = -np.polyfit(np.log(nb_elem[-3:]), np.log(err_ext[-3:]), 1)[0]
        ax.loglog(nb_elem, err_ext, "o-", color=f"C{order - 1}",
                  label=f"{TEX['Q_ext']}, order {order} (slope {slope:.1f})")
        ax.loglog(nb_elem, err_sca, "s--", color=f"C{order - 1}", mfc="none",
                  label=f"{TEX['Q_sca']}, order {order}")
    ax.set_xlabel("number of elements per wavelength")
    ax.set_ylabel("relative error (vs fine mesh)")
    ax.legend(fontsize="small")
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
        sys.exit("usage: python plane_wave_scattering_substrate_2D_driver.py "
                 "[spectrum|convergence] [-setnumber name value ...]")

    # Display the figures (they are also saved as PNG files):
    plt.show()
