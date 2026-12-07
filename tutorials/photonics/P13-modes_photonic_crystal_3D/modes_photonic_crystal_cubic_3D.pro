// Photonics tutorial P13: band diagram of a 3D photonic crystal, the simple
// cubic lattice of dielectric spheres, the simplest 3D photonic crystal (it
// has no complete band gap). It is explained in detail here; the diamond
// lattice of "modes_photonic_crystal_diamond_3D.pro", which has a complete band
// gap, is the same model on another lattice, and only explains what changes.
//
// This tutorial combines the band diagrams of photonics tutorial P06 (Bloch
// waves, eigenvalue problem in "k0 = omega / c", see also P02) with the 3D
// machinery of photonics tutorials P11 (edge elements) and P12 (Bloch
// conditions on the edges and facets). The eigenmodes are the solutions of the
// vector wave equation of P11 without source,
//
//   - curl(curl E) + k0^2 epsr E = 0,
//
// for non-magnetic materials ("mur = 1"): the two polarizations of P06 are no
// longer decoupled.
//
// Lattice and Bloch conditions. The crystal is periodic along the three lattice
// vectors "a1 = a_lat x", "a2 = a_lat y" and "a3 = a_lat z": the unit cell is a
// cube (see "modes_photonic_crystal_cubic_3D.geo" for the Bravais lattice).
// The eigenmodes are Bloch waves, "E(x + aj) = exp(i k_B . aj) E(x)" for j = 1,
// 2, 3, which link the three pairs of opposite faces of the cube (see the
// Constraint), as the two pairs of photonics tutorial P06 in 2D.
//
// Reciprocal lattice. The reciprocal lattice vectors "b1", "b2" and "b3" are
// defined by "ai . bj = 2 Pi delta_ij": for any lattice vectors,
//
//   b1 = 2 Pi (a2 x a3) / V,  b2 = 2 Pi (a3 x a1) / V,
//   b3 = 2 Pi (a1 x a2) / V,
//
// with "x" the cross product and "V = a1 . (a2 x a3)" the volume of the unit
// cell: "bj" is orthogonal to the two lattice vectors "ai" with "i != j". The
// vectors "G = m1 b1 + m2 b2 + m3 b3", with m1, m2, m3 integers, form the
// reciprocal lattice, and satisfy "exp(i G . R) = 1" for any vector "R" of the
// Bravais lattice: the Bloch wavevectors "k_B" and "k_B + G" give the same
// Bloch conditions, hence the same eigenmodes. The Bloch wavevector is given
// in the basis of the reciprocal lattice vectors:
//
//   k_B = kappa_1 b1 + kappa_2 b2 + kappa_3 b3,
//
// so that the phase shifts are simply "exp(i k_B . aj) = exp(2 i Pi kappa_j)",
// whatever the lattice. In the simple cubic case, the reciprocal lattice is
// simple cubic as well, of lattice constant "2 Pi / a_lat":
//
//   b1 = (2 Pi / a_lat) (1, 0, 0),  b2 = (2 Pi / a_lat) (0, 1, 0),
//   b3 = (2 Pi / a_lat) (0, 0, 1),
//
// and "kappa_j" are simply the Cartesian components of "k_B" in units of "2 Pi
// / a_lat".
//
// Brillouin zone. As "k_B" is only defined up to a vector "G", it is
// restricted to the first Brillouin zone: the points closer to the origin than
// to any other point of the reciprocal lattice (its Wigner-Seitz cell). In the
// simple cubic case, it is the cube "|kappa_j| <= 1/2", whose high-symmetry
// points are Gamma (0, 0, 0) (its center), X (1/2, 0, 0) (the center of a
// face), M (1/2, 1/2, 0) (the middle of an edge) and R (1/2, 1/2, 1/2) (a
// corner). The symmetries of the cube reduce it to the irreducible Brillouin
// zone, the tetrahedron of vertices Gamma, X, M and R: the band diagram is
// computed along a path joining them, e.g. Gamma - X - M - Gamma - R - X (with
// the "Loop" buttons of the ONELAB GUI, see the driver of photonics tutorial
// P01, or a Python driver).
//
// Null space and spectral target. As in photonics tutorial P11, any gradient
// field "E = grad phi" (here with "phi" a Bloch wave) satisfies "curl E = 0":
// it is an eigenmode of the equation above with "k0 = 0" (it does not satisfy
// the divergence condition "div(epsr E) = 0" of Maxwell's equations, which
// follows from the equation for "k0 != 0" only). The edge elements contain
// these fields exactly (see GetDP tutorial 5): the discrete problem has an
// eigenvalue "k0 = 0" of very large multiplicity (about the number of nodes of
// the mesh at the lowest order, more at higher orders), but no spurious nonzero
// eigenvalue. The eigensolver returns the "Neig" eigenvalues "k0^2" closest to
// the target "k0_target^2" (see photonics tutorial P02): eigenvalues "k0 = 0"
// would then be found before the bands that are farther from the target than 0,
// roughly above "sqrt(2)" times the target frequency. Their number cannot be
// predicted, as round-off brings back copies of this multiple eigenvalue during
// the iterations: from 8 to more than 40 of them here, depending on "Neig", the
// tolerance, and the number of threads or of MPI ranks, so that they can take
// most of the "Neig" eigenvalues. The null space is therefore excluded with a
// region of interest of SLEPc (see the Resolution): all the "Neig" eigenvalues
// returned are bands, of normalized frequencies above "freq_norm_min". At
// Gamma, the two bands that start from 0 have "k0 = 0" exactly, as the null
// space: they are excluded with it (the driver adds them).
//
// Validation: the empty lattice. With "epsr_sph = epsr_bg", the crystal is
// homogeneous, and its eigenmodes are the plane waves "exp(i (k_B + G) . x)",
// with "G = (2 Pi / a_lat) n" a vector of the reciprocal lattice ("n" with
// integer components), and two polarizations each: the bands are the "light
// cone" of the background folded into the first Brillouin zone, with the
// normalized frequencies
//
//   omega a_lat / (2 Pi c) = |kappa + n| / n_bg,  n_bg = Sqrt[epsr_bg].
//
// For instance, with "epsr_bg = 1", the lowest nonzero frequency is 0.5 at X
// (4 modes: "n = (0, 0, 0)" and "(-1, 0, 0)", two polarizations each), 0.707 at
// M (8 modes), 0.866 at R (16 modes) and 1 at Gamma (12 modes). The finite
// element frequencies reproduce them, with their multiplicities, within about
// 1e-3 on the default mesh, designed for frequencies up to
// "freq_norm_max = 0.7".
//
// Starting point for other models. 3D photonic crystals and band-gap materials:
//  - other lattices (fcc opals, inverse opals of air spheres in a dielectric,
//    woodpiles): the unit cell in the .geo and its lattice vectors, as the
//    files of the diamond lattice do;
//  - photonic crystal slabs (a 2D-periodic slab with air above and below): a
//    supercell tall along z, the bands below the light line;
//  - defect cavities in a 3D crystal: a supercell of several cells with a
//    modified sphere (costly in 3D, see the mesh sizes of the driver).

