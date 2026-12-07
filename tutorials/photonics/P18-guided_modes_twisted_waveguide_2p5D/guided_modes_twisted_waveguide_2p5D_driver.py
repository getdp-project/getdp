# Python driver for photonics tutorial P18 (modes of a twisted microstructured
# optical fiber).
#
# See the driver of photonics tutorial P16 for modal problems with PMLs. Two
# studies are implemented:
#
#   twist        effective indices and losses of the two fundamental modes vs
#                the twist rate, compared with a reference finite element model
#                (see REF_UPPER and REF_LOWER below), with the results of
#                Nicolet et al. (see PAPER_TABLE_1 below) and with the
#                splitting "+- alpha / k0" of a circular fiber;
#   convergence  the same modes at the largest twist rate vs the mesh size,
#                compared with the result of the paper on its fine mesh.
#
# Usage:
#
#   python guided_modes_twisted_waveguide_2p5D_driver.py  (both studies)
#   python guided_modes_twisted_waveguide_2p5D_driver.py twist
#   python guided_modes_twisted_waveguide_2p5D_driver.py convergence
#
# The driver must be launched from the directory containing the model files.
# Additional ONELAB parameters can be given after the name of the study, and are
# passed on to Gmsh and GetDP, e.g.:
#
#   python guided_modes_twisted_waveguide_2p5D_driver.py twist -setnumber nb_elem_wl 6
#
# Requirements: Python 3 with numpy and matplotlib, and GetDP built with SLEPc.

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

MODEL = "guided_modes_twisted_waveguide_2p5D"

# Results written by the PostOperation "Modes_and_Eigenvalues" and read by this
# driver:
RESULTS = ("neff", "loss_dB_m", "E2_core", "E2_phys", "Et2_core", "S3_core")

# ONELAB parameters given on the command line after the name of the study:
ONELAB_PARAMS = sys.argv[2:]

# Verbosity of Gmsh and GetDP, from 0 (silent) to larger values for more
# output (see the driver of photonics tutorial P01):
GMSH_VERBOSITY = 0
GETDP_VERBOSITY = 0

# Default wavelength (see "guided_modes_twisted_waveguide_2p5D_common.pro"):
LAMBDA0 = 1550

# Target of the eigensolver for the weak twists of the studies (0 to 3 rad/mm),
# real: the default target of the model, 1.43465 + 9.7e-4 i, is that of the
# strong twist of 50 rad/mm (see
# "guided_modes_twisted_waveguide_2p5D_common.pro"):
NEFF_TARGET = 1.4388

# Reference: the two fundamental modes of the same fiber, computed with another
# finite element model, of the same formulation as the .pro file, with edge
# elements of order 1 (without the facet functions) for "Et" and nodal elements
# of order 2 for "El", on a straight mesh of 13 600 triangles, for twist rates
# from 0 to 3 rad/mm: effective indices of the mode of larger real part (upper)
# and of the other one (lower).
REF_ALPHA_MM = np.linspace(0, 3, 13)
REF_UPPER = np.array([
    1.438771541 + 4.2843e-08j, 1.438832969 + 4.2864e-08j, 1.438894681 + 4.3070e-08j,
    1.438956405 + 4.3440e-08j, 1.439018143 + 4.3971e-08j, 1.439079894 + 4.4656e-08j,
    1.439141657 + 4.5484e-08j, 1.439203433 + 4.6444e-08j, 1.439265222 + 4.7518e-08j,
    1.439327024 + 4.8693e-08j, 1.439388839 + 4.9955e-08j, 1.439450667 + 5.1294e-08j,
    1.439512508 + 5.2701e-08j])
REF_LOWER = np.array([
    1.438770996 + 4.2796e-08j, 1.438709582 + 4.2934e-08j, 1.438647908 + 4.3203e-08j,
    1.438586247 + 4.3620e-08j, 1.438524600 + 4.4183e-08j, 1.438462965 + 4.4885e-08j,
    1.438401343 + 4.5724e-08j, 1.438339734 + 4.6694e-08j, 1.438278138 + 4.7792e-08j,
    1.438216555 + 4.9013e-08j, 1.438154986 + 5.0353e-08j, 1.438093429 + 5.1808e-08j,
    1.438031886 + 5.3378e-08j])

