# Python driver for photonics tutorial P22 (scattering of a plane wave by a
# sphere, axisymmetric model).
#
# See the driver of photonics tutorial P01 for the general structure. Five
# studies are implemented:
#
#   mie          efficiencies and total field along a line through the axis
#                (3D field rebuilt from the modes), compared with the Mie series
#                of photonics tutorial P17, for both types of PMLs, at normal
#                and oblique incidence; contributions of the modes;
#   convergence  errors vs the mesh size, for both types of PMLs;
#   pml          spherical against cylindrical PMLs, for PML thicknesses from
#                a quarter of a wavelength to two wavelengths, at oblique
#                incidence;
#   gold         efficiency spectra of a gold sphere, with the tabulated
#                permittivity of gold of the Python package refidx (skipped if
#                refidx is not installed: "pip install refidx"), compared with
#                the Mie series;
#   maps         3D total field rebuilt from the modes in three planes: the
#                planes xy and yz, which contain the axis, and the plane xz
#                (y = 0), normal to it; compared with the Mie series, drawn
#                with matplotlib, and written to "E_planes.pos" for a 3D view
#                in Gmsh.
#
# Usage:
#
#   python plane_wave_scattering_axisymmetric_2p5D_driver.py  (all studies)
#   python plane_wave_scattering_axisymmetric_2p5D_driver.py mie
#   python plane_wave_scattering_axisymmetric_2p5D_driver.py convergence
#   python plane_wave_scattering_axisymmetric_2p5D_driver.py pml
#   python plane_wave_scattering_axisymmetric_2p5D_driver.py gold
#   python plane_wave_scattering_axisymmetric_2p5D_driver.py maps
#
# The driver must be launched from the directory containing the model files.
# Additional ONELAB parameters can be given after the name of the study, and are
# passed on to Gmsh and GetDP, e.g.:
#
#   python plane_wave_scattering_axisymmetric_2p5D_driver.py mie -setnumber nb_elem_wl 20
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

MODEL = "plane_wave_scattering_axisymmetric_2p5D"

# ONELAB parameters given on the command line after the name of the study:
ONELAB_PARAMS = sys.argv[2:]

# Verbosity of Gmsh and GetDP, from 0 (silent) to larger values for more
# output (see the driver of photonics tutorial P01):
GMSH_VERBOSITY = 0
GETDP_VERBOSITY = 0

# Default parameters of the model (see
# "plane_wave_scattering_axisymmetric_2p5D_common.pro"), used by the references
# below:
LAMBDA0 = 600
R_SPH = 50
EPSR_BG = 1.7689
EPSR_SPH = 9 + 1j

POLS = (("p", 0), ("s", np.pi / 2))


def run(**params):
    """Mesh the meridian half-plane and solve all the modes for both
    polarizations, with the given ONELAB parameters, e.g. run(pml_type=0)."""
    args = list(ONELAB_PARAMS)
    for name, value in params.items():
        args += ["-setnumber", name, str(value)]
    for pol, _ in POLS:
        for name in ("Q_ext", "Q_abs", "Q_sca", "balance"):
            if os.path.exists(f"{name}_{pol}.txt"):
                os.remove(f"{name}_{pol}.txt")
    getdp_mode.run([GMSH, MODEL + ".geo", "-2", "-v",
                    str(GMSH_VERBOSITY)] + args, check=True)
    getdp_mode.run([GETDP, MODEL + ".pro", "-solve", "Wav_azimuthal_modes",
                    "-v", str(GETDP_VERBOSITY)] + args, check=True)


def read_value(name):
    """Value printed by GetDP in "name.txt" (a single number, "Format
    ValueOnly")."""
    if not os.path.exists(name + ".txt"):
        sys.exit(f"GetDP did not write {name}.txt: check the PostOperation in "
                 f"{MODEL}.pro")
    return np.loadtxt(name + ".txt", ndmin=1)[0]


def read_efficiencies():
    """Efficiencies (extinction, absorption, scattering) and energy balance of
    both polarizations, as a dictionary indexed by "p" and "s"."""
    return {pol: [read_value(f"{q}_{pol}") for q in ("Q_ext", "Q_abs", "Q_sca",
                                                     "balance")]
            for pol, _ in POLS}


