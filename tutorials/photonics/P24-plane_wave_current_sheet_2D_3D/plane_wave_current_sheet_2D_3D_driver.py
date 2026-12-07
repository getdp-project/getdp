# Python driver for photonics tutorial P24 (plane wave created by a current
# sheet on a sphere, in 3D, or on a circle, in 2D).
#
# See the driver of photonics tutorial P01 for an introduction to drivers, and
# that of photonics tutorial P12 for the convergence of edge elements. Two
# studies are implemented:
#
#   convergence  relative L2 errors on E and H in the ball (disk), against the
#                plane wave, as functions of the mean size h of the elements,
#                for several spaces of edge elements, in 3D and in 2D;
#   scatterer    the sphere of photonics tutorial P17 (3D) and the cylinder of
#                photonics tutorial P05 (2D), with their parameters, in the
#                ball: efficiencies and total field along a line, compared with
#                the Mie series.
#
# Usage:
#
#   python plane_wave_current_sheet_2D_3D_driver.py  (both studies)
#   python plane_wave_current_sheet_2D_3D_driver.py convergence
#   python plane_wave_current_sheet_2D_3D_driver.py scatterer
#
# The driver must be launched from the directory containing the model files.
# Additional ONELAB parameters can be given after the name of the study, and are
# passed on to Gmsh and GetDP, e.g.:
#
#   python plane_wave_current_sheet_2D_3D_driver.py convergence \
#       -setnumber phi0_deg 0
#
# Requirements: Python 3 with numpy and matplotlib, and scipy (1.15 or later,
# for "sph_legendre_p") for the study "scatterer".

import os
import shutil
import subprocess
import sys

import matplotlib.pyplot as plt
import numpy as np
from matplotlib.ticker import NullLocator

# Branch performance-improvements: GetDP in serial or on MPI ranks, according
# to the environment variable GETDP_MODE (see ../tests/getdp_mode.py):
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                os.pardir, "tests"))
import getdp_mode  # noqa: E402

# scipy (1.15 or later, for "sph_legendre_p") is only needed by the study
# "scatterer", for the Mie series:
try:
    from scipy.special import (h1vp, hankel1, jv, jvp, sph_legendre_p,
                               spherical_jn, spherical_yn)
    HAVE_SCIPY = True
except ImportError:
    HAVE_SCIPY = False

# Location of the Gmsh and GetDP executables: adapt these two lines to your
# installation (see the driver of photonics tutorial P01 for examples):
GMSH = "/Applications/Gmsh.app/Contents/MacOS/gmsh"
GETDP = "/Applications/Gmsh.app/Contents/MacOS/getdp"

# (with GETDP_MODE, ../tests/getdp_mode.py runs its own Gmsh and GetDP)
for exe in (GMSH, GETDP):
    if not getdp_mode.MODE and shutil.which(exe) is None:
        sys.exit(f"Cannot run '{exe}': check GMSH and GETDP paths at the top of "
                 f"{os.path.basename(__file__)}")

MODEL = "plane_wave_current_sheet_2D_3D"

# Results written by the PostOperation "Map_and_Errors" and read by this driver:
RESULTS = ("err_E", "err_H", "h", "Q_ext", "Q_abs", "Q_sca", "E_line")

# ONELAB parameters given on the command line after the name of the study:
ONELAB_PARAMS = sys.argv[2:]

# Verbosity of Gmsh and GetDP, from 0 (silent) to larger values for more
# output (see the driver of photonics tutorial P01):
GMSH_VERBOSITY = 0
GETDP_VERBOSITY = 0


