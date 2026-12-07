# Python driver for photonics tutorial P19 (T-matrix of an isolated scatterer).
#
# See the driver of photonics tutorial P01 for the general structure. Three
# studies are implemented:
#
#   sphere       T-matrix of a sphere with the three formulas of the .pro
#                file, compared with the Mie coefficients (diagonal T-matrix);
#   ellipsoid    T-matrix of a triaxial ellipsoid, compared entry by entry with
#                the null-field method (EBCM), written below with the same
#                vector spherical wave functions as GetDP, and checks of
#                reciprocity and energy conservation (unitarity);
#   convergence  errors of the three formulas on the sphere vs the mesh size.
#
# Usage:
#
#   python tmatrix_scattering_3D_driver.py  (all studies)
#   python tmatrix_scattering_3D_driver.py sphere
#   python tmatrix_scattering_3D_driver.py ellipsoid
#   python tmatrix_scattering_3D_driver.py convergence
#
# The driver must be launched from the directory containing the model files.
# Additional ONELAB parameters can be given after the name of the study, and are
# passed on to Gmsh and GetDP, e.g.:
#
#   python tmatrix_scattering_3D_driver.py sphere -setnumber nb_elem_wl 8
#
# Requirements: Python 3 with numpy, matplotlib and scipy (1.15 or later, for
# "sph_legendre_p").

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

MODEL = "tmatrix_scattering_3D"

# ONELAB parameters given on the command line after the name of the study:
ONELAB_PARAMS = sys.argv[2:]

# Verbosity of Gmsh and GetDP, from 0 (silent) to larger values for more
# output (see the driver of photonics tutorial P01):
GMSH_VERBOSITY = 0
GETDP_VERBOSITY = 0

# Default parameters of the model (see "tmatrix_scattering_3D_common.pro"),
# used by the references below: the sphere of photonics tutorials P17 and P22
# (radius 50 nm, permittivity 9 + i, in water, at 600 nm):
LAMBDA0 = 600
EPSR_BG = 1.7689
EPSR_SCAT = 9 + 1j
R_SPH = 50


def run(**params):
    """Mesh the geometry and compute the T-matrix with the given ONELAB
    parameters, e.g. run(n_max=3); the fields are not saved."""
    args = ["-setnumber", "FLAG_FIELDS", "0"] + list(ONELAB_PARAMS)
    for name, value in params.items():
        args += ["-setnumber", name, str(value)]
    for name in ("T_matrix_surf", "T_matrix_vol", "T_matrix_vol2"):
        if os.path.exists(name + ".txt"):
            os.remove(name + ".txt")
    getdp_mode.run([GMSH, MODEL + ".geo", "-3", "-v",
                    str(GMSH_VERBOSITY)] + args, check=True)
    getdp_mode.run([GETDP, MODEL + ".pro", "-solve", "Wav_T_matrix", "-v",
                    str(GETDP_VERBOSITY)] + args, check=True)


def read_T(name, n_max):
    """T-matrix written by GetDP in "name.txt": one line "0 Re Im" per entry,
    column after column (see the PostOperation "Column" of the .pro file)."""
    if not os.path.exists(name + ".txt"):
        sys.exit(f"GetDP did not write {name}.txt: check the Resolution in "
                 f"{MODEL}.pro")
    data = np.loadtxt(name + ".txt", ndmin=2)
    p2 = 2 * n_max * (n_max + 2)
    return (data[:, -2] + 1j * data[:, -1]).reshape(p2, p2).T


def read_value(name):
    """Value printed by GetDP in "name.txt" with "Format ValueOnly" (real part
    in the next-to-last column, see photonics tutorial P01)."""
    return np.loadtxt(name + ".txt", ndmin=2)[0, -2]


# Indices of the vector spherical wave functions (VSWFs), numbered as in
# photonics tutorial P17: p = n (n + 1) - m, from 1 to p_max = n_max (n_max +
# 2), first for the "M" functions (rows and columns 0 to p_max - 1 of the
# T-matrix), then for the "N" functions.

