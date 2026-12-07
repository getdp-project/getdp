# Python driver for photonics tutorial P23 (diffraction by a 1D grating, with
# modal ports instead of PMLs).
#
# See the driver of photonics tutorial P10 for the same grating with PMLs. Three
# studies are implemented:
#
#   layer        fill factor 1 (the rod becomes a layer): reflectance,
#                transmittance and absorbance as functions of the wavelength,
#                compared with the analytical formulas (see the .pro file), for
#                both polarizations and both formulations;
#   convergence  fill factor 0.5, ports close to the rods: diffraction
#                efficiencies as functions of the highest order of the ports
#                n_dtn, for several meshes: plateaus at the level of the
#                discretization error;
#   angular      fill factor 0.5: efficiencies of the transmitted orders and
#                energy balance as functions of the angle of incidence, across
#                the Rayleigh anomaly of a transmitted order, compared with
#                photonics tutorial P10 (PMLs).
#
# Usage:
#
#   python diffraction_grating_2D_modal_ports_driver.py  (all studies)
#   python diffraction_grating_2D_modal_ports_driver.py layer
#   python diffraction_grating_2D_modal_ports_driver.py convergence
#   python diffraction_grating_2D_modal_ports_driver.py angular
#
# The driver must be launched from the directory containing the model files.
# Additional ONELAB parameters can be given after the name of the study, and are
# passed on to Gmsh and GetDP, e.g.:
#
#   python diffraction_grating_2D_modal_ports_driver.py layer -setnumber nb_elem_wl 20
#
# Requirements: Python 3 with numpy and matplotlib.

import os
import shutil
import subprocess
import sys
import tempfile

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

MODEL = "diffraction_grating_2D_modal_ports"

# The model of photonics tutorial P10 (same grating, PMLs), compared in the
# study "angular" (in the folder next to this one):
P10_DIR = os.path.join("..", "P10-diffraction_grating_2D")
P10_MODEL = "diffraction_grating_2D"

# Results written by the PostOperation "Map_and_Efficiencies" (of both models;
# "eff_r_check" and "eff_t_check" by this one only) and read by this driver:
RESULTS = ("eff_r", "eff_t", "eff_r_check", "eff_t_check", "R", "T", "A",
           "sum_RTA", "R_layer", "T_layer", "A_layer", "params")

# Largest difference, over all the runs of this model, between the efficiencies
# from the unknowns of the ports and those from the Fourier coefficients of the
# field on the ports (see the .pro file), updated by "efficiencies":
CHECK = {"max": 0.0}

# ONELAB parameters given on the command line after the name of the study:
ONELAB_PARAMS = sys.argv[2:]

# Verbosity of Gmsh and GetDP, from 0 (silent) to larger values for more
# output (see the driver of photonics tutorial P01):
GMSH_VERBOSITY = 0
GETDP_VERBOSITY = 0


def run(model=MODEL, cwd=".", **params):
    """Mesh the geometry and solve the problem, with the given ONELAB
    parameters, e.g. run(lambda0=500, fill=1); the model of photonics tutorial
    P10 is run with model=P10_MODEL in the folder cwd (the command line
    parameters are only given to the model of this tutorial)."""
    args = list(ONELAB_PARAMS) if model == MODEL else []
    for name, value in params.items():
        args += ["-setnumber", name, str(value)]
    for name in RESULTS:
        if os.path.exists(os.path.join(cwd, name + ".txt")):
            os.remove(os.path.join(cwd, name + ".txt"))
    getdp_mode.run([GMSH, model + ".geo", "-2", "-v",
                    str(GMSH_VERBOSITY)] + args, cwd=cwd, check=True)
    getdp_mode.run([GETDP, model + ".pro", "-solve", "Wav", "-pos",
                    "Map_and_Efficiencies", "-v", str(GETDP_VERBOSITY)] + args,
                   cwd=cwd, check=True)


def read(name, cwd="."):
    """Values printed by GetDP with "Format Table" in "name.txt" (see photonics
    tutorial P01): one line per value, the real part in the second column."""
    path = os.path.join(cwd, name + ".txt")
    if not os.path.exists(path):
        sys.exit(f"GetDP did not write {path}: check the PostOperation")
    return np.loadtxt(path, ndmin=2)[:, 1]


