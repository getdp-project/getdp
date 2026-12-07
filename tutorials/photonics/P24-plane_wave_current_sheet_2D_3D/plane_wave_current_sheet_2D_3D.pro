// Photonics tutorial P24: a 3D plane wave in a bounded domain without
// periodicity (or its 2D counterpart, see "2D case" below), in the total field
// formulation. The total field formulation can be useful, for instance, when
// the response of the scatterer is nonlinear (the scattered field formulation
// relies on the linearity of the problem). The plane wave is created by a
// current sheet on a sphere, the inner boundary of a spherical PML, as the
// plane current sheet of photonics tutorial P12 creates it in a periodic cell.
// The current is a sum of vector spherical harmonics, given by the expansion of
// the plane wave on the vector spherical wave functions (photonics tutorial
// P17). The answer is the plane wave itself, compared with the computed field
// (or, with a scatterer in the ball, the Mie series, see "Scatterer" below).
//
// See photonics tutorial P12 for the plane wave, the current sheet and the
// total field formulation, P11 for the vector wave equation and the edge
// elements, and P17 for the spherical PML, the vector spherical wave functions
// (VSWFs), the vector spherical harmonics (VSHs) and the expansion of the plane
// wave.
//
// Why a sheet on a sphere? In the total field formulation, the plane wave
// cannot enter through the PML (photonics tutorial P05): it must be created by
// sources. The plane current sheet of photonics tutorial P12 radiates a plane
// wave only if it is infinite, which suits a periodic cell, not a bounded
// domain. A current on a closed surface, here the sphere S of radius r_dom,
// can create any field inside it (equivalence principle). With an electric
// current only, as in P12, the field outside is not zero: as the mirror wave
// of P12 going up into the PML, it is an outgoing wave, absorbed by the PML,
// which starts at the sheet.
//
// Current sheet. Inside S, the field is the plane wave "E_inc = E0 exp(i k1 .
// r)", expanded on the regular VSWFs as in photonics tutorial P17,
//
//   E_inc = sum_p (a_p^h RgM_p + a_p^e RgN_p),
//   a_p^h = 4 Pi i^n Conj[X_p(k1 / k_bg)] . E0,
//   a_p^e = 4 Pi i^(n - 1) Conj[Z_p(k1 / k_bg)] . E0.
//
// Outside S, the field is outgoing: "E_out = sum_p (c_p^h M_p + c_p^e N_p)".
// On the sphere of radius "r", the tangential parts of "M_p" and "N_p" are
// "z_n(x) X_p" and "((x z_n(x))' / x) Z_p", with "x = k_bg r" and "z_n = j_n"
// or "h_n" (see P17). Across the sheet, the tangential electric field is
// continuous, which gives, at "x = k_bg r_dom",
//
//   c_p^h = a_p^h j_n(x) / h_n(x),   c_p^e = a_p^e (x j_n(x))' / (x h_n(x))',
//
// and the tangential magnetic field "H = curl E / (i omega mu0)" jumps by the
// current: "J_s = e_r /\ (H_out - H_inc)", with "e_r" the outward normal of S.
// With "curl M_p = k_bg N_p", "curl N_p = k_bg M_p", "e_r /\ X_p = Z_p", "e_r
// /\ Z_p = -X_p" and the Wronskian "j_n(x) y_n'(x) - y_n(x) j_n'(x) = 1 / x^2",
//
//   i omega mu0 J_s = e_r /\ (curl E_out - curl E_inc)
//     = -(i k_bg / x^2) sum_p (a_p^h / h_n(x) X_p + a_p^e / dh_n(x) Z_p),
//
// with "dh_n(x) = (x h_n(x))' / x = h_(n-1)(x) - n h_n(x) / x" (as in P17), and
// the VSHs evaluated at the point of the sphere. The current is the 3D
// spherical counterpart of the current "-2 z /\ Hi" of P12. Neither "h_n(x)"
// nor "(x h_n(x))'" vanishes for a real "x": the current is defined for any
// radius of the sphere (no resonance, since the field outside is outgoing).
//
// Why not the current "-2 n /\ H_inc" of P12, with "n" the outward normal? An
// electric current sheet radiates the same tangential electric field on both
// of its sides: the plane sheet of P12 radiates the plane wave on one side and
// its mirror image, which goes into the PML, on the other. On a closed
// surface, the plane wave also leaves the domain, and there the current "-2 n
// /\ H_inc" radiates its mirror image back into the domain. In 2D (see below),
// each order "n" of the field inside is then multiplied by "-i Pi x J_n(x)
// H_n'(x)", which tends to "1 + exp(2 i (x - n Pi / 2 - Pi / 4))" for large
// "x" instead of 1: an error of order 1 on all the propagating orders, whatever
// the radius. The current above is exact because "E_out" is the outgoing field
// whose tangential components on the sphere are those of the plane wave: the
// ratios "j_n(x) / h_n(x)" and "(x j_n(x))' / (x h_n(x))'" are the
// Dirichlet-to-Neumann map of the outside of the sphere, which has no closed
// form for other surfaces. On another closed surface, the same current is
// minus the current induced on a perfectly conducting body of its shape,
// "-n /\ (H_inc + H_s)", where "E_s" is the outgoing field with "n /\ E_s =
// -n /\ E_inc" on the surface (an exterior problem to solve first). Adding the
// magnetic current of a Huygens surface would also cancel the field outside
// (see above): the total-field/scattered-field formulations do it with sources
// on the layer of elements (or cells, in FDTD) along the surface.
//
// Truncation. The sum is truncated at the order n_max ("6Multipole expansion"
// in the menu): the field inside S is then the expansion of the plane wave
// truncated at n_max, which differs from the plane wave mostly near the sheet.
// Beyond the order "x = k_bg r_dom", the terms decrease very fast ("j_n(x)"
// behaves as "x^n / (2n + 1)!!"): n_max = x + 4 x^(1/3) + 2 (the rule of
// Bohren and Huffman for the Mie series, after W. J. Wiscombe, Appl. Opt. 19,
// 1505 (1980)) is enough, i.e. 16 for the default radius of one wavelength
// ("x = 2 Pi"), and 11 for half a wavelength; a warning is printed below it
// (see "plane_wave_current_sheet_2D_3D_common.pro"). In 3D, with one
// wavelength, n_max = 12 instead of 16 gives a relative L2 error of 2e-4 on E
// in the ball, and 14 gives 1e-5.
//
// Spherical PML: as in photonics tutorial P17, the PML stretches the radial
// coordinate beyond r_dom, "r_t = r_dom + s (r - r_dom)", with the equivalent
// materials "epsr = epsr_bg L" and "mur = L". At the sheet, "r_t = r" and the
// tangential fields in the PML are those of the outgoing wave in the
// background: the current above is unchanged. The outgoing field of the sheet
// is as strong as the plane wave: after a round trip in a PML of thickness d,
// it comes back attenuated by "exp(-2 k_bg sigma d)", about 2e-3 for the
// default PML (half a wavelength, sigma = 1), which bounds the accuracy: in
// 2D, with 60 elements per wavelength of order 2, the error on E is 3.5e-3
// with this PML, and 7e-6 with a PML of one wavelength (round trip about
// 4e-6), close to the reflection of the PML in both cases.
//
// 2D case ("dim = 2"). In the plane z = 0, for a plane wave whose wave vector
// and electric field are in the plane (H parallel to z), the unknown is the
// field "E = (Ex, Ey)" in the plane, with edge elements on triangles: the
// formulation below is unchanged, "curl E" being along z. The domain is a
// disk, the sheet a circle, and the PML the cylindrical PML of photonics
// tutorial P05, in the polar basis "L = r_t / (s r) e_r e_r + s r / r_t
// e_phi e_phi + s r_t / r e_z e_z" (permittivity in the plane, permeability
// along z). The VSWFs are replaced by the cylindrical harmonics: inside the
// circle, "H_z = H0 exp(i k1 . r) = H0 sum_n i^n J_n(k_bg r) exp(i n (phi -
// phi_k))" (Jacobi-Anger, with "phi_k" the direction of "k1", see photonics
// tutorial P03); outside, "sum_n c_n H_n(k_bg r) exp(i n phi)", with "H_n =
// J_n + i Y_n" the Hankel function of the first kind. The tangential electric
// field "E_phi", proportional to "d H_z / d r", is continuous across the
// circle, and "H_z" jumps by the current: "J_s = e_r /\ (H_out - H_inc) =
// -(H_z,out - H_z,inc) e_phi". With the Wronskian "J_n(x) Y_n'(x) - J_n'(x)
// Y_n(x) = 2 / (Pi x)", and "omega mu0 H0 = (k1 /\ E0) . z",
//
//   i omega mu0 J_s = -(2 / (Pi x)) ((k1 /\ E0) . z)
//     sum_n i^n exp(i n (phi - phi_k)) / H_n'(x) e_phi,
//
// for "-n_max <= n <= n_max", at "x = k_bg r_dom". Since "H_(-n) = (-1)^n
// H_n", the terms "n" and "-n" are grouped: the sum is "1 / H_0'(x) + 2
// sum_(n >= 1) i^n cos(n (phi - phi_k)) / H_n'(x)", with "H_0' = -H_1" and
// "H_n' = H_(n-1) - n H_n / x". The truncation rule above holds as well.
//
// In 2D, the surface term is integrated on line elements, against the test
// functions of the line elements, which must be the traces of those of the
// triangles.
//
// Weak formulation: as in photonics tutorial P12, find "E" such that
//
//   - (nu curl E, curl E')_Vol_Wav + k0^2 (epsr E, E')_Vol_Wav
//     + (i omega mu0 J_s, E')_Sur_Inc_Wav = 0
//
// for all test functions "E'". The surface term only involves the tangential
// components of "E'" on the sphere, defined with edge elements (photonics
// tutorial P11). The natural condition applies on the outer boundary of the
// PML (see photonics tutorial P05).
//
// Errors. Without scatterer, the relative L2 errors on "E" and "H" in the
// ball, against the plane wave, are computed in the PostProcessing.
//
// Scatterer. Optionally, a sphere (in 2D, a disk: a cylinder) of radius
// r_scat and permittivity epsr_scat is placed at the center of the ball. The
// current sheet does not change: it radiates the plane wave inside whatever the
// ball contains, and the field scattered by the object crosses the sheet (a
// fixed source, by superposition) into the PML. The unknown being the total
// field, no incident field multiplies the contrast of the object, unlike in the
// scattered field formulation of photonics tutorials P05 and P17. The
// extinction and absorption efficiencies follow from the field in the
// scatterer, as in P17:
//
//   Q_ext = k0^2 / k_bg Im[((epsr - epsr_bg) E, Conj[E_inc])_Scatterer]
//           / C_geo,
//   Q_abs = k0^2 / k_bg (Im[epsr] |E|^2, 1)_Scatterer / C_geo,
//
// with "E" the total field and "C_geo = Pi r_scat^2" (in 2D, "2 r_scat", the
// cross-sections being per unit length, as in P05), and "Q_sca = Q_ext -
// Q_abs". The scattering efficiency of P17, the power absorbed in the PMLs, is
// not available here: the PML also absorbs the outgoing wave of the sheet. The
// study "scatterer" of the driver compares these efficiencies, and the field
// along a line across the scatterer, with the Mie series, for the sphere of P17
// and the cylinder of P05, with the parameters of these tutorials.
//
// Starting point for other models. Problems where the incident field must be
// part of the unknown:
//  - nonlinear scatterers (Kerr effect, harmonic generation): the scattered
//    field formulation relies on the linearity of the problem;
//  - other incident fields known by their multipole expansion (focused or
//    Gaussian beams, vector beams, sums of plane waves): only the coefficients
//    of the current change;
//  - scatterers of any shape, or several of them, inside the sheet: only the
//    geometry changes, as in photonics tutorial P17;
//  - sheets of other shapes (a box around an elongated scatterer): the current
//    induced on a perfectly conducting body of the shape of the sheet, from an
//    exterior problem solved first (see above).