def indices(n_max):
    """List of the pairs (n, m), p = 1 ... p_max."""
    nm = []
    for p in range(1, n_max * (n_max + 2) + 1):
        n = int(np.floor(np.sqrt(p)))
        nm.append((n, n * (n + 1) - p))
    return nm


def labels(n_max):
    """Labels (type, n, m) of the rows and columns of the T-matrix."""
    return [(t, n, m) for t in "MN" for (n, m) in indices(n_max)]


def truncate(T, n_from, n_to):
    """Block of the orders n <= n_to of a T-matrix computed up to n_from."""
    p1, p2 = n_from * (n_from + 2), n_to * (n_to + 2)
    sel = list(range(p2)) + list(range(p1, p1 + p2))
    return T[np.ix_(sel, sel)]


# Mie coefficients (Bohren and Huffman, ch. 4), with the time dependence
# exp(-i omega t), for a sphere of radius r and relative permittivity epsr in a
# background of permittivity epsr_bg: the T-matrix is diagonal, with "-b_n"
# for the M functions and "-a_n" for the N functions (see the .pro file).

def mie_T(n_max, r, epsr, lambda0, epsr_bg=1):
    k = 2 * np.pi * np.sqrt(epsr_bg) / lambda0
    m = np.sqrt(complex(epsr) / epsr_bg)
    x = k * r

    def psi(n, z):
        return z * spherical_jn(n, z)

    def dpsi(n, z):
        return spherical_jn(n, z) + z * spherical_jn(n, z, True)

    def xi(n, z):
        return z * (spherical_jn(n, z) + 1j * spherical_yn(n, z))

    def dxi(n, z):
        h = spherical_jn(n, z) + 1j * spherical_yn(n, z)
        dh = spherical_jn(n, z, True) + 1j * spherical_yn(n, z, True)
        return h + z * dh

    diag = []
    for t in "MN":
        for (n, _) in indices(n_max):
            mx = m * x
            if t == "N":
                c = -((m * psi(n, mx) * dpsi(n, x) - psi(n, x) * dpsi(n, mx))
                      / (m * psi(n, mx) * dxi(n, x) - xi(n, x) * dpsi(n, mx)))
            else:
                c = -((psi(n, mx) * dpsi(n, x) - m * psi(n, x) * dpsi(n, mx))
                      / (psi(n, mx) * dxi(n, x) - m * xi(n, x) * dpsi(n, mx)))
            diag.append(c)
    return np.diag(diag)


# Vector spherical harmonics and VSWFs of GetDP (functions "Xnm", "Ynm",
# "Znm", "Mnm" and "Nnm", see photonics tutorial P17), at points given by their
# Cartesian coordinates (arrays of shape (..., 3)). "sph_legendre_p" returns
# the normalized associated Legendre function such that "Y_n^m = P e^(i m
# phi)" (with the Condon-Shortley phase), and its derivative with respect to
# theta.