def read_modes():
    """Contributions of the modes, one line per solve: m, psi0 (polarization),
    Q_ext, Q_abs, Q_sca (see the PostOperation "Mode")."""
    return np.loadtxt("modes.txt", ndmin=2)


def read_line(pol_index):
    """3D total field along the line through the axis (at the height of the
    line of the meridian half-plane, in the plane z = 0), rebuilt from the modes
    (see the .pro file): returns the points (x from -rho_line to rho_line) and
    the Cartesian components of the field. The lines of "E_line_modes.txt" are
    those of the solves of "modes.txt", in the same order (coordinates in
    columns 2 to 4, then the real and imaginary parts of the three components in
    the last six columns)."""
    modes = read_modes()
    data = np.loadtxt("E_line_modes.txt", ndmin=2)
    data = data.reshape(len(modes), -1, data.shape[1])
    rho, y = data[0, :, 2], data[0, :, 3]
    E_0 = np.zeros((len(rho), 3), complex)   # psi = 0
    E_pi = np.zeros((len(rho), 3), complex)  # psi = Pi
    for k, (m, psi0) in enumerate(modes[:, :2]):
        if round(psi0 / (np.pi / 2)) != pol_index:
            continue
        E_m = data[k, :, -6:-3] + 1j * data[k, :, -3:]
        E_0 += E_m
        E_pi += (-1)**int(m) * E_m
    # Local basis (e_rho, e_y, e_psi): (e_x, e_y, e_z) at psi = 0, (-e_x, e_y,
    # -e_z) at psi = Pi:
    E_pi *= np.array([-1, 1, -1])
    xyz = np.concatenate([np.stack([-rho[::-1], y, 0 * y], 1),
                          np.stack([rho, y, 0 * y], 1)])
    return xyz, np.concatenate([E_pi[::-1], E_0])


def read_grid():
    """Total field of the modes on the grid of the meridian half-plane (printed
    with "-setnumber FLAG_GRID 1", see the .pro file), in the order of the
    solves of "modes.txt": returns rho (n_grid points), y (2 n_grid + 1 points)
    and the modes, an array of shape (number of solves, len(y), len(rho), 3), in
    the local basis (e_rho, e_y, e_psi). Each line of "E_grid_modes.txt" is a
    point (the values of y for the first value of rho, then for the second,
    ...): coordinates in columns 2 to 4, then the real and the imaginary parts
    of the three components. In the PMLs, where the total field is not
    defined, GetDP prints a single zero instead of the components: these
    points are set to NaN."""
    modes = read_modes()
    rows = [line.split() for line in open("E_grid_modes.txt") if line.strip()]
    coords = np.array([[float(r[2]), float(r[3])] for r in rows])
    values = np.full((len(rows), 3), np.nan, complex)
    for i, r in enumerate(rows):
        if len(r) >= 14:
            v = np.array(r[-6:], float)
            values[i] = v[:3] + 1j * v[3:]
    rho, y = np.unique(coords[:, 0]), np.unique(coords[:, 1])
    E = values.reshape(len(modes), len(rho), len(y), 3).transpose(0, 2, 1, 3)
    return rho, y, E


def to_cartesian(E, psi):
    """Cartesian components of a field given in the local basis (e_rho, e_y,
    e_psi) at the azimuth psi (scalar, or array of the shape of the points),
    with "e_rho = cos(psi) e_x + sin(psi) e_z" and "e_psi = -sin(psi) e_x +
    cos(psi) e_z"."""
    c, s = np.cos(psi), np.sin(psi)
    return np.stack([c * E[..., 0] - s * E[..., 2], E[..., 1],
                     s * E[..., 0] + c * E[..., 2]], -1)


