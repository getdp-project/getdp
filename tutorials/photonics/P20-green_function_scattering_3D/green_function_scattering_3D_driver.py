# Python driver for photonics tutorial P20 (electric dipole near spheres in
# 3D: dyadic Green function and LDOS).
#
# See the driver of photonics tutorial P01 for the general structure. Three
# studies are implemented (about 50 s per finite element solution on the default
# mesh, more for the trimer); the default run ("all") only runs "mie", the
# others are run by name:
#
#   free_space  dipole in the background alone: total field vs the dyadic Green
#               function, and emitted power (1 exactly), for two refinements
#               around the source;
#   mie         single sphere: emitted, radiated and absorbed powers of the
#               three dipoles, and total field along a line, for both
#               formulations, compared with the Mie series written below;
#   gold        LDOS spectra of a dipole near gold spheres (single sphere,
#               dimer and L-shaped trimer), with the tabulated permittivity of
#               gold of the Python package refidx (skipped if refidx is not
#               installed: "pip install refidx"), and the Mie series for the
#               single sphere.
#
# Usage:
#
#   python green_function_scattering_3D_driver.py               (study "mie")
#   python green_function_scattering_3D_driver.py free_space
#   python green_function_scattering_3D_driver.py mie
#   python green_function_scattering_3D_driver.py gold
#
# The driver must be launched from the directory containing the model files.
# Additional ONELAB parameters can be given after the name of the study, and are
# passed on to Gmsh and GetDP, e.g.:
#
#   python green_function_scattering_3D_driver.py mie -setnumber nb_elem_src 3
#
# Requirements: Python 3 with numpy, matplotlib and scipy (1.15 or later, for
# "sph_legendre_p"), and refidx for the study "gold".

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

MODEL = "green_function_scattering_3D"

# ONELAB parameters given on the command line after the name of the study:
ONELAB_PARAMS = sys.argv[2:]

# Verbosity of Gmsh and GetDP, from 0 (silent) to larger values for more
# output (see the driver of photonics tutorial P01):
GMSH_VERBOSITY = 0
GETDP_VERBOSITY = 0

# Default parameters of the model (see
# "green_function_scattering_3D_common.pro"), used by the references below; the
# dipole lies on the x axis, at the distance D_GAP / 2 from the surface of the
# single sphere:
LAMBDA0 = 600
R_SPH = 50
D_GAP = 20
EPSR_BG = 1.7689
EPSR_SPH = 9 + 1j
R_SRC = np.array([R_SPH + D_GAP / 2, 0, 0])

DIRS = (("x", [1, 0, 0]), ("y", [0, 1, 0]), ("z", [0, 0, 1]))


def run(**params):
    """Mesh the geometry and solve for the three dipoles, with the given ONELAB
    parameters, e.g. run(FLAG_TOTAL=0, pml_type=0)."""
    args = list(ONELAB_PARAMS)
    for name, value in params.items():
        args += ["-setnumber", name, str(value)]
    for d, _ in DIRS:
        for name in ("P_emitted", "P_radiated", "P_absorbed", "err_free",
                     "E_line"):
            if os.path.exists(f"{name}_{d}.txt"):
                os.remove(f"{name}_{d}.txt")
    getdp_mode.run([GMSH, MODEL + ".geo", "-3", "-v",
                    str(GMSH_VERBOSITY)] + args, check=True)
    getdp_mode.run([GETDP, MODEL + ".pro", "-solve", "Wav_dipoles", "-v",
                    str(GETDP_VERBOSITY)] + args, check=True)


def read_value(name):
    """Value printed by GetDP in "name.txt" (real part in the next-to-last
    column, see photonics tutorial P01)."""
    if not os.path.exists(name + ".txt"):
        sys.exit(f"GetDP did not write {name}.txt: check the PostOperation in "
                 f"{MODEL}.pro")
    return np.loadtxt(name + ".txt", ndmin=2)[0, -2]


def read_powers():
    """Emitted, radiated and absorbed powers of the three dipoles (normalized
    by the power emitted in the background), as a dictionary indexed by "x",
    "y" and "z"."""
    return {d: [read_value(f"{q}_{d}") for q in ("P_emitted", "P_radiated",
                                                 "P_absorbed")]
            for d, _ in DIRS}


def read_line(d):
    """Points and total field printed by GetDP along the line (see the
    PostOperation): coordinates in columns 2 to 4, then the real and
    imaginary parts of the three components in the last six columns."""
    data = np.loadtxt(f"E_line_{d}.txt", ndmin=2)
    return data[:, 2:5], data[:, -6:-3] + 1j * data[:, -3:]


# Dyadic Green function of the background (GetDP function "DyadGreenHom", see
# the .pro file).