Include "plane_wave_current_sheet_2D_3D_common.pro";

Group {
  // Physical regions (with the tags of photonics tutorials P05 and P17):
  Scatterer  = Region[ 1 ]; // optional (empty without scatterer)
  Background = Region[ 2 ];
  Pml        = Region[ 3 ];
  Sheet      = Region[ 10 ];

  // Abstract regions:
  //  - "Vol_Wav": overall domain (including the PML)
  //  - "Vol_Phys_Wav": physical domain (without the PML), the ball
  //  - "Vol_Pml_Wav": PML
  //  - "Vol_Scat_Wav": scatterer (empty without scatterer)
  //  - "Sur_Inc_Wav": current sheet that creates the incident wave (as in
  //    photonics tutorial P12)
  Vol_Phys_Wav = Region[ {Scatterer, Background} ];
  Vol_Pml_Wav  = Region[ {Pml} ];
  Vol_Wav      = Region[ {Vol_Phys_Wav, Vol_Pml_Wav} ];
  Vol_Scat_Wav = Region[ {Scatterer} ];
  Sur_Inc_Wav  = Region[ {Sheet} ];
}

Function {
  I[] = Complex[0, 1];
  k0 = 2 * Pi / lambda0;
  k_bg = k0 * n_bg;
  om0 = cel * k0;

  // Materials: scalars in the physical domain, tensors in the PML, "epsr =
  // epsr_bg L" and "nu" the inverse of "L" (see above), with the projections
  // "P_r[] = e_r e_r" on the radial direction (in 2D, in the plane z = 0, where
  // "Z[] = 0") and "P_t[] = I - e_r e_r", inverted separately:
  epsr[ Background ] = epsr_bg;
  epsr[ Scatterer ] = Complex[epsr_scat_re, epsr_scat_im];
  nu[ Vol_Phys_Wav ] = 1;
  s_pml[] = Complex[1, pml_sigma];
  r[] = Norm[XYZ[]];
  P_r[] = SquDyadicProduct[XYZ[] / r[]];
  P_t[] = TensorDiag[1, 1, 1] - P_r[];
  r_t[] = r_dom + s_pml[] * (r[] - r_dom);
  If(dim == 3)
    // Spherical PML of photonics tutorial P17:
    epsr[ Vol_Pml_Wav ] = epsr_bg * (r_t[]^2 / (s_pml[] * r[]^2) * P_r[]
      + s_pml[] * P_t[]);
    nu[ Vol_Pml_Wav ] = s_pml[] * r[]^2 / r_t[]^2 * P_r[] + P_t[] / s_pml[];
  Else
    // Cylindrical PML of photonics tutorial P05, with "P_t" split into the
    // projections on "e_phi" (in the plane) and on "e_z":
    P_z[] = TensorDiag[0, 0, 1];
    P_phi[] = P_t[] - P_z[];
    epsr[ Vol_Pml_Wav ] = epsr_bg * (r_t[] / (s_pml[] * r[]) * P_r[]
      + s_pml[] * r[] / r_t[] * P_phi[] + s_pml[] * r_t[] / r[] * P_z[]);
    nu[ Vol_Pml_Wav ] = s_pml[] * r[] / r_t[] * P_r[]
      + r_t[] / (s_pml[] * r[]) * P_phi[] + r[] / (s_pml[] * r_t[]) * P_z[];
  EndIf

  // Plane wave of photonics tutorial P17: wave vector "k1", unit vector
  // "spol" normal to the plane of incidence (the plane containing "k1" and
  // the z-axis), amplitude "E0" of the electric field for the polarization
  // psi0 (0: p, 90 degrees: s), electric and magnetic fields:
  k1x = -k_bg * Sin[theta0] * Cos[phi0];
  k1y = -k_bg * Sin[theta0] * Sin[phi0];
  k1z = -k_bg * Cos[theta0];
  k1[] = Vector[k1x, k1y, k1z];
  spol[] = Vector[Sin[phi0], -Cos[phi0], 0];
  E0[] = -Cos[psi0] * (k1[] /\ spol[]) / k_bg - Sin[psi0] * spol[];
  E_inc[] = E0[] * Exp[I[] * k1[] * XYZ[]];
  H_inc[] = k1[] /\ E_inc[] / (om0 * mu0);

  x_dom = k_bg * r_dom;
  If(dim == 3)
    // Current sheet (see above): for each index "p", the indices "(n, m)"
    // (see photonics tutorial P17), the radial factors "h_n(x)" and
    // "dh_n(x)" at "x = k_bg r_dom", and the coefficients "a_p^h / h_n(x)"
    // and "a_p^e / dh_n(x)" of the current, with "a_p^h" and "a_p^e" those of
    // the plane wave (VSHs at the point "k1 / k_bg" of the unit sphere, and
    // "i^n = exp(i n Pi / 2)"):
    For p In {1 : p_max}
      n~{p} = Floor[Sqrt[p]];
      m~{p} = n~{p} * (n~{p} + 1) - p;
      h~{p}[] = Complex[JnSph[n~{p}, x_dom], YnSph[n~{p}, x_dom]];
      dh~{p}[] = Complex[JnSph[n~{p} - 1, x_dom], YnSph[n~{p} - 1, x_dom]]
        - n~{p} * h~{p}[] / x_dom;
      a_h~{p}[] = 4 * Pi * Complex[Cos[n~{p} * Pi / 2], Sin[n~{p} * Pi / 2]]
        * Conj[Xnm[n~{p}, m~{p}, k1x / k_bg, k1y / k_bg, k1z / k_bg]] * E0[];
      a_e~{p}[] = 4 * Pi
        * Complex[Cos[(n~{p} - 1) * Pi / 2], Sin[(n~{p} - 1) * Pi / 2]]
        * Conj[Znm[n~{p}, m~{p}, k1x / k_bg, k1y / k_bg, k1z / k_bg]] * E0[];
      coef_h~{p}[] = a_h~{p}[] / h~{p}[];
      coef_e~{p}[] = a_e~{p}[] / dh~{p}[];
    EndFor
    // These coefficients do not depend on the point: they are computed once,
    // in the runtime variables "$coef_h~{p}" and "$coef_e~{p}" (see the
    // Resolution), and not at each integration point of the sheet. The
    // partial sums of the current, with the VSHs at the point of the sheet:
    source_sum~{0}[] = Vector[0, 0, 0];
    For p In {1 : p_max}
      source_sum~{p}[] = source_sum~{p - 1}[]
        + $coef_h~{p} * Xnm[n~{p}, m~{p}, X[], Y[], Z[]]
        + $coef_e~{p} * Znm[n~{p}, m~{p}, X[], Y[], Z[]];
    EndFor
    // Source term "i omega mu0 J_s" of the weak formulation, as in photonics
    // tutorial P12:
    source_surf_tot[] = -I[] * k_bg / x_dom^2 * source_sum~{p_max}[];
  Else
    // Current sheet in 2D (see above): Hankel functions "H_n(x)" for "0 <= n
    // <= n_max + 1", their derivatives "H_n'(x)", and the partial sums of the
    // current, with the angle "phi[]" of the point of the circle, the angle
    // "phi_k" of the direction of "k1" (opposite to the direction phi0 from
    // which the wave comes), and the unit vector "e_phi[]":
    For n In {0 : n_max + 1}
      hc~{n}[] = Complex[Jn[n, x_dom], Yn[n, x_dom]];
    EndFor
    dhc~{0}[] = -hc~{1}[];
    For n In {1 : n_max}
      dhc~{n}[] = hc~{n - 1}[] - n * hc~{n}[] / x_dom;
    EndFor
    phi[] = Atan2[Y[], X[]];
    phi_k = phi0 + Pi;
    e_phi[] = Vector[-Sin[phi[]], Cos[phi[]], 0];
    source_sum~{0}[] = 1 / dhc~{0}[];
    For n In {1 : n_max}
      source_sum~{n}[] = source_sum~{n - 1}[]
        + 2 * Complex[Cos[n * Pi / 2], Sin[n * Pi / 2]]
        * Cos[n * (phi[] - phi_k)] / dhc~{n}[];
    EndFor
    source_surf_tot[] = -2 / (Pi * x_dom) * CompZ[k1[] /\ E0[]]
      * source_sum~{n_max}[] * e_phi[];
  EndIf

  // Normalization of the efficiencies (see "Scatterer" above): the
  // geometrical cross-section of the sphere, or, in 2D, the diameter of the
  // cylinder (cross-sections per unit length):
  C_geo = (dim == 3) ? Pi * r_scat^2 : 2 * r_scat;

  // Mean size "h" of the elements of the ball, for the convergence study of
  // the driver: the number of elements of the region "Background" (physical
  // tag 2), "GetNumElements[]{2}", gives their mean volume (area) "V", and "h"
  // is the edge of the regular tetrahedron (triangle) of that volume (area),
  // "V = h^3 / (6 Sqrt[2])" ("V = Sqrt[3] h^2 / 4"), as in photonics tutorial
  // P12 (where the elements are counted with "ElementVol[]", which is not
  // implemented for curved elements). The volume (area) of the region "$vol"
  // is a runtime variable (see the PostOperation):
  If(dim == 3)
    h_mesh[] = (6 * Sqrt[2] * $vol / GetNumElements[]{2})^(1 / 3);
  Else
    h_mesh[] = (4 * $vol / (Sqrt[3] * GetNumElements[]{2}))^(1 / 2);
  EndIf
}