def field_planes(rho, y, ms, E_modes):
    """3D total field, sum of the modes "E_m exp(i m psi)" of orders ms (see
    the .pro file), in three planes of side 2 r_dom: the planes xy and yz,
    which contain the axis y (each one made of the two half-planes psi and psi
    + Pi), and the plane xz (y = 0), normal to the axis. Returns, for each
    plane, its name, the names and indices of its horizontal and vertical
    coordinates, the points (array of shape (ny, nx, 3)) and the Cartesian
    components of the field."""
    s = np.concatenate([-rho[::-1], rho])  # coordinate across the axis

    def half_plane(psi):
        w = np.exp(1j * ms * psi)[:, None, None, None]
        return to_cartesian(np.sum(w * E_modes, axis=0), psi)

    planes = []
    for name, ih, psi in (("xy", 0, 0), ("yz", 2, np.pi / 2)):
        # Half-plane psi + Pi (coordinate -rho), then half-plane psi:
        E = np.concatenate([half_plane(psi + np.pi)[:, ::-1], half_plane(psi)],
                           axis=1)
        H, V = np.meshgrid(s, y)
        xyz = np.zeros(H.shape + (3,))
        xyz[..., ih], xyz[..., 1] = H, V
        planes.append((name, (ih, 1), xyz, E))
    # Plane xz (y = 0): the modes along rho at y = 0, interpolated at the
    # distance to the axis of each point, times exp(i m psi):
    j0 = np.argmin(np.abs(y))
    X, Z = np.meshgrid(s, s)
    r, psi = np.hypot(X, Z), np.arctan2(Z, X)
    E_loc = np.zeros(X.shape + (3,), complex)
    for m, E_m in zip(ms, E_modes[:, j0]):
        for c in range(3):
            E_c = (np.interp(r, rho, E_m[:, c].real, right=np.nan)
                   + 1j * np.interp(r, rho, E_m[:, c].imag, right=np.nan))
            E_loc[..., c] += E_c * np.exp(1j * m * psi)
    xyz = np.stack([X, np.full(X.shape, y[j0]), Z], -1)
    planes.append(("xz", (0, 2), xyz, to_cartesian(E_loc, psi)))
    return planes


def write_pos(fields, filename):
    """Gmsh file with, for each polarization, the modulus of the total field
    on the three planes (quadrangles) and its real part (the field at t = 0,
    arrows at every sixth point): open it in Gmsh for a 3D view."""
    with open(filename, "w") as f:
        for pol, planes in fields:
            f.write(f'View "|E|, {pol} polarization" {{\n')
            for _, _, xyz, E in planes:
                A = np.linalg.norm(E, axis=-1)
                ny, nx = A.shape
                for j in range(ny - 1):
                    for i in range(nx - 1):
                        c = [(j, i), (j, i + 1), (j + 1, i + 1), (j + 1, i)]
                        v = [A[p] for p in c]
                        if np.isnan(v).any():
                            continue
                        pts = ",".join("%g,%g,%g" % tuple(xyz[p]) for p in c)
                        f.write("SQ(%s){%s};\n" % (pts, ",".join("%g" % a for a in v)))
            f.write("};\n")
            f.write(f'View "Re E, {pol} polarization" {{\n')
            for _, _, xyz, E in planes:
                for p in zip(*[a.ravel() for a in np.indices(E.shape[:2])]):
                    if p[0] % 6 or p[1] % 6 or np.isnan(E[p]).any():
                        continue
                    f.write("VP(%g,%g,%g){%g,%g,%g};\n" % (tuple(xyz[p])
                                                          + tuple(E[p].real)))
            f.write("};\n")
        # Colors without lighting (they show the modulus of the field), and
        # only the p polarization visible at first:
        f.write("n = PostProcessing.NbViews;\nView[n - 4].Light = 0;\n"
                "View[n - 2].Light = 0;\nView[n - 2].Visible = 0;\n"
                "View[n - 1].Visible = 0;\n")


# Plane wave of photonics tutorial P15 (see the .pro file), with the y-axis as
# the axis of revolution: wave vector and polarization (complex amplitude of the
# electric field).

