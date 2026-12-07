# Python driver for photonics tutorial P06 (2D photonic crystal).
#
# See the driver of photonics tutorial P02 for the band diagram of a 1D
# crystal. Two studies are implemented:
#
#   bands        band diagram along the boundary of the irreducible Brillouin
#                zone (Gamma-X-M-Gamma), for both polarizations, compared with
#                the plane wave expansion method (see "pwe" below);
#   convergence  relative error on the eigenvalues of the empty lattice (rods
#                with the permittivity of the background, exact eigenvalues) as
#                a function of the number of elements per wavelength, for finite
#                element orders 1 to 3.
#
# Usage:
#
#   python modes_photonic_crystal_2D_driver.py  (both studies)
#   python modes_photonic_crystal_2D_driver.py bands
#   python modes_photonic_crystal_2D_driver.py convergence
#
# The driver must be launched from the directory containing the model files.
# Additional ONELAB parameters can be given after the name of the study, and are
# passed on to Gmsh and GetDP, e.g.:
#
#   python modes_photonic_crystal_2D_driver.py bands -setnumber r_rod 100
#
# Requirements: Python 3 with numpy, scipy and matplotlib.

import os
import shutil
import subprocess
import sys

import matplotlib.pyplot as plt
import numpy as np
from scipy.linalg import eigh
from scipy.special import j1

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

MODEL = "modes_photonic_crystal_2D"

# Results written by the PostOperation "Modes_and_Eigenvalues" and read by this
# driver:
RESULTS = ("freq_norm", "params")

# ONELAB parameters given on the command line after the name of the study:
ONELAB_PARAMS = sys.argv[2:]

# Verbosity of Gmsh and GetDP, from 0 (silent) to larger values for more
# output (see the driver of photonics tutorial P01):
GMSH_VERBOSITY = 0
GETDP_VERBOSITY = 0


def run(**params):
    """Mesh the geometry and solve the eigenvalue problem, with the given ONELAB
    parameters, e.g. run(k_bloch_x_norm=1, polarization=1)."""
    args = list(ONELAB_PARAMS)
    for name, value in params.items():
        args += ["-setnumber", name, str(value)]
    for name in RESULTS:
        if os.path.exists(name + ".txt"):
            os.remove(name + ".txt")
    getdp_mode.run([GMSH, MODEL + ".geo", "-2", "-v",
                    str(GMSH_VERBOSITY)] + args, check=True)
    getdp_mode.run([GETDP, MODEL + ".pro", "-solve", "Wav_Eig", "-pos",
                    "Modes_and_Eigenvalues", "-slepc", "-v",
                    str(GETDP_VERBOSITY)] + args, check=True)


def read_freq_norm():
    """Normalized frequencies of the eigenmodes, sorted (see the driver of
    photonics tutorial P02 for the format of "freq_norm.txt")."""
    if not os.path.exists("freq_norm.txt"):
        sys.exit(f"GetDP did not write freq_norm.txt: check the PostOperation "
                 f"in {MODEL}.pro")
    return np.sort(np.loadtxt("freq_norm.txt", ndmin=2)[:, 1])


def read_params():
    """Parameters of the last run (written by GetDP in "params.txt")."""
    names = ("period", "r_rod", "epsr_bg", "epsr_rod", "polarization",
             "k_bloch_x_norm", "k_bloch_y_norm")
    # "zip" and "dict": see the driver of photonics tutorial P03.
    return dict(zip(names, np.loadtxt("params.txt").ravel()))


def empty_lattice(p, n_bands):
    """Exact normalized frequencies of the empty lattice: "k0 = |k_B + G| /
    n_bg" for all the vectors "G = (2 Pi / a) (m, n)" of the reciprocal
    lattice, i.e. "omega a / (2 Pi c) = |(kx a / (2 Pi) + m, ky a / (2 Pi) +
    n)| / n_bg", sorted."""
    m = np.arange(-8, 9)
    mm, nn = np.meshgrid(m, m)
    f = np.hypot(p["k_bloch_x_norm"] / 2 + mm, p["k_bloch_y_norm"] / 2 + nn)
    return np.sort(f.ravel())[:n_bands] / np.sqrt(p["epsr_bg"])


