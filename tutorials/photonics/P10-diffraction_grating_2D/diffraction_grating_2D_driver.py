# Python driver for photonics tutorial P10 (diffraction by a 1D grating).
#
# See the driver of photonics tutorial P01 for an introduction to drivers. Four
# studies are implemented:
#
#   layer             fill factor 1 (the rod becomes a layer): reflectance,
#                     transmittance and absorbance as functions of the
#                     wavelength, compared with the analytical formulas (see
#                     the .pro file), for both polarizations;
#   grating_spectrum  fill factor 0.5: diffraction efficiencies of the
#                     propagating orders as functions of the wavelength, with
#                     the Rayleigh anomalies, and energy balance;
#   angular           fill factor 0.5: efficiencies of the transmitted orders
#                     and energy balance as functions of the angle of
#                     incidence, across a Rayleigh anomaly (a grazing
#                     transmitted order), for two thicknesses of the PMLs;
#   benchFMM          fill factor 0.5: diffraction efficiencies of each order
#                     as functions of the wavelength, compared with the Fourier
#                     modal method (FMM, also called RCWA) of the Python package
#                     nannos, an independent method (the study is skipped if
#                     nannos is not installed: "pip install nannos").
#
# Usage:
#
#   python diffraction_grating_2D_driver.py  (all studies)
#   python diffraction_grating_2D_driver.py layer
#   python diffraction_grating_2D_driver.py grating_spectrum
#   python diffraction_grating_2D_driver.py angular
#   python diffraction_grating_2D_driver.py benchFMM
#
# The driver must be launched from the directory containing the model files.
# Additional ONELAB parameters can be given after the name of the study, and are
# passed on to Gmsh and GetDP, e.g.:
#
#   python diffraction_grating_2D_driver.py grating_spectrum -setnumber theta0_deg 0
#
# Requirements: Python 3 with numpy and matplotlib (and nannos for the study
# "benchFMM").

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

MODEL = "diffraction_grating_2D"

# Results written by the PostOperation "Map_and_Efficiencies" and read by this
# driver:
RESULTS = ("eff_r", "eff_t", "R", "T", "A", "sum_RTA", "R_layer", "T_layer",
           "A_layer", "params")

# ONELAB parameters given on the command line after the name of the study:
ONELAB_PARAMS = sys.argv[2:]

# Verbosity of Gmsh and GetDP, from 0 (silent) to larger values for more
# output (see the driver of photonics tutorial P01):
GMSH_VERBOSITY = 0
GETDP_VERBOSITY = 0


def run(**params):
    """Mesh the geometry and solve the problem, with the given ONELAB
    parameters, e.g. run(lambda0=500, fill=1)."""
    args = list(ONELAB_PARAMS)
    for name, value in params.items():
        args += ["-setnumber", name, str(value)]
    for name in RESULTS:
        if os.path.exists(name + ".txt"):
            os.remove(name + ".txt")
    getdp_mode.run([GMSH, MODEL + ".geo", "-2", "-v",
                    str(GMSH_VERBOSITY)] + args, check=True)
    getdp_mode.run([GETDP, MODEL + ".pro", "-solve", "Wav", "-pos",
                    "Map_and_Efficiencies", "-v", str(GETDP_VERBOSITY)] + args,
                   check=True)


def read(name):
    """Values printed by GetDP with "Format Table" in "name.txt" (see photonics
    tutorial P01): one line per value, the real part in the second column."""
    if not os.path.exists(name + ".txt"):
        sys.exit(f"GetDP did not write {name}.txt: check the PostOperation "
                 f"in {MODEL}.pro")
    return np.loadtxt(name + ".txt", ndmin=2)[:, 1]


def read_params():
    """Parameters of the last run (written by GetDP in "params.txt")."""
    names = ("period", "lambda0", "theta0_deg", "epsr_super", "epsr_subs",
             "polarization", "fill", "N", "h_rod", "epsr_rod_re", "epsr_rod_im")
    # "zip" and "dict": see the driver of photonics tutorial P03.
    return dict(zip(names, np.loadtxt("params.txt").ravel()))


def order_color(n):
    """Color of the diffraction order n in the plots (the same in all of
    them)."""
    return {-3: "C5", -2: "C8", -1: "C4", 0: "C0", 1: "C1", 2: "C2", 3: "C3"}.get(n, "k")