def green(xyz, r_src, k):
    """G(r, r_src) at the points xyz (array of shape (N, 3))."""
    R = xyz - r_src
    d = np.linalg.norm(R, axis=1)
    g = np.exp(1j * k * d) / (4 * np.pi * d)
    f_diag = 1 + (1j * k * d - 1) / (k * d)**2
    f_RR = (3 - 3j * k * d - (k * d)**2) / (k * d**2)**2
    return g[:, None, None] * (f_diag[:, None, None] * np.eye(3)
                               + f_RR[:, None, None] * R[:, :, None] * R[:, None, :])


# Mie series for a dipole near a sphere, with the vector spherical wave
# functions (VSWFs) of photonics tutorial P17 (functions "Mnm" and "Nnm" of
# GetDP). The expansion of the dyadic Green function of P19, read with the
# source and the observation points exchanged, gives the field of the dipole
# "p" at "r_src" for "|r| < |r_src|" as a sum of regular VSWFs,
#
#   G(r, r_src) p = i k sum_p (RgM_p(r) Mbar_p(r_src) . p
#                              + RgN_p(r) Nbar_p(r_src) . p),
#
# where "Mbar_p" and "Nbar_p" are the outgoing VSWFs with a conjugate angular
# part (see P19), and for "|r| > |r_src|" as a sum of outgoing VSWFs, with
# "RgMbar_p" and "RgNbar_p" instead. The sphere (centered at the origin, of
# radius smaller than "|r_src|") scatters the regular part with its T-matrix,
# i.e. the Mie coefficients (see P19 and photonics tutorial P17): the
# scattered field is a sum of outgoing VSWFs, and the field inside the sphere
# a sum of regular VSWFs of wavenumber "k m". Then:
#  - "P / P_bg = 1 + 6 Pi / k Im[p . E_s(r_src)]" (see the .pro file);
#  - "P_rad / P_bg" is the ratio of the powers of the outgoing fields of the
#    dipole with and without the sphere, i.e. of the sums of the squared
#    moduli of their coefficients (the outgoing VSWFs are orthonormal on the
#    spheres, see P17);
#  - "P_abs = P - P_rad".
# Close to the sphere, the series converges slowly (as "(r_sph / |r_src|)^(2
# n)"): it is summed up to convergence.

def vsh(n, m, theta, phi):
    """Vector spherical harmonics X, Y, Z of GetDP (see the driver of photonics
    tutorial P17), in Cartesian components."""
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


def vswf(n, m, xyz, k, regular, conj_angular=False):
    """M and N functions at the points xyz, regular or outgoing, possibly with
    conjugate angular parts."""
    r = np.linalg.norm(xyz, axis=-1)
    X, Y, Z = vsh(n, m, np.arccos(np.clip(xyz[..., 2] / r, -1, 1)),
                  np.arctan2(xyz[..., 1], xyz[..., 0]))
    if conj_angular:
        X, Y, Z = X.conj(), Y.conj(), Z.conj()
    x = k * r
    z, dz = spherical_jn(n, x), spherical_jn(n, x, True)
    if not regular:
        z, dz = z + 1j * spherical_yn(n, x), dz + 1j * spherical_yn(n, x, True)
    M = z[..., None] * X
    N = ((np.sqrt(n * (n + 1)) * z / x)[..., None] * Y
         + ((z + x * dz) / x)[..., None] * Z)
    return M, N


def mie_coefficients(n, x, m):
    """Mie coefficients a_n, b_n, c_n, d_n of Bohren and Huffman (see the driver
    of photonics tutorial P17)."""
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