def run(dim, **params):
    """Mesh the geometry and solve the problem in dimension "dim" (2 or 3),
    with the given ONELAB parameters, e.g. run(3, FE_order=2, nb_elem_wl=8)."""
    args = ["-setnumber", "dim", str(dim)] + list(ONELAB_PARAMS)
    for name, value in params.items():
        args += ["-setnumber", name, str(value)]
    for name in RESULTS:
        if os.path.exists(name + ".txt"):
            os.remove(name + ".txt")
    getdp_mode.run([GMSH, MODEL + ".geo", f"-{dim}", "-v",
                    str(GMSH_VERBOSITY)] + args, check=True)
    getdp_mode.run([GETDP, MODEL + ".pro", "-solve", "Wav", "-pos",
                    "Map_and_Errors", "-v", str(GETDP_VERBOSITY)] + args,
                   check=True)


def read(name):
    """Read a value printed by GetDP in "name.txt" (see photonics tutorial
    P01): its real and imaginary parts are the last two columns, and we
    return the real part."""
    if not os.path.exists(name + ".txt"):
        sys.exit(f"GetDP did not write {name}.txt: check the PostOperation "
                 f"in {MODEL}.pro")
    return np.loadtxt(name + ".txt", ndmin=2)[0, -2]


# Orders of the edge elements of the study (the values of "FE_order" in the
# .pro file), and the meshes (numbers of elements per wavelength) for each
# dimension and order: in 3D, the finest mesh of the order 2 has about 120k
# unknowns (with fewer than 4 elements per wavelength, the size of the
# elements is set by the curvature of the sphere, see the .geo file).
SPACES = {0: "order 0 (Whitney)", 1: "order 1", 2: "order 2"}
MESHES = {3: {0: [4, 5, 6, 8, 10], 1: [4, 5, 6, 8, 10], 2: [4, 5, 6, 8]},
          2: {space: [5, 7, 10, 14, 20, 28, 40] for space in (0, 1, 2)}}
# Parameters of the study for each dimension, so that it does not depend on the
# defaults of the ONELAB parameters: wavelength, radius of the domain and PML
# thickness (in wavelengths), and highest multipole order. In 3D, a ball of
# half a wavelength, which keeps the numbers of unknowns above (about 3.3 times
# more with a radius of one wavelength), with "n_max = 12" (Wiscombe's rule of
# the .pro file asks for 11; the default 16, for one wavelength, makes the
# finest mesh 1.5 times longer to compute), and the default PML (half a
# wavelength), whose reflection (about 2e-3, see the .pro file) is smaller than
# the errors of these meshes; in 2D, a disk of one wavelength and "n_max = 16"
# (the defaults) and a PML of one wavelength, the meshes being much finer:
CONVERGENCE = {3: dict(lambda0=633, r_dom_wl=0.5, h_pml_wl=0.5, n_max=12),
               2: dict(lambda0=400, r_dom_wl=1, h_pml_wl=1, n_max=16)}