// The current sheet is included in the support of the function space, so that
// "E" can be evaluated on its triangles (see photonics tutorial P12):
Group {
  Dom_Hcurl_E_Wav = Region[ {Vol_Wav, Sur_Inc_Wav} ];
}

FunctionSpace {
  // Hierarchical edge elements of photonics tutorial P11. On a curved mesh
  // ("geom_order" 2 or 3), these functions, defined on the reference element,
  // are mapped by the curved geometrical transformation: the order of the mesh
  // is a parameter of its own, independent of FE_order (see photonics tutorial
  // P13 and GetDP tutorial 11):
  { Name Hcurl_E_Wav; Type Form1;
    BasisFunction {
      { Name se; NameOfCoef ue; Function BF_HcurlLegendre; Order FE_order;
        Support Dom_Hcurl_E_Wav; Entity Auto; }
    }
  }
}

Formulation {
  // Weak formulation (see above), as in photonics tutorial P12 with the
  // current sheet on the sphere:
  { Name Maxwell_E; Type FemEquation;
    Quantity {
      { Name E; Type Local; NameOfSpace Hcurl_E_Wav; }
    }
    Equation {
      Integral { [ -nu[] * Dof{d E} , {d E} ];
        In Vol_Wav; }
      Integral { [ k0^2 * epsr[] * Dof{E} , {E} ];
        In Vol_Wav; }
      Integral { [ source_surf_tot[] , {E} ];
        In Sur_Inc_Wav; }
    }
  }
}

