# Python driver for photonics tutorial P07 (point source near a cylinder,
# PMLs).
#
# See the driver of photonics tutorial P01 for an introduction to drivers, and
# that of photonics tutorial P03 for the Mie coefficients of the cylinder. The
# reference solution is the series of cylindrical harmonics of the scattered
# field (see "series" below). Three studies are implemented:
#
#   formulations       error on the Fourier-Bessel coefficients of the total
#                      field vs the mesh size, for the total and scattered
#                      field formulations and finite element orders 1 to 3;
#   power              normalized emitted power vs the wavelength, for both
#                      formulations, compared with the series;
#   radiation_pattern  far-field radiation pattern for one realization of the
#                      parameters, from the Fourier-Bessel coefficients of the
#                      finite element solution and of the series.
#
# Usage:
#
#   python green_function_scattering_2D_driver.py  (all studies)
#   python green_function_scattering_2D_driver.py formulations
#   python green_function_scattering_2D_driver.py power
#   python green_function_scattering_2D_driver.py radiation_pattern
#
# The driver must be launched from the directory containing the model files.
# Additional ONELAB parameters can be given after the name of the study, and are
# passed on to Gmsh and GetDP, e.g.:
#
#   python green_function_scattering_2D_driver.py power -setnumber pml_type 1
#
# Requirements: Python 3 with numpy, scipy and matplotlib.

import glob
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

MODEL = "green_function_scattering_2D"

# Results written by the PostOperation "Map_and_LDOS" and read by this driver:
RESULTS = ("power", "power_abs", "balance", "params")

# ONELAB parameters given on the command line after the name of the study:
ONELAB_PARAMS = sys.argv[2:]

# Verbosity of Gmsh and GetDP, from 0 (silent) to larger values for more
# output (see the driver of photonics tutorial P01):
GMSH_VERBOSITY = 0
GETDP_VERBOSITY = 0


def run(**params):
    """Mesh the geometry and solve the problem, with the given ONELAB
    parameters, e.g. run(FLAG_TOTAL=0, FE_order=3)."""
    args = list(ONELAB_PARAMS)
    for name, value in params.items():
        args += ["-setnumber", name, str(value)]
    for name in RESULTS:
        if os.path.exists(name + ".txt"):
            os.remove(name + ".txt")
    for name in glob.glob("c_n_*.txt"):
        os.remove(name)
    getdp_mode.run([GMSH, MODEL + ".geo", "-2", "-v",
                    str(GMSH_VERBOSITY)] + args, check=True)
    getdp_mode.run([GETDP, MODEL + ".pro", "-solve", "Wav", "-pos",
                    "Map_and_LDOS", "-v", str(GETDP_VERBOSITY)] + args,
                   check=True)


def read(name):
    """Read a global value printed by GetDP in "name.txt" (see photonics
    tutorial P01): its real and imaginary parts are the last two columns, and
    we return the real part."""
    if not os.path.exists(name + ".txt"):
        sys.exit(f"GetDP did not write {name}.txt: check the PostOperation "
                 f"in {MODEL}.pro")
    return np.loadtxt(name + ".txt", ndmin=2)[0, -2]


def read_params():
    """Parameters of the last run (written by GetDP in "params.txt")."""
    names = ("r_scat", "r_dom", "lambda0", "epsr_bg", "epsr_scat_re",
             "epsr_scat_im", "mur_scat_re", "mur_scat_im", "polarization",
             "x_src", "y_src", "FLAG_TOTAL", "pml_type", "n_max")
    values = np.loadtxt("params.txt").ravel()
    # "zip" and "dict": see the driver of photonics tutorial P03.
    return dict(zip(names, values))


def mie(p, n_max):
    """Mie coefficients "a_n" of the cylinder, for n = -n_max, ..., n_max (see
    the driver of photonics tutorial P03)."""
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
    n = np.arange(-n_max, n_max + 1)
    a = ((xi_s * ks * jvp(n, xs) * jv(n, x) - xi_b * k * jv(n, xs) * jvp(n, x))
         / (xi_b * k * jv(n, xs) * h1vp(n, x)
            - xi_s * ks * jvp(n, xs) * hankel1(n, x)))
    return n, a, k


def series(p, x, y):
    """Scattered field at the points (x, y), outside the cylinder.

    For "r < r_s" (with "(r_s, phi_s)" the polar coordinates of the source),
    Graf's addition theorem expands "G" in cylindrical harmonics:

      G = (i / 4) sum_n H_n(k r_s) J_n(k r) exp(i n (phi - phi_s)).

    Each harmonic "J_n" is scattered by the cylinder as for the plane wave of
    photonics tutorial P03, into "a_n H_n": the scattered field is

      us = (i / 4) sum_n a_n H_n(k r_s) H_n(k r) exp(i n (phi - phi_s)),

    valid everywhere outside the cylinder. Its terms decrease as "(r_scat^2 /
    (r r_s))^n": the closer the points and the source to the cylinder, the more
    terms are needed."""
    r_s, phi_s = np.hypot(p["x_src"], p["y_src"]), np.arctan2(p["y_src"], p["x_src"])
    r, phi = np.hypot(x, y), np.arctan2(y, x)
    ratio = p["r_scat"] ** 2 / (r_s * np.min(r))
    n, a, k = mie(p, int(np.log(1e-17) / np.log(ratio)) + 10)
    us = np.zeros(len(r), dtype=complex)
    for i in range(len(r)):
        us[i] = 0.25j * np.sum(a * hankel1(n, k * r_s) * hankel1(n, k * r[i])
                               * np.exp(1j * n * (phi[i] - phi_s)))
    return us