# References, from A. Nicolet, F. Zolla, Y. O. Agha and S. Guenneau, "Leaky
# modes in twisted microstructured optical fibers", Waves in Random and Complex
# Media 17, 559-570 (2007) (see the .pro file):
#  - the straight fiber (section 5), with finite elements and with the
#    multipole method;
#  - Table 1, on a mesh of 192 256 elements, at the twist rates of the studies
#    (in rad/mm): the mode whose effective index decreases with the twist, the
#    lower mode of this driver (Fig. 3 shows the other one, the upper mode,
#    whose real part reaches about 1.43952 at 3 rad/mm).
PAPER_STRAIGHT_FEM = 1.43877448 + 4.325885e-08j
PAPER_STRAIGHT_MULTIPOLE = 1.4387741 + 4.3257457e-08j
PAPER_TABLE_1 = {0: 1.43877448428430 + 4.326230e-08j,
                 3: 1.43803515386941 + 5.379252e-08j}


def run(**params):
    """Mesh the cross-section and solve the eigenvalue problem, with the given
    ONELAB parameters, e.g. run(alpha_mm=1.5)."""
    args = list(ONELAB_PARAMS)
    for name, value in params.items():
        args += ["-setnumber", name, str(value)]
    for name in RESULTS:
        if os.path.exists(name + ".txt"):
            os.remove(name + ".txt")
    getdp_mode.run([GMSH, MODEL + ".geo", "-2", "-v",
                    str(GMSH_VERBOSITY)] + args, check=True)
    getdp_mode.run([GETDP, MODEL + ".pro", "-solve", "Wav_Eig_beta", "-pos",
                    "Modes_and_Eigenvalues", "-slepc", "-v",
                    str(GETDP_VERBOSITY)] + args, check=True)


def read(name):
    """Values printed by GetDP in "name.txt", one line per mode, as complex
    numbers (real and imaginary parts in the last two columns, see photonics
    tutorial P01)."""
    if not os.path.exists(name + ".txt"):
        sys.exit(f"GetDP did not write {name}.txt: check the PostOperation "
                 f"in {MODEL}.pro")
    data = np.loadtxt(name + ".txt", ndmin=2)
    return data[:, -2] + 1j * data[:, -1]


def fundamental_modes():
    """Effective indices, losses (dB/m) and circular polarizations (+1 or -1,
    see the .pro file) of the two modes concentrated in the core (more than
    half of the energy density of the physical domain; the PML modes have
    almost none), sorted by decreasing real part of the effective index. This
    selection works for the weak twists of the studies only: following a mode
    along a parameter sweep is in general difficult when the spectrum is rich
    (see "Following a mode" in the .pro file)."""
    neff = read("neff")
    loss = read("loss_dB_m").real
    core = (read("E2_core") / read("E2_phys")).real
    s3 = (read("S3_core") / read("Et2_core")).real
    k = np.flatnonzero(core > 0.5)
    if len(k) != 2:
        sys.exit(f"found {len(k)} modes in the core instead of 2: change the "
                 "number of eigenvalues or the target")
    k = k[np.argsort(-neff[k].real)]
    return neff[k], loss[k], s3[k]


