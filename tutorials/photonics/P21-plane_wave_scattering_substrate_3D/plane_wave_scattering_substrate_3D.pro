// Photonics tutorial P21: scattering of a plane wave by a cube standing on a
// substrate, metallic (gold, the default) or dielectric, in 3D, with the
// scattered field formulation relative to the field of the bare substrate, in
// a domain truncated with Cartesian PMLs. This is the isolated counterpart of
// the crossed grating of photonics tutorial P14, as P09 is that of P10.
//
// Reference field. Without the cube, the plane wave of photonics tutorial P12
// (same angles theta0, phi0 and psi0) illuminates the plane interface z = 0
// between the superstrate (relative permittivity "epsr1 = epsr_super", index
// "n1 = n_super") and the substrate (relative permittivity "epsr2", possibly
// complex, index "n2 = Sqrt[epsr2]"): the field is the closed-form response of
// P12, "E1 = Ei + Er" (incident and reflected waves) above and "E2 = Et"
// (transmitted wave) below, with the Fresnel coefficients of P12. For a
// metal, the z component of the transmitted wave vector is almost imaginary,
// and the choice of P12 (negative imaginary part) makes the transmitted wave
// decay into the metal.
// Note: with a 1D layer between the cube and the substrate (e.g. a spacer),
// the reference field must be the response of the whole 1D system
// (superstrate, layer and substrate) to the plane wave, including the
// multiple reflections in the layer (the formulas of the layer of photonics
// tutorial P10, for each of the s and p components): "E1" above the layer,
// and the fields in the layer and in the substrate, instead of the Fresnel
// field of a single interface.
//
// Scattered field formulation. As in photonics tutorial P09 (in 2D) and P17
// (in 3D), with the reference field "E_ref" (E1 or E2), the scattered field
// "E_s" satisfies
//
//   - curl(nu curl E_s) + k0^2 epsr E_s + k0^2 (epsr - epsr1) E_ref = 0,
//
// the source being supported by the cube, which replaces the superstrate.
//
// Cartesian PMLs. Those of photonics tutorial P17 ("epsr = epsr_layer L",
// "mur = L", "L = diag(sy sz / sx, sx sz / sy, sx sy / sz)"), split at z = 0
// as in P09: each one continues the medium of its layer (the superstrate above
// z = 0, the substrate below). The PMLs along x and y absorb the scattered
// waves in the superstrate (and in a dielectric substrate) and, in both
// layers, the waves guided along the interface (for a metal, the surface
// plasmons launched by the cube, which travel micrometers along the
// interface; for a dielectric, nothing is guided by a single interface).
//
// Truncation of the substrate. Below a dielectric substrate, the scattered
// waves propagate down, and PMLs are needed ("FLAG_PML_BOTTOM = 1"). In a
// metal, the field decays by itself, over a length "lambda0 / (2 Pi Im[n2])"
// (about 30 nm for gold in the visible): after a few such lengths, a
// homogeneous Dirichlet condition (a perfect conductor) truncates the substrate
// ("FLAG_PML_BOTTOM = 0"), the error being the wave sent back by this mirror,
// attenuated by "exp(-2 h_subs |Im[k2z]|)" (6e-5 for 150 nm of gold at 600 nm).
// PMLs below a metal would also work (a PML is a change of coordinates, valid
// in any medium), but they bring almost nothing: the field is evanescent in
// the metal because of the negative real part of its permittivity (it would
// decay without losses), the complex stretching hardly increases this decay
// (it multiplies "k2z", almost imaginary, by "1 + i pml_sigma"), and it adds to
// it an oscillation of short wavelength, which the mesh must resolve as well
// (see the driver). The lateral PMLs of the substrate are kept in both cases.
// The choice is the user's: a Dirichlet condition below a dielectric
// substrate gives a wrong result (a reflecting bottom).
//
// Energy balance. With the reference field, the cross-sections of photonics
// tutorial P17 become, for a plane wave of unit amplitude (in the superstrate,
// lossless, of wavenumber "k_super = k0 n1"),
//
//   C_ext = k0^2 / k_super Im[((epsr - epsr1) E, Conj[E_ref])_Cube],
//   C_abs = k0^2 / k_super (Im[epsr] |E|^2, 1)_Cube,
//   C_sca = k0^2 / k_super (Im[epsr2] |E_s|^2, 1)_Substrate
//           + 1 / k_super (k0^2 Im[Conj[E_s] . (epsr E_s)]
//                     - Im[Conj[curl E_s] . (nu curl E_s)], 1)_PMLs,
//
// with the total field "E = E_ref + E_s". The scattering cross-section is the
// power carried away by the scattered field: absorbed in a lossy substrate (in
// the physical domain), or in the PMLs (radiated in the superstrate, or in
// the substrate below a dielectric, or carried by the surface plasmons, or
// absorbed by the metal in its lateral PMLs). The balance "C_ext = C_abs +
// C_sca" holds up to the integration errors (see photonics tutorial P03): it
// follows from the weak formulation tested with "Conj[E_s]" (the Dirichlet
// condition, where "E_s" vanishes, absorbs nothing), as in P09 and P17. In an
// absorbing medium, the extinction is not uniquely defined (the interference
// of "E_s" and "E_ref" in the metal, which the surface plasmons spread over
// micrometers, cannot be bounded by the domain); the cube lies in the
// lossless superstrate, where the volume definition above is unambiguous. The
// absorption of the reference field by the substrate, which exists without
// the cube, does not appear. Only the totals do not depend on the size of the
// domain: the split of "C_sca" between the substrate and the PMLs depends on
// where the PMLs begin (the surface plasmons are absorbed by the metal on
// their way). The efficiencies are "Q = C / a_cube^2".
//
// Two polarizations, one factorization: as in photonics tutorial P17.
//
// Starting point for other models. Particles on substrates in 3D, at any
// incidence:
//  - nanoparticle-on-mirror cavities (gap plasmons): a particle above the gold
//    substrate, with a gap;
//  - particles and defects on wafers, for optical inspection and dark-field
//    spectroscopy: oblique incidence, the scattering into the superstrate;
//  - nanoparticles on solar cells (light trapping): the power scattered into
//    the substrate, computed separately here;
//  - plasmonic sensing on substrates: tabulated permittivities of the particle
//    and the substrate.

