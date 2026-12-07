// Photonics tutorial P09: scattering of a plane wave by a rectangular rod lying
// on a substrate, for both polarizations (s: E parallel to the rod, p: H
// parallel), with the scattered field formulation relative to the field of the
// bare substrate, in a domain truncated with Cartesian PMLs.
//
// See photonics tutorial P03 for the polarizations and the scattered field
// formulation, and P05 for the PMLs. The same rod and substrate, repeated
// periodically, form the grating of photonics tutorial P10.
//
// Plane wave at oblique incidence. The plane wave comes from the superstrate (y
// > 0, medium 1, index n1), from the direction of angle theta0 measured from
// the y-axis: its wave vector is
//
//   k1 = (k1x, k1y) = -k0 n1 (sin(theta0), cos(theta0)),
//
// i.e. "ui = exp(i k1 . r)", with the notation of photonics tutorial P03 (the
// angle gives the direction from which the wave comes: for theta0 > 0, the wave
// propagates towards negative x). The wave goes down: "k1y < 0".
//
// Reference field of the layered background. Without the rod, the plane wave
// illuminates a plane interface (a "diopter") between the superstrate (y > 0)
// and the substrate (y < 0, medium 2, index n2): the field is known in closed
// form,
//
//   u1 = ui + ur = exp(i k1 . r) + r exp(i k1r . r)   (y > 0)
//   u1 = ut      = t exp(i k2 . r)                    (y < 0)
//
// with the wave vectors "k1r = (k1x, -k1y)" of the reflected wave and "k2 =
// (k1x, k2y)" of the transmitted wave: both share the component "k1x" of the
// incident wave vector along the interface, and "k2y = -Sqrt[k0^2 eps2 -
// k1x^2]" is negative, as "k1y" (the transmitted wave goes down). The Fresnel
// coefficients are "r = (b1 - b2) / (b1 + b2)" and "t = 2 b1 / (b1 + b2)", with
// "b_j = xi_j k_jy": the field "u" and "xi dy u" are continuous across the
// interface ("xi = 1" for s, "1 / epsr" for p, see photonics tutorial P03),
// which gives "1 + r = t" and "b1 (1 - r) = b2 t", as for the interfaces of
// photonics tutorial P01 at normal incidence. This is the response of the
// diopter, computed first.
//
// Scattered field formulation. With the rod, the total field is "u = u1 + us".
// As in photonics tutorial P03, the scattered field "us" is radiated by an
// equivalent source supported by the region where the medium differs from that
// of the reference problem, here the rod only:
//
//   f = div((xi - xi1) grad u1) + k0^2 (chi - chi1) u1     (in the rod),
//
// where "xi1" and "chi1" are the values of "xi" and "chi" in the superstrate,
// which the rod replaces. The reference field "u1" already contains the
// reflection and transmission by the substrate: "us" is outgoing in the layered
// background, and is absorbed by PMLs that continue each medium (the Cartesian
// PMLs of photonics tutorial P05, split at y = 0; a cylindrical PML would mix
// the two media).
//
// Why not the total field formulation? A plane wave cannot enter through PMLs
// (photonics tutorial P05), and the surface source of photonics tutorial P01,
// extended to a line (a current sheet), only radiates a plane wave if the line
// is infinite: it suits a periodic structure computed in one period (see
// photonics tutorial P10), not an isolated rod. The scattered field formulation
// relative to a layered background is the standard approach for an isolated
// object on (or in) a stratified medium. If the rod lay on or in a multilayer
// stack, the reference field would be that of the stack without the rod,
// computed first (analytical solution of photonics tutorial P01, at oblique
// incidence), the source would still be supported by the rod only, and each
// layer would be continued by its own PMLs (guided modes of the stack, if any,
// travel along x and must be absorbed by the side PMLs).
//
// Why not "ui" instead of "u1"? With the incident plane wave as the reference
// field, as in photonics tutorials P03 and P05, the scattered field "us = u -
// ui" would have a source supported by the substrate as well, which is
// unbounded (and continued by the PMLs).
//
// Energy balance (optical theorem). The power removed from the reference field
// by the rod (extinction) is the sum of the power scattered by the rod and of
// the power absorbed in it, "P_ext = P_sca + P_abs". The three terms are
// computed independently (see the PostProcessing).
//
// Starting point for other models. Particles on or in a substrate, in 2D, at
// any incidence:
//  - nanowires on substrates (plasmonic or high-index), and their scattering
//    into the substrate and the superstrate (computed separately here);
//  - surface defects for optical inspection and scatterometry: particles, bumps
//    or grooves (a rod below the interface), the scattered field being always
//    relative to the bare substrate;
//  - light trapping by nanowires on solar cells: the absorption in the rod,
//    with tabulated permittivities;
//  - layered substrates (a film on a substrate): the reference field becomes
//    that of the stack (transfer matrix, from photonics tutorial P01).

