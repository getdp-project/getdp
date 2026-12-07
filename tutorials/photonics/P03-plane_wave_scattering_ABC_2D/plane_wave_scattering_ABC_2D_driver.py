# Python driver for photonics tutorial P03 (2D scattering by a cylinder, Robin
# boundary condition).
#
# See the driver of photonics tutorial P01 for an introduction to drivers. The
# reference solution is the Mie series of the cylinder: an infinite series of
# Bessel functions (J.-M. Jin, "Theory and Computation of Electromagnetic
# Fields", Wiley-IEEE, chap. 6), the 2D analog of Mie's solution for the sphere,
# but "Mie" is the usual name for both. They are computed here with scipy.
#
# Four studies are implemented:
#
#   robin        error on the scattered field vs the radius of the domain, for
#                the Robin conditions without and with the curvature term;
#   spectrum     scattering, absorption and extinction efficiencies vs the
#                wavelength, compared with the Mie series;
#   convergence  error vs the mesh size, for straight and curved elements of
#                orders 1 to 3;
#   orders       error vs the finite element order, from 1 to 8, on coarse
#                meshes of straight and curved elements.
#
# Usage:
#
#   python plane_wave_scattering_ABC_2D_driver.py  (all studies)
#   python plane_wave_scattering_ABC_2D_driver.py robin
#   python plane_wave_scattering_ABC_2D_driver.py spectrum
#   python plane_wave_scattering_ABC_2D_driver.py convergence
#   python plane_wave_scattering_ABC_2D_driver.py orders
#
# The driver must be launched from the directory containing the model files.
# Additional ONELAB parameters can be given after the name of the study, and are
# passed on to Gmsh and GetDP, e.g.:
#
#   python plane_wave_scattering_ABC_2D_driver.py robin -setnumber polarization 1
#
# Requirements: Python 3 with numpy, scipy and matplotlib.

import os
import shutil
import subprocess
import sys

import matplotlib.pyplot as plt
import numpy as np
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

MODEL = "plane_wave_scattering_ABC_2D"

# Results written by the PostOperation "Map_and_Cross_sections" and read by
# this driver:
RESULTS = ("Q_sca", "Q_abs", "Q_ext", "balance", "u_sca_circle", "params")

# ONELAB parameters given on the command line after the name of the study:
ONELAB_PARAMS = sys.argv[2:]

# Verbosity of Gmsh and GetDP, from 0 (silent) to larger values for more
# output (see the driver of photonics tutorial P01):
GMSH_VERBOSITY = 0
GETDP_VERBOSITY = 0


def run(**params):
    """Mesh the geometry and solve the problem, with the given ONELAB
    parameters, e.g. run(lambda0=500, FE_order=3)."""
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


def read_circle(name):
    """Read a field printed by GetDP with "OnGrid" and "Format Table" in
    "name.txt": one line per point, with the coordinates in columns 2 to 4 and
    the real and imaginary parts of the field in the last two columns."""
    if not os.path.exists(name + ".txt"):
        sys.exit(f"GetDP did not write {name}.txt: check the PostOperation "
                 f"in {MODEL}.pro")
    data = np.loadtxt(name + ".txt")
    return data[:, 2], data[:, 3], data[:, -2] + 1j * data[:, -1]


def read_params():
    """Parameters of the last run (written by GetDP in "params.txt")."""
    names = ("r_scat", "r_dom", "r_obs", "lambda0", "epsr_bg", "epsr_scat_re",
             "epsr_scat_im", "mur_scat_re", "mur_scat_im", "polarization",
             "theta0_deg")
    values = np.loadtxt("params.txt").ravel()
    # "zip(names, values)" pairs the i-th name with the i-th value, and "dict"
    # turns these pairs into a dictionary: a parameter is then accessed by its
    # name, e.g. p["lambda0"], instead of by its position in the file:
    return dict(zip(names, values))