Include "modes_photonic_crystal_cubic_3D_common.pro";

Group {
  // Physical regions:
  Sphere     = Region[ 1 ];
  Background = Region[ 2 ];
  Bnd1m      = Region[ 101 ];
  Bnd1p      = Region[ 102 ];
  Bnd2m      = Region[ 201 ];
  Bnd2p      = Region[ 202 ];
  Bnd3m      = Region[ 301 ];
  Bnd3p      = Region[ 302 ];

  // Abstract regions:
  //  - "Vol_Wav": unit cell
  //  - "Sur_Bloch_*_Wav": faces of the cell linked by the Bloch conditions
  Vol_Wav = Region[ {Sphere, Background} ];
  Sur_Bloch_1m_Wav = Region[ {Bnd1m} ];
  Sur_Bloch_1p_Wav = Region[ {Bnd1p} ];
  Sur_Bloch_2m_Wav = Region[ {Bnd2m} ];
  Sur_Bloch_2p_Wav = Region[ {Bnd2p} ];
  Sur_Bloch_3m_Wav = Region[ {Bnd3m} ];
  Sur_Bloch_3p_Wav = Region[ {Bnd3p} ];
}

Function {
  I[] = Complex[0, 1];

  epsr[ Sphere ]     = epsr_sph;
  epsr[ Background ] = epsr_bg;

  // Phase shifts of the Bloch wave over the lattice vectors (see above):
  bloch_phase_1[] = Exp[2 * I[] * Pi * kappa_1];
  bloch_phase_2[] = Exp[2 * I[] * Pi * kappa_2];
  bloch_phase_3[] = Exp[2 * I[] * Pi * kappa_3];

  // Spectral target of the eigensolver, and normalized frequency "omega a_lat /
  // (2 Pi c) = k0 a_lat / (2 Pi)" of the current eigenmode (see photonics
  // tutorial P06):
  k0_target = 2 * Pi * freq_norm_target / a_lat;
  // Bounds of the region of interest of the eigensolver, which excludes the
  // null space (see the top of this file and the Resolution); the upper one is
  // far above any band:
  k0_min = 2 * Pi * freq_norm_min / a_lat;
  k0_max = 2 * Pi * 1000 / a_lat;
  freq_norm[] = a_lat / (2 * Pi) * Complex[$EigenvalueReal, $EigenvalueImag];
}

