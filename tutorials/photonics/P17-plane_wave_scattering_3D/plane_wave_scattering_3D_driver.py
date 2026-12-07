# Python driver for photonics tutorial P17 (scattering of a plane wave by a
# sphere in 3D).
#
# See the driver of photonics tutorial P01 for the general structure. Four
# studies are implemented; the default run ("all") runs the four of them
# (about 8 minutes), each can also be run by name:
#
#   mie          efficiencies and total field along a line, compared with the
#                Mie series written below, for both types of PMLs;
#   multipoles   coefficients of the multipole expansion of the scattered
#                field, compared one by one with those of the Mie series, at
#                normal and oblique incidence;
#   convergence  errors vs the mesh size;
#   kerker       silicon sphere in air, from 450 to 850 nm: contributions of
#                the dipoles and quadrupoles to the scattering, forward and
#                backward scattering (the two Kerker conditions) and far field,
#                all from the coefficients of the multipole expansion computed
#                by GetDP, compared with the Mie series; the permittivity of
#                silicon is tabulated, from the Python package refidx (the
#                study is skipped if refidx is not installed: "pip install
#                refidx").
#
# Usage:
#
#   python plane_wave_scattering_3D_driver.py               (the four studies)
#   python plane_wave_scattering_3D_driver.py mie
#   python plane_wave_scattering_3D_driver.py multipoles
#   python plane_wave_scattering_3D_driver.py convergence
#   python plane_wave_scattering_3D_driver.py kerker
#
# The driver must be launched from the directory containing the model files.
# Additional ONELAB parameters can be given after the name of the study, and are
# passed on to Gmsh and GetDP, e.g.:
#
#   python plane_wave_scattering_3D_driver.py mie -setnumber nb_elem_wl 8
#
# Requirements: Python 3 with numpy, matplotlib and scipy (1.15 or later, for
# "sph_legendre_p"), and refidx for the study "kerker".

import os
import shutil
import subprocess
import sys

import matplotlib.pyplot as plt
import numpy as np
from scipy.special import sph_legendre_p, spherical_jn, spherical_yn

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

MODEL = "plane_wave_scattering_3D"

# ONELAB parameters given on the command line after the name of the study:
ONELAB_PARAMS = sys.argv[2:]

# Verbosity of Gmsh and GetDP, from 0 (silent) to larger values for more
# output (see the driver of photonics tutorial P01):
GMSH_VERBOSITY = 0
GETDP_VERBOSITY = 0

# Default parameters of the model (see "plane_wave_scattering_3D_common.pro"),
# used by the references below:
LAMBDA0 = 600
R_SPH = 50
EPSR_BG = 1.7689
EPSR_SPH = 9 + 1j

POLS = (("p", 0), ("s", np.pi / 2))

# Silicon sphere of the study "kerker" (diameter 150 nm, in air), and the
# wavelengths (nm) computed with the finite elements, denser around the
# electric dipole resonance (497 nm), the second Kerker condition (566 nm),
# the magnetic dipole resonance (611 nm) and the first Kerker condition (659
# nm):
R_SI = 75
EPSR_BG_SI = 1
KERKER_WAVELENGTHS = np.array([480, 497, 530, 566, 590, 611, 630, 659, 700,
                               760, 850])


def run(**params):
    """Mesh the geometry and solve for both polarizations, with the given ONELAB
    parameters, e.g. run(pml_type=0, nb_elem_wl=8)."""
    args = list(ONELAB_PARAMS)
    for name, value in params.items():
        args += ["-setnumber", name, str(value)]
    for pol, _ in POLS:
        for name in ("Q_ext", "Q_abs", "Q_sca", "balance", "E_line",
                     "Q_sca_mult", "multipoles"):
            if os.path.exists(f"{name}_{pol}.txt"):
                os.remove(f"{name}_{pol}.txt")
    getdp_mode.run([GMSH, MODEL + ".geo", "-3", "-v",
                    str(GMSH_VERBOSITY)] + args, check=True)
    getdp_mode.run([GETDP, MODEL + ".pro", "-solve", "Wav_polarizations", "-v",
                    str(GETDP_VERBOSITY)] + args, check=True)