def twist():
    """Twist rates from 0 to 3 rad/mm, default mesh. Without twist, the
    fundamental mode is a degenerate pair of linearly polarized modes (n_eff =
    1.43877 + 4.3e-8 i on the default mesh, an attenuation of 1.5 dB/m); the
    twist splits it into two circularly polarized modes, of opposite
    handedness. Their effective indices follow "n0 +- alpha / k0" (the shift of
    a circular fiber seen in turning coordinates) within about 1e-6 (a slight
    common increase, of the order of "alpha^2"), and their losses increase, by
    about a quarter at 3 rad/mm. The results agree with those of the reference
    model (see REF_UPPER and REF_LOWER above) within 3.4e-6 on the effective
    indices and 2 % on the losses: the error of the reference model (edge
    elements of order 1 for "Et", straight mesh), less accurate than this one
    (edge elements of order 2 and nodal elements of order 3, on a curved mesh;
    see the study "convergence"). Without twist, the effective index agrees
    with that of the paper (section 5 and Table 1) within 8e-8 on the real
    part and 0.05 % on the imaginary part; at 3 rad/mm, the lower mode agrees
    with Table 1 within 6e-8 and 1.1 %, and the upper mode reaches 1.43952, as
    in Fig. 3 of the paper."""
    k0 = 2 * np.pi / LAMBDA0
    # One twist rate out of two (7 values, about 18 s each; the 13 values of
    # the reference give a smoother curve, in about 4 minutes):
    alphas = REF_ALPHA_MM[::2]
    ref_upper, ref_lower = REF_UPPER[::2], REF_LOWER[::2]
    upper, lower = [], []
    for alpha_mm in alphas:
        run(alpha_mm=alpha_mm, neff_target_re=NEFF_TARGET, neff_target_im=0)
        neff, loss, s3 = fundamental_modes()
        upper.append(neff[0])
        lower.append(neff[1])
        print(f"alpha = {alpha_mm:.2f} rad/mm: n_eff = {neff[0].real:.7f} "
              f"{neff[0].imag:+.3e}i ({loss[0]:.3f} dB/m, circular polarization "
              f"{s3[0]:+.2f}) and {neff[1].real:.7f} {neff[1].imag:+.3e}i "
              f"({loss[1]:.3f} dB/m, {s3[1]:+.2f})")
    upper, lower = np.array(upper), np.array(lower)
    n0 = (upper[0] + lower[0]).real / 2
    a = alphas * 1e-6  # in rad/nm
    for name, n_ref in (("FEM", PAPER_STRAIGHT_FEM),
                        ("multipoles", PAPER_STRAIGHT_MULTIPOLE)):
        print(f"straight fiber vs the paper ({name}): "
              f"{upper[0].real - n_ref.real:+.1e} (real part), "
              f"{upper[0].imag / n_ref.imag - 1:+.1%} (imaginary part)")
    for name, n, ref, sign in (("upper", upper, ref_upper, 1),
                               ("lower", lower, ref_lower, -1)):
        print(f"{name} mode: max difference vs the reference model "
              f"{np.max(np.abs(n.real - ref.real)):.1e} (real part), "
              f"{np.max(np.abs(n.imag / ref.imag - 1)):.1e} (relative, "
              f"imaginary part); vs n0 {'+' if sign > 0 else '-'} alpha / k0: "
              f"{np.max(np.abs(n.real - n0 - sign * a / k0)):.1e}")
    paper_alphas = np.array(list(PAPER_TABLE_1))
    paper = np.array(list(PAPER_TABLE_1.values()))
    for alpha_mm, n_ref in PAPER_TABLE_1.items():
        n = lower[np.argmin(np.abs(alphas - alpha_mm))]
        print(f"lower mode at {alpha_mm} rad/mm vs Table 1 of the paper: "
              f"{n.real - n_ref.real:+.1e} (real part), "
              f"{n.imag / n_ref.imag - 1:+.1%} (imaginary part)")
    fig, axes = plt.subplots(1, 2, figsize=(11, 4.5))
    for n, ref, color, label in ((upper, ref_upper, "C0", "upper"),
                                 (lower, ref_lower, "C1", "lower")):
        axes[0].plot(alphas, n.real - n0, "o", color=color, mfc="none",
                     label=f"{label} mode, FEM")
        axes[0].plot(alphas, ref.real - n0, "+", color=color, ms=10,
                     label=f"{label} mode, reference model")
        axes[1].plot(alphas, n.imag, "o-", color=color, mfc="none",
                     label=f"{label} mode, FEM")
        axes[1].plot(alphas, ref.imag, "+--", color=color, ms=10,
                     label=f"{label} mode, reference model")
    axes[0].plot(paper_alphas, paper.real - n0, "kx", ms=8,
                 label="lower mode, Table 1 of the paper")
    axes[1].plot(paper_alphas, paper.imag, "kx", ms=8,
                 label="lower mode, Table 1 of the paper")
    axes[0].plot(alphas, a / k0, "k-", lw=0.8, label=r"$\pm \alpha / k_0$")
    axes[0].plot(alphas, -a / k0, "k-", lw=0.8)
    axes[0].set_ylabel(rf"$\mathrm{{Re}}(n_\mathrm{{eff}}) - n_0$ ($n_0 = {n0:.6f}$)")
    axes[1].set_ylabel(r"$\mathrm{Im}(n_\mathrm{eff})$")
    for ax in axes:
        ax.set_xlabel(r"twist rate $\alpha$ [rad/mm]")
        ax.legend(fontsize="small")
    fig.tight_layout()
    fig.savefig("fig_twist.png", dpi=150)