def pwe(p, n_bands, m_max=20):
    """Normalized frequencies computed with the plane wave expansion method for
    a circular inclusion: the Bloch wave "u_#" is expanded on the plane waves
    "exp(i G . x)", for the "(2 m_max + 1)^2" vectors "G = (2 Pi / a) (m, n)"
    with "|m|, |n| <= m_max", and the Helmholtz equation becomes a dense matrix
    eigenvalue problem. The Fourier coefficients of the permittivity of a
    circular rod of radius "r" in a cell of area "a^2" are known in closed form:

      eps(G) = eps_bg delta(G) + (eps_rod - eps_bg) f 2 J1(|G| r) / (|G| r),

    with "f = Pi r^2 / a^2" the filling fraction (and "2 J1(x) / x = 1" for "G =
    0"). With "q = k_B + G":

      - E parallel: "|q|^2 c_G = k0^2 sum_G' eps(G - G') c_G'", a generalized
        Hermitian eigenvalue problem;
      - H parallel: "sum_G' (q . q') eta(G, G') c_G' = k0^2 c_G", with "eta" the
        inverse of the matrix "[eps(G - G')]" (Ho, Chan and Soukoulis, Phys.
        Rev. Lett. 65, 3152, 1990).

    This method is independent of the finite elements, but it converges
    slowly when the permittivity is discontinuous, especially for H parallel,
    where "1 / epsr" multiplies the derivatives: with "m_max = 20" (1681 plane
    waves), the relative error on the first bands is about 1e-4 for E
    parallel, but still about 1e-2 for H parallel. The finite element mesh,
    which follows the boundary of the rods, does not suffer from this issue."""
    a, r = p["period"], p["r_rod"]
    eps_bg, eps_rod = p["epsr_bg"], p["epsr_rod"]
    m = np.arange(-m_max, m_max + 1)
    gx, gy = [2 * np.pi / a * g.ravel() for g in np.meshgrid(m, m)]
    dg = np.hypot(gx[:, None] - gx[None, :], gy[:, None] - gy[None, :])
    f = np.pi * r ** 2 / a ** 2
    x = np.where(dg == 0, 1, dg * r)
    eps = np.where(dg == 0, eps_bg + (eps_rod - eps_bg) * f,
                   (eps_rod - eps_bg) * f * 2 * j1(x) / x)
    qx = p["k_bloch_x_norm"] * np.pi / a + gx
    qy = p["k_bloch_y_norm"] * np.pi / a + gy
    if p["polarization"] == 0:
        k0_2 = eigh(np.diag(qx ** 2 + qy ** 2), eps, eigvals_only=True,
                    subset_by_index=[0, n_bands - 1])
    else:
        a_mat = (np.outer(qx, qx) + np.outer(qy, qy)) * np.linalg.inv(eps)
        k0_2 = eigh(a_mat, eigvals_only=True, subset_by_index=[0, n_bands - 1])
    return np.sqrt(np.abs(k0_2)) * a / (2 * np.pi)


def bloch_path(n):
    """Normalized Bloch wavevectors "(kx a / Pi, ky a / Pi)" along the boundary
    of the irreducible Brillouin zone, Gamma (0, 0) -> X (1, 0) -> M (1, 1) ->
    Gamma, with "n" intervals per segment, and the distance along the path."""
    t = np.linspace(0, 1, n + 1)
    kx = np.concatenate([t, np.ones(n), 1 - t[1:]])
    ky = np.concatenate([0 * t, t[1:], 1 - t[1:]])
    dist = np.concatenate([[0], np.cumsum(np.hypot(np.diff(kx), np.diff(ky)))])
    return kx, ky, dist


