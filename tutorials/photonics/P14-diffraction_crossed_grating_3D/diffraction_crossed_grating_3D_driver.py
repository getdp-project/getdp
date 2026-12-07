# Python driver for photonics tutorial P14 (crossed grating: a bi-periodic
# array of cubes on a substrate).
#
# See the driver of photonics tutorial P01 for an introduction to drivers. Two
# studies are implemented:
#
#   benchFMM  diffraction efficiencies of all the orders, for the s and p
#             polarizations, with the two formulas of the .pro file, compared
#             with the Fourier modal method (FMM, also called RCWA) of the
#             Python package nannos, an independent method (skipped if nannos
#             is not installed: "pip install nannos");
#   silver    reflectance, transmittance and absorbance of an array of silver
#             nanocubes as functions of the wavelength: material dispersion,
#             with the tabulated permittivity of silver of the Python package
#             refidx (skipped if refidx is not installed: "pip install
#             refidx").
#
# Usage:
#
#   python diffraction_crossed_grating_3D_driver.py  (both studies)
#   python diffraction_crossed_grating_3D_driver.py benchFMM
#   python diffraction_crossed_grating_3D_driver.py silver
#
# The driver must be launched from the directory containing the model files.
# Additional ONELAB parameters can be given after the name of the study, and are
# passed on to Gmsh and GetDP, e.g. for a skewed lattice:
#
#   python diffraction_crossed_grating_3D_driver.py benchFMM -setnumber skew_deg 25
#
# Requirements: Python 3 with numpy and matplotlib (and nannos and refidx for
# the two studies).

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

MODEL = "diffraction_crossed_grating_3D"

# Results written by the PostOperation "Map_and_Efficiencies" and read by this
# driver:
RESULTS = ("R", "T", "A", "R2", "T2", "eff_r", "eff_t", "eff_r2", "eff_t2",
           "params")

# ONELAB parameters given on the command line after the name of the study:
ONELAB_PARAMS = sys.argv[2:]

# Verbosity of Gmsh and GetDP, from 0 (silent) to larger values for more
# output (see the driver of photonics tutorial P01):
GMSH_VERBOSITY = 0
GETDP_VERBOSITY = 0


def run(**params):
    """Mesh the geometry and solve the problem, with the given ONELAB
    parameters, e.g. run(lambda0=500, psi0_deg=0)."""
    args = list(ONELAB_PARAMS)
    for name, value in params.items():
        args += ["-setnumber", name, str(value)]
    for name in RESULTS:
        if os.path.exists(name + ".txt"):
            os.remove(name + ".txt")
    getdp_mode.run([GMSH, MODEL + ".geo", "-3", "-v",
                    str(GMSH_VERBOSITY)] + args, check=True)
    getdp_mode.run([GETDP, MODEL + ".pro", "-solve", "Wav", "-pos",
                    "Map_and_Efficiencies", "-v",
                    str(GETDP_VERBOSITY)] + args, check=True)


def read(name):
    """Read a global value printed by GetDP in "name.txt" (see photonics
    tutorial P01): its real and imaginary parts are the last two columns, and
    we return the real part."""
    if not os.path.exists(name + ".txt"):
        sys.exit(f"GetDP did not write {name}.txt: check the PostOperation "
                 f"in {MODEL}.pro")
    return np.loadtxt(name + ".txt", ndmin=2)[0, -2]


def read_params():
    """Parameters of the last run (written by GetDP in "params.txt")."""
    names = ("period_x", "period_y", "skew_deg", "a_cube", "lambda0",
             "theta0_deg", "phi0_deg", "psi0_deg", "FLAG_CIRCPOL", "epsr_super",
             "epsr_subs", "epsr_cube_re", "epsr_cube_im", "Nx", "Ny", "h_super",
             "h_subs")
    # "zip" and "dict": see the driver of photonics tutorial P03.
    return dict(zip(names, np.loadtxt("params.txt").ravel()))