Include "plane_wave_scattering_substrate_2D_common.pro";

Group {
  // Physical regions:
  Rod         = Region[ 1 ];
  Superstrate = Region[ 2 ];
  Substrate   = Region[ 3 ];
  PmlXAbove   = Region[ 4 ];
  PmlYAbove   = Region[ 5 ];
  PmlXYAbove  = Region[ 6 ];
  PmlXBelow   = Region[ 7 ];
  PmlYBelow   = Region[ 8 ];
  PmlXYBelow  = Region[ 9 ];

  // Abstract regions:
  //  - "Vol_Wav": overall domain
  //  - "Vol_Phys_Wav": physical domain (without the PMLs)
  //  - "Vol_Pml_Wav": PMLs
  //  - "Vol_Scat_Wav": rod, support of the source of the scattered field
  //  - "Vol_Above_Wav", "Vol_Below_Wav": regions in the superstrate and in the
  //    substrate (including the PMLs), where the reference field is "ui + ur"
  //    and "ut"
  //  - "Vol_Pml_Above_Wav", "Vol_Pml_Below_Wav": PMLs of the superstrate and of
  //    the substrate (see the scattering efficiencies below)
  Vol_Phys_Wav = Region[ {Rod, Superstrate, Substrate} ];
  Vol_Pml_Wav  = Region[ {PmlXAbove, PmlYAbove, PmlXYAbove,
                          PmlXBelow, PmlYBelow, PmlXYBelow} ];
  Vol_Wav      = Region[ {Vol_Phys_Wav, Vol_Pml_Wav} ];
  Vol_Scat_Wav = Region[ {Rod} ];
  Vol_Above_Wav = Region[ {Rod, Superstrate, PmlXAbove, PmlYAbove,
                           PmlXYAbove} ];
  Vol_Below_Wav = Region[ {Substrate, PmlXBelow, PmlYBelow, PmlXYBelow} ];
  Vol_Pml_Above_Wav = Region[ {PmlXAbove, PmlYAbove, PmlXYAbove} ];
  Vol_Pml_Below_Wav = Region[ {PmlXBelow, PmlYBelow, PmlXYBelow} ];
}