def mie(p):
    """Mie coefficients "a_n" of the cylinder for the plane wave, and the
    corresponding scattering and extinction efficiencies.

    With the Jacobi-Anger expansion of the plane wave "ui = exp(i (k1x x + k1y
    y))", "ui = sum_n (-1)^n J_n(k r) exp(i n (phi + theta0))", the scattered
    field is "us = sum_n (-1)^n a_n H_n(k r) exp(i n (phi + theta0))" (H_n:
    Hankel function of the first kind), and the field in the cylinder "sum_n
    (-1)^n c_n J_n(ks r) exp(i n (phi + theta0))". The continuity of "u" and "xi
    dr u" at "r = r_scat" gives "a_n", which do not depend on the incident wave.
    See "Theory and Computation of Electromagnetic Fields" by J. Jin, chap 6.4
    """
    k0 = 2 * np.pi / p["lambda0"]
    k = k0 * np.sqrt(p["epsr_bg"])
    eps_s = complex(p["epsr_scat_re"], p["epsr_scat_im"])
    mu_s = complex(p["mur_scat_re"], p["mur_scat_im"])
    ks = k0 * np.sqrt(eps_s * mu_s)
    if p["polarization"] == 0:
        xi_b, xi_s = 1, 1 / mu_s
    else:
        xi_b, xi_s = 1 / p["epsr_bg"], 1 / eps_s
    x, xs = k * p["r_scat"], ks * p["r_scat"]
    n_max = int(abs(xs) + 4 * abs(xs) ** (1 / 3) + 15)
    n = np.arange(-n_max, n_max + 1)
    a = ((xi_s * ks * jvp(n, xs) * jv(n, x) - xi_b * k * jv(n, xs) * jvp(n, x))
         / (xi_b * k * jv(n, xs) * h1vp(n, x)
            - xi_s * ks * jvp(n, xs) * hankel1(n, x)))
    q_sca = 2 / x * np.sum(np.abs(a) ** 2)
    q_ext = -2 / x * np.sum(a.real)
    return n, a, k, q_sca, q_ext


def mie_scattered_field(p, x, y):
    """Scattered field of the Mie series at the points (x, y)."""
    n, a, k, _, _ = mie(p)
    theta0 = np.radians(p["theta0_deg"])
    r, phi = np.hypot(x, y), np.arctan2(y, x)
    us = np.zeros(len(r), dtype=complex)
    # Loop over the points (ri, phi_i); at each point, the sum over the
    # harmonics n is done at once by numpy, since "n" and "a" are arrays:
    for i in range(len(r)):
        us[i] = np.sum((-1.0) ** n * a * hankel1(n, k * r[i])
                       * np.exp(1j * n * (phi[i] + theta0)))
    return us


def relative_error(u, ref):
    """Relative error between two fields sampled on the same points."""
    return np.linalg.norm(u - ref) / np.linalg.norm(ref)


def robin():
    """Error on the scattered field (on the observation circle, compared with
    the Mie series) as a function of the radius of the domain, for the Robin
    conditions without ("kappa = 0") and with ("kappa = 1") the curvature term.
    Curved elements of order 2 are used, fine enough for the discretization
    error to be negligible: the error is that of the Robin condition, which is
    not exact in 2D and decays with the truncation distance."""
    r_doms = np.array([300, 400, 600, 900, 1400])
    fig, ax = plt.subplots()
    for kappa in (0, 1):
        err = []
        for r_dom in r_doms:
            print(f"robin_curvature = {kappa}, r_dom = {r_dom}")
            run(robin_curvature=kappa, r_dom=r_dom,
                FLAG_CURVED=1, FE_order=2, nb_elem_wl=15)
            x, y, u = read_circle("u_sca_circle")
            err.append(relative_error(u, mie_scattered_field(read_params(), x, y)))
        slope = np.polyfit(np.log(r_doms[-3:]), np.log(err[-3:]), 1)[0]
        ax.loglog(r_doms, err, "o-",
                  label=rf"$\kappa = {kappa}$ (slope {slope:.2f})")
    ax.set_xlabel(r"radius of the domain $r_\mathrm{dom}$ [nm]")
    ax.set_ylabel("relative error on the scattered field")
    ax.legend()
    fig.savefig("fig_robin.png", dpi=150)


def spectrum():
    """Scattering, absorption and extinction efficiencies as functions of the
    wavelength, FEM (with the curvature term in the Robin condition) vs Mie.
    The three efficiencies are computed independently by GetDP, and the energy
    balance "Q_ext = Q_sca + Q_abs" should hold to round-off (see the .pro
    file)."""
    wavelengths = np.linspace(300, 900, 31)
    keys = ("Q_sca", "Q_abs", "Q_ext")
    fem = {key: [] for key in keys}
    ref = {key: [] for key in keys}
    balance = []
    for wl in wavelengths:
        print(f"wavelength = {wl:.1f} nm")
        run(lambda0=wl, r_dom=800, robin_curvature=1,
            FLAG_CURVED=1, FE_order=2)
        for key in keys:
            fem[key].append(read(key))
        balance.append(read("balance"))
        _, _, _, q_sca, q_ext = mie(read_params())
        ref["Q_sca"].append(q_sca)
        ref["Q_abs"].append(q_ext - q_sca)
        ref["Q_ext"].append(q_ext)
    print(f"max |Q_sca + Q_abs - Q_ext| = {np.max(np.abs(balance)):.1e}")
    fig, ax = plt.subplots()
    for key, color, label in (("Q_sca", "C0", "scattering"),
                              ("Q_abs", "C1", "absorption"),
                              ("Q_ext", "C2", "extinction")):
        ax.plot(wavelengths, ref[key], color=color, label=label + " (Mie)")
        ax.plot(wavelengths, fem[key], "o", color=color, mfc="none",
                label=label + " (FEM)")
    ax.set_xlabel("wavelength in vacuum [nm]")
    ax.set_ylabel("efficiency")
    ax.legend()
    fig.savefig("fig_spectrum.png", dpi=150)