def convergence():
    """Twist rate 3 rad/mm: effective indices of the two fundamental modes vs
    the number of elements per wavelength, compared, for the lower mode, with
    Table 1 of the paper (on its mesh of 192 256 elements). With the curved
    mesh, which follows the holes, the effective indices converge quickly,
    from below: from 3 to 8 elements per wavelength, that of each mode changes
    by about 2.8e-7, and that of the lower mode ends within 2.2e-8 of Table 1.
    Its imaginary part converges to 5.442e-8, 1.2 % above that of the paper,
    5.379e-8 (whose PML, from 30 to 40 micrometers, has a stretching that the
    paper does not give). On a straight mesh ("-setnumber geom_order 1"), the
    polygonal holes limit the accuracy. The mesh of the cladding and of the
    PML, two and ten times coarser, does not limit the accuracy."""
    # Up to 8 elements per wavelength (about 110 s in total); 12 elements per
    # wavelength take about 130 s more:
    nbs = (3, 4, 6, 8)
    results = []
    for nb in nbs:
        run(alpha_mm=3, nb_elem_wl=nb, neff_target_re=NEFF_TARGET,
            neff_target_im=0)
        neff, _, _ = fundamental_modes()
        results.append(neff)
        print(f"{nb} elements per wavelength: n_eff = {neff[0].real:.9f} "
              f"{neff[0].imag:+.4e}i and {neff[1].real:.9f} {neff[1].imag:+.4e}i")
    results = np.array(results)
    ref = PAPER_TABLE_1[3]
    print(f"lower mode vs Table 1 of the paper: "
          f"{results[-1, 1].real - ref.real:+.1e} (real part), "
          f"{results[-1, 1].imag / ref.imag - 1:+.1%} (imaginary part) at "
          f"{nbs[-1]} elements per wavelength")
    fig, axes = plt.subplots(1, 2, figsize=(11, 4.5))
    axes[0].semilogx(nbs, results[:, 1].real, "o-", color="C1",
                     label="lower mode, FEM")
    axes[0].axhline(ref.real, color="C1", ls="--",
                    label="lower mode, Table 1 of the paper")
    for i, (color, label) in enumerate((("C0", "upper"), ("C1", "lower"))):
        axes[1].semilogx(nbs, results[:, i].imag, "o-", color=color,
                         label=f"{label} mode, FEM")
    axes[1].axhline(ref.imag, color="C1", ls="--",
                    label="lower mode, Table 1 of the paper")
    axes[0].set_ylabel(r"$\mathrm{Re}(n_\mathrm{eff})$ of the lower mode")
    axes[1].set_ylabel(r"$\mathrm{Im}(n_\mathrm{eff})$")
    for ax in axes:
        ax.set_xticks(nbs, [str(nb) for nb in nbs])
        ax.xaxis.set_minor_locator(plt.NullLocator())
        ax.set_xlabel("number of elements per wavelength")
        ax.ticklabel_format(axis="y", useOffset=False)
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

    studies = {"twist": twist, "convergence": convergence}
    if study == "all":
        for f in studies.values():
            f()
    elif study in studies:
        studies[study]()
    else:
        sys.exit("usage: python guided_modes_twisted_waveguide_2p5D_driver.py "
                 "[twist|convergence] [-setnumber name value ...]")

    # Display the figures (they are also saved as PNG files):
    plt.show()