def rayleigh_anomalies(p, wavelengths):
    """Wavelengths at which an order becomes grazing in the superstrate or in
    the substrate (medium j, index n_j): "alpha_n / k0 = -n1 sin(theta0) + n
    lambda0 / d = +/- n_j", i.e. "lambda0 = d (n1 sin(theta0) +/- n_j) / n" (see
    the .pro file)."""
    n1, n2 = np.sqrt(p["epsr_super"]), np.sqrt(p["epsr_subs"])
    s = n1 * np.sin(np.radians(p["theta0_deg"]))
    out = []
    for n in range(-10, 11):
        if n == 0:
            continue
        for n_j, medium in ((n1, "superstrate"), (n2, "substrate")):
            for sign in (1, -1):
                wl = p["period"] * (s + sign * n_j) / n
                if wavelengths.min() <= wl <= wavelengths.max():
                    out.append((wl, n, medium))
    return out


def layer():
    """Fill factor 1: the grating is a layer of thickness h_rod and permittivity
    epsr_rod on the substrate. Reflectance, transmittance and absorbance as
    functions of the wavelength, FEM (dots) vs analytical (lines), for both
    polarizations; the efficiencies of the orders n != 0 must vanish."""
    wavelengths = np.linspace(400, 750, 20)
    fig, axes = plt.subplots(1, 2, figsize=(11, 4.5), sharey=True)
    for pol, ax, name, title in ((0, axes[0], "plain layer, E parallel (s)",
                                  r"plain layer, $\mathbf{E}$ parallel (s)"),
                                 (1, axes[1], "plain layer, H parallel (p)",
                                  r"plain layer, $\mathbf{H}$ parallel (p)")):
        fem = {"R": [], "T": [], "A": []}
        ref = {"R": [], "T": [], "A": []}
        max_other = 0
        for wl in wavelengths:
            print(f"{name}, lambda0 = {wl:.0f} nm")
            run(fill=1, polarization=pol, lambda0=wl)
            for key in fem:
                fem[key].append(read(key)[0])
                ref[key].append(read(key + "_layer")[0])
            n_ord = int(read_params()["N"])
            others = np.delete(np.concatenate([read("eff_r"), read("eff_t")]),
                               [n_ord, 3 * n_ord + 1])
            max_other = max(max_other, np.max(np.abs(others)))
        err = max(np.max(np.abs(np.array(fem[k]) - ref[k])) for k in fem)
        print(f"{name}: max |FEM - analytical| = {err:.1e}, "
              f"max efficiency of the orders n != 0: {max_other:.1e}")
        for key, color in (("R", "C0"), ("T", "C1"), ("A", "C2")):
            ax.plot(wavelengths, ref[key], "-", color=color, label=f"${key}$ (analytical)")
            ax.plot(wavelengths, fem[key], "o", color=color, mfc="none",
                    label=f"${key}$ (FEM)")
        ax.set_title(title)
        ax.set_xlabel("wavelength in vacuum [nm]")
    axes[0].set_ylabel("reflectance, transmittance, absorbance")
    axes[0].legend(fontsize="small")
    fig.tight_layout()
    fig.savefig("fig_layer.png", dpi=150)


