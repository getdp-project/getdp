// Photonics tutorial P13, diamond lattice: band diagram of the diamond lattice
// of dielectric spheres of the MPB tutorial (https://mpb.readthedocs.io,
// "Diamond Lattice of Spheres"), which has a complete band gap: a frequency
// range in which no wave propagates in the crystal, in any direction and for
// any polarization.
//
// The model is that of the simple cubic lattice of
// "modes_photonic_crystal_cubic_3D.pro", which explains it in detail (vector
// wave equation, Bloch conditions, reciprocal lattice, Brillouin zone, null
// space and spectral target): only what changes is explained here. The
// changes come from the lattice, face-centered cubic (fcc, see
// "modes_photonic_crystal_diamond_3D.geo"): its lattice vectors "a1", "a2" and
// "a3" are not orthogonal, and the unit cell they span is skewed (a
// parallelepiped). The Bloch conditions link its pairs of opposite faces with
// these translations (see the Constraint); their phase shifts "exp(2 i Pi
// kappa_j)" are unchanged.
//
// Reciprocal lattice. The general formulas "b1 = 2 Pi (a2 x a3) / V" etc.,
// with the volume "V = a_lat^3 / 4" of the fcc cell, give
//
//   b1 = (2 Pi / a_lat) (-1, 1, 1),  b2 = (2 Pi / a_lat) (1, -1, 1),
//   b3 = (2 Pi / a_lat) (1, 1, -1):
//
// the reciprocal lattice is body-centered cubic (bcc), i.e. the simple cubic
// lattice of lattice constant "4 Pi / a_lat" plus the centers of its cubes.
// The "bj" are not orthogonal either: "kappa_j" are no longer the Cartesian
// components of "k_B", e.g. "kappa = (0, 1/2, 1/2)" is "k_B = (2 Pi / a_lat)
// (1, 0, 0)".
//
// Brillouin zone. The Wigner-Seitz cell of the bcc lattice is no longer a cube
// (nor the domain "|kappa_j| <= 1/2"): it is a truncated octahedron, with 6
// square faces normal to the axes and 8 hexagonal faces normal to the
// diagonals of the cube. Its high-symmetry points are, in units of "2 Pi /
// a_lat" and in the basis of the "bj" used by the driver:
//
//   Gamma  (0, 0, 0)          kappa = (0, 0, 0)        center
//   X      (1, 0, 0)          kappa = (0, 1/2, 1/2)    center of a square
//   L      (1/2, -1/2, 1/2)   kappa = (0, 1/2, 0)      center of a hexagon
//   W      (1, 0, 1/2)        kappa = (1/4, 3/4, 1/2)  corner
//   U      (1, -1/4, 1/4)     kappa = (0, 5/8, 3/8)    middle of an edge
//                                                      square-hexagon
//   K      (3/4, 0, 3/4)      kappa = (3/8, 3/4, 3/8)  middle of an edge
//                                                      hexagon-hexagon
//
// and the band diagram is computed along the path
// X - U - L - Gamma - X - W - K.

Include "modes_photonic_crystal_diamond_3D_common.pro";

Group {
  // Physical regions:
  Spheres    = Region[ 1 ];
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
  Vol_Wav = Region[ {Spheres, Background} ];
  Sur_Bloch_1m_Wav = Region[ {Bnd1m} ];
  Sur_Bloch_1p_Wav = Region[ {Bnd1p} ];
  Sur_Bloch_2m_Wav = Region[ {Bnd2m} ];
  Sur_Bloch_2p_Wav = Region[ {Bnd2p} ];
  Sur_Bloch_3m_Wav = Region[ {Bnd3m} ];
  Sur_Bloch_3p_Wav = Region[ {Bnd3p} ];
}

Function {
  I[] = Complex[0, 1];

  epsr[ Spheres ]    = epsr_sph;
  epsr[ Background ] = epsr_bg;

  // Phase shifts, spectral target and normalized frequency, as in the simple
  // cubic lattice:
  bloch_phase_1[] = Exp[2 * I[] * Pi * kappa_1];
  bloch_phase_2[] = Exp[2 * I[] * Pi * kappa_2];
  bloch_phase_3[] = Exp[2 * I[] * Pi * kappa_3];
  k0_target = 2 * Pi * freq_norm_target / a_lat;
  k0_min = 2 * Pi * freq_norm_min / a_lat;
  k0_max = 2 * Pi * 1000 / a_lat;
  freq_norm[] = a_lat / (2 * Pi) * Complex[$EigenvalueReal, $EigenvalueImag];
}