def mie_dipole(r_sph, epsr, lambda0, epsr_bg, r_src, p, xyz=None, tol=1e-7,
               n_max=120):
    """Emitted, radiated and absorbed powers (normalized by the power emitted in
    the background) of the dipole p at r_src near a sphere of radius r_sph
    centered at the origin, and, if points xyz are given, the total field
    there."""
    k = 2 * np.pi * np.sqrt(epsr_bg) / lambda0
    m = np.sqrt(complex(epsr) / epsr_bg)
    p = np.asarray(p, float)
    E_s = np.zeros(3, complex)
    sum_0 = sum_tot = 0
    if xyz is not None:
        inside = np.linalg.norm(xyz, axis=1) < r_sph
        E = np.zeros(xyz.shape, complex)
        E[~inside] = green(xyz[~inside], r_src, k) @ p
    ldos_prev = 1
    for n in range(1, n_max + 1):
        a, b, c, d = mie_coefficients(n, k * r_sph, m)
        for mm in range(n, -n - 1, -1):
            Mb, Nb = vswf(n, mm, r_src, k, False, conj_angular=True)
            RMb, RNb = vswf(n, mm, r_src, k, True, conj_angular=True)
            a_h, a_e = 1j * k * np.dot(Mb, p), 1j * k * np.dot(Nb, p)
            f_h, f_e = -b * a_h, -a * a_e
            M, N = vswf(n, mm, r_src, k, False)
            E_s += f_h * M + f_e * N
            f0_h, f0_e = 1j * k * np.dot(RMb, p), 1j * k * np.dot(RNb, p)
            sum_0 += abs(f0_h)**2 + abs(f0_e)**2
            sum_tot += abs(f0_h + f_h)**2 + abs(f0_e + f_e)**2
            if xyz is not None:
                M, N = vswf(n, mm, xyz[~inside], k, False)
                E[~inside] += f_h * M + f_e * N
                M, N = vswf(n, mm, xyz[inside], k * m, True)
                E[inside] += c * a_h * M + d * a_e * N
        ldos = 1 + 6 * np.pi / k * np.imag(np.dot(p, E_s))
        if abs(ldos - ldos_prev) < tol * abs(ldos) and n > 5:
            break
        ldos_prev = ldos
    p_rad = sum_tot / sum_0
    powers = (ldos, p_rad, ldos - p_rad)
    return powers if xyz is None else (powers, E)


def free_space():
    """Dipole in the background alone (the spheres take the permittivity of the
    background), total field formulation: emitted power (1 for the exact
    field), and relative L2 error of the total field vs "G p" outside a ball of
    radius a tenth of the wavelength around the source (computed by GetDP),
    with the spherical PML and two refinements around the source (the Cartesian
    PMLs give the same accuracy, at a much higher cost, see photonics tutorial
    P17). The emitted power is within a few 1e-3 of 1. The error on the
    field, about 1e-1 with the default refinement (elements of size R / 2 at
    the distance R from the source) and 8e-2 with R / 3, is dominated by the
    near field (as "1 / R^3") just outside the ball, the hardest part of the
    field for the finite elements; it decreases with the refinement."""
    k = 2 * np.pi * np.sqrt(EPSR_BG) / LAMBDA0
    fig, ax = plt.subplots()
    for nb in (2, 3):
        run(FLAG_FREE_SPACE=1, FLAG_TOTAL=1, nb_elem_src=nb)
        for d, p in DIRS:
            print(f"R / {nb} around the source, dipole along {d}: P / P_bg = "
                  f"{read_value('P_emitted_' + d):.5f}, relative L2 error on the "
                  f"field {read_value('err_free_' + d):.1e}")
        xyz, E = read_line("x")
        ax.plot(xyz[:, 0], np.abs(E[:, 0]), label=f"FEM, $R / {nb}$")
    E_ref = green(xyz, R_SRC, k) @ np.array([1, 0, 0])
    ax.plot(xyz[:, 0], np.abs(E_ref[:, 0]), "k--",
            label=r"$\mathbf{G}\,\mathbf{p}$ (DyadGreenHom)")
    ax.set_yscale("log")
    ax.set_xlabel("$x$ [nm] ($y = 20$ nm, $z = 10$ nm)")
    ax.set_ylabel("$|E_x|$ (dipole along $x$)")
    ax.legend(fontsize="small")
    fig.tight_layout()
    fig.savefig("fig_free_space.png", dpi=150)


def mie():
    """Single sphere (radius 50 nm, permittivity 9 + i, in water, at 600 nm),
    dipole at 10 nm from its surface on the x axis: emitted, radiated and
    absorbed powers of the dipoles along x (normal to the surface) and along y
    and z (tangential; the same by symmetry), for both formulations, vs the Mie
    series, and total field along a line for the dipole along x. On the
    default mesh, the total field formulation agrees with the series within
    1e-2, with an exact balance of the powers (see the .pro file), and the
    scattered field formulation, where the absorbed power is deduced from the
    two others, within 2e-3; the field along the line is within about 1e-2."""
    ref = {d: mie_dipole(R_SPH, EPSR_SPH, LAMBDA0, EPSR_BG, R_SRC, p)
           for d, p in DIRS}
    for d, _ in DIRS:
        print(f"Mie, dipole along {d}: P / P_bg {ref[d][0]:.4f}, P_rad / P_bg "
              f"{ref[d][1]:.4f}, P_abs / P_bg {ref[d][2]:.4f}")
    fig, ax = plt.subplots()
    for total, name in ((1, "total field"), (0, "scattered field")):
        run(FLAG_TOTAL=total)
        powers = read_powers()
        for d, _ in DIRS:
            print(f"{name}, dipole along {d}: "
                  + ", ".join(f"{q} {powers[d][i]:.4f} ({powers[d][i] / ref[d][i] - 1:+.1e})"
                              for i, q in enumerate(("P / P_bg", "P_rad / P_bg",
                                                     "P_abs / P_bg"))))
        xyz, E = read_line("x")
        ax.plot(xyz[:, 0], np.linalg.norm(E, axis=1), label=f"FEM, {name}")
    _, E_mie = mie_dipole(R_SPH, EPSR_SPH, LAMBDA0, EPSR_BG, R_SRC, [1, 0, 0],
                          xyz=xyz)
    keep = np.abs(np.linalg.norm(xyz, axis=1) - R_SPH) > 0.02 * R_SPH
    print(f"field along the line (dipole along x), relative L2 error of the "
          f"last formulation: {np.linalg.norm(E[keep] - E_mie[keep]) / np.linalg.norm(E_mie[keep]):.1e}")
    ax.plot(xyz[:, 0], np.linalg.norm(E_mie, axis=1), "k--", label="Mie")
    ax.set_yscale("log")
    ax.set_xlabel("$x$ [nm] ($y = 20$ nm, $z = 10$ nm)")
    ax.set_ylabel(r"$|\mathbf{E}|$ (dipole along $x$)")
    ax.legend(fontsize="small")
    fig.tight_layout()
    fig.savefig("fig_mie.png", dpi=150)