def convergence():
    """Error on the scattered field as a function of the number of elements
    per wavelength, for straight and curved (isoparametric) elements of
    orders 1 to 3.

    The comparison with the Mie series would be limited by the error of the
    Robin condition (see the "robin" study): the reference is instead a FEM
    solution of the same problem (same domain and boundary condition) on a fine
    mesh of curved elements of order 3, so that only the discretization error
    is measured. With straight elements, the boundaries are approximated by
    polygons: this geometrical error decreases as "h^2" only, and limits the
    convergence of the orders 2 and 3."""
    common = dict(robin_curvature=1)
    print("reference solution on a fine mesh of curved elements of order 3")
    run(FLAG_CURVED=1, FE_order=3, nb_elem_wl=60, **common)
    _, _, u_ref = read_circle("u_sca_circle")
    nb_elem = np.array([4, 6, 8, 12, 16, 24])
    fig, ax = plt.subplots()
    for curved, style in ((0, "--"), (1, "-")):
        for order in (1, 2, 3):
            err = []
            for n in nb_elem:
                print(f"curved = {curved}, order = {order}, nb_elem_wl = {n}")
                run(FLAG_CURVED=curved, FE_order=order, nb_elem_wl=n, **common)
                err.append(relative_error(read_circle("u_sca_circle")[2], u_ref))
            slope = -np.polyfit(np.log(nb_elem[-3:]), np.log(err[-3:]), 1)[0]
            kind = "curved" if curved else "straight"
            ax.loglog(nb_elem, err, "o" + style, color=f"C{order - 1}",
                      label=f"{kind}, order {order} (slope {slope:.1f})")
    ax.set_xlabel("number of elements per wavelength")
    ax.set_ylabel("relative error on the scattered field")
    ax.legend()
    fig.savefig("fig_convergence.png", dpi=150)


def orders():
    """Error on the scattered field as a function of the finite element order,
    from 1 to 8, on two coarse meshes (2 and 4 elements per wavelength), for
    straight and curved elements (see the study "orders" of photonics tutorial
    P01).

    As in the "convergence" study, the reference is a FEM solution of the same
    problem, here with curved elements of order 8 and 12 elements per
    wavelength: only the discretization error is measured. With straight
    elements, it stops at the error of the polygons from order 3 on (9e-2 and
    3e-2). With curved elements, it decreases exponentially with the order, by
    a factor of about 8 per order with 2 elements per wavelength and 15 with 4,
    until the mesh, which remains of order 4 beyond order 4, limits it in turn
    (about 1e-8 with 4 elements per wavelength).

    A high order thus allows for a much coarser mesh: the order 6 with 2
    elements per wavelength (1678 unknowns) is as accurate (2e-5) as the order
    2 with 32 (40147 unknowns). It does not give more digits than the model
    has: compared with the Mie series, the error is 2e-2 whatever the
    discretization, that of the Robin condition for this domain (see the
    "robin" study)."""
    common = dict(robin_curvature=1)
    print("reference solution with curved elements of order 8")
    run(FLAG_CURVED=1, FE_order=8, nb_elem_wl=12, **common)
    _, _, u_ref = read_circle("u_sca_circle")
    fe_orders = np.arange(1, 9)
    fig, ax = plt.subplots()
    for n, color in ((2, "C0"), (4, "C1")):
        for curved, style in ((0, "--"), (1, "-")):
            err = []
            for order in fe_orders:
                print(f"nb_elem_wl = {n}, curved = {curved}, order = {order}")
                run(FLAG_CURVED=curved, FE_order=order, nb_elem_wl=n, **common)
                err.append(relative_error(read_circle("u_sca_circle")[2], u_ref))
            kind = "curved" if curved else "straight"
            ax.semilogy(fe_orders, err, "o" + style, color=color,
                        label=f"{kind}, {n} elements per wavelength")
    ax.set_xlabel("finite element order $p$")
    ax.set_ylabel("relative error on the scattered field")
    ax.legend()
    fig.savefig("fig_orders.png", dpi=150)


# The code below is executed when the file is run as a script (see the driver of
# photonics tutorial P01):
if __name__ == "__main__":
    if len(sys.argv) > 1:
        study = sys.argv[1]
    else:
        study = "all"

    if study == "robin":
        robin()
    elif study == "spectrum":
        spectrum()
    elif study == "convergence":
        convergence()
    elif study == "orders":
        orders()
    elif study == "all":
        robin()
        spectrum()
        convergence()
        orders()
    else:
        sys.exit("usage: python plane_wave_scattering_ABC_2D_driver.py "
                 "[robin|spectrum|convergence|orders] "
                 "[-setnumber name value ...]")

    # Display the figures (they are also saved as PNG files):
    plt.show()