Include "plane_wave_scattering_substrate_3D_common.pro";

Group {
  // Physical regions:
  Cube        = Region[ 1 ];
  Superstrate = Region[ 2 ];
  Substrate   = Region[ 3 ];
  PmlAbove    = Region[ 4 ];
  PmlBelow    = Region[ 5 ];
  BndBottom   = Region[ 10 ];

  // Abstract regions (see photonics tutorial P17):
  //  - "Vol_Above_Wav", "Vol_Below_Wav": physical domain above and below z = 0
  //  - "Sur_Dir_Wav": bottom of the domain, with the Dirichlet condition (a
  //    metallic substrate, "FLAG_PML_BOTTOM = 0"); empty below the PMLs of a
  //    dielectric substrate, whose outer boundary has the natural condition
  //    (see photonics tutorial P05)
  Vol_Above_Wav = Region[ {Cube, Superstrate} ];
  Vol_Below_Wav = Region[ {Substrate} ];
  Vol_Phys_Wav  = Region[ {Vol_Above_Wav, Vol_Below_Wav} ];
  Vol_Pml_Wav   = Region[ {PmlAbove, PmlBelow} ];
  Vol_Wav       = Region[ {Vol_Phys_Wav, Vol_Pml_Wav} ];
  Vol_Scat_Wav  = Region[ {Cube} ];
  Sur_Dir_Wav   = Region[ {} ];
  If(!FLAG_PML_BOTTOM)
    Sur_Dir_Wav += Region[ {BndBottom} ];
  EndIf
}