def convergence():
    """Relative L2 errors on E and H in the ball (3D, top) or in the disk (2D,
    bottom), against the plane wave, as functions of the mean size "h" of the
    elements there (measured by GetDP from their number, see the .pro file),
    for the edge elements of orders 0, 1 and 2 (see the FunctionSpace in the
    .pro file). The slopes over the three finest meshes are given in the
    legends. The study takes about 4 minutes.

    As in photonics tutorial P12, the error on E is expected to decrease as
    "h", "h^2" and "h^3", and that on H (the curl of E) as "h", "h" and
    "h^2": the order 1 improves the field but not its curl (the curves of the
    orders 0 and 1 coincide for H). The current sheet does not change these
    rates: the slopes are 1.0 and 1.7 on E and 1.1 and 1.0 on H in 3D, 1.0
    and 2.0 on E and 1.0 and 1.0 on H in 2D, for the orders 0 and 1. In 3D,
    at order 2 (slopes 2.5 on E and 2.0 on H), the error on E converges as
    "h^3" in the inner part of the ball, and more slowly in the elements next
    to the sheet and to the PML, whose reflection (about 2e-3, see the .pro
    file) is also not far below the errors of the finest mesh. In 2D, at order
    2 (slopes 2.8 on E and 2.0 on H), the error on E decreases as "h^3" (slopes
    3.0 to 3.3 between successive meshes) down to 3e-5, and more slowly on the
    finest mesh (1.3e-5), which approaches the reflection of the PML of one
    wavelength (about 4e-6, see the .pro file)."""
    errors = {}
    for dim in (2, 3):
        for space, meshes in MESHES[dim].items():
            h, err_e, err_h = [], [], []
            for n in meshes:
                print(f"dim = {dim}, FE_order = {space}, nb_elem_wl = {n}")
                run(dim, FE_order=space, nb_elem_wl=n, **CONVERGENCE[dim])
                # Mean size of the elements of the ball, measured by GetDP (see
                # the .pro file):
                h.append(read("h"))
                err_e.append(read("err_E"))
                err_h.append(read("err_H"))
            errors[dim, space] = (np.array(h), np.array(err_e), np.array(err_h))

    # Ticks of the mesh sizes, in nm (wavelengths of CONVERGENCE):
    ticks = {3: [70, 80, 100, 120, 150], 2: [10, 15, 20, 30, 50, 70]}
    fig, axes = plt.subplots(2, 2, figsize=(11, 8.5))
    for row, dim in enumerate((3, 2)):
        for col, name in enumerate(("E", "H")):
            ax = axes[row, col]
            for k, space in enumerate(SPACES):
                if (dim, space) not in errors:
                    continue
                h, err_e, err_h = errors[dim, space]
                err = err_e if name == "E" else err_h
                # Slope over the three finest meshes (unstructured meshes make
                # the errors slightly irregular):
                s = np.polyfit(np.log(h[-3:]), np.log(err[-3:]), 1)[0]
                ax.loglog(h, err, "o-", color=f"C{k}",
                          label=f"{SPACES[space]} (slope {s:.1f})")
            where = "ball (3D)" if dim == 3 else "disk (2D)"
            ax.set_title(rf"({'abcd'[2 * row + col]}) $\mathbf{{{name}}}$ in the {where}",
                         fontsize="medium")
            ax.xaxis.set_minor_locator(NullLocator())
            ax.set_xticks(ticks[dim], [str(t) for t in ticks[dim]])
            ax.set_xlabel("mean size $h$ of the elements of the "
                          f"{where[:-5]} [nm]")
            ax.set_ylabel(rf"relative $L^2$ error on $\mathbf{{{name}}}$")
            ax.legend(fontsize="small", loc="lower right")
    fig.tight_layout()
    fig.savefig("fig_convergence.png", dpi=150)


# Study "scatterer": the parameters of the sphere of photonics tutorial P17 (in
# water, at normal incidence along -z, p polarization) and of the cylinder of
# photonics tutorial P05 (in vacuum, the plane wave coming from +y: "theta0 = 0"
# in P05 is "phi0 = 90" degrees here, and the polarization is H parallel to z,
# that of the 2D model, see the .pro file). The current sheet is the sphere
# (circle) where the PMLs of P17 (P05) start: at a quarter of a wavelength from
# the sphere, and at 400 nm from the axis of the cylinder, both followed by a
# PML of one wavelength; "n_max" follows the rule of the .pro file (16 for the
# circle of radius one wavelength).
LAMBDA_P17, EPSR_BG_P17, R_P17 = 600, 1.7689, 50
SCATTERERS = {
    3: dict(lambda0=LAMBDA_P17, epsr_bg=EPSR_BG_P17, r_scat=R_P17,
            epsr_scat_re=9, epsr_scat_im=1,
            r_dom_wl=0.25 + R_P17 * np.sqrt(EPSR_BG_P17) / LAMBDA_P17,
            h_pml_wl=1, theta0_deg=0, phi0_deg=0, psi0_deg=0, nb_elem_wl=6,
            nb_elem_scat=6, n_max=12),
    2: dict(lambda0=400, epsr_bg=1, r_scat=100, epsr_scat_re=9, epsr_scat_im=1,
            r_dom_wl=1, h_pml_wl=1, phi0_deg=90, nb_elem_wl=10, n_max=16)}


