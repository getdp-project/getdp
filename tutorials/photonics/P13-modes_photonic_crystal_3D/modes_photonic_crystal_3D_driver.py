# Python driver for photonics tutorial P13 (band diagrams of the simple cubic
# lattice of spheres, and of the diamond lattice of spheres, a 3D photonic
# crystal with a complete band gap).
#
# See the driver of photonics tutorial P06 for an introduction to band
# diagrams. The driver computes the band diagram along a path in the Brillouin
# zone with the finite element model, then with MPB, the plane wave solver of
# the MPB tutorial "Diamond Lattice of Spheres" (https://mpb.readthedocs.io),
# and plots both.
#
# Usage, for the simple cubic lattice (the default) or the diamond one:
#
#   python modes_photonic_crystal_3D_driver.py [cubic|diamond]
#
# The driver must be launched from the directory containing the model files.
# Additional ONELAB parameters can be given on the command line, and are passed
# on to Gmsh and GetDP (and to MPB for the geometry and the materials), e.g.:
#
#   python modes_photonic_crystal_3D_driver.py -setnumber nb_elem_wl 6
#
# Requirements: Python 3 with numpy and matplotlib, and optionally the Python
# interface of MPB ("meep.mpb", from the conda-forge package "pymeep"; without
# it, only the finite element bands are plotted).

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

# Lattice, "cubic" (the default) or "diamond", given as the first argument, and
# the corresponding model:
LATTICE = "cubic"
if len(sys.argv) > 1 and sys.argv[1] in ("cubic", "diamond"):
    LATTICE = sys.argv.pop(1)
MODEL = f"modes_photonic_crystal_{LATTICE}_3D"

# ONELAB parameters given on the command line (after the lattice):
ONELAB_PARAMS = sys.argv[1:]

# Verbosity of Gmsh and GetDP, from 0 (silent) to larger values for more
# output (see the driver of photonics tutorial P01):
GMSH_VERBOSITY = 0
GETDP_VERBOSITY = 0

# Path in the Brillouin zone: its high-symmetry points, called "corners" here,
# in the basis of the reciprocal lattice vectors (kappa_1, kappa_2, kappa_3, see
# the .pro files), Gamma-X-M-Gamma-R-X for the cubic lattice, and as in the MPB
# tutorial for the diamond one; and the number of points between two consecutive
# corners:
CORNERS = {
    "cubic": (("Gamma", (0, 0, 0)), ("X", (0.5, 0, 0)), ("M", (0.5, 0.5, 0)),
              ("Gamma", (0, 0, 0)), ("R", (0.5, 0.5, 0.5)), ("X", (0.5, 0, 0))),
    "diamond": (("X", (0, 0.5, 0.5)), ("U", (0, 0.625, 0.375)),
                ("L", (0, 0.5, 0)), ("Gamma", (0, 0, 0)), ("X", (0, 0.5, 0.5)),
                ("W", (0.25, 0.75, 0.5)), ("K", (0.375, 0.75, 0.375))),
}[LATTICE]
NB_BETWEEN = 4

# Resolution of MPB (points per lattice constant), as in the MPB tutorial, and
# number of bands (the MPB tutorial computes 5):
MPB_RESOLUTION = 16
MPB_BANDS = 10


def bloch_path():
    """Bloch wavevectors along the path, with NB_BETWEEN points between two
    consecutive corners (as "mp.interpolate" in MPB), and the indices of the
    corners in the path."""
    path, ticks = [], []
    for (_, k0), (_, k1) in zip(CORNERS[:-1], CORNERS[1:]):
        ticks.append(len(path))
        for t in np.arange(NB_BETWEEN + 1) / (NB_BETWEEN + 1):
            path.append((1 - t) * np.array(k0) + t * np.array(k1))
    ticks.append(len(path))
    path.append(np.array(CORNERS[-1][1]))
    return path, ticks


def fem_bands(path):
    """Normalized frequencies computed by the finite element model at each
    Bloch wavevector of the path, as a list of arrays: the eigenvalues returned
    by the eigensolver, which excludes the null space ("k0 = 0", see the .pro
    file). At Gamma, the two bands that start from 0 have "k0 = 0" exactly, as
    the null space, and are excluded with it: they are added here (and drawn on
    top of each other). The mesh does not depend on the Bloch wavevector: it is
    made once."""
    args = list(ONELAB_PARAMS)
    getdp_mode.run([GMSH, MODEL + ".geo", "-3", "-v",
                    str(GMSH_VERBOSITY)] + args, check=True)
    freqs = []
    for kappa in path:
        print(f"FEM: kappa = ({kappa[0]:.4f}, {kappa[1]:.4f}, {kappa[2]:.4f})")
        if os.path.exists("freq_norm.txt"):
            os.remove("freq_norm.txt")
        getdp_mode.run([GETDP, MODEL + ".pro", "-solve", "Wav_Eig", "-pos",
                        "Eigenvalues_Only", "-slepc", "-v",
                        str(GETDP_VERBOSITY)] + args
                       + ["-setnumber", "kappa_1", str(kappa[0]),
                          "-setnumber", "kappa_2", str(kappa[1]),
                          "-setnumber", "kappa_3", str(kappa[2])], check=True)
        # One line per eigenmode, the real part in the next-to-last column:
        f = np.loadtxt("freq_norm.txt", ndmin=2)[:, -2]
        freqs.append(f if np.any(kappa) else np.concatenate(([0, 0], f)))
    return freqs