def plane_wave(k, theta_i, phi_i, psi_i):
    k1 = -k * np.array([np.sin(theta_i) * np.sin(phi_i), np.cos(theta_i),
                        np.sin(theta_i) * np.cos(phi_i)])
    spol = np.array([-np.cos(phi_i), 0, np.sin(phi_i)])
    E_p = -np.cross(k1, spol) / k
    return k1, np.cos(psi_i) * E_p - np.sin(psi_i) * spol


# Mie series of the driver of photonics tutorial P17, written with the vector
# spherical wave functions of photonics tutorial P17 (see the driver of P17 for
# the expansion of the plane wave and the Mie coefficients). The polar axis of
# the spherical coordinates is z: the sphere does not care, and the plane wave
# above is given in Cartesian components.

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


def mie_field(xyz, r, epsr, lambda0, epsr_bg, k1, E0, n_max=15):
    """Total field at the points xyz (array of shape (N, 3)) for a sphere of
    radius r centered at the origin, illuminated by the plane wave "E0 exp(i k1
    . r)"."""
    k = 2 * np.pi * np.sqrt(epsr_bg) / lambda0
    m = np.sqrt(complex(epsr) / epsr_bg)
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


def line_error(pol_index, theta_i, phi_i):
    """Relative L2 error of the total field along the line through the axis,
    vs the Mie series. As in the driver of photonics tutorial P17, the points
    within 2 % of the radius from the surface of the sphere are left out."""
    xyz, E = read_line(pol_index)
    k = 2 * np.pi * np.sqrt(EPSR_BG) / LAMBDA0
    k1, E0 = plane_wave(k, theta_i, phi_i, POLS[pol_index][1])
    E_mie = mie_field(xyz, R_SPH, EPSR_SPH, LAMBDA0, EPSR_BG, k1, E0)
    keep = np.abs(np.linalg.norm(xyz, axis=1) - R_SPH) > 0.02 * R_SPH
    err = np.linalg.norm(E[keep] - E_mie[keep]) / np.linalg.norm(E_mie[keep])
    return xyz, E, E_mie, err


def mie():
    """Sphere of photonics tutorial P17 (radius 50 nm, permittivity 9 + i, in
    water, at 600 nm), both polarizations, both types of PMLs, at normal
    incidence (along the axis: modes m = -1 and 1 only) and at oblique
    incidence (theta_i = 40, phi_i = 30 degrees: modes |m| <= 6). The
    efficiencies, which do not depend on the incidence, agree with the Mie
    series within 1.2e-4 on the default mesh (1e-5 with the cylindrical PMLs,
    see the study "pml"; a few 1e-3 for the 3D model of P17, at a fraction
    of its cost), with the energy balance to round-off. The 3D field rebuilt
    along the line through the axis agrees within 7e-4 (2e-5 for the p
    polarization at normal incidence, whose field, normal to the plane of the
    line, does not jump at the surface of the sphere). The contributions of the
    modes to the extinction decrease by about two decades per order beyond
    "k_bg r_sph" (here 0.7): the automatic truncation |m| <= "k_bg r_sph + 5"
    is more than enough."""
    q_mie = mie_efficiencies(R_SPH, EPSR_SPH, LAMBDA0, EPSR_BG)
    print(f"Mie: Q_ext {q_mie[0]:.6f}, Q_abs {q_mie[1]:.6f}, Q_sca {q_mie[2]:.6f}")
    fig, axes = plt.subplots(1, 3, figsize=(15, 4))
    for col, (theta_deg, phi_deg) in enumerate(((0, 0), (40, 30))):
        theta_i, phi_i = np.radians(theta_deg), np.radians(phi_deg)
        for pml_type, name in ((1, "spherical"), (0, "cylindrical")):
            run(pml_type=pml_type, theta_i_deg=theta_deg, phi_i_deg=phi_deg)
            q = read_efficiencies()
            for k, (pol, _) in enumerate(POLS):
                xyz, E, E_mie, err = line_error(k, theta_i, phi_i)
                print(f"theta_i = {theta_deg}, phi_i = {phi_deg}, {name} PML, {pol}"
                      f" polarization: Q_ext {q[pol][0]:.6f}, Q_abs {q[pol][1]:.6f}"
                      f", Q_sca {q[pol][2]:.6f} (relative differences "
                      + ", ".join(f"{q[pol][i] / q_mie[i] - 1:+.1e}"
                                  for i in range(3))
                      + f"), balance {q[pol][3]:.1e}, field on the line "
                      f"{err:.1e}")
                if pol == "p":
                    axes[col].plot(xyz[:, 0], np.linalg.norm(E, axis=1),
                                   label=f"FEM, {name} PML")
                    if pml_type == 1:
                        axes[col].plot(xyz[:, 0], np.linalg.norm(E_mie, axis=1),
                                       "k--", label="Mie")
            if col == 1 and pml_type == 1:
                modes = read_modes()
                for k, (pol, _) in enumerate(POLS):
                    sel = np.round(modes[:, 1] / (np.pi / 2)) == k
                    axes[2].semilogy(modes[sel, 0], np.abs(modes[sel, 2]), "o-",
                                     label=f"{pol} polarization")
        axes[col].set_title(rf"p polarization, $\theta_i = {theta_deg}$, "
                            rf"$\varphi_i = {phi_deg}$ degrees")
        axes[col].set_xlabel(f"$x$ [nm] ($y = {0.2 * R_SPH:g}$ nm, $z = 0$)")
        axes[col].set_ylabel(r"$|\mathbf{E}|$ (total field)")
        axes[col].legend(fontsize="small")
    axes[2].set_title(r"contributions of the modes ($\theta_i = 40$ degrees)")
    axes[2].set_xlabel("azimuthal order $m$")
    axes[2].set_ylabel(r"$|Q_\mathrm{ext}|$ of the mode")
    axes[2].legend(fontsize="small")
    fig.tight_layout()
    fig.savefig("fig_mie.png", dpi=150)


