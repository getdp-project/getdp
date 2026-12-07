# Python driver for photonics tutorial P12 (3D plane wave on a plane interface,
# bi-periodic cell).
#
# See the driver of photonics tutorial P01 for an introduction to drivers. Two
# studies are implemented:
#
#   angles       reflectance and transmittance as functions of the polar angle
#                of incidence, for the s and p polarizations, compared with the
#                Fresnel formulas (Brewster angle in p polarization);
#   convergence  relative L2 errors on E and H in the substrate as functions of
#                the mesh size h, for the orders 0 to 3 of the edge elements.
#
# Usage:
#
#   python plane_wave_biperiodic_3D_driver.py  (both studies)
#   python plane_wave_biperiodic_3D_driver.py angles
#   python plane_wave_biperiodic_3D_driver.py convergence
#
# The driver must be launched from the directory containing the model files.
# Additional ONELAB parameters can be given after the name of the study, and are
# passed on to Gmsh and GetDP, e.g.:
#
#   python plane_wave_biperiodic_3D_driver.py angles -setnumber phi0_deg 0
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

MODEL = "plane_wave_biperiodic_3D"

# Results written by the PostOperation "Map_and_Energy" and read by this driver:
RESULTS = ("R", "T", "A", "R_ana", "T_ana", "A_ana", "err_E", "err_H", "h")

# ONELAB parameters given on the command line after the name of the study:
ONELAB_PARAMS = sys.argv[2:]

# Verbosity of Gmsh and GetDP, from 0 (silent) to larger values for more
# output (see the driver of photonics tutorial P01):
GMSH_VERBOSITY = 0
GETDP_VERBOSITY = 0


def run(**params):
    """Mesh the geometry and solve the problem, with the given ONELAB
    parameters, e.g. run(theta0_deg=60, FE_order=2)."""
    args = list(ONELAB_PARAMS)
    for name, value in params.items():
        args += ["-setnumber", name, str(value)]
    for name in RESULTS:
        if os.path.exists(name + ".txt"):
            os.remove(name + ".txt")
    getdp_mode.run([GMSH, MODEL + ".geo", "-3", "-v",
                    str(GMSH_VERBOSITY)] + args, check=True)
    getdp_mode.run([GETDP, MODEL + ".pro", "-solve", "Wav", "-pos",
                    "Map_and_Energy", "-v", str(GETDP_VERBOSITY)] + args,
                   check=True)


def read(name):
    """Read a global value printed by GetDP in "name.txt" (see photonics
    tutorial P01): its real and imaginary parts are the last two columns, and
    we return the real part."""
    if not os.path.exists(name + ".txt"):
        sys.exit(f"GetDP did not write {name}.txt: check the PostOperation "
                 f"in {MODEL}.pro")
    return np.loadtxt(name + ".txt", ndmin=2)[0, -2]


def angles():
    """Reflectance and transmittance as functions of the polar angle, for the s
    (psi0 = 90 degrees) and p (psi0 = 0) polarizations, FEM (dots) vs Fresnel
    (lines). In p polarization, the reflectance vanishes at the Brewster angle,
    "arctan(n2 / n1)" (about 65.9 degrees for the default substrate). The sum
    "R + T + A" is also checked.

    Near grazing incidence, the reflected wave reaches the upper PML almost
    tangentially, and is damped over its thickness "d" by "exp(-k0 n1 sigma
    cos(theta0) d)" only (see photonics tutorial P05): the PMLs are taken two
    wavelengths thick here (h_pml_wl = 2, twice the default), and the angles
    stop at 75 degrees. At 85 degrees, this factor would still be about 0.3:
    thicker PMLs would be needed."""
    thetas = np.arange(0, 76, 5)
    fig, ax = plt.subplots()
    for psi, color, name in ((90, "C0", "s"), (0, "C1", "p")):
        fem_r, fem_t, ref_r, ref_t, sums = [], [], [], [], []
        for theta in thetas:
            print(f"{name} polarization, theta0 = {theta} deg")
            run(FLAG_CIRCPOL=0, psi0_deg=psi, theta0_deg=theta, h_pml_wl=2)
            fem_r.append(read("R"))
            fem_t.append(read("T"))
            ref_r.append(read("R_ana"))
            ref_t.append(read("T_ana"))
            sums.append(read("R") + read("T") + read("A"))
        print(f"{name} polarization: max |R + T + A - 1| = "
              f"{np.max(np.abs(np.array(sums) - 1)):.1e}")
        ax.plot(thetas, ref_r, "-", color=color, label=f"$R$, {name} (Fresnel)")
        ax.plot(thetas, fem_r, "o", color=color, mfc="none", label=f"$R$, {name} (FEM)")
        ax.plot(thetas, ref_t, "--", color=color, label=f"$T$, {name} (Fresnel)")
        ax.plot(thetas, fem_t, "s", color=color, mfc="none", label=f"$T$, {name} (FEM)")
    ax.set_xlabel(r"polar angle of incidence $\theta_0$ [deg]")
    ax.set_ylabel("reflectance, transmittance")
    ax.legend(fontsize="small", ncol=2)
    fig.savefig("fig_angles.png", dpi=150)