def bands():
    """Band diagram for both polarizations: finite elements (dots) and plane
    wave expansion (lines), up to the highest normalized frequency of interest
    "f_max" (for which the mesh is designed). The band gaps (frequency ranges
    between two consecutive bands that do not overlap along the path) are
    shaded. For the default crystal of Joannopoulos et al. (ch. 5, rods of
    radius 0.2 a and permittivity 8.9 in air), there is a large gap for E
    parallel between the first and second bands (from 0.322 to 0.443 here),
    a narrow one between the fourth and fifth bands (near 0.78, along the
    path), and none for H parallel below 0.8."""
    f_max = 0.8
    kx, ky, dist = bloch_path(10)
    fig, ax = plt.subplots()
    for pol, color, name, tex in ((0, "C0", "E parallel", r"$\mathbf{E}$ parallel"),
                                  (1, "C3", "H parallel", r"$\mathbf{H}$ parallel")):
        fem, ref = [], []
        for kxn, kyn in zip(kx, ky):
            print(f"polarization = {pol}, k_B a / Pi = ({kxn:.2f}, {kyn:.2f})")
            run(polarization=pol, k_bloch_x_norm=kxn, k_bloch_y_norm=kyn,
                freq_norm_max=f_max)
            f = read_freq_norm()
            fem.append(f)
            ref.append(pwe(read_params(), len(f)))
        fem, ref = np.array(fem), np.array(ref)
        ax.plot(dist, ref, "-", color=color, lw=1)
        ax.plot(dist, fem, "o", color=color, mfc="none", ms=4)
        ax.plot([], [], "o-", color=color, mfc="none", label=tex)
        for i in range(fem.shape[1] - 1):
            low, high = fem[:, i].max(), fem[:, i + 1].min()
            if low < high < f_max:
                ax.axhspan(low, high, color=color, alpha=0.15, zorder=0)
                print(f"{name}: band gap between bands {i + 1} and {i + 2}, "
                      f"from {low:.4f} to {high:.4f}")
    ticks = [0, 1, 2, dist[-1]]
    ax.set_xticks(ticks, [r"$\Gamma$", "X", "M", r"$\Gamma$"])
    for t in ticks:
        ax.axvline(t, color="k", lw=0.5)
    ax.set_xlim(0, dist[-1])
    ax.set_ylim(0, f_max)
    ax.set_ylabel(r"normalized frequency $\omega a / (2 \pi c)$")
    ax.set_title("dots: finite elements, lines: plane wave expansion",
                 fontsize="small")
    ax.legend(loc="upper center", bbox_to_anchor=(0.5, -0.06), ncol=2,
              frameon=False)
    fig.tight_layout()
    fig.savefig("fig_bands.png", dpi=150)


def convergence():
    """Relative error on the first three eigenvalues of the empty lattice
    ("epsr_rod = epsr_bg", exact eigenvalues, see "empty_lattice"), at a
    generic Bloch wavevector, as a function of the number of elements per
    wavelength, for the isoparametric elements of orders 1 to 3.

    The empty lattice checks the Bloch conditions in both directions (including
    the corners of the cell). As in photonics tutorial P02, the error on the
    eigenvalues is expected to decrease as "h^(2p)". Orders 1 and 2 reach the
    expected slopes; order 3 reaches about 5 instead of 6: its convergence is
    limited by the curved elements along the boundary of the rod (which, here,
    has the permittivity of the background). Replacing the rod by a square
    inclusion, meshed with straight elements, restores a slope close to 6."""
    nb_elem = np.array([4, 6, 8, 12, 16, 24])
    common = dict(epsr_rod=1, epsr_bg=1, k_bloch_x_norm=0.5,
                  k_bloch_y_norm=0.25, freq_norm_max=1, Neig=3)
    fig, ax = plt.subplots()
    for order in (1, 2, 3):
        err = []
        for n in nb_elem:
            print(f"order = {order}, nb_elem_wl = {n}")
            run(FE_order=order, nb_elem_wl=n, **common)
            f = read_freq_norm()
            exact = empty_lattice(read_params(), len(f))
            err.append(np.max(np.abs(f - exact) / exact))
        err = np.array(err)
        slope = -np.log(err[-2] / err[-1]) / np.log(nb_elem[-2] / nb_elem[-1])
        ax.loglog(nb_elem, err, "o-",
                  label=f"order {order} (slope {slope:.2f}, expected {2 * order})")
    ax.set_xlabel("number of elements per wavelength")
    ax.set_ylabel("relative error on the first 3 eigenvalues")
    ax.set_title(r"Empty lattice ($\varepsilon_\mathrm{rod} = "
                 r"\varepsilon_\mathrm{bg}$), $k_\mathrm{B} a / \pi = (0.5, 0.25)$")
    ax.legend()
    fig.savefig("fig_convergence.png", dpi=150)


# The code below is executed when the file is run as a script (see the driver of
# photonics tutorial P01):
if __name__ == "__main__":
    if len(sys.argv) > 1:
        study = sys.argv[1]
    else:
        study = "all"

    if study == "bands":
        bands()
    elif study == "convergence":
        convergence()
    elif study == "all":
        bands()
        convergence()
    else:
        sys.exit("usage: python modes_photonic_crystal_2D_driver.py [bands|convergence] "
                 "[-setnumber name value ...]")

    # Display the figures (they are also saved as PNG files):
    plt.show()