def coefficients_reference(p):
    """Fourier-Bessel coefficients "c_n" of the total field outside the circle
    of radius r_dom, which contains the source and the cylinder (see the .pro
    file), for "|n| <= n_max". For "r > r_s", Graf's addition theorem expands
    "G" in outgoing harmonics,

      G = (i / 4) sum_n J_n(k r_s) H_n(k r) exp(i n (phi - phi_s)),

    and the scattered field is the series of "series" above, so that

      c_n = (i / 4) (J_n(k r_s) + a_n H_n(k r_s)) exp(-i n phi_s)."""
    n_max = int(p["n_max"])
    r_s, phi_s = np.hypot(p["x_src"], p["y_src"]), np.arctan2(p["y_src"], p["x_src"])
    n, a, k = mie(p, n_max)
    return n, 0.25j * (jv(n, k * r_s) + a * hankel1(n, k * r_s)) * np.exp(-1j * n * phi_s)


def read_coefficients(n_max):
    """Fourier-Bessel coefficients "c_n" of the total field, for "|n| <=
    n_max", written by GetDP in the files "c_n_<n + n_max>.txt" (see the .pro
    file)."""
    c = []
    for i in range(2 * n_max + 1):
        name = f"c_n_{i}.txt"
        if not os.path.exists(name):
            sys.exit(f"GetDP did not write {name}: check the PostOperation "
                     f"in {MODEL}.pro")
        data = np.loadtxt(name, ndmin=2)
        c.append(data[0, -2] + 1j * data[0, -1])
    return np.array(c)


def power_reference(p):
    """Normalized emitted power "1 + 4 Im[us(x_src)]", from the series."""
    us = series(p, np.array([p["x_src"]]), np.array([p["y_src"]]))[0]
    return 1 + 4 * us.imag


def relative_error(u, ref):
    """Relative error between two fields sampled on the same points."""
    return np.linalg.norm(u - ref) / np.linalg.norm(ref)


def formulations():
    """Relative L2 error on the Fourier-Bessel coefficients of the total field
    ("c_n" for "|n| <= n_max", see the .pro file), compared with the series, as
    a function of the number of elements per wavelength, for the total (solid
    lines) and scattered (dashed lines) field formulations and finite element
    orders 1 to 3 (curved elements), with PMLs thick enough for their
    reflection to be negligible (see photonics tutorial P05).

    With the scattered field formulation, whose unknown is smooth, the
    coefficients converge as "h^2p", with slopes close to 2, 4 and 6 for orders
    1, 2 and 3 (down to 3e-9 at order 3 for 24 elements per wavelength). With
    the total field formulation, the finite elements cannot represent the
    singularity of "G" at the source, which limits the accuracy of the whole
    solution: the error is larger, and the gain of the higher orders smaller
    (slopes of about 2, 3 and 3.4, and 1e-6 at order 3 for 24 elements per
    wavelength)."""
    nb_elem = np.array([4, 6, 8, 12, 16, 24])
    fig, ax = plt.subplots()
    for total, style in ((1, "-"), (0, "--")):
        kind = "total field" if total else "scattered field"
        for order in (1, 2, 3):
            err = []
            for n in nb_elem:
                print(f"FLAG_TOTAL = {total}, FE_order = {order}, "
                      f"nb_elem_wl = {n}")
                run(FLAG_TOTAL=total, FE_order=order, nb_elem_wl=n,
                    FLAG_CURVED=1, h_pml_wl=1.5)
                p = read_params()
                _, c_ref = coefficients_reference(p)
                err.append(relative_error(read_coefficients(int(p["n_max"])), c_ref))
            ax.loglog(nb_elem, err, "o" + style, color=f"C{order - 1}",
                      label=f"{kind}, order {order}")
    ax.set_xlabel("number of elements per wavelength")
    ax.set_ylabel("relative $L^2$ error on the coefficients $c_n$ (vs series)")
    ax.legend(fontsize="small", ncol=2)
    fig.savefig("fig_formulations.png", dpi=150)