Function {
  I[] = Complex[0, 1];
  k0 = 2 * Pi / lambda0;

  epsr_rod[] = Complex[epsr_rod_re, epsr_rod_im];
  n1 = Sqrt[epsr_super];

  // The functions "xi" and "chi" of photonics tutorial P03, with their values
  // "xi1", "chi1" (superstrate) and "xi2", "chi2" (substrate):
  If(polarization == 0) // s (E parallel)
    xi1 = 1;  chi1 = epsr_super;
    xi2 = 1;  chi2 = epsr_subs;
    xi[ Rod ]  = 1;
    chi[ Rod ] = epsr_rod[];
  Else // p (H parallel)
    xi1 = 1 / epsr_super;  chi1 = 1;
    xi2 = 1 / epsr_subs;   chi2 = 1;
    xi[ Rod ]  = 1 / epsr_rod[];
    chi[ Rod ] = 1;
  EndIf
  xi[ Superstrate ] = xi1;  chi[ Superstrate ] = chi1;
  xi[ Substrate ]   = xi2;  chi[ Substrate ]   = chi2;

  // Cartesian PMLs of photonics tutorial P05, each continuing its medium:
  s_pml[] = Complex[1, pml_sigma];
  sx[ Region[{PmlXAbove, PmlXYAbove, PmlXBelow, PmlXYBelow}] ] = s_pml[];
  sx[ Region[{PmlYAbove, PmlYBelow}] ]                         = 1;
  sy[ Region[{PmlYAbove, PmlXYAbove, PmlYBelow, PmlXYBelow}] ] = s_pml[];
  sy[ Region[{PmlXAbove, PmlXBelow}] ]                         = 1;
  xi[ Region[{PmlXAbove, PmlYAbove, PmlXYAbove}] ] =
    xi1 * TensorDiag[sy[] / sx[], sx[] / sy[], 1];
  chi[ Region[{PmlXAbove, PmlYAbove, PmlXYAbove}] ] = chi1 * sx[] * sy[];
  xi[ Region[{PmlXBelow, PmlYBelow, PmlXYBelow}] ] =
    xi2 * TensorDiag[sy[] / sx[], sx[] / sy[], 1];
  chi[ Region[{PmlXBelow, PmlYBelow, PmlXYBelow}] ] = chi2 * sx[] * sy[];

  // Reference field of the diopter and its gradient (see above):
  k1x = -k0 * n1 * Sin[theta0];
  k1y = -k0 * n1 * Cos[theta0];
  k2y[] = -Sqrt[Complex[k0^2 * epsr_subs - k1x^2, 0]];
  k1[]  = Vector[k1x, k1y, 0];
  k1r[] = Vector[k1x, -k1y, 0];
  k2[]  = Vector[k1x, k2y[], 0];
  r_dio[] = (xi1 * k1y - xi2 * k2y[]) / (xi1 * k1y + xi2 * k2y[]);
  t_dio[] = 2 * xi1 * k1y / (xi1 * k1y + xi2 * k2y[]);
  ui[] = Exp[I[] * k1[] * XYZ[]];
  ur[] = r_dio[] * Exp[I[] * k1r[] * XYZ[]];
  ut[] = t_dio[] * Exp[I[] * k2[] * XYZ[]];
  u1[ Vol_Above_Wav ]      = ui[] + ur[];
  u1[ Vol_Below_Wav ]      = ut[];
  grad_u1[ Vol_Above_Wav ] = I[] * (k1[] * ui[] + k1r[] * ur[]);
  grad_u1[ Vol_Below_Wav ] = I[] * k2[] * ut[];

  // Normalization of the cross-sections: intensity of the incident plane wave,
  // "xi1 k0 n1" (see photonics tutorial P03), and width of the rod
  // (efficiencies):
  norm = 1 / (xi1 * k0 * n1 * w_rod);
}

Group {
  Dom_H1_u_Wav = Region[ {Vol_Wav} ];
}

FunctionSpace {
  // Hierarchical basis functions of photonics tutorial P01, on straight
  // elements (the rod is rectangular, see the .geo file):
  { Name H1_u_Wav; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_H1Legendre; Order FE_order;
        Support Dom_H1_u_Wav; Entity Auto; }
    }
  }
}

Formulation {
  // Weak formulation of photonics tutorial P03 for the scattered field "us",
  // with the PMLs of P05: find "us" such that
  //
  //   - (xi grad us, grad u')_Vol_Wav + k0^2 (chi us, u')_Vol_Wav
  //     - ((xi - xi1) grad u1, grad u')_Vol_Scat_Wav
  //     + k0^2 ((chi - chi1) u1, u')_Vol_Scat_Wav = 0
  //
  // for all test functions "u'" (the outer boundary of the PMLs has the
  // natural condition, see photonics tutorial P05).
  { Name Helmholtz_u; Type FemEquation;
    Quantity {
      { Name us; Type Local; NameOfSpace H1_u_Wav; }
    }
    Equation {
      Integral { [ -xi[] * Dof{d us} , {d us} ];
        In Vol_Wav; }
      Integral { [ k0^2 * chi[] * Dof{us} , {us} ];
        In Vol_Wav; }
      // The two source terms involve the reference field, which is not a
      // polynomial: "Auto{2}" and "Auto{1}" integrate them with the degree
      // "2 p + 2" of the integrals of the PostProcessing, as required by the
      // energy balance below (see photonics tutorial P03):
      Integral { [ -(xi[] - xi1) * grad_u1[] , {d us} ];
        In Vol_Scat_Wav; Integration Auto{2}; }
      Integral { [ k0^2 * (chi[] - chi1) * u1[] , {us} ];
        In Vol_Scat_Wav; Integration Auto{1}; }
    }
  }
}

