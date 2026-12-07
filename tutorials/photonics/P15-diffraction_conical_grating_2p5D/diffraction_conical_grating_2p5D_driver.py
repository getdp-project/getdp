# Python driver for photonics tutorial P15 (1D grating under conical
# incidence).
#
# See the driver of photonics tutorial P01 for an introduction to drivers, and
# that of photonics tutorial P10 for the 1D grating. Two studies are
# implemented:
#
#   layer     fill factor 1 (the rod becomes a layer): reflectance and
#             transmittance as functions of the azimuthal angle phi_i, for the
#             s and p polarizations, compared with the analytical formulas (see
#             the .pro file);
#   benchFMM  fill factor 0.5: diffraction efficiencies of each order as
#             functions of phi_i, for the s and p polarizations, compared with
#             the Fourier modal method (FMM, also called RCWA) of the Python
#             package nannos, an independent method (the study is skipped if
#             nannos is not installed: "pip install nannos").
#
# Usage:
#
#   python diffraction_conical_grating_2p5D_driver.py  (both studies)
#   python diffraction_conical_grating_2p5D_driver.py layer
#   python diffraction_conical_grating_2p5D_driver.py benchFMM
#
# The driver must be launched from the directory containing the model files.
# Additional ONELAB parameters can be given after the name of the study, and are
# passed on to Gmsh and GetDP, e.g.:
#
#   python diffraction_conical_grating_2p5D_driver.py benchFMM -setnumber theta_i_deg 40
#
# Requirements: Python 3 with numpy and matplotlib (and nannos for the study
# "benchFMM").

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

MODEL = "diffraction_conical_grating_2p5D"

# Results written by the PostOperation "Map_and_Efficiencies" and read by this
# driver:
RESULTS = ("R", "T", "A", "R_layer", "T_layer", "eff_r", "eff_t", "params")

# ONELAB parameters given on the command line after the name of the study:
ONELAB_PARAMS = sys.argv[2:]

# Verbosity of Gmsh and GetDP, from 0 (silent) to larger values for more
# output (see the driver of photonics tutorial P01):
GMSH_VERBOSITY = 0
GETDP_VERBOSITY = 0


def run(**params):
    """Mesh the geometry and solve the problem, with the given ONELAB
    parameters, e.g. run(phi_i_deg=135, psi_i_deg=0)."""
    args = list(ONELAB_PARAMS)
    for name, value in params.items():
        args += ["-setnumber", name, str(value)]
    for name in RESULTS:
        if os.path.exists(name + ".txt"):
            os.remove(name + ".txt")
    getdp_mode.run([GMSH, MODEL + ".geo", "-2", "-v",
                    str(GMSH_VERBOSITY)] + args, check=True)
    getdp_mode.run([GETDP, MODEL + ".pro", "-solve", "Wav", "-pos",
                    "Map_and_Efficiencies", "-v",
                    str(GETDP_VERBOSITY)] + args, check=True)


def read(name):
    """Read the values printed by GetDP in "name.txt" (see photonics tutorial
    P01): one line per value (e.g. one per diffraction order), whose real part
    is the next-to-last column."""
    if not os.path.exists(name + ".txt"):
        sys.exit(f"GetDP did not write {name}.txt: check the PostOperation "
                 f"in {MODEL}.pro")
    return np.loadtxt(name + ".txt", ndmin=2)[:, -2]


def read_params():
    """Parameters of the last run (written by GetDP in "params.txt")."""
    names = ("period", "lambda0", "theta_i_deg", "phi_i_deg", "psi_i_deg",
             "FLAG_CIRCPOL", "epsr_super", "epsr_subs", "fill", "N", "h_rod",
             "epsr_rod_re", "epsr_rod_im", "h_super")
    # "zip" and "dict": see the driver of photonics tutorial P03.
    return dict(zip(names, np.loadtxt("params.txt").ravel()))