Function {
  I[] = Complex[0, 1];
  k0 = 2 * Pi / lambda0;
  k_super = k0 * n_super; // wavenumber in the superstrate

  // Materials: scalars in the physical domain, tensors in the PMLs (see
  // above), each with the permittivity of its layer:
  epsr1 = epsr_super;
  epsr2[] = Complex[epsr_subs_re, epsr_subs_im];
  epsr[ Cube ]        = Complex[epsr_cube_re, epsr_cube_im];
  epsr[ Superstrate ] = epsr1;
  epsr[ Substrate ]   = epsr2[];
  nu[ Vol_Phys_Wav ] = 1;
  s_pml[] = Complex[1, pml_sigma];
  sx[] = (Fabs[X[]] > x_dom) ? s_pml[] : 1;
  sy[] = (Fabs[Y[]] > x_dom) ? s_pml[] : 1;
  sz[] = (Z[] > z_dom || Z[] < -h_subs) ? s_pml[] : 1;
  L_pml[] = TensorDiag[sy[] * sz[] / sx[], sx[] * sz[] / sy[], sx[] * sy[] / sz[]];
  epsr[ PmlAbove ] = epsr1 * L_pml[];
  epsr[ PmlBelow ] = epsr2[] * L_pml[];
  nu[ Vol_Pml_Wav ] = TensorDiag[sx[] / (sy[] * sz[]), sy[] / (sx[] * sz[]),
    sz[] / (sx[] * sy[])];

  // Reference field of photonics tutorial P12 (see above), without the vacuum
  // constants: wave vectors of the incident, reflected and transmitted waves,
  // unit vector "spol" normal to the plane of incidence, and Fresnel
  // coefficients (for "E" in s polarization, for "H" in p polarization):
  k1x = -k_super * Sin[theta0] * Cos[phi0];
  k1y = -k_super * Sin[theta0] * Sin[phi0];
  k1z = -k_super * Cos[theta0];
  k2z[] = -Sqrt[k0^2 * epsr2[] - k1x^2 - k1y^2];
  k1[] = Vector[k1x, k1y, k1z];
  k1r[] = Vector[k1x, k1y, -k1z];
  k2[] = Vector[k1x, k1y, k2z[]];
  spol[] = Vector[Sin[phi0], -Cos[phi0], 0];
  rs[] = (k1z - k2z[]) / (k1z + k2z[]);
  ts[] = 2 * k1z / (k1z + k2z[]);
  rp[] = (k1z * epsr2[] - k2z[] * epsr1) / (k1z * epsr2[] + k2z[] * epsr1);
  tp[] = 2 * k1z * epsr2[] / (k1z * epsr2[] + k2z[] * epsr1);
  // s waves: "E" along "spol"; p waves: "H" along "spol", and "E" from Ampere's
  // law, "E = -k /\ H / (omega epsilon)" for each plane wave, normalized so
  // that the incident "E" has a unit amplitude (as "E_p" in P17):
  Eis[] = spol[] * Exp[I[] * k1[] * XYZ[]];
  Ers[] = rs[] * spol[] * Exp[I[] * k1r[] * XYZ[]];
  Ets[] = ts[] * spol[] * Exp[I[] * k2[] * XYZ[]];
  Eip[] = -(k1[] /\ spol[]) / k_super * Exp[I[] * k1[] * XYZ[]];
  Erp[] = -rp[] * (k1r[] /\ spol[]) / k_super * Exp[I[] * k1r[] * XYZ[]];
  Etp[] = -tp[] * n_super / (k0 * epsr2[]) * (k2[] /\ spol[])
    * Exp[I[] * k2[] * XYZ[]];
  // Polarization psi0 given by the runtime variable "$psi0" (see P17):
  E_ref[ Vol_Above_Wav ] = Cos[$psi0] * (Eip[] + Erp[])
    - Sin[$psi0] * (Eis[] + Ers[]);
  E_ref[ Vol_Below_Wav ] = Cos[$psi0] * Etp[] - Sin[$psi0] * Ets[];

  // Normalization of the efficiencies:
  C_geo = a_cube^2;
}

Constraint {
  // Homogeneous Dirichlet condition on the scattered field at the bottom of a
  // metallic substrate (see above):
  { Name Dirichlet;
    Case {
      { Region Sur_Dir_Wav; Value 0; }
    }
  }
}

Group {
  Dom_Hcurl_E_Wav = Region[ {Vol_Wav, Sur_Dir_Wav} ];
}

FunctionSpace {
  // Hierarchical edge elements of photonics tutorial P11 (see also P17):
  { Name Hcurl_E_Wav; Type Form1;
    BasisFunction {
      { Name se; NameOfCoef ue; Function BF_HcurlLegendre; Order FE_order;
        Support Dom_Hcurl_E_Wav; Entity Auto; }
    }
    Constraint {
      { NameOfCoef ue; EntityType Auto; NameOfConstraint Dirichlet; }
    }
  }
}

Formulation {
  // Scattered field formulation (see above), as in photonics tutorial P17:
  { Name Maxwell_E; Type FemEquation;
    Quantity {
      { Name E; Type Local; NameOfSpace Hcurl_E_Wav; }
    }
    Equation {
      Integral { [ -nu[] * Dof{d E} , {d E} ];
        In Vol_Wav; }
      Integral { [ k0^2 * epsr[] * Dof{E} , {E} ];
        In Vol_Wav; }
      Integral { [ k0^2 * (epsr[] - epsr1) * E_ref[] , {E} ];
        In Vol_Scat_Wav; }
    }
  }
}

Resolution {
  { Name Wav_polarizations;
    System {
      { Name Sys_Wav; NameOfFormulation Maxwell_E; Type Complex; }
    }
    Operation {
      // Two polarizations, one factorization (see photonics tutorial P17):
      Evaluate[ $psi0 = 0 ];
      Generate[Sys_Wav];
      Solve[Sys_Wav];
      PostOperation[Map_and_Cross_sections~{0}];
      Evaluate[ $psi0 = Pi / 2 ];
      GenerateRHS[Sys_Wav];
      SolveAgain[Sys_Wav];
      PostOperation[Map_and_Cross_sections~{1}];
    }
  }
}

