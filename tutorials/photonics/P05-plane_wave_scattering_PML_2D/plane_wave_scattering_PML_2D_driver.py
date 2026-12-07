# Python driver for photonics tutorial P05 (2D scattering by a cylinder, PMLs).
#
# See the driver of photonics tutorial P01 for an introduction to drivers, and
# that of photonics tutorial P03 for the Mie series of the cylinder (the
# reference solution). Three studies are implemented:
#
#   pml          error on the scattered field vs the thickness of the PMLs,
#                for Cartesian and cylindrical PMLs and several stretchings,
#                on a given mesh;
#   convergence  errors on the Fourier-Bessel coefficients of the scattered
#                field and on the scattering efficiency vs the number of
#                elements per wavelength, compared with the Mie series;
#   spectrum     efficiencies of a silver nanowire vs the wavelength (plasmon
#                resonance), compared with the Mie series.
#
# Usage:
#
#   python plane_wave_scattering_PML_2D_driver.py  (all studies)
#   python plane_wave_scattering_PML_2D_driver.py pml
#   python plane_wave_scattering_PML_2D_driver.py convergence
#   python plane_wave_scattering_PML_2D_driver.py spectrum
#
# The driver must be launched from the directory containing the model files.
# Additional ONELAB parameters can be given after the name of the study, and are
# passed on to Gmsh and GetDP, e.g.:
#
#   python plane_wave_scattering_PML_2D_driver.py convergence -setnumber pml_type 1
#
# Requirements: Python 3 with numpy, scipy, matplotlib and refidx (tabulated
# permittivity of silver, for the spectrum study, skipped without it).

import glob
import os
import shutil
import subprocess
import sys

import matplotlib.pyplot as plt
import numpy as np
from scipy.special import h1vp, hankel1, jv, jvp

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

MODEL = "plane_wave_scattering_PML_2D"

# Results written by the PostOperation "Map_and_Cross_sections" and read by
# this driver:
RESULTS = ("Q_sca_fb", "Q_sca_trace", "Q_sca_pml", "Q_abs", "Q_ext",
           "balance", "u_sca_circle", "params")

# ONELAB parameters given on the command line after the name of the study:
ONELAB_PARAMS = sys.argv[2:]

# Verbosity of Gmsh and GetDP, from 0 (silent) to larger values for more
# output (see the driver of photonics tutorial P01):
GMSH_VERBOSITY = 0
GETDP_VERBOSITY = 0


def run(**params):
    """Mesh the geometry and solve the problem, with the given ONELAB
    parameters, e.g. run(lambda0=500, FE_order=3)."""
    args = list(ONELAB_PARAMS)
    for name, value in params.items():
        args += ["-setnumber", name, str(value)]
    for name in RESULTS:
        if os.path.exists(name + ".txt"):
            os.remove(name + ".txt")
    for name in glob.glob("a_n_*.txt"):
        os.remove(name)
    getdp_mode.run([GMSH, MODEL + ".geo", "-2", "-v",
                    str(GMSH_VERBOSITY)] + args, check=True)
    getdp_mode.run([GETDP, MODEL + ".pro", "-solve", "Wav", "-pos",
                    "Map_and_Cross_sections", "-v",
                    str(GETDP_VERBOSITY)] + args, check=True)


def read(name):
    """Read a global value printed by GetDP in "name.txt" (see photonics
    tutorial P01): its real and imaginary parts are the last two columns, and
    we return the real part."""
    if not os.path.exists(name + ".txt"):
        sys.exit(f"GetDP did not write {name}.txt: check the PostOperation "
                 f"in {MODEL}.pro")
    return np.loadtxt(name + ".txt", ndmin=2)[0, -2]


def read_circle(name):
    """Read a field printed by GetDP on the observation circle (see the driver
    of photonics tutorial P03)."""
    if not os.path.exists(name + ".txt"):
        sys.exit(f"GetDP did not write {name}.txt: check the PostOperation "
                 f"in {MODEL}.pro")
    data = np.loadtxt(name + ".txt")
    return data[:, 2], data[:, 3], data[:, -2] + 1j * data[:, -1]


def read_params():
    """Parameters of the last run (written by GetDP in "params.txt")."""
    names = ("r_scat", "r_dom", "r_obs", "lambda0", "epsr_bg", "epsr_scat_re",
             "epsr_scat_im", "mur_scat_re", "mur_scat_im", "polarization",
             "theta0_deg", "pml_type", "pml_sigma", "n_max")
    values = np.loadtxt("params.txt").ravel()
    # "zip" and "dict": see the driver of photonics tutorial P03.
    return dict(zip(names, values))