def read_params():
    """Parameters of the last run (written by GetDP in "params.txt")."""
    names = ("period", "lambda0", "theta0_deg", "epsr_super", "epsr_subs",
             "polarization", "fill", "N", "h_rod", "epsr_rod_re", "epsr_rod_im",
             "FLAG_TOTAL", "nb_elem_wl")
    # "zip" and "dict": see the driver of photonics tutorial P03.
    return dict(zip(names, np.loadtxt("params.txt").ravel()))


def efficiencies(cwd="."):
    """Efficiencies of the reflected and transmitted orders of the last run, as
    dictionaries {order n: efficiency} (the orders -N ... N of the run). For
    this model, they are computed from the unknowns of the ports, and compared
    with those from the Fourier coefficients of the field on the ports
    ("eff_r_check.txt", "eff_t_check.txt"): the largest difference is kept in
    CHECK."""
    eff_r, eff_t = read("eff_r", cwd), read("eff_t", cwd)
    if os.path.exists(os.path.join(cwd, "eff_r_check.txt")):
        CHECK["max"] = max(CHECK["max"],
                           np.max(np.abs(eff_r - read("eff_r_check", cwd))),
                           np.max(np.abs(eff_t - read("eff_t_check", cwd))))
    n_ord = len(eff_r) // 2
    return ({n - n_ord: e for n, e in enumerate(eff_r)},
            {n - n_ord: e for n, e in enumerate(eff_t)})


def order_color(n):
    """Color of the diffraction order n in the plots (the same in all of
    them)."""
    return {-3: "C5", -2: "C8", -1: "C4", 0: "C0", 1: "C1", 2: "C2", 3: "C3"}.get(n, "k")


def layer():
    """Fill factor 1: the grating is a layer of thickness h_rod and permittivity
    epsr_rod on the substrate. Reflectance, transmittance and absorbance as
    functions of the wavelength, FEM (circles: scattered field formulation,
    crosses: total field formulation) vs analytical (lines), for both
    polarizations; the efficiencies of the orders n != 0 must vanish. Both
    formulations agree with the analytical formulas to about 1e-4 (the
    discretization error, default mesh), and the orders n != 0 are below
    1e-9: the ports neither reflect nor diffract the plane waves."""
    wavelengths = np.linspace(400, 750, 15)
    fig, axes = plt.subplots(1, 2, figsize=(11, 4.5), sharey=True)
    for pol, ax, name, title in ((0, axes[0], "E parallel (s)",
                                  r"$\mathbf{E}$ parallel (s)"),
                                 (1, axes[1], "H parallel (p)",
                                  r"$\mathbf{H}$ parallel (p)")):
        for form, marker, form_name in ((0, "o", "scattered"), (1, "x", "total")):
            fem = {"R": [], "T": [], "A": []}
            ref = {"R": [], "T": [], "A": []}
            max_other = 0
            for wl in wavelengths:
                run(fill=1, polarization=pol, lambda0=wl, FLAG_TOTAL=form)
                for key in fem:
                    fem[key].append(read(key)[0])
                    ref[key].append(read(key + "_layer")[0])
                eff_r, eff_t = efficiencies()
                others = [abs(e) for n, e in list(eff_r.items()) + list(eff_t.items())
                          if n != 0]
                max_other = max(max_other, max(others))
            err = max(np.max(np.abs(np.array(fem[k]) - ref[k])) for k in fem)
            print(f"{name}, {form_name} field formulation: max |FEM - analytical| "
                  f"= {err:.1e}, max efficiency of the orders n != 0: "
                  f"{max_other:.1e}")
            for key, color in (("R", "C0"), ("T", "C1"), ("A", "C2")):
                if form == 0:
                    ax.plot(wavelengths, ref[key], "-", color=color,
                            label=f"${key}$ (analytical)")
                ax.plot(wavelengths, fem[key], marker, color=color, mfc="none",
                        label=f"${key}$ (FEM, {form_name})")
        ax.set_title(title)
        ax.set_xlabel("wavelength in vacuum [nm]")
    axes[0].set_ylabel("reflectance, transmittance, absorbance")
    axes[0].legend(fontsize="small", ncol=3)
    fig.tight_layout()
    fig.savefig("fig_layer.png", dpi=150)