def gold():
    """LDOS spectra of a dipole along x (along the axis of the dimer) at the
    center of the gap of gold dimers and trimers, and at the same distance
    from a single gold sphere (radius 50 nm, gaps of 20 nm, in water), total
    field formulation: emitted (LDOS) and radiated powers. The permittivity of
    gold is tabulated (Johnson and Christy, from refidx, see the driver of
    photonics tutorial P14). The coupled plasmon of the dimer strongly
    enhances both, at longer wavelengths than for the single sphere (for which
    the Mie series is shown)."""
    try:
        import refidx as ri
    except ImportError:
        print("refidx is not installed (pip install refidx): skipping the study")
        return
    gold_jc = ri.DataBase().materials["main"]["Au"]["Johnson"]
    wavelengths = np.arange(450, 751, 25)
    fig, axes = plt.subplots(1, 2, figsize=(11, 4))
    wl_fine = np.linspace(wavelengths[0], wavelengths[-1], 60)
    ref = np.array([mie_dipole(R_SPH, np.conj(gold_jc.get_index(wl / 1000)**2),
                               wl, EPSR_BG, R_SRC, [1, 0, 0]) for wl in wl_fine])
    axes[0].plot(wl_fine, ref[:, 0], "k-", label="single sphere, Mie")
    axes[1].plot(wl_fine, ref[:, 1], "k-", label="single sphere, Mie")
    for cluster, name, color in ((0, "single sphere", "C0"), (1, "dimer", "C1"),
                                 (2, "trimer", "C2")):
        powers = []
        for wl in wavelengths:
            epsr = np.conj(gold_jc.get_index(wl / 1000)**2)
            run(cluster=cluster, lambda0=wl, epsr_sph_re=epsr.real,
                epsr_sph_im=epsr.imag)
            powers.append(read_powers()["x"])
            print(f"{name}, {wl} nm: P / P_bg {powers[-1][0]:.3f}, P_rad / P_bg "
                  f"{powers[-1][1]:.3f}")
        powers = np.array(powers)
        axes[0].plot(wavelengths, powers[:, 0], "o", color=color, label=name)
        axes[1].plot(wavelengths, powers[:, 1], "o", color=color, label=name)
    axes[0].set_ylabel(r"$P / P_\mathrm{bg}$ (LDOS)")
    axes[1].set_ylabel(r"$P_\mathrm{rad} / P_\mathrm{bg}$")
    for ax in axes:
        ax.set_yscale("log")
        ax.set_xlabel("wavelength in vacuum [nm]")
        ax.legend(fontsize="small")
    fig.suptitle("dipole along $x$ near gold spheres in water (Johnson and Christy, "
                 "from refidx)")
    fig.tight_layout()
    fig.savefig("fig_gold.png", dpi=150)


# The code below is executed when the file is run as a script (see the driver of
# photonics tutorial P01):
if __name__ == "__main__":
    if len(sys.argv) > 1:
        study = sys.argv[1]
    else:
        study = "all"

    studies = {"free_space": free_space, "mie": mie, "gold": gold}
    if study == "all":
        mie()
    elif study in studies:
        studies[study]()
    else:
        sys.exit("usage: python green_function_scattering_3D_driver.py "
                 "[free_space|mie|gold] [-setnumber name value ...]")

    # Display the figures (they are also saved as PNG files):
    plt.show()