def layer():
    """Fill factor 1: the rod becomes a layer of thickness h_rod, which neither
    diffracts nor couples the polarizations. Its reflectance and transmittance
    do not depend on the azimuthal angle phi_i (only on theta_i): the FEM
    (dots) must give the same values as the analytical formulas (lines) for all
    phi_i, from the classical incidence (90 degrees) to the plane of incidence
    containing the rods (180 degrees), in the s (psi_i = 90 degrees) and p
    (psi_i = 0) polarizations. This checks the conical formulation (coupling
    of "Et" and "El"), the reference field and the extraction of the orders;
    the differences are below 1e-4."""
    phis = np.arange(90, 181, 15)
    fig, ax = plt.subplots()
    for psi, color, name in ((90, "C0", "s"), (0, "C1", "p")):
        fem_r, fem_t, ref_r, ref_t = [], [], [], []
        for phi in phis:
            print(f"{name} polarization, phi_i = {phi} deg")
            run(fill=1, theta_i_deg=35, phi_i_deg=phi, psi_i_deg=psi, FLAG_CIRCPOL=0)
            fem_r.append(read("R")[0])
            fem_t.append(read("T")[0])
            ref_r.append(read("R_layer")[0])
            ref_t.append(read("T_layer")[0])
        print(f"{name} polarization: max |FEM - analytical| = "
              f"{np.max(np.abs(np.array(fem_r) - ref_r)):.1e} (R), "
              f"{np.max(np.abs(np.array(fem_t) - ref_t)):.1e} (T)")
        ax.plot(phis, ref_r, "-", color=color, label=f"$R$, {name} (analytical)")
        ax.plot(phis, fem_r, "o", color=color, mfc="none", label=f"$R$, {name} (FEM)")
        ax.plot(phis, ref_t, "--", color=color, label=f"$T$, {name} (analytical)")
        ax.plot(phis, fem_t, "s", color=color, mfc="none", label=f"$T$, {name} (FEM)")
    ax.set_xlabel(r"azimuthal angle $\varphi_i$ [deg] ($\theta_i = 35$ deg)")
    ax.set_ylabel("reflectance, transmittance")
    ax.legend(fontsize="small", ncol=2)
    fig.savefig("fig_layer.png", dpi=150)


def FMM_efficiencies(p, nh=101, formulation="tangent"):
    """Diffraction efficiencies of the reflected and transmitted orders computed
    with the Fourier modal method of nannos, for the grating of the last run
    (parameters "p"), as dictionaries {order n: efficiency}, as in the driver
    of photonics tutorial P10. nannos uses the 3D frame of photonics tutorials
    P12 and P14 (x periodic, rods along y, z normal to the layers, pointing
    into the stack), with (theta, phi) the direction of propagation: with the
    angles (theta0, phi0, psi0) = (theta_i, phi_i - 90 degrees, psi_i) of P12
    and P14 (see the .pro file), nannos' angles are (-theta0, phi0, psi0), as
    in the driver of photonics tutorial P14 (psi is 90 degrees for s and 0 for
    p)."""
    import nannos as nn
    period, h_rod = p["period"], p["h_rod"]
    lattice = nn.Lattice(period, discretization=2**11)
    eps = lattice.ones() * complex(p["epsr_super"])
    eps[lattice.stripe(period / 2, p["fill"] * period)] = complex(p["epsr_rod_re"],
                                                                  p["epsr_rod_im"])
    superstrate = lattice.Layer("superstrate", epsilon=p["epsr_super"])
    rods = lattice.Layer("rods", thickness=h_rod)
    rods.epsilon = eps
    substrate = lattice.Layer("substrate", epsilon=p["epsr_subs"])
    wave = nn.PlaneWave(wavelength=p["lambda0"],
                        angles=(-p["theta_i_deg"], p["phi_i_deg"] - 90, p["psi_i_deg"]))
    sim = nn.Simulation([superstrate, rods, substrate], wave, nh=nh,
                        formulation=formulation)
    eff_r, eff_t = sim.diffraction_efficiencies(orders=True)
    orders = np.array(sim.harmonics)[0].astype(int)
    return (dict(zip(orders, np.real(np.array(eff_r)))),
            dict(zip(orders, np.real(np.array(eff_t)))))