Resolution {
  { Name Wav;
    System {
      { Name Sys_Wav; NameOfFormulation Maxwell_E; Type Complex; }
    }
    Operation {
      // Coefficients of the current sheet in 3D (see the Function block), used
      // by the assembly and by the PostProcessing ("-solve" and "-pos" in the
      // same run). They are complex: they are evaluated once the complex
      // system is initialized ("InitSolution"); before, "Evaluate" would only
      // compute with real numbers:
      If(dim == 3)
        InitSolution[Sys_Wav];
        For p In {1 : p_max}
          Evaluate[ $coef_h~{p} = coef_h~{p}[], $coef_e~{p} = coef_e~{p}[] ];
        EndFor
      EndIf
      Generate[Sys_Wav]; Solve[Sys_Wav]; // SaveSolution[Sys_Wav];
    }
  }
}

// Fields, current of the sheet ("J_s", in A/m for a plane wave of 1 V/m), and
// relative L2 errors on "E" and "H" against the plane wave, computed with
// runtime variables as in photonics tutorial P01 (the region of integration is
// given in the PostOperation):
PostProcessing {
  { Name Wav; NameOfFormulation Maxwell_E;
    Quantity {
      { Name E; Value { Term { [ {E} ]; In Vol_Wav; } } }
      { Name H; Value { Term { [ -I[] / (om0 * mu0) * {d E} ];
            In Vol_Phys_Wav; } } }
      { Name E_inc; Value { Term { [ E_inc[] ]; In Vol_Phys_Wav; } } }
      { Name J_s; Value { Term { [ source_surf_tot[] / (I[] * om0 * mu0) ];
            In Sur_Inc_Wav; } } }

      { Name err_E_2; Value { Integral { [ SquNorm[{E} - E_inc[]] ];
            In Vol_Phys_Wav; } } }
      { Name ref_E_2; Value { Integral { [ SquNorm[E_inc[]] ];
            In Vol_Phys_Wav; } } }
      { Name err_H_2; Value { Integral {
            [ SquNorm[-I[] / (om0 * mu0) * {d E} - H_inc[]] ];
            In Vol_Phys_Wav; } } }
      { Name ref_H_2; Value { Integral { [ SquNorm[H_inc[]] ];
            In Vol_Phys_Wav; } } }
      { Name err_E; Value { Term { [ Sqrt[$err_E_2 / $ref_E_2] ];
            In Vol_Phys_Wav; } } }
      { Name err_H; Value { Term { [ Sqrt[$err_H_2 / $ref_H_2] ];
            In Vol_Phys_Wav; } } }

      // Efficiencies with the scatterer (see "Scatterer" above); "Q_sca" is a
      // combination of runtime variables, as the energy balance of photonics
      // tutorial P17 ("Type Global": evaluated once, see P17):
      { Name Q_ext; Value { Integral {
            [ k0^2 / k_bg * Im[(epsr[] - epsr_bg) * {E} * Conj[E_inc[]]]
              / C_geo ];
            In Vol_Scat_Wav; } } }
      { Name Q_abs; Value { Integral {
            [ k0^2 / k_bg * Im[epsr[]] * SquNorm[{E}] / C_geo ];
            In Vol_Scat_Wav; } } }
      { Name Q_sca; Value { Term { Type Global; [ $Q_ext - $Q_abs ];
            In Vol_Scat_Wav; } } }

      // Mesh size (see the Function block), from the elements of the ball
      // outside the scatterer (physical tag 2):
      { Name vol; Value { Integral { [ 1 ];
            In Background; } } }
      { Name h_mesh; Value { Term { [ h_mesh[] ];
            In Vol_Phys_Wav; } } }
    }
  }
}