def read_line():
    """Points and total field printed by GetDP along the line across the
    scatterer (see the PostOperation): coordinates in columns 2 to 4, then the
    real and imaginary parts of the three components in the last six columns
    (as in the driver of photonics tutorial P17)."""
    if not os.path.exists("E_line.txt"):
        sys.exit(f"GetDP did not write E_line.txt: check the PostOperation "
                 f"in {MODEL}.pro")
    data = np.loadtxt("E_line.txt", ndmin=2)
    return data[:, 2:5], data[:, -6:-3] + 1j * data[:, -3:]


# Plane wave of photonics tutorials P12 and P17 (see the .pro file): wave vector
# and polarization (complex amplitude of the electric field).

def plane_wave(k, theta0, phi0, psi0):
    k1 = -k * np.array([np.sin(theta0) * np.cos(phi0),
                        np.sin(theta0) * np.sin(phi0), np.cos(theta0)])
    spol = np.array([np.sin(phi0), -np.cos(phi0), 0])
    E_p = -np.cross(k1, spol) / k
    return k1, np.cos(psi0) * E_p - np.sin(psi0) * spol


# Mie series of the sphere, from the driver of photonics tutorial P17 (see
# there for the notations): vector spherical harmonics, vector spherical wave
# functions, Mie coefficients of Bohren and Huffman, efficiencies and total
# field.

def indices(n_max):
    """List of the pairs (n, m), p = 1 ... n_max (n_max + 2)."""
    nm = []
    for p in range(1, n_max * (n_max + 2) + 1):
        n = int(np.floor(np.sqrt(p)))
        nm.append((n, n * (n + 1) - p))
    return nm


def vsh(n, m, theta, phi):
    """Vector spherical harmonics X, Y, Z (functions "Xnm", "Ynm" and "Znm" of
    GetDP), in Cartesian components (arrays of shape (..., 3))."""
    P, dP = sph_legendre_p(n, m, theta, diff_n=1)
    c = 1 / np.sqrt(n * (n + 1))
    e = np.exp(1j * m * phi)
    u = 1j * m * P / np.sin(theta) * c * e
    s = dP * c * e
    st, ct, sp, cp = np.sin(theta), np.cos(theta), np.sin(phi), np.cos(phi)
    e_r = np.stack([st * cp, st * sp, ct], -1)
    e_t = np.stack([ct * cp, ct * sp, -st], -1)
    e_p = np.stack([-sp, cp, 0 * sp], -1)
    X = u[..., None] * e_t - s[..., None] * e_p
    Y = (P * e)[..., None] * e_r
    Z = s[..., None] * e_t + u[..., None] * e_p
    return X, Y, Z


def vswf(n, m, xyz, k, regular):
    """M and N functions at the points xyz, regular ("j_n") or outgoing ("h_n =
    j_n + i y_n")."""
    r = np.linalg.norm(xyz, axis=-1)
    X, Y, Z = vsh(n, m, np.arccos(xyz[..., 2] / r),
                  np.arctan2(xyz[..., 1], xyz[..., 0]))
    x = k * r
    z, dz = spherical_jn(n, x), spherical_jn(n, x, True)
    if not regular:
        z, dz = z + 1j * spherical_yn(n, x), dz + 1j * spherical_yn(n, x, True)
    M = z[..., None] * X
    N = ((np.sqrt(n * (n + 1)) * z / x)[..., None] * Y
         + ((z + x * dz) / x)[..., None] * Z)
    return M, N