def convergence():
    """Fill factor 0.5, ports at 5 nm from the rods (above their top and below
    the interface y = 0), where the evanescent orders radiated by the rods are
    strong: largest difference on the efficiencies of the orders -3 ... 3 with
    a reference (60 elements per wavelength, n_dtn = 64), as a function of the
    highest order n_dtn of the ports, for 5, 10, 20 and 40 elements per
    wavelength (scattered field formulation). With n_dtn = 3 (the propagating
    orders and the first evanescent one), the ports reflect the evanescent
    orders they miss: about 1e-2. The difference then decreases quickly with
    n_dtn, along the same curve for all the meshes (the truncation error of the
    ports), until it reaches a plateau, at the level of the discretization
    error of the mesh (1.2e-3, 1.2e-4, 7e-6 and 4e-7, about h^4): the plateau
    starts at n_dtn of about 6, 8, 12 and 20, below the Nyquist-Shannon limit
    of the port (dotted lines: half the number of degrees of freedom of the
    field on the top port, about 7, 14, 27 and 54), beyond which the orders of
    the ports are not resolved by the mesh: adding them cannot improve the
    solution. With ports farther from the rods (300 nm, the default), the
    evanescent orders are negligible on the ports, and the plateau is reached
    at n_dtn = 3. The efficiencies of the reference do not depend on the
    position of the ports (5 or 20 nm: the same R0 to 7 digits): the DtN maps
    are exact."""
    h = 5
    nbs = (5, 10, 20, 40)
    n_dtns = (3, 4, 6, 8, 10, 12, 16, 20, 24, 32, 48, 64)
    keys = [(k, n) for k in "rt" for n in range(-3, 4)]

    def values():
        eff_r, eff_t = efficiencies()
        return np.array([(eff_r if k == "r" else eff_t)[n] for k, n in keys])

    print("reference: 60 elements per wavelength, n_dtn = 64")
    run(fill=0.5, h_super=h, h_subs=h, nb_elem_wl=60, n_dtn=64)
    ref = values()
    p = read_params()
    fig, ax = plt.subplots(figsize=(7, 4.5))
    for k, nb in enumerate(nbs):
        err = []
        for n_dtn in n_dtns:
            run(fill=0.5, h_super=h, h_subs=h, nb_elem_wl=nb, n_dtn=n_dtn)
            err.append(np.max(np.abs(values() - ref)))
        print(f"{nb} elements per wavelength: " + ", ".join(
            f"{e:.1e} (n_dtn = {n})" for e, n in zip(err, n_dtns)))
        ax.semilogy(n_dtns, err, "o-", color=f"C{k}", ms=4,
                    label=f"{nb} elements per wavelength")
        # Nyquist-Shannon limit of the top port: half the number of degrees of
        # freedom per period, "elements on the port x order of the elements"
        # (the mesh size there is that of the superstrate):
        lc = p["lambda0"] / (np.sqrt(p["epsr_super"]) * nb)
        n_b = np.ceil(p["period"] / lc) * 2
        ax.axvline(n_b / 2, color=f"C{k}", ls=":", lw=1)
    ax.set_xlabel(r"highest order of the ports $n_\mathrm{dtn}$")
    ax.set_ylabel("largest difference on the efficiencies")
    ax.set_title(f"ports at {h} nm from the rods (dotted: Nyquist limit of the "
                 "port)", fontsize="small")
    ax.legend(fontsize="small")
    fig.tight_layout()
    fig.savefig("fig_convergence.png", dpi=150)