Constraint {
  // Bloch conditions along the three lattice vectors: each point of a "+" face
  // is linked to its image on the "-" face, translated by "-aj" (see photonics
  // tutorial P06). The edges of the cube belong to two linked faces, and its
  // vertices to three: GetDP resolves these chains of links, as for the
  // corners of the square cell of P06.
  { Name Bloch;
    Case {
      { Region Sur_Bloch_1p_Wav; Type LinkCplx; RegionRef Sur_Bloch_1m_Wav;
        Coefficient bloch_phase_1[]; Function Vector[X[] - a_lat, Y[], Z[]]; }
      { Region Sur_Bloch_2p_Wav; Type LinkCplx; RegionRef Sur_Bloch_2m_Wav;
        Coefficient bloch_phase_2[]; Function Vector[X[], Y[] - a_lat, Z[]]; }
      { Region Sur_Bloch_3p_Wav; Type LinkCplx; RegionRef Sur_Bloch_3m_Wav;
        Coefficient bloch_phase_3[]; Function Vector[X[], Y[], Z[] - a_lat]; }
    }
  }
}

Group {
  Dom_Hcurl_E_Wav = Region[ {Vol_Wav} ];
}

FunctionSpace {
  // Hierarchical edge elements of photonics tutorial P11 with Bloch
  // conditions, as in photonics tutorial P12:
  { Name Hcurl_Bloch_E_Wav; Type Form1;
    BasisFunction {
      { Name se; NameOfCoef ue; Function BF_HcurlLegendre; Order FE_order;
        Support Dom_Hcurl_E_Wav; Entity Auto; }
    }
    Constraint {
      { NameOfCoef ue; EntityType Auto; NameOfConstraint Bloch; }
    }
  }
}

Formulation {
  // Weak formulation of photonics tutorial P11, without source and with "nu =
  // 1", as an eigenvalue problem in "k0^2" (see photonics tutorial P06): find
  // "E" in "Hcurl_Bloch_E_Wav" and "k0" such that
  //
  //   - (curl E, curl E')_Vol_Wav + k0^2 (epsr E, E')_Vol_Wav = 0
  //
  // for all test functions "E'". The boundary terms vanish on the linked faces,
  // as in P06.
  { Name Maxwell_Eig_omega; Type FemEquation;
    Quantity {
      { Name E; Type Local; NameOfSpace Hcurl_Bloch_E_Wav; }
    }
    Equation {
      Integral { [ -Dof{d E} , {d E} ];
        In Vol_Wav; }
      Integral { Eig[ -epsr[] * Dof{E} , {E} ]; Order 2;
        In Vol_Wav; }
    }
  }
}