def mie_coefficients(n, x, m):
    """Mie coefficients a_n, b_n (scattered field) and c_n, d_n (field inside)
    of Bohren and Huffman, for the size parameter x and the relative index m."""
    def j(z): return spherical_jn(n, z)
    def h(z): return spherical_jn(n, z) + 1j * spherical_yn(n, z)
    def dpsi(z): return j(z) + z * spherical_jn(n, z, True)
    def dxi(z): return h(z) + z * (spherical_jn(n, z, True)
                                   + 1j * spherical_yn(n, z, True))
    mx = m * x
    a = ((m * mx * j(mx) * dpsi(x) - x * j(x) * dpsi(mx))
         / (m * mx * j(mx) * dxi(x) - x * h(x) * dpsi(mx)))
    b = ((mx * j(mx) * dpsi(x) - m * x * j(x) * dpsi(mx))
         / (mx * j(mx) * dxi(x) - m * x * h(x) * dpsi(mx)))
    c = (j(x) * dxi(x) - h(x) * dpsi(x)) / (j(mx) * dxi(x) - h(x) * dpsi(mx))
    d = (m * (j(x) * dxi(x) - h(x) * dpsi(x))
         / (m**2 * j(mx) * dxi(x) - h(x) * dpsi(mx)))
    return a, b, c, d


def mie_efficiencies(r, epsr, lambda0, epsr_bg, n_max=30):
    """Extinction, absorption and scattering efficiencies of a sphere."""
    k = 2 * np.pi * np.sqrt(epsr_bg) / lambda0
    x, m = k * r, np.sqrt(complex(epsr) / epsr_bg)
    q_ext = q_sca = 0
    for n in range(1, n_max + 1):
        a, b, _, _ = mie_coefficients(n, x, m)
        q_ext += (2 * n + 1) * (a + b).real
        q_sca += (2 * n + 1) * (abs(a)**2 + abs(b)**2)
    q_ext, q_sca = 2 * q_ext / x**2, 2 * q_sca / x**2
    return q_ext, q_ext - q_sca, q_sca


def mie_field(xyz, r, epsr, lambda0, epsr_bg, theta0, phi0, psi0, n_max=15):
    """Total field at the points xyz (array of shape (N, 3)) for a sphere of
    radius r centered at the origin."""
    k = 2 * np.pi * np.sqrt(epsr_bg) / lambda0
    m = np.sqrt(complex(epsr) / epsr_bg)
    k1, E0 = plane_wave(k, theta0, phi0, psi0)
    k_hat = k1 / k
    theta_k = np.arccos(np.clip(k_hat[2], -1, 1))
    phi_k = np.arctan2(k_hat[1], k_hat[0])
    inside = np.linalg.norm(xyz, axis=1) < r
    E = np.zeros(xyz.shape, complex)
    E[~inside] = E0 * np.exp(1j * xyz[~inside] @ k1)[:, None]
    for (n, mm) in indices(n_max):
        X, _, Z = vsh(n, mm, theta_k, phi_k)
        a_h = 4 * np.pi * 1j**n * np.dot(X.conj(), E0)
        a_e = 4 * np.pi * 1j**(n - 1) * np.dot(Z.conj(), E0)
        a, b, c, d = mie_coefficients(n, k * r, m)
        M, N = vswf(n, mm, xyz[~inside], k, False)
        E[~inside] += -b * a_h * M - a * a_e * N
        M, N = vswf(n, mm, xyz[inside], k * m, True)
        E[inside] += c * a_h * M + d * a_e * N
    return E


# Series of the cylinder for H parallel to z (the polarization of the 2D model),
# from the driver of photonics tutorial P05: "H_z = H0 sum_n i^n exp(i n (phi -
# phi_k)) R_n(r)", with "phi_k" the direction of "k1", "R_n = J_n(k r) + a_n
# H_n(k r)" outside and "c_n J_n(k_s r)" inside, from the continuity of "H_z"
# and of "dH_z / dr / epsr" at "r = R". The electric field follows from "E = i
# / (omega eps0 epsr) curl H" (with "omega mu0 H0 = (k1 /\ E0) . z").