def read_value(name):
    """Value printed by GetDP in "name.txt" (real part in the next-to-last
    column, see photonics tutorial P01)."""
    if not os.path.exists(name + ".txt"):
        sys.exit(f"GetDP did not write {name}.txt: check the PostOperation in "
                 f"{MODEL}.pro")
    return np.loadtxt(name + ".txt", ndmin=2)[0, -2]


def read_efficiencies():
    """Efficiencies (extinction, absorption, scattering) and energy balance of
    both polarizations, as a dictionary indexed by "p" and "s"."""
    return {pol: [read_value(f"{q}_{pol}") for q in ("Q_ext", "Q_abs", "Q_sca",
                                                     "balance")]
            for pol, _ in POLS}


def read_line(pol):
    """Points and total field printed by GetDP along the line (see the
    PostOperation): coordinates in columns 2 to 4, then the real and
    imaginary parts of the three components in the last six columns."""
    data = np.loadtxt(f"E_line_{pol}.txt", ndmin=2)
    return data[:, 2:5], data[:, -6:-3] + 1j * data[:, -3:]


def read_multipoles(pol):
    """Coefficients of the multipole expansion of the scattered field printed
    by GetDP in "multipoles_pol.txt" (one line "0 Re Im" per coefficient,
    "f^h" then "f^e", see the PostOperation), as two complex arrays indexed by
    p - 1."""
    if not os.path.exists(f"multipoles_{pol}.txt"):
        sys.exit(f"GetDP did not write multipoles_{pol}.txt: check the "
                 f"PostOperation in {MODEL}.pro")
    data = np.loadtxt(f"multipoles_{pol}.txt", ndmin=2)
    f = data[:, -2] + 1j * data[:, -1]
    return f[:len(f) // 2], f[len(f) // 2:]


# Plane wave of photonics tutorials P12 and P14 (see the .pro file): wave vector
# and polarization (complex amplitude of the electric field).

def plane_wave(k, theta0, phi0, psi0):
    k1 = -k * np.array([np.sin(theta0) * np.cos(phi0),
                        np.sin(theta0) * np.sin(phi0), np.cos(theta0)])
    spol = np.array([np.sin(phi0), -np.cos(phi0), 0])
    E_p = -np.cross(k1, spol) / k
    return k1, np.cos(psi0) * E_p - np.sin(psi0) * spol


# Mie series, written with the vector spherical wave functions (VSWFs) "M_p"
# and "N_p" (see the .pro file, with their GetDP counterparts "Mnm" and
# "Nnm"), numbered by p = n (n + 1) - m. The plane
# wave "E0 exp(i k1 . r)" expands on the regular VSWFs as
#
#   E_inc = sum_p (a_p^h RgM_p + a_p^e RgN_p),
#   a_p^h = 4 Pi i^n Conj[X_p(k1 / k)] . E0,
#   a_p^e = 4 Pi i^(n - 1) Conj[Z_p(k1 / k)] . E0;
#
# the scattered field is "sum_p (-b_n a_p^h M_p - a_n a_p^e N_p)" (outgoing
# VSWFs) and the field inside the sphere "sum_p (c_n a_p^h RgM_p + d_n a_p^e
# RgN_p)" (regular VSWFs of wavenumber "k m"), with the Mie coefficients "a_n",
# "b_n", "c_n", "d_n" of Bohren and Huffman (ch. 4) and the relative refractive
# index "m" of the sphere.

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


def incident_coefficients(theta0, phi0, psi0, n_max):
    """Coefficients "a_p^h" and "a_p^e" of the plane wave on the regular VSWFs
    (see above), for p = 1 ... n_max (n_max + 2), as two complex arrays
    indexed by p - 1."""
    k_hat, E0 = plane_wave(1, theta0, phi0, psi0)
    theta_k = np.arccos(np.clip(k_hat[2], -1, 1))
    phi_k = np.arctan2(k_hat[1], k_hat[0])
    a_h, a_e = [], []
    for (n, m) in indices(n_max):
        X, _, Z = vsh(n, m, theta_k, phi_k)
        a_h.append(4 * np.pi * 1j**n * np.dot(X.conj(), E0))
        a_e.append(4 * np.pi * 1j**(n - 1) * np.dot(Z.conj(), E0))
    return np.array(a_h), np.array(a_e)


def mie_multipoles(r, epsr, lambda0, epsr_bg, theta0, phi0, psi0, n_max):
    """Coefficients "f_p^h = -b_n a_p^h" and "f_p^e = -a_n a_p^e" of the
    scattered field of a sphere of radius r centered at the origin, for p = 1
    ... n_max (n_max + 2), as two complex arrays indexed by p - 1."""
    k = 2 * np.pi * np.sqrt(epsr_bg) / lambda0
    m = np.sqrt(complex(epsr) / epsr_bg)
    a_h, a_e = incident_coefficients(theta0, phi0, psi0, n_max)
    f_h, f_e = [], []
    for p, (n, _) in enumerate(indices(n_max)):
        a, b, _, _ = mie_coefficients(n, k * r, m)
        f_h.append(-b * a_h[p])
        f_e.append(-a * a_e[p])
    return np.array(f_h), np.array(f_e)


def mie_from_multipoles(f_h, f_e, theta0, phi0, psi0):
    """Mie coefficients a_n and b_n (n = 1 ... n_max) of a sphere, recovered
    from the coefficients "f_p^e = -a_n a_p^e" and "f_p^h = -b_n a_p^h" of the
    multipole expansion of its scattered field (computed by GetDP), by least
    squares over the orders m of each n (at normal incidence, only m = 1 and
    -1 are excited)."""
    n_max = int(round(np.sqrt(len(f_h) + 1))) - 1
    a_h, a_e = incident_coefficients(theta0, phi0, psi0, n_max)
    n_p = np.array([n for n, _ in indices(n_max)])
    a, b = [], []
    for n in range(1, n_max + 1):
        s = n_p == n
        a.append(-np.vdot(a_e[s], f_e[s]) / np.vdot(a_e[s], a_e[s]))
        b.append(-np.vdot(a_h[s], f_h[s]) / np.vdot(a_h[s], a_h[s]))
    return np.array(a), np.array(b)


def scattering_quantities(a, b, x):
    """From the Mie coefficients a_n and b_n (n = 1 ... n_max, at least 2) and
    the size parameter x = k_bg r: the contributions of the electric and
    magnetic dipoles (n = 1) and quadrupoles (n = 2) to the scattering
    efficiency, "2 (2n + 1) |a_n|^2 / x^2" and "2 (2n + 1) |b_n|^2 / x^2", their
    sum over n, and the forward and backward scattering efficiencies, "|sum
    (2n + 1) (a_n + b_n)|^2 / x^2" and "|sum (2n + 1) (-1)^n (a_n - b_n)|^2 /
    x^2" (Bohren and Huffman, sec. 4.6: 4 pi / (pi r^2) times the differential
    scattering cross-section in these directions)."""
    n = np.arange(1, len(a) + 1)
    w = 2 * n + 1
    return {"ED": 6 * abs(a[0])**2 / x**2, "MD": 6 * abs(b[0])**2 / x**2,
            "EQ": 10 * abs(a[1])**2 / x**2, "MQ": 10 * abs(b[1])**2 / x**2,
            "sca": 2 * np.sum(w * (abs(a)**2 + abs(b)**2)) / x**2,
            "forward": abs(np.sum(w * (a + b)))**2 / x**2,
            "backward": abs(np.sum(w * (-1.0)**n * (a - b)))**2 / x**2}


def amplitude_functions(a, b, theta):
    """Scattering amplitudes S1 (plane normal to the incident electric field)
    and S2 (plane of the incident electric field) of Bohren and Huffman (eq.
    4.74), at the scattering angles theta (0: forward), with the angular
    functions pi_n and tau_n of their upward recurrence (eq. 4.47)."""
    mu = np.cos(theta)
    pi_prev, pi_n = np.zeros_like(mu), np.ones_like(mu)
    S1 = S2 = 0
    for n in range(1, len(a) + 1):
        if n > 1:
            pi_prev, pi_n = pi_n, ((2 * n - 1) * mu * pi_n - n * pi_prev) / (n - 1)
        tau_n = n * mu * pi_n - (n + 1) * pi_prev
        c = (2 * n + 1) / (n * (n + 1))
        S1 = S1 + c * (a[n - 1] * pi_n + b[n - 1] * tau_n)
        S2 = S2 + c * (a[n - 1] * tau_n + b[n - 1] * pi_n)
    return S1, S2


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


def line_error(pol, psi0):
    """Relative L2 error of the total field along the line, vs the Mie series.
    The points within 2 % of the radius from the surface of the sphere are
    left out: there, the curved elements, which only approximate the sphere,
    may put a point on the wrong side of the surface, where the normal
    component of the field jumps."""
    xyz, E = read_line(pol)
    E_mie = mie_field(xyz, R_SPH, EPSR_SPH, LAMBDA0, EPSR_BG, 0, 0, psi0)
    keep = np.abs(np.linalg.norm(xyz, axis=1) - R_SPH) > 0.02 * R_SPH
    err = np.linalg.norm(E[keep] - E_mie[keep]) / np.linalg.norm(E_mie[keep])
    return xyz, E, E_mie, err


def mie():
    """Sphere (radius 50 nm, permittivity 9 + i, in water, at 600 nm, normal
    incidence along -z), both polarizations and both types of PMLs: efficiencies
    vs the Mie series (within 5e-3 on the default mesh), energy balance (to
    round-off), and total field along a line across the sphere (relative L2
    error of about 5e-3: the field near the sphere, which varies on the scale of
    its radius, is resolved by few elements of the background, see the study
    "convergence"). For a sphere, the two polarizations give the same
    efficiencies."""
    q_mie = mie_efficiencies(R_SPH, EPSR_SPH, LAMBDA0, EPSR_BG)
    print(f"Mie: Q_ext {q_mie[0]:.6f}, Q_abs {q_mie[1]:.6f}, Q_sca {q_mie[2]:.6f}")
    fig, axes = plt.subplots(1, 2, figsize=(11, 4), sharey=True)
    for pml_type, name in ((1, "spherical"), (0, "Cartesian")):
        run(pml_type=pml_type)
        q = read_efficiencies()
        for k, (pol, psi0) in enumerate(POLS):
            xyz, E, E_mie, err = line_error(pol, psi0)
            print(f"{name} PML, {pol} polarization: Q_ext {q[pol][0]:.6f}, Q_abs "
                  f"{q[pol][1]:.6f}, Q_sca {q[pol][2]:.6f} (relative differences "
                  + ", ".join(f"{q[pol][i] / q_mie[i] - 1:+.1e}" for i in range(3))
                  + f"), balance {q[pol][3]:.1e}, field on the line {err:.1e}")
            axes[k].plot(xyz[:, 0], np.linalg.norm(E, axis=1), label=f"FEM, {name} PML")
            if pml_type == 1:
                axes[k].plot(xyz[:, 0], np.linalg.norm(E_mie, axis=1), "k--",
                             label="Mie")
    for k, (pol, _) in enumerate(POLS):
        axes[k].set_title(f"{pol} polarization")
        axes[k].set_xlabel("$x$ [nm] ($y = 10$ nm, $z = 5$ nm)")
        axes[k].legend(fontsize="small")
    axes[0].set_ylabel(r"$|\mathbf{E}|$ (total field)")
    fig.tight_layout()
    fig.savefig("fig_mie.png", dpi=150)


def multipoles():
    """Sphere of the study "mie", spherical PML, at normal incidence (along -z:
    only the orders m = 1 and -1 are excited) and at oblique incidence (theta0 =
    40, phi0 = 30 degrees: all the orders m): coefficients of the multipole
    expansion of the scattered field computed by GetDP (see the .pro file),
    compared one by one with those of the Mie series, and scattering efficiency
    from the coefficients.

    The coefficients agree in modulus and phase, which checks the conventions
    of the VSWFs of GetDP, of the plane wave and of the Mie coefficients. On
    the default mesh, the dipole coefficients (n = 1), which dominate (k_bg
    r_sph = 0.7), are within about 8e-3 of the Mie series; the quadrupole ones
    (n = 2), twenty to a few hundred times smaller, have smaller absolute
    errors, hence relative errors of a few 1e-2 (up to 8e-2 for the
    smallest); the coefficients that vanish (e.g. m != 1 and -1 at normal
    incidence) are below 1e-3 of the largest one. The scattering efficiency
    from the coefficients is within about 4e-3 of the Mie series, as the power
    absorbed in the PMLs. With 9 elements per wavelength ("-setnumber
    nb_elem_wl 9 -setnumber nb_elem_sph 9"), the dipole coefficients are within
    2e-3 and the scattering efficiency from them within 3e-4 (2e-3 for the
    power absorbed in the PMLs): the differences are discretization errors,
    decreasing about as "h^3" or faster."""
    q_mie = mie_efficiencies(R_SPH, EPSR_SPH, LAMBDA0, EPSR_BG)
    fig, axes = plt.subplots(1, 2, figsize=(11, 4.5), sharey=True)
    for ax, (theta_deg, phi_deg) in zip(axes, ((0, 0), (40, 30))):
        run(theta0_deg=theta_deg, phi0_deg=phi_deg)
        q = read_efficiencies()
        for k, (pol, psi0) in enumerate(POLS):
            f_h, f_e = read_multipoles(pol)
            n_max = int(round(np.sqrt(len(f_h) + 1))) - 1
            r_h, r_e = mie_multipoles(R_SPH, EPSR_SPH, LAMBDA0, EPSR_BG,
                                      np.radians(theta_deg), np.radians(phi_deg),
                                      psi0, n_max)
            f, ref = np.concatenate([f_h, f_e]), np.concatenate([r_h, r_e])
            labels = [f"{t}(n = {n}, m = {mm:+d})" for t in "MN"
                      for (n, mm) in indices(n_max)]
            scale = np.max(np.abs(ref))
            print(f"theta0 = {theta_deg}, phi0 = {phi_deg}, {pol} polarization: "
                  f"max |f - f_Mie| / max |f_Mie| = "
                  f"{np.max(np.abs(f - ref)) / scale:.1e}; coefficients above "
                  f"1e-3 max |f_Mie|:")
            for i in np.flatnonzero(np.abs(ref) > 1e-3 * scale):
                print(f"   {labels[i]:18s} FEM {f[i]:+.5f}, Mie {ref[i]:+.5f}, "
                      f"relative difference {abs(f[i] / ref[i] - 1):.1e}")
            print(f"   Q_sca: from the multipoles {read_value('Q_sca_mult_' + pol):.6f}, "
                  f"PML absorption {q[pol][2]:.6f}, Mie {q_mie[2]:.6f}")
            ax.semilogy(np.abs(ref), "o" if k == 0 else "s", mfc="none",
                        color=f"C{k}", label=f"Mie, {pol}")
            ax.semilogy(np.abs(f), "x" if k == 0 else "+", color=f"C{k}",
                        label=f"FEM, {pol}")
        ax.axvline(len(f_h) - 0.5, color="k", lw=0.5)
        ax.set_title(rf"$\theta_0 = {theta_deg}$, $\varphi_0 = {phi_deg}$ degrees "
                     r"(left: $\mathbf{M}$, right: $\mathbf{N}$)",
                     fontsize="small")
        ax.set_xlabel(r"index of the coefficient ($p - 1$, then "
                      r"$p_\mathrm{max} + p - 1$)")
        ax.legend(fontsize="small")
    axes[0].set_ylabel("$|f_p|$ (coefficients of the scattered field)")
    fig.tight_layout()
    fig.savefig("fig_multipoles.png", dpi=150)


def convergence():
    """Spherical PML: relative errors on the efficiencies (p polarization) and
    on the field along the line vs the number of elements per wavelength (also
    used as the minimum number of elements along a diameter of the sphere)."""
    q_mie = mie_efficiencies(R_SPH, EPSR_SPH, LAMBDA0, EPSR_BG)
    nbs = (4, 6, 8)
    errors = []
    for nb in nbs:
        run(pml_type=1, nb_elem_wl=nb, nb_elem_sph=nb)
        q = read_efficiencies()["p"]
        errors.append([abs(q[i] / q_mie[i] - 1) for i in range(3)]
                      + [line_error("p", 0)[3]])
        print(f"{nb} elements per wavelength: errors on Q_ext, Q_abs, Q_sca "
              + ", ".join(f"{e:.1e}" for e in errors[-1][:3])
              + f", field on the line {errors[-1][3]:.1e}")
    errors = np.array(errors)
    fig, ax = plt.subplots()
    for i, label in enumerate((r"$Q_\mathrm{ext}$", r"$Q_\mathrm{abs}$",
                                r"$Q_\mathrm{sca}$", "field on the line")):
        ax.loglog(nbs, errors[:, i], "o-", label=label)
    ax.set_xticks(nbs, [str(nb) for nb in nbs])
    ax.xaxis.set_minor_locator(plt.NullLocator())
    ax.set_xlabel("number of elements per wavelength")
    ax.set_ylabel("relative error vs Mie")
    ax.legend()
    fig.tight_layout()
    fig.savefig("fig_convergence.png", dpi=150)


def kerker():
    """Silicon sphere of diameter 150 nm in air, at normal incidence, from 450
    to 850 nm: the Mie expansion at work. High-index dielectric spheres have,
    besides the electric dipole resonance, a magnetic dipole resonance, when
    the wavelength in the sphere is about its diameter (a loop of the electric
    field inside the sphere). Where the electric and magnetic dipoles are
    equal ("a_1 = b_1", on the red side of the magnetic resonance), their
    backward fields cancel: the sphere scatters almost nothing backward, the
    first Kerker condition (M. Kerker, D.-S. Wang and C. L. Giles, J. Opt.
    Soc. Am. 73, 765, 1983; observed with silicon nanoparticles of this size
    by Y. H. Fu et al., Nat. Commun. 4, 1527, 2013). Between the two
    resonances, where "a_1" and "b_1" are nearly opposite, the scattering is
    mostly backward, the second Kerker condition (the forward scattering
    cannot vanish: the optical theorem ties it to the extinction).

    The permittivity of silicon is tabulated (crystalline silicon, M. A.
    Green, Sol. Energy Mater. Sol. Cells 92, 1305, 2008), here from the
    database of the Python package refidx, which returns the refractive index
    with the exp(+i omega t) convention: the permittivity is its complex
    conjugate in the exp(-i omega t) convention of the series (see the driver
    of photonics tutorial P14). The finite element model computes the
    coefficients of the multipole expansion of the scattered field (see the
    study "multipoles"), from which the Mie coefficients a_n and b_n are
    recovered: they give (a) the contributions of the electric and magnetic
    dipoles and quadrupoles to the scattering efficiency, (b) the forward and
    backward scattering efficiencies, and (c) the far field (Bohren and
    Huffman, ch. 4), all compared with the Mie series (lines); (a) also shows
    the scattering efficiency of the model (power absorbed in the PMLs).

    The Mie series puts the electric and magnetic dipole resonances at 497 and
    611 nm, the second Kerker condition at 566 nm (backward scattering 3.5
    times the forward one) and the first at 659 nm, where the backward
    scattering falls to 5e-4, four orders of magnitude below the forward one;
    the quadrupoles only matter at the blue end (magnetic quadrupole resonance
    at 476 nm). On the default mesh (about 25 s per wavelength, 4.5 minutes in
    all), from 497 to 850 nm, the scattering efficiency of the model is within
    1.2 % of the Mie series and the recovered a_1 and b_1 within 9e-3 (2.3e-2
    for a_1 at its resonance); the backward scattering at the first Kerker
    condition is 6.5e-4, its residual being the discretization error on "a_1
    - b_1". At 480 nm, where the index of silicon reaches 4.4, the scattering
    efficiency is 4 % too low on the default mesh, a discretization error
    (1.5 % and 0.7 % with 8 and 10 elements per wavelength). At both Kerker
    conditions, "a_1 = +-b_1" makes the dipolar far field the same in both
    planes, with a zero backward or a minimum forward. The coefficients of the
    s polarization agree with those of the p polarization within 1e-3."""
    try:
        import refidx as ri
    except ImportError:
        print("refidx is not installed (pip install refidx): skipping the study")
        return
    silicon = ri.DataBase().materials["main"]["Si"]["Green-2008"]

    def epsr_si(wl):
        return np.conj(silicon.get_index(wl / 1000)**2)

    def mie_ab(wl, n_max=3):
        """Mie coefficients a_n and b_n of the silicon sphere, n = 1 ... n_max,
        and the size parameter."""
        x = 2 * np.pi * np.sqrt(EPSR_BG_SI) / wl * R_SI
        m = np.sqrt(epsr_si(wl) / EPSR_BG_SI)
        ab = np.array([mie_coefficients(n, x, m)[:2] for n in range(1, n_max + 1)])
        return ab[:, 0], ab[:, 1], x

    # Mie series on a fine grid of wavelengths, and the two Kerker conditions:
    # the smallest backward scattering (relative to the scattering) on the
    # red side of the magnetic dipole resonance, and the smallest ratio of the
    # forward to the backward scattering between the two dipole resonances:
    wl_fine = np.arange(450, 851, 1.0)
    mie = [scattering_quantities(*mie_ab(wl)) for wl in wl_fine]
    mie = {key: np.array([q[key] for q in mie]) for key in mie[0]}
    q_sca_mie = np.array([mie_efficiencies(R_SI, epsr_si(wl), wl, EPSR_BG_SI)[2]
                          for wl in wl_fine])
    i_md = np.argmax(mie["MD"])
    i_ed = np.argmax(np.where(wl_fine < wl_fine[i_md], mie["ED"], 0))
    red = wl_fine > wl_fine[i_md]
    wl_k1 = wl_fine[red][np.argmin((mie["backward"] / mie["sca"])[red])]
    between = (wl_fine > wl_fine[i_ed]) & (wl_fine < wl_fine[i_md])
    wl_k2 = wl_fine[between][np.argmin((mie["forward"] / mie["backward"])[between])]
    print(f"Mie: electric dipole resonance at {wl_fine[i_ed]:.0f} nm, magnetic "
          f"dipole resonance at {wl_fine[i_md]:.0f} nm; first Kerker condition "
          f"at {wl_k1:.0f} nm, second at {wl_k2:.0f} nm")

    # Finite elements (p polarization; the s polarization gives the same
    # coefficients, by symmetry):
    fem, ab_fem = [], []
    for wl in KERKER_WAVELENGTHS:
        epsr = epsr_si(wl)
        run(lambda0=wl, r_sph=R_SI, epsr_bg=EPSR_BG_SI, epsr_sph_re=epsr.real,
            epsr_sph_im=epsr.imag)
        q = read_efficiencies()
        ab = {pol: mie_from_multipoles(*read_multipoles(pol), 0, 0, psi0)
              for pol, psi0 in POLS}
        a, b, x = mie_ab(wl, len(ab["p"][0]))
        ref = scattering_quantities(a, b, x)
        fem.append(scattering_quantities(*ab["p"], x))
        fem[-1]["sca_pml"] = q["p"][2]
        ab_fem.append(ab["p"])
        q_mie = mie_efficiencies(R_SI, epsr, wl, EPSR_BG_SI)
        ps = max(np.max(np.abs(ab["p"][i] - ab["s"][i])) for i in (0, 1))
        print(f"{wl} nm: Q_sca {q['p'][2]:.4f} (Mie {q_mie[2]:.4f}), electric "
              f"dipole {fem[-1]['ED']:.4f} ({ref['ED']:.4f}), magnetic dipole "
              f"{fem[-1]['MD']:.4f} ({ref['MD']:.4f}), forward "
              f"{fem[-1]['forward']:.4f} ({ref['forward']:.4f}), backward "
              f"{fem[-1]['backward']:.3e} ({ref['backward']:.3e}); a_1, b_1 "
              f"within {abs(ab['p'][0][0] / a[0] - 1):.1e}, "
              f"{abs(ab['p'][1][0] / b[0] - 1):.1e}; p vs s {ps:.1e}; balance "
              f"{max(abs(q['p'][3]), abs(q['s'][3])):.1e}")
    fem = {key: np.array([q[key] for q in fem]) for key in fem[0]}

    fig = plt.figure(figsize=(16, 4.8))
    ax = fig.add_subplot(1, 3, 1)
    ax.plot(wl_fine, q_sca_mie, "k-", label=r"$Q_\mathrm{sca}$")
    for key, color, ls, label in (
            ("ED", "C0", "-", r"electric dipole ($a_1$)"),
            ("MD", "C3", "-", r"magnetic dipole ($b_1$)"),
            ("EQ", "C0", "--", r"electric quadrupole ($a_2$)"),
            ("MQ", "C3", "--", r"magnetic quadrupole ($b_2$)")):
        ax.plot(wl_fine, mie[key], ls, color=color, lw=1, label=label)
    ax.plot(KERKER_WAVELENGTHS, fem["sca_pml"], "ko", mfc="none",
            label=r"$Q_\mathrm{sca}$, FEM (PML absorption)")
    ax.plot(KERKER_WAVELENGTHS, fem["ED"], "x", color="C0",
            label="dipoles, FEM (multipoles)")
    ax.plot(KERKER_WAVELENGTHS, fem["MD"], "x", color="C3")
    ax.set_ylabel("scattering efficiency")
    ax.set_title("(a) multipole decomposition (lines: Mie)", fontsize="medium")
    ax = fig.add_subplot(1, 3, 2)
    ax.semilogy(wl_fine, mie["forward"], "-", color="C2",
                label=r"forward ($\theta = 0$)")
    ax.semilogy(wl_fine, mie["backward"], "-", color="C1",
                label=r"backward ($\theta = 180^\circ$)")
    ax.semilogy(KERKER_WAVELENGTHS, fem["forward"], "o", color="C2", mfc="none",
                label="FEM (multipoles)")
    ax.semilogy(KERKER_WAVELENGTHS, fem["backward"], "o", color="C1", mfc="none")
    ax.set_ylabel("forward and backward scattering efficiencies")
    ax.set_title("(b) the two Kerker conditions (lines: Mie)", fontsize="medium")
    for wl, name in ((wl_k2, "2nd Kerker"), (wl_k1, "1st Kerker")):
        for ax in fig.axes[:2]:
            ax.axvline(wl, color="0.6", lw=0.8, ls=":")
        ax.text(wl, ax.get_ylim()[0] * 2, f" {name}\n {wl:.0f} nm",
                fontsize="small", va="bottom")
    for ax in fig.axes[:2]:
        ax.set_xlabel("wavelength in vacuum [nm]")
        ax.legend(fontsize="small")

    # Far field at the FEM wavelengths closest to the Kerker conditions:
    # "|S2|^2" in the plane of the incident electric field (left half),
    # "|S1|^2" in the plane normal to it (right half), normalized by the
    # maximum of the Mie series:
    ax = fig.add_subplot(1, 3, 3, projection="polar")
    theta = np.linspace(0, np.pi, 181)
    for wl_k, color in ((wl_k1, "C2"), (wl_k2, "C1")):
        i = np.argmin(np.abs(KERKER_WAVELENGTHS - wl_k))
        wl = KERKER_WAVELENGTHS[i]
        S1, S2 = amplitude_functions(*mie_ab(wl)[:2], theta)
        scale = max(np.max(abs(S1)**2), np.max(abs(S2)**2))
        ax.plot(theta, abs(S2)**2 / scale, "-", color=color,
                label=f"{wl} nm, Mie")
        ax.plot(-theta, abs(S1)**2 / scale, "-", color=color)
        S1, S2 = amplitude_functions(*ab_fem[i], theta[::10])
        ax.plot(theta[::10], abs(S2)**2 / scale, "o", color=color, mfc="none",
                ms=4, label=f"{wl} nm, FEM")
        ax.plot(-theta[::10], abs(S1)**2 / scale, "o", color=color, mfc="none",
                ms=4)
    ax.set_theta_zero_location("N")
    ax.set_thetagrids(range(0, 360, 45))
    ax.set_title(r"(c) far field ($0^\circ$: forward; left: plane of "
                 r"$\mathbf{E}$, right: normal to it)", fontsize="medium")
    ax.legend(fontsize="small", loc="lower left", bbox_to_anchor=(-0.35, -0.12))
    fig.suptitle(f"silicon sphere, diameter {2 * R_SI} nm, in air (Green 2008, "
                 "from refidx)")
    fig.tight_layout()
    fig.savefig("fig_kerker.png", dpi=150)


# The code below is executed when the file is run as a script (see the driver of
# photonics tutorial P01):
if __name__ == "__main__":
    if len(sys.argv) > 1:
        study = sys.argv[1]
    else:
        study = "all"

    studies = {"mie": mie, "multipoles": multipoles, "convergence": convergence,
               "kerker": kerker}
    if study == "all":
        multipoles()
        mie()
        convergence()
        kerker()
    elif study in studies:
        studies[study]()
    else:
        sys.exit("usage: python plane_wave_scattering_3D_driver.py "
                 "[mie|multipoles|convergence|kerker] "
                 "[-setnumber name value ...]")

    # Display the figures (they are also saved as PNG files):
    plt.show()