Resolution {
  { Name Wav;
    System {
      { Name Sys_Wav; NameOfFormulation Helmholtz_u; Type Complex; }
    }
    Operation {
      Generate[Sys_Wav]; Solve[Sys_Wav]; // SaveSolution[Sys_Wav];
    }
  }
}

// Cross-sections, normalized by the incident intensity "xi1 k0 n1" (see
// photonics tutorial P03) and by the width of the rod (efficiencies):
//
//  - absorption: power absorbed in the rod by the total field "u = u1 + us"
//    (photonics tutorial P03),
//
//      P_abs = (k0^2 Im[chi] |u|^2 - Im[xi] |grad u|^2, 1)_Rod;
//
//  - scattering: power absorbed by the PMLs, which absorb the outgoing
//    scattered field (photonics tutorial P05),
//
//      P_sca = (k0^2 Im[chi] |us|^2
//               - Im[conj(grad us) . (xi grad us)], 1)_PMLs;
//
//    The PMLs of the superstrate and of the substrate are separate regions,
//    so that the scattered power is split into the power scattered into the
//    superstrate (Q_sca_super) and into the substrate (Q_sca_subs), with
//    "Q_sca = Q_sca_super + Q_sca_subs": the part of "us" that ends up in each
//    half-plane (its far field above and below the interface). This is
//    not the reflected and transmitted power of the whole structure: these
//    include the interference of "us" with the reflected and transmitted waves
//    of the bare substrate, "ur" and "ut", which is the part of the extinction
//    that is not scattered or absorbed, in the specular and transmitted
//    directions only;
//
//  - extinction: the power taken from the reference field. The power balance
//    of the total field in the physical domain involves the flux of "u1"
//    (zero: the background is lossless), the flux of "us" (P_sca), and the
//    cross terms between "u1" and "us". Integrating these cross terms by parts
//    with the equations satisfied by "u1" and "us" turns them into an integral
//    over the rod only (a volume form of the optical theorem):
//
//      P_ext = Im[(k0^2 (chi - chi1) conj(u1) u
//                  - (xi - xi1) conj(grad u1) . grad u, 1)_Rod].
//
// The energy balance "P_ext = P_sca + P_abs" holds exactly for the finite
// element solution, to round-off since the source terms and the PostProcessing
// use the same Gauss rules (see the Formulation and photonics tutorial
// P03): testing the discrete weak formulation with "conj(us)" gives the same
// identity, as for the energy balance of the total field formulation of
// photonics tutorial P01. It checks the consistency of the computation (source,
// signs, normalizations, PMLs), not its accuracy, which is estimated by
// refining the mesh and changing the PMLs (see the driver).
//
// N.B.: the substrate is here a lossless dielectric ("epsr_subs" real, at
// least 1). On a metal (silver or gold, Re[epsr_subs] < -epsr_super), the
// interface guides surface plasmons in p polarization (H parallel; a single
// interface guides no wave in s polarization), of wavenumber "k0
// Sqrt[epsr_super epsr_subs / (epsr_super + epsr_subs)]" along x. The rod
// launches them in both directions: they carry part of the scattered power
// along the interface, confined within a skin depth in the metal (a few tens of
// nanometers, which the mesh must resolve), and decay along x as the metal
// absorbs them. The computation above then changes:
//  - the reference field keeps its formulas, with a complex "epsr_subs" (the
//    square root "k2y" then has a negative imaginary part, and "ut" decays
//    downward), but the mesh size and the PML thickness, given in wavelengths
//    of the substrate, must use the modulus of its index, and the mesh must
//    resolve the skin depth;
//  - the power absorbed by the metal from "us" in the physical domain must be
//    added to "P_sca", otherwise "P_sca" depends on where the PMLs begin (the
//    plasmons are absorbed by the metal on their way to the lateral PMLs), and
//    the balance fails;
//  - "Q_sca_super" and "Q_sca_subs" no longer separate the far fields, since
//    the lateral PMLs also absorb the plasmons, on both sides of the interface.
// "P_ext" and "P_abs" are unchanged, since the rod lies in the lossless
// superstrate. Photonics tutorial P21 treats this case in 3D (a cube on gold).

