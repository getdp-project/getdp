// Photonics tutorial P06: band diagram of a 2D photonic crystal, a square
// lattice of circular rods, for both polarizations.
//
// This tutorial combines the eigenvalue problem with Bloch conditions of
// photonics tutorial P02 (see P02 for the Bloch theorem, the eigenvalue "k0 =
// omega / c", the normalized frequency and the eigensolver) with the two
// polarizations of photonics tutorial P03: the rods are parallel to z, and so
// are "E" (E parallel) or "H" (H parallel). The eigenmodes are the solutions
// of
//
//   div(xi grad u) + k0^2 chi u = 0,
//
// with "(xi, chi) = (1, epsr)" for "u = Ez" (E parallel) and "(1 / epsr, 1)"
// for "u = Hz" (H parallel), the materials being non-magnetic (see P03).
// Joannopoulos et al. ("Photonic Crystals: Molding the Flow of Light", 2nd
// ed., Princeton, 2008, ch. 5) call these polarizations TM and TE: we keep the
// E/H parallel names of P03, which do not depend on the community (see P03).
//
// Bloch conditions in 2D. The permittivity is now periodic in two directions,
// with the same period "a" ("period" in the parameters; square lattice). As
// in 1D, the eigenmodes are Bloch waves,
// "u(x, y) = exp(i (kx x + ky y)) u_#(x, y)" with "u_#" periodic in x and y,
// i.e.
//
//   u(x + a, y) = exp(i kx a) u(x, y),  u(x, y + a) = exp(i ky a) u(x, y),
//
// and the study is restricted to the unit cell, with two Bloch conditions (see
// the Constraint below). The Bloch wavevector "k_bloch = (kx, ky)" spans the
// first Brillouin zone, the square "[-Pi / a, Pi / a]^2". The symmetries of
// the lattice and of the rods (rotations by 90 degrees and mirrors) reduce it
// to the irreducible Brillouin zone, the triangle of vertices
// "Gamma = (0, 0)", "X = (Pi / a, 0)" and "M = (Pi / a, Pi / a)". Band
// diagrams are usually computed along its boundary, "Gamma-X-M-Gamma" (see
// the driver), where the extrema of the bands are generally found. A band gap
// is a frequency range covered by no band for any "k_bloch": no wave can
// propagate in the crystal, in any direction of the plane (for the chosen
// polarization).
//
// References (see the driver):
//  - with "epsr_rod = epsr_bg" (empty lattice), the eigenmodes are the plane
//    waves "exp(i (k_bloch + G) . r)", for all the vectors
//    "G = (2 Pi / a) (m, n)" of the reciprocal lattice, i.e.
//    "k0 = |k_bloch + G| / n_bg" exactly (the bands of the homogeneous
//    medium, "folded" into the first Brillouin zone);
//  - with rods, the plane wave expansion method, an independent method (that
//    of the MPB software used by Joannopoulos et al.), implemented in the
//    driver.
//
// Starting point for other models. Other 2D photonic crystals:
//  - other lattices (triangular, honeycomb): the lattice vectors in the Bloch
//    conditions (as the skewed lattice of photonics tutorial P14) and the path
//    in the Brillouin zone in the driver;
//  - lattices of holes (the triangular lattice of air holes of photonic crystal
//    slabs and fibers): swap the permittivities;
//  - cavities and waveguides in photonic crystals: a supercell of several
//    periods with a missing or modified rod; the defect modes appear in the
//    band gap (cavity), or as a band along the line defect (waveguide
//    dispersion);
//  - band-gap maps: sweeps of the rod radius and permittivity in the driver.

Include "modes_photonic_crystal_2D_common.pro";

Group {
  // Physical regions:
  Rod        = Region[ 1 ];
  Background = Region[ 2 ];
  BndLeft    = Region[ 10 ];
  BndRight   = Region[ 11 ];
  BndBottom  = Region[ 20 ];
  BndTop     = Region[ 21 ];
  PtGlobal   = Region[ 100 ];

  // Abstract regions:
  //  - "Vol_Wav": unit cell
  //  - "Sur_Bloch_*_Wav": boundaries of the unit cell linked by the Bloch
  //    conditions
  Vol_Wav               = Region[ {Rod, Background} ];
  Sur_Bloch_Left_Wav    = Region[ {BndLeft} ];
  Sur_Bloch_Right_Wav   = Region[ {BndRight} ];
  Sur_Bloch_Bottom_Wav  = Region[ {BndBottom} ];
  Sur_Bloch_Top_Wav     = Region[ {BndTop} ];
}

Function {
  I[] = Complex[0, 1];

  // The functions "xi" and "chi" of photonics tutorial P03:
  If(polarization == 0) // E parallel
    xi[ Vol_Wav ]    = 1;
    chi[ Rod ]       = epsr_rod;
    chi[ Background ] = epsr_bg;
  Else // H parallel
    xi[ Rod ]        = 1 / epsr_rod;
    xi[ Background ] = 1 / epsr_bg;
    chi[ Vol_Wav ]   = 1;
  EndIf

  // Phase shifts of the Bloch wave over one period, along x and y:
  bloch_phase_x[] = Exp[I[] * k_bloch_x * period];
  bloch_phase_y[] = Exp[I[] * k_bloch_y * period];

  // Spectral target of the eigensolver, and normalized frequency "omega a / (2
  // Pi c) = k0 a / (2 Pi)" of the current eigenmode (see photonics tutorial
  // P02):
  k0_target = 2 * Pi * freq_norm_target / period;
  freq_norm[] = period / (2 * Pi) * Complex[$EigenvalueReal, $EigenvalueImag];
}