// Cuts of the field in 3D, in the planes y = 0 and x = 0, just inside the
// sheet: number of points along each side, and half side:
npts_cut = 50;
c_cut = (1 - 1e-3) * r_dom;

PostOperation {
  { Name Map_and_Errors; NameOfPostProcessing Wav;
    Operation {
      // Fields (two steps per view, real and imaginary parts), and current of
      // the sheet:
      Print[ E_inc, OnElementsOf Vol_Phys_Wav, File "E_inc.pos" ];
      Print[ J_s, OnElementsOf Sur_Inc_Wav, File "J_s.pos" ];
      Print[ E, OnElementsOf Vol_Wav, File "E.pos" ];
      Print[ E, OnElementsOf Vol_Phys_Wav, File "E_in_domain.pos",
        Name "E in domain" ];
      If(dim == 3)
        Print[ E, OnPlane { {-c_cut, 0, -c_cut} {c_cut, 0, -c_cut}
                            {-c_cut, 0, c_cut} } {npts_cut, npts_cut},
          File "E_cut_y0.pos", Name "E_tot, cut y = 0" ];
        Print[ E, OnPlane { {0, -c_cut, -c_cut} {0, c_cut, -c_cut}
                            {0, -c_cut, c_cut} } {npts_cut, npts_cut},
          File "E_cut_x0.pos", Name "E_tot, cut x = 0" ];
      EndIf
      If(scatterer == 0)
        // Relative L2 errors on "E" and "H" in the ball, written to text
        // files and sent to the ONELAB GUI (see photonics tutorials P01 and
        // P12):
        Print[ err_E_2[Vol_Phys_Wav], OnGlobal, Format Table, File "",
          StoreInVariable $err_E_2 ];
        Print[ ref_E_2[Vol_Phys_Wav], OnGlobal, Format Table, File "",
          StoreInVariable $ref_E_2 ];
        Print[ err_H_2[Vol_Phys_Wav], OnGlobal, Format Table, File "",
          StoreInVariable $err_H_2 ];
        Print[ ref_H_2[Vol_Phys_Wav], OnGlobal, Format Table, File "",
          StoreInVariable $ref_H_2 ];
        Print[ err_E, OnPoint {0, 0, 0}, Format ValueOnly, File "err_E.txt",
          SendToServer "9Errors/0Relative L2 error on E (background)"{0},
          Color "MistyRose" ];
        Print[ err_H, OnPoint {0, 0, 0}, Format ValueOnly, File "err_H.txt",
          SendToServer "9Errors/1Relative L2 error on H (background)"{0},
          Color "MistyRose" ];
      Else
        // Efficiencies, written to text files and sent to the ONELAB GUI,
        // and total field along a line across the scatterer, slightly off
        // its center (as in photonics tutorial P17), for the comparison with
        // the Mie series in the driver (one line per point: coordinates,
        // then real and imaginary parts of the three components):
        Print[ Q_ext[Vol_Scat_Wav], OnGlobal, Format Table, File "Q_ext.txt",
          StoreInVariable $Q_ext,
          SendToServer "7Efficiencies/0Q_ext"{0}, Color "LightGreen" ];
        Print[ Q_abs[Vol_Scat_Wav], OnGlobal, Format Table, File "Q_abs.txt",
          StoreInVariable $Q_abs,
          SendToServer "7Efficiencies/1Q_abs"{0}, Color "LightGreen" ];
        Print[ Q_sca, OnPoint {0, 0, 0}, Format ValueOnly, File "Q_sca.txt",
          SendToServer "7Efficiencies/2Q_sca = Q_ext - Q_abs"{0},
          Color "LightGreen" ];
        z_line = (dim == 3) ? 0.1 * r_scat : 0;
        Print[ E, OnLine {{-0.95 * r_dom, 0.2 * r_scat, z_line}
            {0.95 * r_dom, 0.2 * r_scat, z_line}} {200}, Format Table,
          File "E_line.txt" ];
      EndIf

      // Mean size of the elements of the ball, for the driver (see the
      // Function block):
      Print[ vol[Background], OnGlobal, Format Table, File "",
        StoreInVariable $vol ];
      Print[ h_mesh, OnPoint {0, 0, 0}, Format ValueOnly, File "h.txt" ];
    }
  }
}