def read_mie_coefficients(n_max):
    """Fourier-Bessel coefficients "a_n" of the scattered field, for "|n| <=
    n_max", written by GetDP in the files "a_n_<n + n_max>.txt" (see the
    .pro file): the orders and the complex coefficients."""
    n = np.arange(-n_max, n_max + 1)
    a = []
    for i in n + n_max:
        name = f"a_n_{i}.txt"
        if not os.path.exists(name):
            sys.exit(f"GetDP did not write {name}: check the PostOperation "
                     f"in {MODEL}.pro")
        data = np.loadtxt(name, ndmin=2)
        a.append(data[0, -2] + 1j * data[0, -1])
    return n, np.array(a)


def mie(p):
    """Mie coefficients of the cylinder for the plane wave, and the scattering
    and extinction efficiencies (see the driver of photonics tutorial P03)."""
    k0 = 2 * np.pi / p["lambda0"]
    k = k0 * np.sqrt(p["epsr_bg"])
    eps_s = complex(p["epsr_scat_re"], p["epsr_scat_im"])
    mu_s = complex(p["mur_scat_re"], p["mur_scat_im"])
    ks = k0 * np.sqrt(eps_s * mu_s)
    if p["polarization"] == 0:
        xi_b, xi_s = 1, 1 / mu_s
    else:
        xi_b, xi_s = 1 / p["epsr_bg"], 1 / eps_s
    x, xs = k * p["r_scat"], ks * p["r_scat"]
    n_max = int(abs(xs) + 4 * abs(xs) ** (1 / 3) + 15)
    n = np.arange(-n_max, n_max + 1)
    a = ((xi_s * ks * jvp(n, xs) * jv(n, x) - xi_b * k * jv(n, xs) * jvp(n, x))
         / (xi_b * k * jv(n, xs) * h1vp(n, x)
            - xi_s * ks * jvp(n, xs) * hankel1(n, x)))
    q_sca = 2 / x * np.sum(np.abs(a) ** 2)
    q_ext = -2 / x * np.sum(a.real)
    return n, a, k, q_sca, q_ext


def mie_scattered_field(p, x, y):
    """Scattered field of the Mie series at the points (x, y)."""
    n, a, k, _, _ = mie(p)
    theta0 = np.radians(p["theta0_deg"])
    r, phi = np.hypot(x, y), np.arctan2(y, x)
    us = np.zeros(len(r), dtype=complex)
    for i in range(len(r)):
        us[i] = np.sum((-1.0) ** n * a * hankel1(n, k * r[i])
                       * np.exp(1j * n * (phi[i] + theta0)))
    return us


def relative_error(u, ref):
    """Relative error between two fields sampled on the same points."""
    return np.linalg.norm(u - ref) / np.linalg.norm(ref)


def pml():
    """Error on the scattered field (on the observation circle, compared with
    the Mie series) as a function of the thickness of the PMLs, for Cartesian
    (solid lines) and cylindrical (dashed lines) PMLs and several stretchings
    "sigma", on a given mesh (curved elements of order 2, fine enough for the
    discretization error to be small).

    For "sigma <= 1", the error decreases exponentially with "sigma" times the
    thickness (reflection of the continuous PMLs), down to the discretization
    error (about 2e-4 here). For larger "sigma", the waves are damped over a
    few elements: the discrete PMLs reflect, whatever their thickness, and the
    error stalls at a higher level (about 1e-3 for "sigma = 4"). For a cylinder
    at the center of the domain, both types of PMLs behave similarly: the
    cylindrical PML, reached at normal incidence by the scattered waves, is
    slightly more accurate for a given thickness (by 5 to 25 % here), and its
    mesh is smaller (no corners, and no background outside the circle of
    radius r_dom, see the .geo file). For comparison, the Robin condition of
    photonics tutorial P03 gives an error of about 2e-2 (with the curvature
    term) for the same domain radius (r_dom = 400 nm)."""
    thicknesses = np.array([0.1, 0.2, 0.3, 0.5, 0.75, 1, 1.5])
    fig, ax = plt.subplots()
    for pml_type, style in ((0, "-"), (1, "--")):
        for sigma, color in ((0.5, "C0"), (1, "C1"), (2, "C2"), (4, "C3")):
            err = []
            for t in thicknesses:
                print(f"pml_type = {pml_type}, pml_sigma = {sigma}, "
                      f"h_pml_wl = {t}")
                run(pml_type=pml_type, pml_sigma=sigma, h_pml_wl=t,
                    FLAG_CURVED=1, FE_order=2, nb_elem_wl=15)
                x, y, u = read_circle("u_sca_circle")
                err.append(relative_error(u, mie_scattered_field(read_params(), x, y)))
            kind = "cylindrical" if pml_type else "Cartesian"
            ax.semilogy(thicknesses, err, "o" + style, color=color,
                        label=rf"{kind}, $\sigma = {sigma}$")
    ax.set_xlabel("PML thickness [wavelengths]")
    ax.set_ylabel("relative error on the scattered field")
    ax.legend(fontsize="small", ncol=2)
    fig.savefig("fig_pml.png", dpi=150)