PostProcessing {
  { Name Wav; NameOfFormulation Maxwell_E;
    Quantity {
      // The reference field, and hence the total field, are only defined in
      // the physical domain:
      { Name E_sca; Value { Local { [ {E} ]; In Vol_Wav; } } }
      { Name E_tot; Value { Local { [ {E} + E_ref[] ];
            In Vol_Phys_Wav; } } }
      { Name norm_E_tot; Value { Local { [ Norm[{E} + E_ref[]] ];
            In Vol_Phys_Wav; } } }
      // Efficiencies (see above); the scattering is split into its parts:
      // absorbed in the substrate, and absorbed in the PMLs of the superstrate
      // and of the substrate:
      { Name Q_ext; Value { Integral {
            [ k0^2 / k_super * Im[(epsr[] - epsr1) * ({E} + E_ref[])
                * Conj[E_ref[]]] / C_geo ];
            In Vol_Scat_Wav; } } }
      { Name Q_abs; Value { Integral {
            [ k0^2 / k_super * Im[epsr[]] * SquNorm[{E} + E_ref[]] / C_geo ];
            In Vol_Scat_Wav; } } }
      { Name Q_subs; Value { Integral {
            [ k0^2 / k_super * Im[epsr[]] * SquNorm[{E}] / C_geo ];
            In Vol_Below_Wav; } } }
      { Name Q_pml; Value { Integral {
            [ (k0^2 * Im[Conj[{E}] * (epsr[] * {E})]
               - Im[Conj[{d E}] * (nu[] * {d E})]) / k_super / C_geo ];
            In Vol_Pml_Wav; } } }
      { Name Q_sca; Value { Term { Type Global;
            [ $Q_subs + $Q_pml_super + $Q_pml_subs ]; In Vol_Wav; } } }
      { Name balance; Value { Term { Type Global;
            [ $Q_subs + $Q_pml_super + $Q_pml_subs + $Q_abs - $Q_ext ];
            In Vol_Wav; } } }
    }
  }
}

PostOperation {
  // Fields and efficiencies of each polarization:
  For pol In {0 : 1}
    If(pol == 0)
      name_pol = "p";
    Else
      name_pol = "s";
    EndIf
    { Name Map_and_Cross_sections~{pol}; NameOfPostProcessing Wav;
      Operation {
        // Total field in the physical domain (two steps in the view, real and
        // imaginary parts; use a cutting plane in Gmsh, e.g. the plane y = 0
        // through the cube):
        Print[ E_tot, OnElementsOf Vol_Phys_Wav,
          File StrCat["E_tot_", name_pol, ".pos"],
          Name StrCat["E_tot, ", name_pol, " polarization"] ];
        Print[ Q_ext[Vol_Scat_Wav], OnGlobal, Format Table,
          File StrCat["Q_ext_", name_pol, ".txt"], StoreInVariable $Q_ext,
          SendToServer StrCat["7Efficiencies/", name_pol, " polarization/0Q_ext"]{0},
          Color "LightGreen" ];
        Print[ Q_abs[Vol_Scat_Wav], OnGlobal, Format Table,
          File StrCat["Q_abs_", name_pol, ".txt"], StoreInVariable $Q_abs,
          SendToServer StrCat["7Efficiencies/", name_pol, " polarization/1Q_abs"]{0},
          Color "LightGreen" ];
        Print[ Q_subs[Vol_Below_Wav], OnGlobal, Format Table,
          File StrCat["Q_subs_", name_pol, ".txt"], StoreInVariable $Q_subs ];
        Print[ Q_pml[PmlAbove], OnGlobal, Format Table,
          File StrCat["Q_pml_super_", name_pol, ".txt"],
          StoreInVariable $Q_pml_super ];
        Print[ Q_pml[PmlBelow], OnGlobal, Format Table,
          File StrCat["Q_pml_subs_", name_pol, ".txt"], StoreInVariable $Q_pml_subs ];
        Print[ Q_sca, OnPoint {0, 0, 0}, Format ValueOnly,
          File StrCat["Q_sca_", name_pol, ".txt"],
          SendToServer StrCat["7Efficiencies/", name_pol, " polarization/2Q_sca"]{0},
          Color "LightGreen" ];
        Print[ balance, OnPoint {0, 0, 0}, Format ValueOnly,
          File StrCat["balance_", name_pol, ".txt"],
          SendToServer StrCat["7Efficiencies/", name_pol,
            " polarization/3Q_sca + Q_abs - Q_ext"]{0},
          Color "MistyRose" ];
      }
    }
  EndFor
}

// Options used when the model is run from the ONELAB GUI: "-solve" alone, the
// PostOperations being called by the Resolution:
DefineConstant[
  C_ = {"-solve", Name "GetDP/9ComputeCommand", Visible 1},
  P_ = {"", Name "GetDP/2PostOperationChoices", Visible 0}
];