def benchFMM():
    """Fill factor 0.5: diffraction efficiencies of each order as functions of
    the azimuthal angle phi_i, FEM (dots) vs nannos (lines), for the s and p
    polarizations. At phi_i = 90 degrees, the efficiencies are those of
    photonics tutorial P10 (classical incidence). As phi_i increases, the
    orders move on a cone, some appear or disappear (the number of propagating
    orders depends on "alpha_n^2 + k1z^2", see the .pro file), and the
    polarizations are coupled. At phi_i = 180 degrees, the plane of incidence
    contains the rods, and the orders n and -n have the same efficiencies.
    With PMLs two wavelengths thick ("h_pml_wl = 2", twice the default), the
    differences between the FEM and nannos are at most 6e-4 on all the orders,
    and the energy balance of the FEM holds to 4e-4 or better."""
    try:
        import nannos
    except ImportError:
        print("nannos is not installed (pip install nannos): skipping the comparison")
        return
    phis = np.arange(90, 181, 10)
    fig, axes = plt.subplots(2, 2, figsize=(11, 8), sharex=True)
    for psi, row, name in ((90, axes[0], "s"), (0, axes[1], "p")):
        fem, ref, diff, sums = {}, {}, [], []
        for phi in phis:
            print(f"{name} polarization, phi_i = {phi} deg")
            run(fill=0.5, phi_i_deg=phi, psi_i_deg=psi, FLAG_CIRCPOL=0,
                h_pml_wl=2)
            p = read_params()
            n_ord = int(p["N"])
            ref_r, ref_t = FMM_efficiencies(p)
            sums.append(read("R")[0] + read("T")[0] + read("A")[0] - 1)
            for kind, values, ref_kind in (("r", read("eff_r"), ref_r),
                                           ("t", read("eff_t"), ref_t)):
                for i, e in enumerate(values):
                    n = i - n_ord
                    fem.setdefault((kind, n), {})[phi] = e
                    ref.setdefault((kind, n), {})[phi] = ref_kind.get(n, 0)
                    diff.append(abs(e - ref_kind.get(n, 0)))
        print(f"{name} polarization: max |FEM - nannos| = {max(diff):.1e}, "
              f"max |R + T + A - 1| = {np.max(np.abs(sums)):.1e}")
        for ax, kind, title in ((row[0], "r", "reflected"), (row[1], "t", "transmitted")):
            for (k, n), values in sorted(fem.items(), key=lambda x: x[0][1]):
                e = np.array([values.get(phi, 0) for phi in phis])
                r = np.array([ref[(k, n)].get(phi, 0) for phi in phis])
                if k == kind and max(e.max(), r.max()) > 1e-3:
                    ax.plot(phis, r, "-", color=f"C{n % 10}", label=f"$n = {n}$")
                    ax.plot(phis, e, "o", color=f"C{n % 10}", ms=3, mfc="none")
            ax.set_title(f"{name}, {title} orders (lines: nannos, dots: FEM)",
                         fontsize="small")
            ax.legend(fontsize="small")
    for ax in axes[1]:
        ax.set_xlabel(r"azimuthal angle $\varphi_i$ [deg]")
    for row in axes:
        row[0].set_ylabel("diffraction efficiency")
    fig.tight_layout()
    fig.savefig("fig_benchFMM.png", dpi=150)


# The code below is executed when the file is run as a script (see the driver of
# photonics tutorial P01):
if __name__ == "__main__":
    if len(sys.argv) > 1:
        study = sys.argv[1]
    else:
        study = "all"

    if study == "layer":
        layer()
    elif study == "benchFMM":
        benchFMM()
    elif study == "all":
        layer()
        benchFMM()
    else:
        sys.exit("usage: python diffraction_conical_grating_2p5D_driver.py [layer|benchFMM] "
                 "[-setnumber name value ...]")

    # Display the figures (they are also saved as PNG files):
    plt.show()