def convergence():
    """Errors with respect to the Mie series as functions of the number of
    elements per wavelength, for finite element orders 1 to 3 (one color per
    order), with curved elements (solid lines):

      (a) relative L2 error on the Fourier-Bessel coefficients of the
          scattered field computed in the .pro file, "a_n" for "|n| <= n_max",
          also with straight elements (gray dotted lines, orders 2 and 3);
      (b), (c), (d) relative errors on the three scattering efficiencies of
          the .pro file: from the Fourier-Bessel coefficients "Q_sca_fb",
          from the power absorbed in the PMLs "Q_sca_pml", and from the flux
          of the normal derivative obtained with "Trace" "Q_sca_trace".

    The slopes over the last three meshes are written at the end of the
    curves. The errors are plotted in absolute value, with open markers where
    they are negative: a sharp dip in a curve is a change of sign of the
    error, not an exceptional accuracy.

    The error on the coefficients decreases with slopes close to 2 and 4 for
    orders 1 and 2, i.e. as "h^2p": the coefficients are integrals of the field
    on the circle, which converge as the volume integrals of the .pro file, and
    faster than the field itself. At order 3, it soon reaches the error of the
    PMLs (about 4e-6). With straight elements, the circle (and the cylinder)
    are polygons: the error of this approximation dominates from order 2 on,
    and decreases as "h^2" whatever the order (about 8e-4 for 24 elements per
    wavelength; the curves of orders 2 and 3 coincide). At order 1, the meshes
    are straight in both cases: only the curved case is computed.

    The scattering efficiency from the coefficients is about as accurate as the
    power absorbed in the PMLs, a volume integral (more accurate at order 2,
    but less regularly). The flux of the normal derivative is much less
    accurate: with elements of order "p", it is about as accurate as the other
    two with elements of order "p - 1" (slopes close to 1 and 2), and it hardly
    converges at order 1.

    The PMLs are those of the .pro file, Cartesian by default. The cylindrical
    PML gives similar errors, with a higher level at order 3 (about 6e-6 on the
    coefficients and 1e-5 on the efficiencies): add "-setnumber pml_type 1"
    after the name of the study (see the top of this file)."""
    nb_elem = np.array([6, 8, 12, 16, 24])
    keys = ("a_n", "Q_sca_fb", "Q_sca_pml", "Q_sca_trace")
    # Errors (signed for the efficiencies), with curved elements (orders 1 to
    # 3) and straight elements (orders 2 and 3):
    err = {}
    for curved, orders in ((1, (1, 2, 3)), (0, (2, 3))):
        for order in orders:
            err[curved, order] = {key: [] for key in keys}
            for n in nb_elem:
                print(f"FLAG_CURVED = {curved}, FE_order = {order}, "
                      f"nb_elem_wl = {n}")
                run(FLAG_CURVED=curved, FE_order=order, nb_elem_wl=n)
                p = read_params()
                n_fem, a_fem = read_mie_coefficients(int(p["n_max"]))
                n_mie, a_mie, _, q_sca, _ = mie(p)
                err[curved, order]["a_n"].append(
                    relative_error(a_fem, a_mie[np.isin(n_mie, n_fem)]))
                for key in keys[1:]:
                    err[curved, order][key].append(read(key) / q_sca - 1)
            err[curved, order] = {key: np.array(e) for key, e in
                                  err[curved, order].items()}
    pml_kind = "cylindrical PML" if p["pml_type"] else "Cartesian PMLs"

    def plot(ax, e, color, style="-", slope=True):
        """Plot "|e|", with filled markers where "e > 0" and open ones where
        "e < 0", and write the slope over the last three meshes at the end of
        the curve."""
        ax.loglog(nb_elem, np.abs(e), style, color=color)
        ax.loglog(nb_elem[e > 0], e[e > 0], "o", color=color)
        ax.loglog(nb_elem[e < 0], -e[e < 0], "o", color=color, mfc="white")
        if slope:
            s = -np.polyfit(np.log(nb_elem[-3:]), np.log(np.abs(e[-3:])), 1)[0]
            ax.text(nb_elem[-1] * 1.06, abs(e[-1]), f"slope {s:.1f}",
                    color=color, va="center", fontsize="small")

    titles = {"a_n": r"(a) Fourier-Bessel coefficients $a_n$",
              "Q_sca_fb": r"(b) $Q_\mathrm{sca}$ from the coefficients $a_n$",
              "Q_sca_pml": r"(c) $Q_\mathrm{sca}$ from the power absorbed in "
                           "the PMLs",
              "Q_sca_trace": r"(d) $Q_\mathrm{sca}$ from the flux of the normal "
                             "derivative"}
    fig, axes = plt.subplots(2, 2, figsize=(11, 8.5))
    axes = dict(zip(titles, axes.ravel()))
    for key, ax in axes.items():
        # No slope at order 3, which soon reaches the error of the PMLs:
        for order in (1, 2, 3):
            plot(ax, err[1, order][key], f"C{order - 1}", slope=order < 3)
        ax.set_title(titles[key], fontsize="medium")
        ax.set_ylabel(r"relative $L^2$ error on the $a_n$" if key == "a_n"
                      else r"relative error on $Q_\mathrm{sca}$")
    # Straight elements: the curves of orders 2 and 3 coincide.
    plot(axes["a_n"], err[0, 2]["a_n"], "gray", ":", slope=False)
    plot(axes["a_n"], err[0, 3]["a_n"], "gray", ":")
    # Same scale for the three efficiencies:
    q = np.abs([err[1, order][key] for order in (1, 2, 3) for key in keys[1:]])
    for key in keys[1:]:
        axes[key].set_ylim(q.min() / 2, q.max() * 2)
    # Ticks at the computed numbers of elements per wavelength (set once all
    # the curves are plotted, as "loglog" resets them):
    for ax in axes.values():
        ax.set_xlim(0.9 * nb_elem[0], 1.6 * nb_elem[-1])
        ax.set_xticks(nb_elem, [str(n) for n in nb_elem])
        ax.minorticks_off()
    for key in ("Q_sca_pml", "Q_sca_trace"):
        axes[key].set_xlabel("number of elements per wavelength")
    # One legend for the whole figure:
    handles = [plt.Line2D([], [], color=f"C{order - 1}", marker="o")
               for order in (1, 2, 3)]
    labels = [f"order {order}, curved elements" for order in (1, 2, 3)]
    handles += [plt.Line2D([], [], color="gray", ls=":", marker="o"),
                plt.Line2D([], [], color="k", ls="none", marker="o",
                           mfc="white")]
    labels += ["orders 2 and 3, straight elements (a)", "negative error"]
    fig.legend(handles, labels, loc="upper center", ncol=5, fontsize="small",
               bbox_to_anchor=(0.5, 0.955))
    fig.suptitle(f"Errors with respect to the Mie series ({pml_kind})")
    fig.tight_layout(rect=(0, 0, 1, 0.94))
    fig.savefig("fig_convergence.png", dpi=150)