def grating_spectrum():
    """Fill factor 0.5: efficiencies of the reflected and transmitted orders
    that propagate somewhere in the range, as functions of the wavelength, for
    the default polarization, with the Rayleigh anomalies (vertical lines),
    where an order appears or disappears and the efficiencies vary abruptly.
    The energy balance "R + T + A = 1" is checked at each wavelength: it holds
    to about 4e-4 (median), except next to the Rayleigh anomalies (3e-3 at 511
    nm, next to the anomaly of the reflected order -1 at 526 nm), where the
    grazing order travels almost parallel to the PML and is poorly absorbed by
    it (see photonics tutorial P05). Thicker PMLs ("-setnumber h_pml_wl 2")
    bring the median down to about 1e-4."""
    wavelengths = np.linspace(360, 780, 22)
    eff = {}
    sums = []
    for wl in wavelengths:
        print(f"lambda0 = {wl:.0f} nm")
        run(fill=0.5, lambda0=wl)
        n_ord = int(read_params()["N"])
        for kind in ("r", "t"):
            for i, e in enumerate(read("eff_" + kind)):
                eff.setdefault((kind, i - n_ord), {})[wl] = e
        sums.append(read("sum_RTA")[0])
    dev = np.abs(np.array(sums) - 1)
    print(f"max |R + T + A - 1| = {dev.max():.1e}, at lambda0 = "
          f"{wavelengths[np.argmax(dev)]:.0f} nm; median: {np.median(dev):.1e}")
    p = read_params()
    fig, axes = plt.subplots(1, 2, figsize=(11, 4.5), sharey=True)
    for ax, kind, title in ((axes[0], "r", "reflected orders"),
                            (axes[1], "t", "transmitted orders")):
        for (k, n), values in sorted(eff.items(), key=lambda x: x[0][1]):
            e = np.array([values.get(wl, 0) for wl in wavelengths])
            if k == kind and e.max() > 1e-3:
                ax.plot(wavelengths, e, "-o", ms=3, color=order_color(n),
                        label=f"$n = {n}$")
        for wl, n, medium in rayleigh_anomalies(p, wavelengths):
            ax.axvline(wl, color="0.7", lw=0.8, ls="--" if medium == "substrate" else ":")
        ax.set_title(title)
        ax.set_xlabel("wavelength in vacuum [nm]")
        ax.legend(fontsize="small")
    axes[0].set_ylabel("diffraction efficiency")
    fig.tight_layout()
    fig.savefig("fig_grating.png", dpi=150)


def angular():
    """Fill factor 0.5, default wavelength and polarization: efficiencies of
    the transmitted orders and energy balance as functions of the angle of
    incidence theta0, across the Rayleigh anomaly of the transmitted order -1,
    grazing in the substrate when "-n1 sin(theta0) - lambda0 / d = -n2" (48.59
    degrees with the default parameters, where the transmitted order 3 is
    grazing too, "3 lambda0 / d - n1 sin(theta0) = n2"), with PMLs one and two
    wavelengths thick. The angles are sampled every 0.25 degree, never
    exactly on the anomaly (the closest samples are 0.125 degree away). Near
    the anomaly, the grazing order travels almost parallel to the PMLs (before
    the anomaly), or is an evanescent wave that decays very slowly (after it):
    in both cases, it is poorly absorbed by the PMLs, and reflected by their
    outer boundary (see photonics tutorial P05). The energy balance degrades
    to 1.9e-2 (PMLs one wavelength thick, at 48.2 degrees) and 8e-3 (two
    wavelengths), and the efficiency of the grazing order depends on the
    thickness of the PMLs, by up to 2.4e-2 (half of its value, with a
    spurious bump before the anomaly): the results are wrong over several
    degrees around the anomaly (|R + T + A - 1| still reaches 4.5e-3 and
    2e-4, for the two thicknesses, more than 4 degrees away from it). Thicker
    PMLs reduce the problem without removing it: the closer to the anomaly,
    the thicker the PMLs needed."""
    run(fill=0.5)
    p = read_params()
    n1, n2 = np.sqrt(p["epsr_super"]), np.sqrt(p["epsr_subs"])
    s = (n2 - p["lambda0"] / p["period"]) / n1
    if abs(s) >= 1:
        sys.exit("no Rayleigh anomaly of the transmitted order -1 for these "
                 "parameters")
    theta_ra = np.degrees(np.arcsin(s))
    print(f"Rayleigh anomaly of the transmitted order -1 at theta0 = "
          f"{theta_ra:.3f} degrees")
    thetas = theta_ra + 0.25 * (np.arange(-20, 20) + 0.5)
    fig, axes = plt.subplots(1, 2, figsize=(11, 4.5))
    eff = {}
    for h, style in ((1, "-"), (2, "--")):
        sums = []
        for theta in thetas:
            run(fill=0.5, theta0_deg=theta, h_pml_wl=h)
            n_ord = int(read_params()["N"])
            for i, e in enumerate(read("eff_t")):
                eff.setdefault((h, i - n_ord), {})[theta] = e
            sums.append(read("sum_RTA")[0])
        dev = np.abs(np.array(sums) - 1)
        far = np.abs(thetas - theta_ra) > 4
        name = f"PMLs {h} wavelength{'s' if h > 1 else ''} thick"
        print(f"{name}: max |R + T + A - 1| = "
              f"{dev.max():.1e} at theta0 = {thetas[np.argmax(dev)]:.2f} "
              f"degrees, {dev[far].max():.1e} beyond 4 degrees from the "
              "anomaly")
        axes[1].semilogy(thetas, dev, "o" + style, ms=3, label=name)
        for (hh, n), values in sorted(eff.items(), key=lambda x: x[0][1]):
            e = np.array([values.get(t, 0) for t in thetas])
            if hh == h and e.max() > 1e-3:
                axes[0].plot(thetas, e, style, color=order_color(n),
                             label=f"$n = {n}$" if h == 1 else None)
    t_1 = [np.array([eff[(h, -1)].get(t, 0) for t in thetas]) for h in (1, 2)]
    print(f"transmitted order -1: max difference between the two PMLs "
          f"{np.max(np.abs(t_1[0] - t_1[1])):.1e}")
    for ax in axes:
        ax.axvline(theta_ra, color="0.7", lw=0.8, ls="--")
        ax.set_xlabel(r"angle of incidence $\theta_0$ [degrees]")
    axes[0].set_ylabel("efficiency of the transmitted orders")
    axes[0].set_title("lines: PMLs 1 wavelength thick, dashed: 2",
                      fontsize="small")
    axes[0].legend(fontsize="small")
    axes[1].set_ylabel("$|R + T + A - 1|$")
    axes[1].legend(fontsize="small")
    fig.tight_layout()
    fig.savefig("fig_angular.png", dpi=150)