def convergence():
    """Relative L2 errors on E and H in the substrate, where the mesh is
    uniform, as functions of the mesh size "h" there, for the orders 0 to 3 of
    the edge elements. "h" is measured by GetDP from the number of tetrahedra
    (see the .pro file): in this small cell, it does not follow the prescribed
    size "lambda0 / (n_subs nb_elem_wl)", and the slopes fitted against the
    latter would be too small.

    For the orders 0, 1, 2 and 3 (see the FunctionSpace in the .pro file and
    photonics tutorial P11), the error on E is expected to decrease as "h",
    "h^2", "h^3" and "h^4", and that on H (the curl of E) as "h", "h", "h^2"
    and "h^3": the order 1 improves the field but not its curl. The measured
    slopes (three finest meshes) are 1.09, 2.08 and 3.09 on E for the orders
    0 to 2, and 1.06, 1.09, 2.09 and 2.98 on H for the orders 0 to 3. At
    order 3, the error on E levels off at about 2e-5 on the finest meshes,
    whereas that on H keeps decreasing."""
    # From 20 elements per wavelength, the mesh size in the superstrate (31.6
    # nm and less) is smaller than half the period (37.5 nm); on the coarser
    # meshes, the elements are constrained by the period (see above). The
    # slopes are fitted on the three finest meshes:
    nb_elem = np.array([2, 4, 6, 10, 12, 20, 28])
    fig, axes = plt.subplots(1, 2, figsize=(11, 4.5))
    for order in range(0, 4):
        h, err_e, err_h = [], [], []
        for n in nb_elem:
            print(f"FE_order = {order}, nb_elem_wl = {n}")
            run(FE_order=order, nb_elem_wl=n, h_pml_wl=1)
            # Mesh size in the substrate, measured by GetDP (see the .pro file):
            h.append(read("h"))
            err_e.append(read("err_E"))
            err_h.append(read("err_H"))
        # Slopes fitted on the three finest meshes (unstructured meshes make the
        # errors slightly irregular):
        for ax, err in zip(axes, (err_e, err_h)):
            slope = np.polyfit(np.log(h[-3:]), np.log(err[-3:]), 1)[0]
            ax.loglog(h, err, "o-", label=f"order {order} (slope {slope:.2f})")
    for ax, name in zip(axes, ("E", "H")):
        ax.set_xlabel("mesh size $h$ in the substrate [nm]")
        ax.set_ylabel(rf"relative $L^2$ error on $\mathbf{{{name}}}$ in the substrate")
        ax.legend(fontsize="small")
    fig.tight_layout()
    fig.savefig("fig_convergence.png", dpi=150)


# The code below is executed when the file is run as a script (see the driver of
# photonics tutorial P01):
if __name__ == "__main__":
    if len(sys.argv) > 1:
        study = sys.argv[1]
    else:
        study = "all"

    if study == "angles":
        angles()
    elif study == "convergence":
        convergence()
    elif study == "all":
        angles()
        convergence()
    else:
        sys.exit("usage: python plane_wave_biperiodic_3D_driver.py "
                 "[angles|convergence] [-setnumber name value ...]")

    # Display the figures (they are also saved as PNG files):
    plt.show()