Resolution {
  // Linear eigenvalue problem in "k0^2", as in photonics tutorial P06:
  { Name Wav_Eig;
    System {
      { Name Sys_Wav_Eig; NameOfFormulation Maxwell_Eig_omega; Type Complex; }
    }
    Operation {
      // Options of SLEPc (see photonics tutorial P02): its relative tolerance,
      // and the region of interest, here a rectangle of the complex plane of
      // the eigenvalue "k0^2", from "k0_min^2" to "k0_max^2" (real part) and
      // between "-k0_max^2" and "k0_max^2" (imaginary part). The eigenvalues
      // outside the region are not accepted: the null space is excluded.
      SetGlobalSolverOptions[ Sprintf(StrCat["-eps_tol %g -rg_type interval ",
          "-rg_interval_endpoints %.10g,%.10g,%.10g,%.10g"], eig_tol,
          k0_min^2, k0_max^2, -k0_max^2, k0_max^2) ];
      GenerateSeparate[Sys_Wav_Eig];
      EigenSolve[Sys_Wav_Eig, Neig, k0_target^2, 0];
    }
  }
}

PostProcessing {
  { Name Wav_Eig; NameOfFormulation Maxwell_Eig_omega;
    Quantity {
      { Name E; Value { Term { [ {E} ]; In Vol_Wav; } } }
      // Electric energy density:
      { Name energy_E; Value { Term { [ epsr[] * SquNorm[{E}] ];
            In Vol_Wav; } } }
      // Constant, evaluated at any point:
      { Name freq_norm; Value { Term { [ freq_norm[] ]; In Vol_Wav; } } }
    }
  }
}

PostOperation {
  { Name Modes_and_Eigenvalues; NameOfPostProcessing Wav_Eig;
    Operation {
      // Eigenmodes (two steps per eigenmode in the view, real and imaginary
      // parts, see photonics tutorial P02), with the legend of their
      // eigenvalues, exported at the order "post_order" (see photonics
      // tutorial P02, and P04 for the view with a legend, which the first
      // process writes alone in an MPI run):
      Print[ E, OnElementsOf Vol_Wav, Order post_order, File "modes_cubic.pos",
        EigenvalueLegend ];

      // Normalized frequencies, one line per eigenmode (see "Eigenvalues_Only"
      // below for "Format TimeTable"), and sent to the ONELAB GUI, one entry
      // per eigenmode (see photonics tutorial P02):
      Print[ freq_norm, OnPoint {0, 0, 0}, Format TimeTable,
        File "freq_norm_cubic.txt" ];
      For i In {0 : Neig - 1}
        Print[ freq_norm, OnPoint {0, 0, 0}, TimeStep i, Format ValueOnly,
          File "", SendToServer Sprintf("7Eigenmodes/Mode %02g", i + 1){0},
          Color "LightGreen" ];
      EndFor
    }
  }
  // Eigenvalues only, without the fields, for the Python driver and the tests
  // ("-pos Eigenvalues_Only"): the normalized frequencies, which do not depend
  // on the point, are printed at a single point with "Format TimeTable", which
  // writes one line per time step of GetDP, i.e. per eigenmode (a
  // "Format Table" would write them all on a single line): the index of the
  // step, its "time" (here the real part of the eigenvalue "k0"), the
  // coordinates of the point, then the real and imaginary parts of the value:
  { Name Eigenvalues_Only; NameOfPostProcessing Wav_Eig;
    Operation {
      Print[ freq_norm, OnPoint {0, 0, 0}, Format TimeTable, File "freq_norm.txt" ];
      Echo[ Sprintf("%.16g %.16g %.16g %.16g", a_lat, r_sph, epsr_bg, epsr_sph),
        Format Table, File "params.txt", TimeStep 0 ];
    }
  }
}

// Use SLEPc as eigensolver when the model is run from the ONELAB GUI (see
// photonics tutorial P02):
DefineConstant[
  C_ = {"-solve -pos -slepc", Name "GetDP/9ComputeCommand", Visible 1}
];