def silver_permittivity(wavelength):
    """Relative permittivity of silver at the given wavelength in vacuum (in
    nanometers), from the measurements of P. B. Johnson and R. W. Christy,
    "Optical constants of the noble metals", Phys. Rev. B 6, 4370 (1972),
    interpolated by the "refidx" module. "refidx" returns the index "n - i
    kappa" (time dependence "exp(i omega t)"); with the time dependence
    "exp(-i omega t)" of the tutorials (absorption for "Im[epsr] > 0"), the
    permittivity is the conjugate of its square."""
    import refidx as ri
    silver = ri.DataBase().materials["main"]["Ag"]["Johnson"]
    return np.conj(silver.get_index(wavelength / 1000)) ** 2


def spectrum():
    """Scattering, absorption and extinction efficiencies of a silver
    nanowire of radius 25 nm in vacuum, as functions of the wavelength, FEM
    (dots) vs Mie (lines), with the permittivity of silver of Johnson and
    Christy (see "silver_permittivity"). This is the reference case, a wire of
    circular cross section, of J. P. Kottmann, O. J. F. Martin, D. R. Smith and
    S. Schultz, "Plasmon resonances of silver nanowires with a nonregular cross
    section", Phys. Rev. B 64, 235402 (2001).

    The plasmon resonance of the wire only exists for an electric field normal
    to its axis, i.e. for the H parallel polarization ("polarization = 1"). For
    a thin wire (quasi-static limit), it occurs at "epsr = -epsr_bg", i.e. at
    about 338 nm for silver in vacuum. With a radius of 25 nm, retardation
    shifts the extinction peak slightly, to about 343 nm, where scattering and
    absorption are comparable. In the metal, the field decays over the skin
    depth, which sets the mesh size (see the .geo file): curved elements of
    order 2 are used, with 10 elements per wavelength, and the cylindrical PML.
    The energy balance holds to round-off with the power absorbed in the PMLs,
    "Q_ext = Q_sca_pml + Q_abs" (see the .pro file); "Q_sca_fb" is computed
    from the Fourier-Bessel coefficients."""
    # The study needs "refidx" (see "silver_permittivity"):
    try:
        import refidx
    except ImportError:
        print("refidx is not installed (pip install refidx): skipping the study")
        return
    r_scat = 25
    wavelengths = np.linspace(300, 500, 41)
    keys = ("Q_sca_fb", "Q_abs", "Q_ext")
    fem = {key: [] for key in keys}
    balance = []
    for wl in wavelengths:
        print(f"wavelength = {wl:.1f} nm")
        epsr = silver_permittivity(wl)
        run(lambda0=wl, r_scat=r_scat, epsr_scat_re=epsr.real,
            epsr_scat_im=epsr.imag, mur_scat_re=1, mur_scat_im=0,
            polarization=1, FLAG_CURVED=1, FE_order=2, nb_elem_wl=10,
            pml_type=1)
        for key in keys:
            fem[key].append(read(key))
        balance.append(read("balance"))
    print(f"max |Q_sca_pml + Q_abs - Q_ext| = {np.max(np.abs(balance)):.1e}")
    # Mie series on a finer set of wavelengths, with the parameters of the
    # last run (only the wavelength and the permittivity change):
    p = read_params()
    wl_mie = np.linspace(wavelengths[0], wavelengths[-1], 100)
    ref = {key: [] for key in keys}
    for wl in wl_mie:
        epsr = silver_permittivity(wl)
        p.update(lambda0=wl, epsr_scat_re=epsr.real, epsr_scat_im=epsr.imag)
        _, _, _, q_sca, q_ext = mie(p)
        ref["Q_sca_fb"].append(q_sca)
        ref["Q_abs"].append(q_ext - q_sca)
        ref["Q_ext"].append(q_ext)
    fig, ax = plt.subplots()
    for key, color, label in (("Q_sca_fb", "C0", "scattering"),
                              ("Q_abs", "C1", "absorption"),
                              ("Q_ext", "C2", "extinction")):
        ax.plot(wl_mie, ref[key], color=color, label=label + " (Mie)")
        ax.plot(wavelengths, fem[key], "o", color=color, mfc="none",
                label=label + " (FEM)")
    ax.set_title(r"silver nanowire, radius 25 nm, $\mathbf{H}$ parallel "
                 "(Kottmann et al. 2001)")
    ax.set_xlabel("wavelength in vacuum [nm]")
    ax.set_ylabel("efficiency")
    ax.legend()
    fig.savefig("fig_spectrum.png", dpi=150)


# The code below is executed when the file is run as a script (see the driver of
# photonics tutorial P01):
if __name__ == "__main__":
    if len(sys.argv) > 1:
        study = sys.argv[1]
    else:
        study = "all"

    if study == "pml":
        pml()
    elif study == "convergence":
        convergence()
    elif study == "spectrum":
        spectrum()
    elif study == "all":
        pml()
        convergence()
        spectrum()
    else:
        sys.exit("usage: python plane_wave_scattering_PML_2D_driver.py [pml|convergence|spectrum] "
                 "[-setnumber name value ...]")

    # Display the figures (they are also saved as PNG files):
    plt.show()