Constraint {
  // Bloch conditions along the three lattice vectors, as in the simple cubic
  // lattice, with the translations "-aj" of the fcc lattice: each point of a
  // "+" face is linked to its image on the "-" face, translated by "-aj",
  // which is not along an axis for a skewed cell:
  { Name Bloch;
    Case {
      { Region Sur_Bloch_1p_Wav; Type LinkCplx; RegionRef Sur_Bloch_1m_Wav;
        Coefficient bloch_phase_1[];
        Function Vector[X[], Y[] - a_lat / 2, Z[] - a_lat / 2]; }
      { Region Sur_Bloch_2p_Wav; Type LinkCplx; RegionRef Sur_Bloch_2m_Wav;
        Coefficient bloch_phase_2[];
        Function Vector[X[] - a_lat / 2, Y[], Z[] - a_lat / 2]; }
      { Region Sur_Bloch_3p_Wav; Type LinkCplx; RegionRef Sur_Bloch_3m_Wav;
        Coefficient bloch_phase_3[];
        Function Vector[X[] - a_lat / 2, Y[] - a_lat / 2, Z[]]; }
    }
  }
}

Group {
  Dom_Hcurl_E_Wav = Region[ {Vol_Wav} ];
}

FunctionSpace {
  // Edge elements with Bloch conditions, as in the simple cubic lattice:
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
  // Weak formulation of the simple cubic lattice:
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
  // Linear eigenvalue problem in "k0^2", as in the simple cubic lattice:
  { Name Wav_Eig;
    System {
      { Name Sys_Wav_Eig; NameOfFormulation Maxwell_Eig_omega; Type Complex; }
    }
    Operation {
      // Relative tolerance of the eigensolver, and region of interest that
      // excludes the null space (see the simple cubic lattice):
      SetGlobalSolverOptions[ Sprintf(StrCat["-eps_tol %g -rg_type interval ",
          "-rg_interval_endpoints %.10g,%.10g,%.10g,%.10g"], eig_tol,
          k0_min^2, k0_max^2, -k0_max^2, k0_max^2) ];
      GenerateSeparate[Sys_Wav_Eig];
      EigenSolve[Sys_Wav_Eig, Neig, k0_target^2, 0];
      // SaveSolutions[Sys_Wav_Eig];
    }
  }
}

PostProcessing {
  { Name Wav_Eig; NameOfFormulation Maxwell_Eig_omega;
    Quantity {
      { Name E; Value { Term { [ {E} ]; In Vol_Wav; } } }
      // Electric energy density, as in the MPB tutorial:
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
      // Eigenmodes and the normalized frequencies, as in the simple cubic
      // lattice:
      Print[ E, OnElementsOf Vol_Wav, Order post_order,
        File "modes_diamond.pos", EigenvalueLegend ];
      Print[ freq_norm, OnPoint {0, 0, 0}, Format TimeTable,
        File "freq_norm_diamond.txt" ];
      For i In {0 : Neig - 1}
        Print[ freq_norm, OnPoint {0, 0, 0}, TimeStep i, Format ValueOnly,
          File "", SendToServer Sprintf("7Eigenmodes/Mode %02g", i + 1){0},
          Color "LightGreen" ];
      EndFor
    }
  }
  // Eigenvalues only, and the parameters of the run, for the Python driver, as
  // in the simple cubic lattice:
  { Name Eigenvalues_Only; NameOfPostProcessing Wav_Eig;
    Operation {
      Print[ freq_norm, OnPoint {0, 0, 0}, Format TimeTable, File "freq_norm.txt" ];
      Echo[ Sprintf("%.16g %.16g %.16g %.16g", a_lat, r_sph, epsr_bg, epsr_sph),
        Format Table, File "params.txt", TimeStep 0 ];
    }
  }
}

// Options used when the model is run from the ONELAB GUI, as in the simple
// cubic lattice:
DefineConstant[
  C_ = {"-solve -pos -slepc", Name "GetDP/9ComputeCommand", Visible 1}
];