def vsh(n, m, theta, phi):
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
    """M and N functions, regular ("j_n") or outgoing ("h_n = j_n + i y_n"),
    possibly with conjugate angular parts."""
    r = np.linalg.norm(xyz, axis=-1)
    X, Y, Z = vsh(n, m, np.arccos(xyz[..., 2] / r),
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


# Null-field method (extended boundary condition method, Waterman 1965) for a
# homogeneous scatterer: the field inside is expanded on the regular VSWFs of
# the scatterer, "E_1 = sum_q c_q RgPsi_q(k_1 r)". For two fields "E" and "F"
# satisfying the same Maxwell equation, the integral
#
#   B(E, F) = int_S n . (E /\ curl F - F /\ curl E) dS
#
# does not depend on the surface S (Lorentz reciprocity). Applied to the total
# field on the surface of the scatterer (whose tangential components are those
# of "E_1") and to the outgoing and regular VSWFs with conjugate angular parts
# ("Psibar_p", "RgPsibar_p") in the background, it gives "Q c = (i / k) a"
# (null field inside the scatterer) and "RgQ c = -(i / k) f", with
#
#   Q_pq = B(RgPsi_q(k_1 r), Psibar_p(k r)),
#   RgQ_pq = B(RgPsi_q(k_1 r), RgPsibar_p(k r)),
#
# hence "T = -RgQ Q^-1". The integrals over the surface of the ellipsoid are
# computed with Gauss-Legendre points in the parametric angle t and uniform
# points in phi. For a sphere, this gives the Mie coefficients to machine
# precision; for a moderately elongated ellipsoid, the block n <= n_max
# converges quickly with the truncation "n_ebcm" (checked below).

def ebcm_T(rx, ry, rz, epsr, lambda0, n_max, epsr_bg=1, n_ebcm=None):
    if n_ebcm is None:
        n_ebcm = n_max + 6
    k = 2 * np.pi * np.sqrt(epsr_bg) / lambda0
    k1 = 2 * np.pi * np.sqrt(complex(epsr)) / lambda0
    # Quadrature points on the surface R(t, phi) = (rx sin t cos phi, ry sin t
    # sin phi, rz cos t), and "n dS = (dR/dt /\ dR/dphi) dt dphi":
    n_pts = 4 * n_ebcm + 20
    t, w = np.polynomial.legendre.leggauss(n_pts)
    t, w = np.pi / 2 * (t + 1), np.pi / 2 * w
    phi = 2 * np.pi * np.arange(n_pts) / n_pts
    t, phi = np.meshgrid(t, phi, indexing="ij")
    w = w[:, None] * 2 * np.pi / n_pts
    st, ct, sp, cp = np.sin(t), np.cos(t), np.sin(phi), np.cos(phi)
    xyz = np.stack([rx * st * cp, ry * st * sp, rz * ct], -1).reshape(-1, 3)
    nds = (np.stack([ry * rz * st**2 * cp, rx * rz * st**2 * sp,
                     rx * ry * st * ct], -1) * w[..., None]).reshape(-1, 3)

    def B(E, curl_E, F, curl_F):
        return np.sum((np.cross(E, curl_F) - np.cross(F, curl_E)) * nds)

    nm = indices(n_ebcm)
    p_max = len(nm)
    inside = [vswf(n, m, xyz, k1, True) for (n, m) in nm]
    Q = np.zeros((2 * p_max, 2 * p_max), complex)
    RgQ = np.zeros((2 * p_max, 2 * p_max), complex)
    for i, (n, m) in enumerate(nm):
        for regular, mat in ((False, Q), (True, RgQ)):
            Mb, Nb = vswf(n, m, xyz, k, regular, conj_angular=True)
            for j, (Mi, Ni) in enumerate(inside):
                # curl M = k N and curl N = k M (k1 inside the scatterer):
                mat[i, j] = B(Mi, k1 * Ni, Mb, k * Nb)
                mat[i, p_max + j] = B(Ni, k1 * Mi, Mb, k * Nb)
                mat[p_max + i, j] = B(Mi, k1 * Ni, Nb, k * Mb)
                mat[p_max + i, p_max + j] = B(Ni, k1 * Mi, Nb, k * Mb)
    return truncate(-RgQ @ np.linalg.inv(Q), n_ebcm, n_max)


# Two properties of the T-matrix of any scatterer, used as self-consistency
# checks (in the study "ellipsoid"):
#  - reciprocity: with the VSWFs of GetDP, "Conj[Psi_(n, m)]" (angular part)
#    is "(-1)^m Psi_(n, -m)", and the reciprocity of the scattering problem
#    gives "T_(t,n,m),(t',n',m') = (-1)^(m + m') T_(t',n',-m'),(t,n,-m)";
#  - energy conservation, for a lossless scatterer: the scattering matrix "S =
#    I + 2 T" is unitary (each incident VSWF of unit amplitude is the sum of
#    an incoming and an outgoing wave of amplitudes 1/2).
# Both hold for the infinite matrix; the T-matrix truncated at n_max satisfies
# them up to the couplings with the orders n > n_max.

def reciprocity_defect(T, n_max):
    lab = labels(n_max)
    pos = {l: i for i, l in enumerate(lab)}
    Tr = np.zeros_like(T)
    for i, (t, n, m) in enumerate(lab):
        for j, (t2, n2, m2) in enumerate(lab):
            Tr[i, j] = (-1)**(m + m2) * T[pos[(t2, n2, -m2)], pos[(t, n, -m)]]
    return np.max(np.abs(T - Tr)) / np.max(np.abs(T))


def unitarity_defect(T):
    S = np.eye(len(T)) + 2 * T
    return np.max(np.abs(S.conj().T @ S - np.eye(len(T))))


def plot_T(ax, T, title):
    im = ax.imshow(np.log10(np.abs(T) + 1e-16), vmin=-8, vmax=0, cmap="viridis")
    p = len(T) // 2
    ax.axhline(p - 0.5, color="w", lw=0.8)
    ax.axvline(p - 0.5, color="w", lw=0.8)
    ax.set_title(title, fontsize="small")
    ax.set_xticks([p / 2 - 0.5, 3 * p / 2 - 0.5])
    ax.set_xticklabels([r"$\mathbf{M}$", r"$\mathbf{N}$"])
    ax.set_yticks([p / 2 - 0.5, 3 * p / 2 - 0.5])
    ax.set_yticklabels([r"$\mathbf{M}$", r"$\mathbf{N}$"])
    return im


def averaged_efficiencies(T, r_circ, lambda0, epsr_bg):
    """Extinction and scattering efficiencies averaged over all the
    directions and polarizations of an incident plane wave (equivalently, over
    all the orientations of the scatterer), from the T-matrix alone
    (Mishchenko, Travis and Lacis, "Scattering, absorption, and emission of
    light by small particles", 2002, ch. 5):

      <C_ext> = -(2 Pi / k^2) Re[sum_j T_jj],
      <C_sca> = (2 Pi / k^2) sum_ij |T_ij|^2,

    normalized by the cross-section "Pi r_circ^2" of the circumscribed sphere
    (for a sphere, the Mie efficiencies truncated at n_max); their difference
    is the averaged absorption efficiency."""
    x2 = (2 * np.pi * np.sqrt(epsr_bg) * r_circ / lambda0)**2
    return -2 * np.trace(T).real / x2, 2 * np.sum(np.abs(T)**2) / x2


def sphere():
    """Sphere of the default parameters (radius 50 nm, permittivity 9 + i, in
    water, at 600 nm, n_max = 2): T-matrices of the three formulas vs the Mie
    coefficients.
    The FEM T-matrices are diagonal up to the discretization error (largest
    off-diagonal entries printed); the diagonal entries are the same for the
    2n + 1 values of m; the orientation-averaged efficiencies computed from
    the T-matrices (see "averaged_efficiencies") are compared with those of
    the Mie coefficients.
    Formula 2 is the most accurate (largest error on the diagonal 1.5e-3,
    against 1.1e-2 for formula 1 and 3.4e-3 for formula 3). The real parts of
    the diagonal entries, small next to their imaginary parts, give the
    extinction: they are the least accurate, with formula 1 in particular (10 %
    on that of the electric quadrupole, against 3 % for formula 3 and 0.3 %
    for formula 2). <Q_ext>, dominated by the electric dipole, is within 0.3 %
    of that of the Mie coefficients (below by 0.15 %, 0.2 % and 0.3 % for
    formulas 1, 2 and 3)."""
    n_max = 2
    run(n_max=n_max)
    T_mie = mie_T(n_max, R_SPH, EPSR_SCAT, LAMBDA0, EPSR_BG)
    fig, axes = plt.subplots(1, 4, figsize=(14, 3.6), layout="constrained")
    plot_T(axes[0], T_mie, r"Mie, $\log_{10} |T|$")
    q_mie = averaged_efficiencies(T_mie, R_SPH, LAMBDA0, EPSR_BG)
    for k, name in enumerate(("surf", "vol", "vol2")):
        T = read_T("T_matrix_" + name, n_max)
        err = np.abs(np.diag(T) / np.diag(T_mie) - 1)
        off = np.max(np.abs(T - np.diag(np.diag(T))))
        q = averaged_efficiencies(T, R_SPH, LAMBDA0, EPSR_BG)
        print(f"formula {k + 1} ({name}): largest off-diagonal entry "
              f"{off:.1e}; <Q_ext> {q[0]:.6f}, <Q_sca> {q[1]:.6f} (Mie "
              f"{q_mie[0]:.6f}, {q_mie[1]:.6f})")
        for i, (t, n, m) in enumerate(labels(n_max)):
            print(f"   T[{t}{n},{m:+d}] = {T[i, i]:.6f}, Mie {T_mie[i, i]:.6f}, "
                  f"relative difference {err[i]:.1e}")
        im = plot_T(axes[k + 1], T - T_mie,
                    rf"formula {k + 1}, $\log_{{10}} |T - T_\mathrm{{Mie}}|$")
    print(f"time of the first solve {read_value('time_first'):.2f} s, of the "
          f"others {read_value('time_again'):.2f} s (mean)")
    fig.colorbar(im, ax=axes, shrink=0.8)
    fig.savefig("fig_sphere.png", dpi=150)


def ellipsoid():
    """Triaxial ellipsoid (radii 90, 70 and 50 nm), lossless (permittivity 9,
    so that the energy conservation can be checked), in the background and at
    the wavelength of the default parameters, n_max = 2: T-matrices of the three
    formulas vs the null-field method. All the blocks are now populated
    (couplings between n and n + 2, between m and m + 2, and between M and N),
    up to zeros imposed by the symmetries of the ellipsoid. Reciprocity and
    unitarity are checked on the three T-matrices: the null-field one satisfies
    them up to the truncation at n_max (unitarity) and to round-off
    (reciprocity); formula 2 is reciprocal to round-off by construction (see
    the .pro file), formulas 1 and 3 up to the discretization error. The three
    formulas are about equally close to the null-field method (1.9e-3, 1.6e-3
    and 1.7e-3 for formulas 1, 2 and 3)."""
    n_max = 2
    rx, ry, rz = 90, 70, 50
    run(n_max=n_max, ell_rx=rx, ell_ry=ry, ell_rz=rz, epsr_scat_im=0)
    epsr = EPSR_SCAT.real
    T_ref = ebcm_T(rx, ry, rz, epsr, LAMBDA0, n_max, EPSR_BG, n_ebcm=n_max + 8)
    T_conv = ebcm_T(rx, ry, rz, epsr, LAMBDA0, n_max, EPSR_BG, n_ebcm=n_max + 6)
    scale = np.max(np.abs(T_ref))
    print(f"null-field method: change with the truncation (n_max + 6 -> n_max "
          f"+ 8) {np.max(np.abs(T_conv - T_ref)) / scale:.1e}, reciprocity "
          f"{reciprocity_defect(T_ref, n_max):.1e}, unitarity "
          f"{unitarity_defect(T_ref):.1e}")
    fig, axes = plt.subplots(1, 4, figsize=(14, 3.6), layout="constrained")
    plot_T(axes[0], T_ref, r"null-field method, $\log_{10} |T|$")
    for k, name in enumerate(("surf", "vol", "vol2")):
        T = read_T("T_matrix_" + name, n_max)
        print(f"formula {k + 1} ({name}): max |T - T_ref| / max |T_ref| = "
              f"{np.max(np.abs(T - T_ref)) / scale:.1e}, reciprocity "
              f"{reciprocity_defect(T, n_max):.1e}, unitarity "
              f"{unitarity_defect(T):.1e}")
        im = plot_T(axes[k + 1], T - T_ref,
                    rf"formula {k + 1}, $\log_{{10}} |T - T_\mathrm{{ref}}|$")
    fig.colorbar(im, ax=axes, shrink=0.8)
    fig.savefig("fig_ellipsoid.png", dpi=150)


def convergence():
    """Sphere: largest relative error on the diagonal entries of the T-matrix
    (that of the magnetic quadrupole, the smallest entry) vs the number of
    elements per wavelength (also used as the minimum number of elements
    across the sphere), for the three formulas, with curved elements, and with
    straight elements at 6 elements per wavelength. With curved elements, the
    errors decrease as h^2.8 (formula 1), h^3.4 (formula 2) and h^3.0
    (formula 3), from 2.7e-2, 5.5e-3 and 1.1e-2 at 4 elements per wavelength
    to 3.9e-3, 5.1e-4 and 1.3e-3 at 8; straight elements are 9 (formula 1),
    54 (formula 2) and 25 (formula 3) times less accurate at 6 elements per
    wavelength. The scatterer and the background can also be refined
    separately ("nb_elem_scat" and "nb_elem_wl"): formula 2 mostly depends on
    the mesh of the scatterer, formulas 1 and 3 on that of the background and
    the PML. The cost grows quickly with the number of elements (the time of
    the first solve is printed)."""
    n_max = 2
    T_mie = mie_T(n_max, R_SPH, EPSR_SCAT, LAMBDA0, EPSR_BG)

    def errors():
        return [np.max(np.abs(np.diag(read_T("T_matrix_" + name, n_max))
                              / np.diag(T_mie) - 1))
                for name in ("surf", "vol", "vol2")]

    nbs = (4, 6, 8)
    curved = []
    for nb in nbs:
        run(n_max=n_max, nb_elem_wl=nb, nb_elem_scat=nb)
        curved.append(errors())
        print(f"{nb} elements per wavelength, curved: formula 1 "
              f"{curved[-1][0]:.1e}, formula 2 {curved[-1][1]:.1e}, formula 3 "
              f"{curved[-1][2]:.1e} (first solve "
              f"{read_value('time_first'):.1f} s)")
    run(n_max=n_max, nb_elem_wl=6, nb_elem_scat=6, geom_order=1)
    straight = errors()
    print(f"6 elements per wavelength, straight: formula 1 {straight[0]:.1e}, "
          f"formula 2 {straight[1]:.1e}, formula 3 {straight[2]:.1e}")
    curved = np.array(curved)
    fig, ax = plt.subplots()
    for k in range(3):
        ax.loglog(nbs, curved[:, k], "o-", color=f"C{k}",
                  label=f"formula {k + 1}, curved elements")
        ax.loglog([6], [straight[k]], "s", color=f"C{k}", mfc="none",
                  label=f"formula {k + 1}, straight elements")
    ax.set_xticks(nbs, [str(nb) for nb in nbs])
    ax.xaxis.set_minor_locator(plt.NullLocator())
    ax.set_xlabel("number of elements per wavelength")
    ax.set_ylabel("largest relative error on the diagonal of $T$")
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

    studies = {"sphere": sphere, "ellipsoid": ellipsoid,
               "convergence": convergence}
    if study == "all":
        for f in studies.values():
            f()
    elif study in studies:
        studies[study]()
    else:
        sys.exit("usage: python tmatrix_scattering_3D_driver.py "
                 "[sphere|ellipsoid|convergence] [-setnumber name value ...]")

    # Display the figures (they are also saved as PNG files):
    plt.show()