Constraint {
  // Bloch conditions (see photonics tutorial P02), one per direction: the
  // values on the right (top) boundary are linked to those on the left
  // (bottom) boundary, translated by one period along x (y), up to the phase
  // factor of the Bloch wave.
  //
  // The corners of the cell belong to two linked boundaries. The top right
  // corner, for instance, is linked to the top left corner by the first
  // condition, and to the bottom right corner by the second one; these are in
  // turn linked to the bottom left corner. GetDP resolves such chains of
  // links: all four corners end up expressed in terms of the bottom left one,
  // with the phase factors "exp(i kx a)", "exp(i ky a)" and "exp(i (kx + ky)
  // a)", consistently along both paths.
  { Name Bloch;
    Case {
      { Region Sur_Bloch_Right_Wav; Type LinkCplx; RegionRef Sur_Bloch_Left_Wav;
        Coefficient bloch_phase_x[]; Function Vector[X[] - period, Y[], Z[]]; }
      { Region Sur_Bloch_Top_Wav; Type LinkCplx; RegionRef Sur_Bloch_Bottom_Wav;
        Coefficient bloch_phase_y[]; Function Vector[X[], Y[] - period, Z[]]; }
    }
  }
}

Group {
  Dom_H1_u_Wav = Region[ {Vol_Wav} ];
}

FunctionSpace {
  // Curved (isoparametric) elements of photonics tutorial P03, in the Bloch
  // space of photonics tutorial P02: the hierarchical functions, on a mesh of
  // the order of the elements, at most 4 (the curved elements are more accurate
  // for the circular rods). The Bloch conditions apply to all the coefficients
  // of the linked boundaries ("EntityType Auto"): those of their nodes and of
  // their edges. The functions of an edge depend on its orientation, given by
  // the tags of its nodes: GetDP takes the orientation of the periodic
  // counterpart of each linked edge from the links of the nodes, so that both
  // edges carry the same functions.
  { Name H1_Bloch_u_Wav; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_H1Legendre; Order FE_order;
        Support Dom_H1_u_Wav; }
    }
    Constraint {
      { NameOfCoef un; EntityType Auto; NameOfConstraint Bloch; }
    }
  }
}

Formulation {
  // Weak formulation of photonics tutorial P02, with the functions "xi" and
  // "chi" of P03: find "u" in "H1_Bloch_u_Wav" and "k0" such that
  //
  //   - (xi grad u, grad u')_Vol_Wav + k0^2 (chi u, u')_Vol_Wav = 0
  //
  // for all test functions "u'". The boundary terms vanish on the linked
  // boundaries, for the same reason as in P02: the flux "xi dn u" and the test
  // functions satisfy conjugate Bloch conditions, and the normals of two linked
  // boundaries are opposite.
  { Name Helmholtz_Eig_omega; Type FemEquation;
    Quantity {
      { Name u; Type Local; NameOfSpace H1_Bloch_u_Wav; }
    }
    Equation {
      Integral { [ -xi[] * Dof{d u} , {d u} ];
        In Vol_Wav; }
      Integral { Eig[ -chi[] * Dof{u} , {u} ]; Order 2;
        In Vol_Wav; }
    }
  }
}

Resolution {
  // Linear eigenvalue problem in "k0^2", as in photonics tutorial P02:
  { Name Wav_Eig;
    System {
      { Name Sys_Wav_Eig; NameOfFormulation Helmholtz_Eig_omega; Type Complex; }
    }
    Operation {
      // Relative tolerance of the eigensolver (see photonics tutorial P02):
      SetGlobalSolverOptions[ Sprintf("-eps_tol %g", eig_tol) ];
      GenerateSeparate[Sys_Wav_Eig];
      EigenSolve[Sys_Wav_Eig, Neig, k0_target^2, 0];
      // SaveSolutions[Sys_Wav_Eig];
    }
  }
}

PostProcessing {
  { Name Wav_Eig; NameOfFormulation Helmholtz_Eig_omega;
    Quantity {
      { Name u; Value { Term { [ {u} ]; In Vol_Wav; } } }
      // Global value, evaluated at the corner point (see photonics tutorial
      // P02):
      { Name freq_norm; Value { Integral { [ freq_norm[] ];
            In PtGlobal; } } }
    }
  }
}

PostOperation {
  { Name Modes_and_Eigenvalues; NameOfPostProcessing Wav_Eig;
    Operation {
      // Eigenmodes (two steps per eigenmode in the view, real and imaginary
      // parts), exported on elements of order "post_order" (see photonics
      // tutorial P02 for both):
      Print[ u, OnElementsOf Vol_Wav, Order post_order, File "modes.pos",
        EigenvalueLegend ];

      // Normalized frequencies of the eigenmodes, in a text file and in the
      // ONELAB GUI (one entry per eigenmode, see photonics tutorial P02):
      Print[ freq_norm[PtGlobal], OnGlobal, Format Table,
        File "freq_norm.txt" ];
      For i In {0 : Neig - 1}
        Print[ freq_norm[PtGlobal], OnGlobal, TimeStep i, Format Table, File "",
          SendToServer Sprintf("7Eigenmodes/Mode %02g/0Normalized frequency (FEM)",
            i + 1){0}, Color "LightGreen" ];
      EndFor

      // Parameters of the run, for the references in the driver (see photonics
      // tutorial P02):
      Echo[ Sprintf("%.16g %.16g %.16g %.16g %.16g %.16g %.16g", period, r_rod,
          epsr_bg, epsr_rod, polarization, k_bloch_x_norm, k_bloch_y_norm),
        Format Table, File "params.txt", TimeStep 0 ];
    }
  }
}

// Use SLEPc as eigensolver when the model is run from the ONELAB GUI (see
// photonics tutorial P02):
DefineConstant[
  C_ = {"-solve -pos -slepc", Name "GetDP/9ComputeCommand", Visible 1}
];