def FMM_efficiencies(p, nh=101, formulation="tangent"):
    """Diffraction efficiencies of the reflected and transmitted orders computed
    with the Fourier modal method of nannos, for the grating of the last run
    (parameters "p"), as dictionaries {order n: efficiency}.

    The grating is a stack of three layers (superstrate, patterned layer of the
    rods, substrate), and the permittivity of the patterned layer is expanded in
    "nh" Fourier harmonics. The conventions of nannos must be matched with ours:
      - time: nannos also uses exp(-i omega t) (a lossy medium has a positive
        imaginary permittivity, as here);
      - angles: in nannos, (theta, phi) give the direction of propagation of
        the plane wave, whereas our theta0 gives the direction it comes from
        (see the .pro file): our theta0 is nannos' theta = -theta0, which gives
        the same Bloch wavenumber "k1x", hence the same numbering of the
        orders;
      - polarization: nannos' angle psi is 90 degrees for s (E along the rods)
        and 0 for p;
      - position of the rods along x: irrelevant for the efficiencies.
    For p, the default formulation of nannos ("original", with the Laurent rule
    for the product of the permittivity and the field) converges slowly; the
    "tangent" formulation, which applies the correct factorization rules (Li,
    JOSA A 13, 1870, 1996) to the field components normal and tangent to the
    edges of the rods, converges much faster (see the study "benchFMM")."""
    import nannos as nn
    period, h_rod = p["period"], p["h_rod"]
    lattice = nn.Lattice(period, discretization=2**11)
    eps = lattice.ones() * complex(p["epsr_super"])
    eps[lattice.stripe(period / 2, p["fill"] * period)] = complex(p["epsr_rod_re"],
                                                                  p["epsr_rod_im"])
    superstrate = lattice.Layer("superstrate", epsilon=p["epsr_super"])
    rods = lattice.Layer("rods", thickness=h_rod)
    rods.epsilon = eps
    substrate = lattice.Layer("substrate", epsilon=p["epsr_subs"])
    psi = 90 if p["polarization"] == 0 else 0
    wave = nn.PlaneWave(wavelength=p["lambda0"], angles=(-p["theta0_deg"], 0, psi))
    sim = nn.Simulation([superstrate, rods, substrate], wave, nh=nh,
                        formulation=formulation)
    eff_r, eff_t = sim.diffraction_efficiencies(orders=True)
    orders = np.array(sim.harmonics[0]).astype(int)
    return (dict(zip(orders, np.real(np.array(eff_r)))),
            dict(zip(orders, np.real(np.array(eff_t)))))