def cylinder_coefficients(n, R, epsr, lambda0, epsr_bg):
    """Coefficients a_n and c_n of the cylinder of radius R and permittivity
    epsr, for the orders n (array), and the wavenumbers outside and inside."""
    k0 = 2 * np.pi / lambda0
    k, ks = k0 * np.sqrt(epsr_bg), k0 * np.sqrt(complex(epsr))
    x, xs = k * R, ks * R
    a = ((ks / epsr * jvp(n, xs) * jv(n, x)
          - k / epsr_bg * jv(n, xs) * jvp(n, x))
         / (k / epsr_bg * jv(n, xs) * h1vp(n, x)
            - ks / epsr * jvp(n, xs) * hankel1(n, x)))
    c = (jv(n, x) + a * hankel1(n, x)) / jv(n, xs)
    return a, c, k, ks


def cylinder_efficiencies(R, epsr, lambda0, epsr_bg, n_max=30):
    """Extinction, absorption and scattering efficiencies of the cylinder, per
    unit length and normalized by its diameter (as in photonics tutorial
    P05)."""
    n = np.arange(-n_max, n_max + 1)
    a, _, k, _ = cylinder_coefficients(n, R, epsr, lambda0, epsr_bg)
    q_sca = 2 / (k * R) * np.sum(np.abs(a) ** 2)
    q_ext = -2 / (k * R) * np.sum(a.real)
    return q_ext, q_ext - q_sca, q_sca


def cylinder_field(xyz, R, epsr, lambda0, epsr_bg, phi0, n_max=30):
    """Total electric field (in the plane z = 0) at the points xyz, for the
    plane wave of the 2D model coming from the direction phi0."""
    n = np.arange(-n_max, n_max + 1)
    a, c, k, ks = cylinder_coefficients(n, R, epsr, lambda0, epsr_bg)
    k0 = 2 * np.pi / lambda0
    k1, E0 = plane_wave(k, np.pi / 2, phi0, np.pi / 2)
    phi_k = np.arctan2(k1[1], k1[0])
    E = np.zeros(xyz.shape, complex)
    for i, (x, y, _) in enumerate(xyz):
        r, phi = np.hypot(x, y), np.arctan2(y, x)
        w = 1j ** n * np.exp(1j * n * (phi - phi_k))
        if r < R:
            R_n, dR_n, eps = c * jv(n, ks * r), c * ks * jvp(n, ks * r), epsr
        else:
            R_n = jv(n, k * r) + a * hankel1(n, k * r)
            dR_n = k * (jvp(n, k * r) + a * h1vp(n, k * r))
            eps = epsr_bg
        dh_dr, dh_dphi = np.sum(w * dR_n), np.sum(1j * n * w * R_n)
        dh_dx = np.cos(phi) * dh_dr - np.sin(phi) / r * dh_dphi
        dh_dy = np.sin(phi) * dh_dr + np.cos(phi) / r * dh_dphi
        C = 1j / (k0**2 * eps) * np.cross(k1, E0)[2]
        E[i, :2] = C * dh_dy, -C * dh_dx
    return E