def power():
    """Normalized emitted power as a function of the wavelength, computed with
    both formulations and with the series. With the total field formulation,
    the power balance (emitted power minus power absorbed in the cylinder and
    the PMLs, see the .pro file) is also checked: it vanishes to round-off."""
    wavelengths = np.linspace(300, 900, 31)
    power_scattered, power_total = [], []
    ref = []
    balance = []
    for wl in wavelengths:
        for total in (0, 1):
            print(f"wavelength = {wl:.1f} nm, FLAG_TOTAL = {total}")
            run(FLAG_TOTAL=total, lambda0=wl, FLAG_CURVED=1, FE_order=2)
            if total:
                power_total.append(read("power"))
                balance.append(read("balance"))
            else:
                power_scattered.append(read("power"))
        ref.append(power_reference(read_params()))
    print(f"total field: max |emitted - absorbed power| = "
          f"{np.max(np.abs(balance)):.1e}")
    fig, ax = plt.subplots()
    ax.plot(wavelengths, ref, "k", label="Mie series")
    ax.plot(wavelengths, power_total, "o", mfc="none", label="FEM, total field formulation")
    ax.plot(wavelengths, power_scattered, "x", label="FEM, scattered field formulation")
    ax.set_xlabel("wavelength in vacuum [nm]")
    ax.set_ylabel(r"normalized emitted power $P / P_\mathrm{bg}$")
    ax.legend()
    fig.savefig("fig_power.png", dpi=150)


def far_field(n, c, phi):
    """Far-field radiation pattern from the Fourier-Bessel coefficients.

    Outside the circle of radius r_dom, the total field is
    "u = sum_n c_n H_n(k r) exp(i n phi)". Far from the structure, the Hankel
    function behaves as "H_n(k r) ~ sqrt(2 / (pi k r)) exp(i (k r - n pi / 2 -
    pi / 4))", so that the field is an outgoing cylindrical wave of angular
    amplitude "f(phi) = sum_n c_n (-i)^n exp(i n phi)". The pattern
    "|f|^2" is normalized by that of the source alone in the background, which
    is isotropic ("|f| = 1/4" for "G", by the Jacobi-Anger expansion): its mean
    over the directions is then the power radiated to infinity, divided by the
    power emitted by the same source in the background."""
    f = np.zeros(len(phi), dtype=complex)
    for i in range(len(phi)):
        f[i] = np.sum(c * (-1j) ** n * np.exp(1j * n * phi[i]))
    return np.abs(f) ** 2 / (1 / 4) ** 2


def radiation_pattern():
    """Radiation pattern of the point source near the cylinder, for one
    realization of the parameters (the default ones, with order 2 curved
    elements and 12 elements per wavelength): computed from the series
    coefficients and from the coefficients of the finite element solution.

    Both come from the same "c_n" as in "formulations", which are the only
    output of the model needed here: the near field computed in the whole
    domain (PMLs included) gives the field at infinity through a single
    circle.

    This shows how the free-space radiation pattern (a circle in 2D) is
    deformed by a scatterer in the vicinity of the point source."""
    run(FLAG_CURVED=1, FE_order=2, nb_elem_wl=12, h_pml_wl=1.5)
    p = read_params()
    n, c_ref = coefficients_reference(p)
    c_fem = read_coefficients(int(p["n_max"]))
    phi = np.linspace(0, 2 * np.pi, 361)
    d_ref = far_field(n, c_ref, phi)
    d_fem = far_field(n, c_fem, phi)
    print(f"max |FEM - series| / max(series) = "
          f"{np.max(np.abs(d_fem - d_ref)) / np.max(d_ref):.1e}")
    print(f"power radiated to infinity / power emitted in the background: "
          f"{np.mean(d_ref):.4f} (series), {np.mean(d_fem):.4f} (FEM)")

    fig = plt.figure(figsize=(10, 4.5))
    ax = fig.add_subplot(1, 2, 1, projection="polar")
    ax.plot(phi, d_ref, "k", label="series")
    ax.plot(phi[::10], d_fem[::10], "o", mfc="none", label="FEM")
    ax.set_title("radiation pattern (normalized by the source alone)")
    ax.set_rlabel_position(135)
    ax.legend(loc="lower right", bbox_to_anchor=(1.15, -0.1), fontsize="small")
    ax = fig.add_subplot(1, 2, 2)
    ax.semilogy(np.degrees(phi), np.abs(d_fem - d_ref) / np.max(d_ref), "k")
    ax.set_xlabel(r"direction $\varphi$ [deg]")
    ax.set_ylabel(r"$|\mathrm{FEM} - \mathrm{series}| / \max(\mathrm{series})$")
    fig.tight_layout()
    fig.savefig("fig_pattern.png", dpi=150)


# The code below is executed when the file is run as a script (see the driver of
# photonics tutorial P01):
if __name__ == "__main__":
    if len(sys.argv) > 1:
        study = sys.argv[1]
    else:
        study = "all"

    if study == "formulations":
        formulations()
    elif study == "power":
        power()
    elif study == "radiation_pattern":
        radiation_pattern()
    elif study == "all":
        formulations()
        power()
        radiation_pattern()
    else:
        sys.exit("usage: python green_function_scattering_2D_driver.py "
                 "[formulations|power|radiation_pattern] [-setnumber name value ...]")

    # Display the figures (they are also saved as PNG files):
    plt.show()