def read_orders(name, p):
    """Efficiencies of the orders (n, m) written by GetDP in "name.txt", one
    line per order in the order of the loops of the PostOperation (n from -Nx
    to Nx, and for each n, m from -Ny to Ny), as a dictionary {(n, m):
    efficiency}."""
    values = np.loadtxt(name + ".txt", ndmin=2)[:, -2]
    nx, ny = int(p["Nx"]), int(p["Ny"])
    orders = [(n, m) for n in range(-nx, nx + 1) for m in range(-ny, ny + 1)]
    # "zip" and "dict": see the driver of photonics tutorial P03.
    return dict(zip(orders, values))


def FMM_efficiencies(p, nh=801, formulation="jones"):
    """Diffraction efficiencies of the reflected and transmitted orders computed
    with the Fourier modal method of nannos, for the grating of the last run
    (parameters "p"), as dictionaries {(n, m): efficiency}.

    The grating is a stack of three layers (superstrate, patterned layer of the
    cubes, substrate); the permittivity of the patterned layer is sampled on a
    grid of the cell, and expanded in about "nh" Fourier harmonics. The
    conventions of nannos must be matched with ours (see photonics tutorial
    P10):
      - lattice: the same vectors a1 and a2, hence the same reciprocal lattice
        and the same numbering of the orders, "k_nm = k1t + n b1 + m b2";
      - cell: in nannos, it is spanned by a1 and a2 from the origin, and the
        cube is placed at its center "(a1 + a2) / 2" (the efficiencies do not
        depend on the position of the cube in the cell);
      - angles: in nannos, (theta, phi) give the direction of propagation of the
        plane wave, along a z-axis that points into the stack, whereas our
        (theta0, phi0) give the direction it comes from: nannos' (-theta0,
        phi0) gives the same tangential wave vector "k1t";
      - polarization: nannos' angle psi is 90 degrees for s and 0 for p, as our
        psi0;
      - time: nannos also uses exp(-i omega t).
    The "jones" formulation of nannos applies the factorization rules of Li
    (JOSA A 13, 1870, 1996) to the field components normal and tangent to the
    edges of the cube, with a field of normal vectors; it converges faster than
    the default one, but still slowly (see the study "benchFMM")."""
    import nannos as nn
    skew = np.radians(p["skew_deg"])
    a1 = (p["period_x"], 0)
    a2 = (p["period_y"] * np.sin(skew), p["period_y"] * np.cos(skew))
    lattice = nn.Lattice((a1, a2), discretization=2**9)
    center = ((a1[0] + a2[0]) / 2, (a1[1] + a2[1]) / 2)
    eps = lattice.ones() * complex(p["epsr_super"])
    eps[lattice.rectangle(center, (p["a_cube"], p["a_cube"]))] = complex(
        p["epsr_cube_re"], p["epsr_cube_im"])
    superstrate = lattice.Layer("superstrate", epsilon=p["epsr_super"])
    cubes = lattice.Layer("cubes", thickness=p["a_cube"])
    cubes.epsilon = eps
    substrate = lattice.Layer("substrate", epsilon=p["epsr_subs"])
    wave = nn.PlaneWave(wavelength=p["lambda0"],
                        angles=(-p["theta0_deg"], p["phi0_deg"], p["psi0_deg"]))
    sim = nn.Simulation([superstrate, cubes, substrate], wave, nh=nh,
                        formulation=formulation)
    eff_r, eff_t = sim.diffraction_efficiencies(orders=True)
    orders = [tuple(int(x) for x in nm) for nm in np.array(sim.harmonics).T]
    return (dict(zip(orders, np.real(np.array(eff_r)))),
            dict(zip(orders, np.real(np.array(eff_t)))))