def convergence():
    """Normal incidence, both types of PMLs: relative errors on the efficiencies
    (p polarization) and on the field along the line vs the number of elements
    per wavelength (also used as the minimum number of elements along a
    diameter of the sphere). With the default elements of order 3, the errors
    are below 2e-4 from 5 elements per wavelength on, and then decrease by
    about a decade each time the elements are halved (between "h^3" and "h^4",
    irregularly on the coarsest meshes), down to the reflection on the PMLs:
    1e-6 to 2e-6 on the efficiencies at 40 elements per wavelength (a PML two
    wavelengths thick, "-setnumber h_pml_wl 2", lowers the errors there to
    4e-7 on the efficiencies and 1.5e-7 on the field). These meshes are much
    finer than those of the 3D model of photonics tutorial P17, for a fraction
    of its cost."""
    q_mie = mie_efficiencies(R_SPH, EPSR_SPH, LAMBDA0, EPSR_BG)
    nbs = (5, 10, 20, 40)
    fig, ax = plt.subplots()
    for pml_type, name, style in ((1, "spherical", "-"), (0, "cylindrical", "--")):
        errors = []
        for nb in nbs:
            run(pml_type=pml_type, nb_elem_wl=nb, nb_elem_sph=nb)
            q = read_efficiencies()["p"]
            errors.append([abs(q[i] / q_mie[i] - 1) for i in range(3)]
                          + [line_error(0, 0, 0)[3]])
            print(f"{name} PML, {nb} elements per wavelength: errors on Q_ext, "
                  "Q_abs, Q_sca " + ", ".join(f"{e:.1e}" for e in errors[-1][:3])
                  + f", field on the line {errors[-1][3]:.1e}")
        errors = np.array(errors)
        for i, label in enumerate((r"$Q_\mathrm{ext}$", r"$Q_\mathrm{abs}$",
                                   r"$Q_\mathrm{sca}$", "field on the line")):
            ax.loglog(nbs, errors[:, i], "o" + style, color=f"C{i}",
                      label=f"{label}, {name} PML")
    ax.set_xticks(nbs, [str(nb) for nb in nbs])
    ax.xaxis.set_minor_locator(plt.NullLocator())
    ax.set_xlabel("number of elements per wavelength")
    ax.set_ylabel("relative error vs Mie")
    ax.legend(fontsize="small")
    fig.tight_layout()
    fig.savefig("fig_convergence.png", dpi=150)