def scatterer():
    """The sphere of photonics tutorial P17 (3D, radius 50 nm, permittivity 9 +
    i, in water, at 600 nm) and the cylinder of photonics tutorial P05 (2D,
    radius 100 nm, permittivity 9 + i, in vacuum, at 400 nm), with the
    parameters of these tutorials (see SCATTERERS), inside the current sheet:
    efficiencies (Q_sca = Q_ext - Q_abs, see the .pro file) and total field
    along a line across the scatterer, compared with the Mie series. The study
    takes about 15 seconds.

    With the default edge elements of order 2, in 2D, the efficiencies agree
    with the series within 4e-4, and the field on the line within 4e-4:
    better than P05 itself with H parallel and its cylindrical PML (6e-3 on
    Q_abs, with nodal elements of order 2). In 3D, they agree within 3.4e-3
    (Q_ext 8e-4, Q_abs 3.1e-3, Q_sca 3.4e-3), and the field on the line
    within 5.4e-3, as P17 with the same mesh sizes (2.5e-3, 3e-4 and 4.3e-3).
    In the total field formulation, the incident wave itself is discretized,
    whereas the scattered field formulation of P17 only discretizes the field
    scattered by this small sphere: this needs the order 2, whose error on E
    in the empty ball is much smaller than that of the orders 0 and 1 (see
    the study "convergence")."""
    if not HAVE_SCIPY:
        sys.exit("The study 'scatterer' needs scipy 1.15 or later")
    fig, axes = plt.subplots(1, 2, figsize=(11, 4))
    for ax, dim in zip(axes, (3, 2)):
        p = SCATTERERS[dim]
        run(dim, scatterer=1, **p)
        q = [read(name) for name in ("Q_ext", "Q_abs", "Q_sca")]
        r, epsr = p["r_scat"], complex(p["epsr_scat_re"], p["epsr_scat_im"])
        lambda0, epsr_bg = p["lambda0"], p["epsr_bg"]
        xyz, E = read_line()
        if dim == 3:
            q_ref = mie_efficiencies(r, epsr, lambda0, epsr_bg)
            angles = [np.radians(p[f"{a}0_deg"])
                      for a in ("theta", "phi", "psi")]
            E_ref = mie_field(xyz, r, epsr, lambda0, epsr_bg, *angles)
            name = "sphere of P17 (3D)"
        else:
            q_ref = cylinder_efficiencies(r, epsr, lambda0, epsr_bg)
            E_ref = cylinder_field(xyz, r, epsr, lambda0, epsr_bg,
                                   np.radians(p["phi0_deg"]))
            name = "cylinder of P05 (2D)"
        # Points within 2 % of the radius from the surface of the scatterer
        # are left out, as in the driver of P17: the curved elements only
        # approximate the surface, and the normal component of the field jumps
        # across it.
        keep = np.abs(np.linalg.norm(xyz, axis=1) - r) > 0.02 * r
        err = (np.linalg.norm(E[keep] - E_ref[keep])
               / np.linalg.norm(E_ref[keep]))
        print(f"{name}: Q_ext {q[0]:.6f}, Q_abs {q[1]:.6f}, Q_sca {q[2]:.6f}; "
              f"Mie {q_ref[0]:.6f}, {q_ref[1]:.6f}, {q_ref[2]:.6f} (relative "
              "differences " + ", ".join(f"{q[i] / q_ref[i] - 1:+.1e}"
                                         for i in range(3))
              + f"); field on the line {err:.1e}")
        ax.plot(xyz[:, 0], np.linalg.norm(E, axis=1),
                label="FEM, current sheet")
        ax.plot(xyz[:, 0], np.linalg.norm(E_ref, axis=1), "k--",
                label="Mie series")
        for x in (-r, r):
            ax.axvline(x, color="0.6", lw=0.8)
        ax.set_title(name, fontsize="medium")
        where = f"$y$ = {0.2 * r:g} nm"
        if dim == 3:
            where += f", $z$ = {0.1 * r:g} nm"
        ax.set_xlabel(f"$x$ [nm] ({where})")
        ax.set_ylabel(r"$|\mathbf{E}|$ (total field)")
        ax.legend(fontsize="small")
    fig.tight_layout()
    fig.savefig("fig_scatterer.png", dpi=150)


# The code below is executed when the file is run as a script (see the driver of
# photonics tutorial P01):
if __name__ == "__main__":
    if len(sys.argv) > 1:
        study = sys.argv[1]
    else:
        study = "all"

    if study in ("convergence", "all"):
        convergence()
    if study in ("scatterer", "all"):
        scatterer()
    if study not in ("convergence", "scatterer", "all"):
        sys.exit("usage: python plane_wave_current_sheet_2D_3D_driver.py "
                 "[convergence|scatterer] [-setnumber name value ...]")

    # Display the figures (they are also saved as PNG files):
    plt.show()