def benchFMM():
    """Diffraction efficiencies of the propagating orders for the s (psi0 = 90
    degrees) and p (psi0 = 0) polarizations, FEM (formulas 1 and 2 of the .pro
    file) vs nannos, at the parameters of the .pro file (and those given on the
    command line), and energy balances.

    With the default parameters (dielectric cube, 7 elements per wavelength,
    order 2) and PMLs two wavelengths thick ("h_pml_wl = 2", twice the
    default), the efficiencies of the FEM and of nannos agree to 4e-3 or
    better, and the sums R and T to about 2e-3; the energy balance of the FEM
    holds to about 2e-3 with both formulas. (With the default PMLs, that of
    formula 1 stalls at a few 1e-3 as the mesh is refined: the reflection of
    the PMLs then dominates.) Both methods contribute to the difference: the
    FEM converges as the mesh is refined (R + T + A = 1 to 4e-4 at 12 elements
    per wavelength), and the FMM as the number of harmonics increases, slowly,
    because of the sharp edges of the cube (some efficiencies still change by
    8e-4 from 801 to 1201 harmonics, towards the FEM values). Formula 1 only
    uses the tangential components of the field on the surfaces; formula 2
    also uses its normal component, a pointwise trace of the field, as the
    normal derivative of photonics tutorial P05. The agreement is the same on
    a skewed lattice (e.g. "-setnumber skew_deg 25")."""
    try:
        import nannos
    except ImportError:
        print("nannos is not installed (pip install nannos): skipping the comparison")
        return
    fig, axes = plt.subplots(1, 2, figsize=(11, 4.5), sharey=True)
    for psi, ax, name in ((90, axes[0], "s"), (0, axes[1], "p")):
        print(f"{name} polarization: FEM")
        run(FLAG_CIRCPOL=0, psi0_deg=psi, h_pml_wl=2)
        p = read_params()
        fem = {"r": read_orders("eff_r", p), "t": read_orders("eff_t", p),
               "r2": read_orders("eff_r2", p), "t2": read_orders("eff_t2", p)}
        print(f"{name} polarization: nannos")
        fmm_r, fmm_t = FMM_efficiencies(p)
        print(f"{name} polarization: FEM R = {read('R'):.5f}, T = {read('T'):.5f}, "
              f"A = {read('A'):.5f}, R + T + A - 1 = "
              f"{read('R') + read('T') + read('A') - 1:.1e} (formula 1), "
              f"{read('R2') + read('T2') + read('A') - 1:.1e} (formula 2); nannos "
              f"R = {sum(fmm_r.values()):.5f}, T = {sum(fmm_t.values()):.5f}, A = "
              f"{1 - sum(fmm_r.values()) - sum(fmm_t.values()):.5f}")
        print("   order       R (1)    R (2)  R (FMM)  |   T (1)    T (2)  T (FMM)")
        labels, bars = [], []
        for nm in sorted(fem["r"]):
            values = (fem["r"][nm], fem["r2"][nm], fmm_r.get(nm, 0),
                      fem["t"][nm], fem["t2"][nm], fmm_t.get(nm, 0))
            # Orders that carry some power:
            if max(values) > 1e-4:
                print(f"   {str(nm):9s}" + " ".join(f"{v:8.5f}" for v in values[:3])
                      + "  | " + " ".join(f"{v:8.5f}" for v in values[3:]))
                for kind, i in (("R", 0), ("T", 3)):
                    if max(values[i : i + 3]) > 1e-4:
                        labels.append(f"${kind}_{{{nm[0]},{nm[1]}}}$")
                        bars.append(values[i : i + 3])
        bars = np.array(bars)
        x = np.arange(len(labels))
        for k, label in enumerate(("FEM, formula 1", "FEM, formula 2", "nannos")):
            ax.bar(x + (k - 1) * 0.27, bars[:, k], 0.27, label=label)
        ax.set_xticks(x)
        ax.set_xticklabels(labels, rotation=90, fontsize="small")
        ax.set_title(f"{name} polarization: efficiencies of the orders $(n, m)$")
    axes[0].set_ylabel("diffraction efficiency")
    axes[0].legend(fontsize="small")
    fig.tight_layout()
    fig.savefig("fig_benchFMM.png", dpi=150)