def benchFMM():
    """Diffraction efficiencies of each order as functions of the wavelength,
    FEM (dots) vs nannos (lines), for both polarizations, with fill factor 0.5.
    The PMLs are two wavelengths thick ("h_pml_wl = 2", twice the default), as
    the grazing orders are poorly absorbed by thinner ones (see the study
    "grating_spectrum"). The differences on the propagating orders are about
    3e-5 (s) and 1e-4 (p) (median); the largest ones (9e-4 for s, 2e-3 for p,
    at 732 nm) still occur next to a Rayleigh anomaly (transmitted order 2, at
    737 nm). The convergence of nannos with the number of harmonics is also
    printed, at the default wavelength, for the two formulations in p
    polarization."""
    try:
        import nannos  # noqa: F401
    except ImportError:
        print("nannos is not installed (pip install nannos): skipping the comparison")
        return
    run(fill=0.5, polarization=1, h_pml_wl=2)
    p = read_params()
    print(f"p polarization, lambda0 = {p['lambda0']:.0f} nm: R0 (FEM) = "
          f"{read('eff_r')[int(p['N'])]:.5f}; nannos:")
    for formulation in ("original", "tangent"):
        r0 = [FMM_efficiencies(p, nh, formulation)[0][0] for nh in (21, 51, 101)]
        print(f"  {formulation:8s}: R0 = " + ", ".join(
            f"{v:.5f} (nh = {nh})" for v, nh in zip(r0, (21, 51, 101))))
    wavelengths = np.linspace(360, 780, 22)
    fig, axes = plt.subplots(2, 2, figsize=(11, 8), sharex=True)
    for pol, row, name in ((0, axes[0], "s"), (1, axes[1], "p")):
        diff = []
        fem, ref = {}, {}
        for wl in wavelengths:
            print(f"{name} polarization, lambda0 = {wl:.0f} nm")
            run(fill=0.5, polarization=pol, lambda0=wl, h_pml_wl=2)
            p = read_params()
            n_ord = int(p["N"])
            ref_r, ref_t = FMM_efficiencies(p)
            for kind, values, ref_kind in (("r", read("eff_r"), ref_r),
                                           ("t", read("eff_t"), ref_t)):
                for i, e in enumerate(values):
                    n = i - n_ord
                    fem.setdefault((kind, n), {})[wl] = e
                    ref.setdefault((kind, n), {})[wl] = ref_kind.get(n, 0)
                    # Differences on the orders that carry some power:
                    if max(e, ref_kind.get(n, 0)) > 1e-4:
                        diff.append((abs(e - ref_kind.get(n, 0)), wl))
        values = np.array([x for x, _ in diff])
        print(f"{name} polarization: |FEM - nannos| on the efficiencies of the "
              f"propagating orders: median {np.median(values):.1e}, max "
              f"{values.max():.1e} at lambda0 = {diff[np.argmax(values)][1]:.0f} nm")
        for ax, kind, title in ((row[0], "r", "reflected"), (row[1], "t", "transmitted")):
            for (k, n), values in sorted(fem.items(), key=lambda x: x[0][1]):
                # (the number of computed orders depends on the wavelength)
                e = np.array([values.get(wl, 0) for wl in wavelengths])
                r = np.array([ref[(k, n)].get(wl, 0) for wl in wavelengths])
                if k == kind and max(e.max(), r.max()) > 1e-3:
                    ax.plot(wavelengths, r, "-", color=order_color(n), label=f"$n = {n}$")
                    ax.plot(wavelengths, e, "o", color=order_color(n), ms=3, mfc="none")
            ax.set_title(f"{name}, {title} orders (lines: nannos, dots: FEM)",
                         fontsize="small")
            ax.legend(fontsize="small")
    for ax in axes[1]:
        ax.set_xlabel("wavelength in vacuum [nm]")
    for row in axes:
        row[0].set_ylabel("diffraction efficiency")
    fig.tight_layout()
    fig.savefig("fig_benchFMM.png", dpi=150)


# The code below is executed when the file is run as a script (see the driver of
# photonics tutorial P01):
if __name__ == "__main__":
    if len(sys.argv) > 1:
        study = sys.argv[1]
    else:
        study = "all"

    if study == "layer":
        layer()
    elif study == "grating_spectrum":
        grating_spectrum()
    elif study == "angular":
        angular()
    elif study == "benchFMM":
        benchFMM()
    elif study == "all":
        layer()
        grating_spectrum()
        angular()
        benchFMM()
    else:
        sys.exit("usage: python diffraction_grating_2D_driver.py "
                 "[layer|grating_spectrum|angular|benchFMM] "
                 "[-setnumber name value ...]")

    # Display the figures (they are also saved as PNG files):
    plt.show()