PostProcessing {
  { Name Wav; NameOfFormulation Helmholtz_u;
    Quantity {
      { Name u_sca; Value { Term { [ {us} ]; In Vol_Wav; } } }
      { Name u_ref; Value { Term { [ u1[] ]; In Vol_Phys_Wav; } } }
      { Name u_tot; Value { Term { [ {us} + u1[] ]; In Vol_Phys_Wav; } } }
      { Name Q_abs; Value { Integral {
            [ norm * (k0^2 * Im[chi[]] * SquNorm[{us} + u1[]]
                      - Im[xi[]] * SquNorm[{d us} + grad_u1[]]) ];
            In Rod; } } }
      { Name Q_sca; Value { Integral {
            [ norm * (k0^2 * Im[chi[]] * SquNorm[{us}]
                      - Im[Conj[{d us}] * (xi[] * {d us})]) ];
            In Vol_Pml_Wav; } } }
      { Name Q_ext; Value { Integral {
            [ norm * Im[k0^2 * (chi[] - chi1) * Conj[u1[]] * ({us} + u1[])
                        - (xi[] - xi1) * Conj[grad_u1[]] * ({d us} + grad_u1[])] ];
            In Rod; } } }
      { Name balance; Value { Term { [ $Q_sca + $Q_abs - $Q_ext ];
            In Vol_Wav; } } }
    }
  }
}

PostOperation {
  { Name Map_and_Cross_sections; NameOfPostProcessing Wav;
    Operation {
      // Fields: the scattered field is also printed in the PMLs, where it is
      // damped:
      Print[ u_sca, OnElementsOf Vol_Wav, File "u_sca.pos" ];
      Print[ u_ref, OnElementsOf Vol_Phys_Wav, File "u_ref.pos" ];
      Print[ u_tot, OnElementsOf Vol_Phys_Wav, File "u_tot.pos" ];

      // Efficiencies, written to text files and sent to the ONELAB GUI, and
      // defect of the energy balance, printed at a point with "Format
      // ValueOnly" (see photonics tutorial P03):
      Print[ Q_sca[Vol_Pml_Wav], OnGlobal, Format Table, File "Q_sca.txt",
        StoreInVariable $Q_sca,
        SendToServer "7Efficiencies/0Scattering (FEM)"{0}, Color "LightGreen" ];
      Print[ Q_sca[Vol_Pml_Above_Wav], OnGlobal, Format Table,
        File "Q_sca_super.txt",
        SendToServer "7Efficiencies/4Scattering into the superstrate (FEM)"{0},
        Color "LightGreen" ];
      Print[ Q_sca[Vol_Pml_Below_Wav], OnGlobal, Format Table,
        File "Q_sca_subs.txt",
        SendToServer "7Efficiencies/5Scattering into the substrate (FEM)"{0},
        Color "LightGreen" ];
      Print[ Q_abs[Rod], OnGlobal, Format Table, File "Q_abs.txt",
        StoreInVariable $Q_abs,
        SendToServer "7Efficiencies/1Absorption (FEM)"{0}, Color "LightGreen" ];
      Print[ Q_ext[Rod], OnGlobal, Format Table, File "Q_ext.txt",
        StoreInVariable $Q_ext,
        SendToServer "7Efficiencies/2Extinction (FEM)"{0}, Color "LightGreen" ];
      Print[ balance, OnPoint {0, h_rod / 2, 0}, Format ValueOnly, File "balance.txt",
        SendToServer "7Efficiencies/3Q_sca + Q_abs - Q_ext"{0},
        Color "MistyRose" ];

      // Parameters of the run, for the driver (see photonics tutorial P02):
      Echo[ Sprintf("%.16g %.16g %.16g %.16g %.16g", lambda0, theta0_deg,
          epsr_super, epsr_subs, polarization),
        Format Table, File "params.txt" ];
    }
  }
}