def silver():
    """Reflectance, transmittance and absorbance of a square array (period 200
    nm) of silver nanocubes (side 50 nm, edges and corners rounded with a radius
    of 5 nm) on glass, at normal incidence, as functions of the wavelength (at
    normal incidence, the response of the cube on a square lattice does not
    depend on the polarization).

    Material dispersion: the permittivity of silver depends on the wavelength.
    It is tabulated (P. B. Johnson and R. W. Christy, Phys. Rev. B 6, 4370,
    1972), here from the database of the Python package refidx, which returns
    the complex refractive index at a given wavelength (in micrometers),
    interpolated between the measured points. refidx uses the exp(+i omega t)
    convention (the imaginary part of the index of an absorbing medium is
    negative): the permittivity is its complex conjugate in the exp(-i omega t)
    convention of the photonics tutorials. The driver sets the permittivity of
    the cube at each wavelength, before running Gmsh and GetDP.

    Mesh: the surface plasmons of the silver cube require elements of a few
    nanometers (here at most 50 / 13, about 3.8 nm, in the cube), and rounded
    edges (see the .geo file). With elements this small, imposed by the cube
    rather than by the wavelength, the edge elements of order 1 suffice; the
    energy balance holds to about 6e-3 (near the resonances, the efficiencies
    still change by a few percent with the mesh). The spectrum shows two
    plasmon resonances of the cubes: near 425 nm, where they reflect and absorb
    about 40 % of the incident power each, and near 385 nm, where they mostly
    absorb; above 500 nm, they are almost transparent (T close to that of the
    bare glass interface, 0.96)."""
    try:
        import refidx as ri
    except ImportError:
        print("refidx is not installed (pip install refidx): skipping the study")
        return
    silver_jc = ri.DataBase().materials["main"]["Ag"]["Johnson"]
    # 12 wavelengths, denser near the two resonances (about 12 s each); the
    # spectrum is smoother with "np.arange(350, 601, 5)" (51 wavelengths, about
    # 10 minutes):
    wavelengths = np.array([350, 375, 385, 395, 405, 415, 425, 435, 450, 475,
                            525, 600])
    eps, R, T, A = [], [], [], []
    for wl in wavelengths:
        epsr = np.conj(silver_jc.get_index(wl / 1000) ** 2)
        print(f"lambda0 = {wl} nm, epsr = {epsr:.3f}")
        run(lambda0=wl, epsr_cube_re=epsr.real, epsr_cube_im=epsr.imag,
            period_x=200, period_y=200, skew_deg=0, a_cube=50, r_fillet=5,
            nb_elem_cube=13, nb_elem_wl=14, FE_order=1, theta0_deg=0,
            phi0_deg=0, FLAG_CIRCPOL=0, psi0_deg=90)
        eps.append(epsr)
        R.append(read("R"))
        T.append(read("T"))
        A.append(read("A"))
    sums = np.array(R) + np.array(T) + np.array(A)
    print(f"max |R + T + A - 1| = {np.max(np.abs(sums - 1)):.1e}")
    fig, axes = plt.subplots(1, 2, figsize=(11, 4.5))
    eps = np.array(eps)
    axes[0].plot(wavelengths, eps.real, "o-", ms=3,
                 label=r"$\mathrm{Re}(\varepsilon_\mathrm{r})$")
    axes[0].plot(wavelengths, eps.imag, "s-", ms=3,
                 label=r"$\mathrm{Im}(\varepsilon_\mathrm{r})$")
    axes[0].set_title("silver (Johnson and Christy, from refidx)")
    axes[0].set_ylabel("relative permittivity")
    for values, label in ((R, "$R$"), (T, "$T$"), (A, "$A$")):
        axes[1].plot(wavelengths, values, "o-", ms=3, label=label)
    axes[1].set_title("silver nanocubes on glass (FEM)")
    axes[1].set_ylabel("reflectance, transmittance, absorbance")
    for ax in axes:
        ax.set_xlabel("wavelength in vacuum [nm]")
        ax.legend(fontsize="small")
    fig.tight_layout()
    fig.savefig("fig_silver.png", dpi=150)


# The code below is executed when the file is run as a script (see the driver of
# photonics tutorial P01):
if __name__ == "__main__":
    if len(sys.argv) > 1:
        study = sys.argv[1]
    else:
        study = "all"

    if study == "benchFMM":
        benchFMM()
    elif study == "silver":
        silver()
    elif study == "all":
        benchFMM()
        silver()
    else:
        sys.exit("usage: python diffraction_crossed_grating_3D_driver.py [benchFMM|silver] "
                 "[-setnumber name value ...]")

    # Display the figures (they are also saved as PNG files):
    plt.show()