def pml(theta_deg=40, phi_deg=30):
    """Spherical against cylindrical PMLs, at oblique incidence (theta_i = 40,
    phi_i = 30 degrees: modes |m| <= 6, whose terms in "m / rho" also enter
    the PMLs), for PML thicknesses from a quarter of a wavelength to two
    wavelengths (one by default), on the default mesh: largest relative
    differences of the efficiencies (extinction, absorption and scattering,
    both polarizations) with the Mie series, and between the two types of
    PMLs. A quarter of a wavelength is too thin (5e-2), half a wavelength gives
    about 1.5e-3; from one wavelength on, the reflection on the PMLs is below
    the discretization error, which depends on the mesh: 1.2e-4 with the
    spherical PML, 8e-6 with the cylindrical PMLs (their meshes differ: the
    rectangle of the cylindrical PMLs adds the corners of the domain), so that
    the two types agree within 1.1e-4. With 20 elements per wavelength
    ("-setnumber nb_elem_wl 20 -setnumber nb_elem_sph 20", about four times
    longer), the plateau goes down to 1e-5 (spherical) and 3e-6
    (cylindrical), and the two types agree within 7e-6."""
    q_mie = mie_efficiencies(R_SPH, EPSR_SPH, LAMBDA0, EPSR_BG)
    thicknesses = (0.25, 0.5, 1, 2)
    types = ((1, "spherical"), (0, "cylindrical"))
    err = {name: [] for _, name in types}
    diff = []
    for h in thicknesses:
        q = {}
        for pml_type, name in types:
            run(pml_type=pml_type, h_pml_wl=h, theta_i_deg=theta_deg,
                phi_i_deg=phi_deg)
            q[name] = read_efficiencies()
            err[name].append(max(abs(q[name][pol][i] / q_mie[i] - 1)
                                 for pol, _ in POLS for i in range(3)))
        diff.append(max(abs(q["cylindrical"][pol][i] / q["spherical"][pol][i] - 1)
                        for pol, _ in POLS for i in range(3)))
        print(f"PML thickness {h:g} wavelengths: largest relative difference "
              f"of the efficiencies with Mie {err['spherical'][-1]:.1e} "
              f"(spherical), {err['cylindrical'][-1]:.1e} (cylindrical); "
              f"cylindrical vs spherical {diff[-1]:.1e}")
    fig, ax = plt.subplots()
    ax.semilogy(thicknesses, err["spherical"], "o-", label="spherical PML vs Mie")
    ax.semilogy(thicknesses, err["cylindrical"], "s--",
                label="cylindrical PMLs vs Mie")
    ax.semilogy(thicknesses, diff, "k^:", label="cylindrical vs spherical")
    ax.set_xticks(thicknesses, [f"{h:g}" for h in thicknesses])
    ax.set_xlabel("PML thickness [wavelengths in the background]")
    ax.set_ylabel("largest relative difference\nof the efficiencies")
    ax.set_title(rf"$\theta_i = {theta_deg}$, $\varphi_i = {phi_deg}$ degrees, "
                 "default mesh", fontsize="small")
    ax.legend(fontsize="small")
    fig.tight_layout()
    fig.savefig("fig_pml.png", dpi=150)