def mpb_bands(path):
    """Normalized frequencies of the MPB_BANDS lowest bands computed by MPB at
    each Bloch wavevector of the path, for the same lattice of spheres
    (parameters written by GetDP in "params.txt"), as in the MPB tutorial. MPB
    takes the lattice constant as unit of length, and gives the frequencies in
    units of "c / a_lat", i.e. the normalized frequencies of the .pro file.
    Returns None if MPB is not installed."""
    try:
        import meep as mp
        from meep import mpb
    except ImportError:
        print("MPB not found: only the finite element bands are plotted (see "
              "the requirements at the top of the driver to install MPB)")
        return None
    a_lat, r_sph, epsr_bg, epsr_sph = np.loadtxt("params.txt").ravel()[:4]
    sphere = mp.Medium(epsilon=epsr_sph)
    if LATTICE == "cubic":
        # The simple cubic lattice, and the sphere at the center of the cell:
        lattice = mp.Lattice(size=mp.Vector3(1, 1, 1))
        geometry = [mp.Sphere(r_sph / a_lat, material=sphere)]
    else:
        # The face-centered cubic lattice, and the two spheres of the primitive
        # cell (see the .geo file):
        lattice = mp.Lattice(basis_size=mp.Vector3(*[np.sqrt(0.5)] * 3),
                             basis1=mp.Vector3(0, 1, 1),
                             basis2=mp.Vector3(1, 0, 1),
                             basis3=mp.Vector3(1, 1, 0))
        geometry = [mp.Sphere(r_sph / a_lat, center=mp.Vector3(c, c, c),
                              material=sphere) for c in (0.125, -0.125)]
    ms = mpb.ModeSolver(geometry_lattice=lattice, geometry=geometry,
                        default_material=mp.Medium(epsilon=epsr_bg),
                        k_points=[mp.Vector3(*kappa) for kappa in path],
                        resolution=MPB_RESOLUTION, num_bands=MPB_BANDS)
    ms.run()
    return np.array(ms.all_freqs)


def plot(fem, mpb, ticks):
    """Band diagram: the finite element eigenvalues (dots) and, if MPB is
    installed, the MPB bands (lines), with the complete gap of MPB between the
    bands 2 and 3, if any (the cubic lattice of spheres has none)."""
    fig, ax = plt.subplots(figsize=(7, 5))
    if mpb is not None:
        low, high = np.max(mpb[:, 1]), np.min(mpb[:, 2])
        if high > low:
            ax.axhspan(low, high, color="yellow", alpha=0.4,
                       label=f"complete gap (MPB), {low:.4f} to {high:.4f}")
        ax.plot(mpb, "x-", color='C0')
        ax.plot([], [], "x-", color='C0', lw=1, label=f"MPB (resolution {MPB_RESOLUTION})")
    for i, f in enumerate(fem):
        ax.plot([i] * len(f), f, "o", ms=5, color="C3", mfc='none', mew=1,
                label="FEM" if i == 0 else None)
    # Up to just above the MPB bands, if any, and from just below 0, to show the
    # eigenvalues 0 at Gamma:
    top = ax.get_ylim()[1] if mpb is None else 1.1 * mpb.max()
    ax.set_ylim(-0.02 * top, top)
    ax.set_xticks(ticks)
    ax.set_xticklabels([name.replace("Gamma", r"$\Gamma$")
                        for name, _ in CORNERS])
    for t in ticks:
        ax.axvline(t, color="gray", lw=0.5)
    ax.set_xlim(0, len(fem) - 1)
    ax.set_ylabel(r"normalized frequency $\omega a / (2 \pi c)$")
    ax.set_title(f"{LATTICE} lattice of spheres")
    ax.legend(fontsize="small", loc="lower right")
    fig.tight_layout()
    fig.savefig(f"fig_bands_{LATTICE}.png", dpi=150)


# The code below is executed when the file is run as a script (see the driver of
# photonics tutorial P01):
if __name__ == "__main__":
    path, ticks = bloch_path()
    # The finite element model first: MPB takes its parameters (sphere radius
    # and permittivities) from "params.txt", written by GetDP during this run
    # (before it, the file may be that of another run, e.g. of the other
    # lattice):
    fem = fem_bands(path)
    mpb = mpb_bands(path)
    plot(fem, mpb, ticks)

    # Display the figure (it is also saved as a PNG file):
    plt.show()