def angular():
    """Fill factor 0.5, default wavelength and polarization: efficiencies of
    the transmitted orders and energy balance as functions of the angle of
    incidence theta0, across the Rayleigh anomaly of the transmitted order -1
    (grazing in the substrate at 48.59 degrees with the default parameters,
    together with the transmitted order 3, see the study "angular" of the
    driver of photonics tutorial P10), every 0.25 degree, never exactly on the
    anomaly (the closest samples are 0.125 degree away). Lines: modal ports
    (scattered field formulation); dots and crosses: photonics tutorial P10,
    with PMLs one and two wavelengths thick. With the modal ports, the
    efficiencies vary smoothly up to the anomaly, where that of the grazing
    order vanishes with a vertical tangent (as the square root of the distance
    to the anomaly, the factor "Re[beta2_n]"), while the order 3 appears in the
    same way after it, and the other orders have a kink; the energy balance
    holds to 9e-5 (scattered field) and 2e-15 (total field) at all the angles.
    The PMLs of P10 poorly absorb the grazing order (see the driver of P10):
    their energy balance degrades to 1.9e-2 (one wavelength) and 8e-3 (two
    wavelengths), and their efficiencies differ from those of the modal ports
    by up to 2.2e-2 and 4.8e-3 (on the grazing order, with a spurious bump
    before the anomaly), over several degrees. The two formulations of the
    modal ports differ by 7e-5 (the discretization error). Away from the
    Rayleigh anomalies, the modal ports and the PMLs (two wavelengths thick)
    agree: at theta0 = 20 degrees, the efficiencies of the propagating orders
    differ by 1.4e-5 (median over the wavelengths from 360 to 780 nm)."""
    work = tempfile.mkdtemp()
    for ext in (".geo", ".pro", "_common.pro"):
        shutil.copy(os.path.join(P10_DIR, P10_MODEL + ext), work)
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
    pol = int(p["polarization"])
    cases = (("modal ports, scattered field", "-", dict(FLAG_TOTAL=0)),
             ("modal ports, total field", None, dict(FLAG_TOTAL=1)),
             ("P10, PMLs 1 wavelength thick", "o", dict(h_pml_wl=1)),
             ("P10, PMLs 2 wavelengths thick", "x", dict(h_pml_wl=2)))
    eff, sums = {}, {}
    for name, _, params in cases:
        for theta in thetas:
            if name.startswith("P10"):
                run(model=P10_MODEL, cwd=work, fill=0.5, theta0_deg=theta,
                    polarization=pol, **params)
                cwd = work
            else:
                run(fill=0.5, theta0_deg=theta, **params)
                cwd = "."
            for n, e in efficiencies(cwd)[1].items():
                eff.setdefault((name, n), {})[theta] = e
            sums.setdefault(name, []).append(read("sum_RTA", cwd)[0])
    shutil.rmtree(work)
    fig, axes = plt.subplots(1, 2, figsize=(11, 4.5))
    ref = cases[0][0]
    for name, marker, _ in cases:
        dev = np.abs(np.array(sums[name]) - 1)
        # (the number of orders of P10 depends on the angle)
        diff = max(np.max(np.abs(
            np.array([eff[(name, n)].get(t, 0) for t in thetas])
            - np.array([eff.get((ref, n), {}).get(t, 0) for t in thetas])))
            for (nm, n) in eff if nm == name)
        print(f"{name}: max |R + T + A - 1| = {dev.max():.1e}, max difference "
              f"on the transmitted efficiencies with the modal ports "
              f"(scattered field) {diff:.1e}")
        axes[1].semilogy(thetas, dev + 1e-17, (marker or "^") + "-", ms=3,
                         label=name)
        if marker is None:
            continue
        for (nm, n), values in sorted(eff.items(), key=lambda x: x[0][1]):
            e = np.array([values.get(t, 0) for t in thetas])
            if nm == name and e.max() > 1e-3:
                axes[0].plot(thetas, e, marker, color=order_color(n), ms=3,
                             mfc="none",
                             label=f"$n = {n}$" if marker == "-" else None)
    for ax in axes:
        ax.axvline(theta_ra, color="0.7", lw=0.8, ls="--")
        ax.set_xlabel(r"angle of incidence $\theta_0$ [degrees]")
    axes[0].set_ylabel("efficiency of the transmitted orders")
    axes[0].set_title("lines: modal ports; P10: dots (PMLs 1 wavelength "
                      "thick), crosses (2)", fontsize="small")
    axes[0].legend(fontsize="small")
    axes[1].set_ylabel("$|R + T + A - 1|$")
    axes[1].legend(fontsize="small")
    fig.tight_layout()
    fig.savefig("fig_angular.png", dpi=150)


# The code below is executed when the file is run as a script (see the driver of
# photonics tutorial P01):
if __name__ == "__main__":
    if len(sys.argv) > 1:
        study = sys.argv[1]
    else:
        study = "all"

    studies = {"layer": layer, "convergence": convergence, "angular": angular}
    if study == "all":
        for f in studies.values():
            f()
    elif study in studies:
        studies[study]()
    else:
        sys.exit("usage: python diffraction_grating_2D_modal_ports_driver.py "
                 "[layer|convergence|angular] "
                 "[-setnumber name value ...]")
    print("Efficiencies from the unknowns of the ports vs from the Fourier "
          "coefficients of the field on the ports: largest difference "
          f"{CHECK['max']:.1e} over all the runs")

    # Display the figures (they are also saved as PNG files):
    plt.show()