def maps(theta_deg=40, phi_deg=30):
    """3D total field of the sphere at oblique incidence (theta_i = 40, phi_i =
    30 degrees, modes |m| <= 6), rebuilt from the modes in the planes xy and
    yz, which contain the axis y, and in the plane xz (y = 0), normal to it, for
    both polarizations, and compared with the Mie series. The colors show the
    modulus of the field; the arrows its real part (the field at t = 0) in the
    plane; the arrow in the corner is the projection of the wave vector of the
    incident wave on the plane (the colors include the component normal to the
    plane, which the arrows do not show). The field agrees with the Mie series
    within 5e-4 in the three planes, as along the line of the study "mie" (the
    points within a step of the grid from the surface of the sphere left out).
    The maps are also written to "E_planes.pos", for a 3D view in Gmsh ("gmsh
    E_planes.pos"). The grid of the meridian half-plane has "n_grid" points
    along rho (60 by default, "-setnumber n_grid 40" for a coarser one):
    "E_grid_modes.txt", which holds the field of all the modes on it, takes
    about 35 MB."""
    run(theta_i_deg=theta_deg, phi_i_deg=phi_deg, FLAG_GRID=1)
    rho, y, E_modes = read_grid()
    modes = read_modes()
    k = 2 * np.pi * np.sqrt(EPSR_BG) / LAMBDA0
    theta_i, phi_i = np.radians(theta_deg), np.radians(phi_deg)
    labels = {"xy": "plane $xy$ (contains the axis $y$)",
              "yz": "plane $yz$ (contains the axis $y$)",
              "xz": "plane $xz$ ($y = 0$, normal to the axis)"}
    fig, axes = plt.subplots(2, 3, figsize=(15, 9.6), layout="constrained")
    fields = []
    for row, (pol, psi_pol) in enumerate(POLS):
        sel = np.round(modes[:, 1] / (np.pi / 2)) == row
        planes = field_planes(rho, y, modes[sel, 0].astype(int), E_modes[sel])
        fields.append((pol, planes))
        k1, E0 = plane_wave(k, theta_i, phi_i, psi_pol)
        # Same color scale and arrow scale for the three planes:
        vmax = max(np.nanmax(np.linalg.norm(E, axis=-1)) for *_, E in planes)
        q = max(1, len(rho) // 8)
        step = q * (rho[1] - rho[0])
        amax = max(np.nanmax(np.hypot(E[::q, ::q, a].real, E[::q, ::q, b].real))
                   for _, (a, b), _, E in planes)
        for col, (name, (a, b), xyz, E) in enumerate(planes):
            ax = axes[row, col]
            H, V = xyz[..., a], xyz[..., b]
            valid = ~np.isnan(E).any(axis=-1)
            E_mie = np.full(E.shape, np.nan, complex)
            # (NaN on the z-axis, where the Mie series is singular, see below:
            # numpy is asked not to warn about it)
            with np.errstate(invalid="ignore", divide="ignore"):
                E_mie[valid] = mie_field(xyz[valid], R_SPH, EPSR_SPH, LAMBDA0,
                                         EPSR_BG, k1, E0)
            # Points left out of the error: within a step of the grid from the
            # surface of the sphere, where the field jumps (in the plane xz,
            # the interpolation along rho smears the jump over a step), and on
            # the z-axis, where the formulas of the Mie series (in spherical
            # coordinates around z) are singular:
            keep = (valid & np.isfinite(E_mie).all(axis=-1)
                    & (np.abs(np.linalg.norm(xyz, axis=-1) - R_SPH)
                       > rho[1] - rho[0]))
            err = (np.linalg.norm(E[keep] - E_mie[keep])
                   / np.linalg.norm(E_mie[keep]))
            print(f"{pol} polarization, plane {name}: relative L2 error vs Mie "
                  f"{err:.1e}")
            im = ax.pcolormesh(H, V, np.linalg.norm(E, axis=-1), cmap="inferno",
                               vmin=0, vmax=vmax, shading="nearest")
            ax.quiver(H[::q, ::q], V[::q, ::q], E[::q, ::q, a].real,
                      E[::q, ::q, b].real, color="white", angles="xy",
                      scale_units="xy", scale=amax / (0.9 * step), width=0.004)
            ax.add_patch(plt.Circle((0, 0), R_SPH, fill=False, color="white",
                                    ls="--", lw=0.8))
            kp = np.array([k1[a], k1[b]]) / k
            corner = np.array([H.min(), V.max()]) * 0.75
            ax.annotate("", xy=corner + 0.3 * rho[-1] * kp, xytext=corner,
                        arrowprops=dict(arrowstyle="-|>", color="cyan", lw=1.5))
            ax.text(*corner, r"$\mathbf{k}$", color="cyan", ha="right", va="bottom")
            ax.set_aspect("equal")
            ax.set_xlabel("$" + "xyz"[a] + "$ [nm]")
            ax.set_ylabel("$" + "xyz"[b] + "$ [nm]")
            ax.set_title(f"{pol} polarization, {labels[name]}\n"
                         f"error vs Mie {err:.1e}", fontsize="medium")
        fig.colorbar(im, ax=axes[row, :], shrink=0.85,
                     label=r"$|\mathbf{E}|$ (total field, incident amplitude 1)")
    fig.suptitle(rf"Total field rebuilt from the azimuthal modes, $\theta_i = "
                 rf"{theta_deg}$, $\varphi_i = {phi_deg}$ degrees")
    fig.savefig("fig_maps.png", dpi=150)
    write_pos(fields, "E_planes.pos")


def gold():
    """Efficiency spectra of a gold sphere (radius 50 nm, in water, normal
    incidence, spherical PML), compared with the Mie series. The permittivity
    of gold is tabulated (P. B. Johnson and R. W. Christy, Phys. Rev. B 6, 4370,
    1972), here from the database of the Python package refidx, as in the
    driver of photonics tutorial P17 (complex conjugate of the index squared,
    for the exp(-i omega t) convention). On the default mesh, the efficiencies
    agree with the Mie series within 1e-4 across the plasmon resonance (near
    570 nm), with the energy balance to round-off."""
    try:
        import refidx as ri
    except ImportError:
        print("refidx is not installed (pip install refidx): skipping the study")
        return
    gold_jc = ri.DataBase().materials["main"]["Au"]["Johnson"]
    wavelengths = np.arange(450, 751, 15)
    q_fem = []
    for wl in wavelengths:
        epsr = np.conj(gold_jc.get_index(wl / 1000)**2)
        run(lambda0=wl, epsr_sph_re=epsr.real, epsr_sph_im=epsr.imag)
        q = read_efficiencies()["p"]
        q_mie = mie_efficiencies(R_SPH, epsr, wl, EPSR_BG)
        q_fem.append(q[:3])
        print(f"{wl} nm: Q_ext {q[0]:.5f}, Q_abs {q[1]:.5f}, Q_sca {q[2]:.5f} "
              "(relative differences "
              + ", ".join(f"{q[i] / q_mie[i] - 1:+.1e}" for i in range(3))
              + f"), balance {q[3]:.1e}")
    q_fem = np.array(q_fem)
    wl_fine = np.linspace(wavelengths[0], wavelengths[-1], 200)
    q_mie = np.array([mie_efficiencies(R_SPH, np.conj(gold_jc.get_index(wl / 1000)
                                                      ** 2), wl, EPSR_BG)
                      for wl in wl_fine])
    fig, ax = plt.subplots()
    for i, label in enumerate((r"$Q_\mathrm{ext}$", r"$Q_\mathrm{abs}$",
                               r"$Q_\mathrm{sca}$")):
        ax.plot(wl_fine, q_mie[:, i], "-", color=f"C{i}", label=f"{label}, Mie")
        ax.plot(wavelengths, q_fem[:, i], "o", color=f"C{i}", mfc="none",
                label=f"{label}, FEM")
    ax.set_xlabel("wavelength in vacuum [nm]")
    ax.set_ylabel("efficiency")
    ax.set_title("gold sphere in water (Johnson and Christy, from refidx)")
    ax.legend(fontsize="small")
    fig.tight_layout()
    fig.savefig("fig_gold.png", dpi=150)


# The code below is executed when the file is run as a script (see the driver of
# photonics tutorial P01):
if __name__ == "__main__":
    if len(sys.argv) > 1:
        study = sys.argv[1]
    else:
        study = "all"

    studies = {"mie": mie, "convergence": convergence, "pml": pml, "gold": gold,
               "maps": maps}
    if study == "all":
        for f in studies.values():
            f()
    elif study in studies:
        studies[study]()
    else:
        sys.exit("usage: python plane_wave_scattering_axisymmetric_2p5D_driver.py "
                 "[mie|convergence|pml|gold|maps] [-setnumber name value ...]")

    # Display the figures (they are also saved as PNG files):
    plt.show()
