// Photonics tutorial P12: a 3D plane wave on a plane interface, computed in a
// bi-periodic unit cell truncated with PMLs along z: photonics tutorial P01 in
// 3D. The answer is known in closed form (Fresnel coefficients), but the
// whole 3D machinery is exercised: edge elements, Bloch conditions in two
// directions, PMLs, Poynting balance.
//
// Vector wave equation. As in photonics tutorial P11, where it is introduced
// together with the edge elements (Form1) that discretize "E", the electric
// field satisfies
//
//   - curl(mur^-1 curl E) + k0^2 epsr E = 0,
//
// with the time convention exp(-i omega t) of the photonics tutorials, and the
// magnetic field follows from Faraday's law, "H = curl E / (i omega mu0 mur)".
// Here the permittivity and permeability depend on the medium (the interface,
// and the PMLs below), and the wave is injected by a source.
//
// Incident plane wave. The plane wave comes from the superstrate (z > 0), of
// index "n1", in the direction of spherical angles (theta0, phi0): its wave
// vector is
//
//   k1 = -k0 n1 (sin(theta0) cos(phi0), sin(theta0) sin(phi0), cos(theta0)),
//
// i.e. the angles give the direction from which the wave comes. The plane of
// incidence contains the z-axis and "k1". The incident field is split into its
// "s" part ("senkrecht", E perpendicular to the plane of incidence) and its "p"
// part (E parallel to the plane of incidence, i.e. H perpendicular to it). The
// reflected and transmitted waves keep the polarization of each part, with the
// scalar Fresnel coefficients of photonics tutorial P01 written with the z
// components of the wave vectors (see the Function block). A linear
// polarization is a combination of "p" and "s" with the angle psi0 (psi0 = 0:
// p; psi0 = 90 degrees: s); a circular polarization is a combination with a
// factor +/- i (a phase shift of a quarter period).
//
// Bloch conditions. The interface is invariant along x and y: the incident,
// reflected and transmitted waves share the same components "(k1x, k1y)" of
// their wave vectors. The problem is restricted to a square cell of side
// "period" with the Bloch conditions of photonics tutorial P06, here with the
// phase shifts "exp(i k1x period)" and "exp(i k1y period)" imposed by the
// incident wave. The period is arbitrary: it is chosen smaller than the
// wavelength, so that no diffraction order other than the specular one exists
// (diffraction by periodic structures: photonics tutorials P10 in 2D and P14 in
// 3D).
//
// Total field formulation. As in photonics tutorial P01, the unknown is the
// total field, and the incident wave enters through a surface source: a
// current sheet on the interface between the superstrate and the upper PML
// (see below and the Formulation). Below the sheet, the field is "Ei + Er" in
// the superstrate and "Et" in the substrate; above it, only waves going up
// exist, which are absorbed by the PML. The incident wave itself never enters
// a PML (see photonics tutorial P05). In P01, the surface source comes from
// the outgoing condition applied to "u - ui" on the boundary through which
// the incident wave enters, "dx u = -i k_bg u + 2 i k_bg ui": its factor 2 is
// found again in the current of the sheet (see below).
//
// Current of the sheet. The sheet is a surface density of electric current
// "J_s" on the plane "Sur_Inc_Wav", in the medium of the superstrate (which
// the PML continues without reflection). Across such a sheet, the tangential
// components of "E" are continuous, and those of "H" jump by the current,
// "z /\ (H_above - H_below) = J_s" (R. F. Harrington, "Time-Harmonic
// Electromagnetic Fields", McGraw-Hill, 1961, sec. 4-12, "Plane current
// sheets", with the time convention exp(j omega t)). A current with the phase
// "exp(i (k1x x + k1y y))" of the incident wave radiates two plane waves with
// the same tangential "E", one on each side, going away from the sheet: below,
// a wave of wave vector "k1"; above, its mirror image, of wave vector
// "(k1x, k1y, -k1z)", whose tangential "H" is opposite. For the wave below to
// be the incident wave, the tangential "H" must be "Hi" below the sheet and
// "-Hi" above it, hence the current
//
//   J_s = -2 z /\ Hi   (on Sur_Inc_Wav).
//
// The factor 2 comes, as in photonics tutorial P01, from the outgoing wave
// condition: above the sheet, the wave it radiates goes up, away from it,
// instead of continuing the incident wave (which would have the same "H" on
// both sides, hence no jump and no current). This current enters the weak
// formulation through the jump of "z /\ curl E = i omega mu0 z /\ H" across
// the sheet (see the Formulation). The waves coming from below (the reflected
// wave "Er") cross the sheet unaffected: the sheet is virtual, it has no
// permittivity or conductivity, and its current is imposed, independent of
// the field (a source term in the Formulation, without "Dof"). The source is
// also called a "virtual antenna" in the sense that it adds a field, it does
// not change the medium. (A "physical antenna" or sheet, of surface
// conductivity "sigma_s" for instance, would also carry the induced current
// "sigma_s E", a term with "Dof", and would reflect part of the waves.)
//
// Starting point for other models. Bi-periodic structures in 3D, at any
// incidence and polarization (linear or circular):
//  - unit cells with a scatterer (crossed gratings, metasurfaces): this is
//    photonics tutorial P14, a cube on the substrate;
//  - multilayer stacks at oblique incidence (thin-film filters): more layers in
//    the .geo, compared with the transfer matrix;
//  - anisotropic layers (liquid crystals, birefringent films): a tensor
//    permittivity;
//  - geometrically chiral unit cells (circular dichroism of metasurfaces): the
//    circular polarizations are already available.

Include "plane_wave_biperiodic_3D_common.pro";

Group {
  // Physical regions:
  PmlBelow    = Region[ 1 ];
  Substrate   = Region[ 2 ];
  Superstrate = Region[ 3 ];
  PmlAbove    = Region[ 4 ];
  BndXm       = Region[ 101 ];
  BndXp       = Region[ 102 ];
  BndYm       = Region[ 201 ];
  BndYp       = Region[ 202 ];
  BndTop      = Region[ 301 ];
  BndBottom   = Region[ 302 ];

  // Abstract regions:
  //  - "Vol_Wav": overall domain
  //  - "Vol_Phys_Wav": physical domain (without the PMLs)
  //  - "Vol_Pml_Wav": PMLs
  //  - "Sur_Bloch_*_Wav": lateral faces linked by the Bloch conditions
  //  - "Sur_Inc_Wav": current sheet through which the incident wave enters
  Vol_Phys_Wav = Region[ {Substrate, Superstrate} ];
  Vol_Pml_Wav  = Region[ {PmlBelow, PmlAbove} ];
  Vol_Wav      = Region[ {Vol_Phys_Wav, Vol_Pml_Wav} ];
  Sur_Bloch_Xm_Wav = Region[ {BndXm} ];
  Sur_Bloch_Xp_Wav = Region[ {BndXp} ];
  Sur_Bloch_Ym_Wav = Region[ {BndYm} ];
  Sur_Bloch_Yp_Wav = Region[ {BndYp} ];
  Sur_Inc_Wav  = Region[ {BndTop} ];
}

Function {
  I[] = Complex[0, 1];
  k0  = 2 * Pi / lambda0;
  om0 = cel * k0;

  epsr1[] = Complex[epsr_super, 0];
  epsr2[] = Complex[epsr_subs_re, epsr_subs_im];
  n1[] = Sqrt[epsr1[]];
  n1 = Sqrt[epsr_super];

  // Materials, and PMLs of photonics tutorial P05 in their 3D form: the
  // stretching "s = 1 + i sigma" of the coordinate z turns each medium of
  // relative permittivity "epsr" into a medium of tensors "epsr L" and "mur =
  // L", with "L = diag(s, s, 1 / s)". "nu" is the inverse of "mur":
  sz[] = Complex[1, pml_sigma];
  epsr[ Superstrate ] = epsr1[];
  epsr[ Substrate ]   = epsr2[];
  epsr[ PmlAbove ]    = epsr1[] * TensorDiag[sz[], sz[], 1 / sz[]];
  epsr[ PmlBelow ]    = epsr2[] * TensorDiag[sz[], sz[], 1 / sz[]];
  nu[ Vol_Phys_Wav ]  = 1;
  nu[ Vol_Pml_Wav ]   = TensorDiag[1 / sz[], 1 / sz[], sz[]];

  // Wave vectors of the incident, reflected and transmitted waves (see above).
  // The z component of the transmitted wave vector is the square root with a
  // negative real part (the wave goes down), and a negative imaginary part in a
  // lossy substrate (the wave decays as z decreases):
  k1x[] = -k0 * n1[] * Sin[theta0] * Cos[phi0];
  k1y[] = -k0 * n1[] * Sin[theta0] * Sin[phi0];
  k1z[] = -k0 * n1[] * Cos[theta0];
  k2x[] = k1x[];
  k2y[] = k1y[];
  k2z[] = -Sqrt[k0^2 * epsr2[] - k1x[]^2 - k1y[]^2];
  k1[]  = Vector[k1x[], k1y[], k1z[]];
  k2[]  = Vector[k2x[], k2y[], k2z[]];
  k1r[] = Vector[k1x[], k1y[], -k1z[]];

  // Unit vector perpendicular to the plane of incidence, shared by the three
  // waves:
  spol[] = Vector[Sin[phi0], -Cos[phi0], 0];

  // Fresnel coefficients (see photonics tutorial P01), for "E" in s
  // polarization and for "H" in p polarization (the field perpendicular to the
  // plane of incidence in both cases):
  rs[] = (k1z[] - k2z[]) / (k1z[] + k2z[]);
  ts[] = 2 * k1z[] / (k1z[] + k2z[]);
  rp[] = (k1z[] * epsr2[] - k2z[] * epsr1[]) / (k1z[] * epsr2[] + k2z[] * epsr1[]);
  tp[] = 2 * k1z[] * epsr2[] / (k1z[] * epsr2[] + k2z[] * epsr1[]);

  // s polarization: "E" along "spol", of unit amplitude for the incident wave:
  AmplEis[] = spol[];
  AmplErs[] = rs[] * spol[];
  AmplEts[] = ts[] * spol[];
  // p polarization: "H" along "spol", with the amplitude that gives an
  // incident "E" of unit amplitude:
  AmplHis[] = Sqrt[ep0 * epsr1[] / mu0] * spol[];
  AmplHrs[] = Sqrt[ep0 * epsr1[] / mu0] * rp[] * spol[];
  AmplHts[] = Sqrt[ep0 * epsr1[] / mu0] * tp[] * spol[];

  // The fields, with the plane wave phase factors:
  Eis[] = AmplEis[] * Exp[I[] * k1[]  * XYZ[]];
  Ers[] = AmplErs[] * Exp[I[] * k1r[] * XYZ[]];
  Ets[] = AmplEts[] * Exp[I[] * k2[]  * XYZ[]];
  His[] = AmplHis[] * Exp[I[] * k1[]  * XYZ[]];
  Hrs[] = AmplHrs[] * Exp[I[] * k1r[] * XYZ[]];
  Hts[] = AmplHts[] * Exp[I[] * k2[]  * XYZ[]];

  // The electric fields of the p polarization, from Ampere's law "curl H = -i
  // omega epsilon E" applied to each plane wave ("curl" becomes "i k /\"):
  Eip[] = -1 / (om0 * ep0 * epsr1[]) * k1[]  /\ His[];
  Erp[] = -1 / (om0 * ep0 * epsr1[]) * k1r[] /\ Hrs[];
  Etp[] = -1 / (om0 * ep0 * epsr2[]) * k2[]  /\ Hts[];

  // The incident field, of amplitude Ae, as a combination of the s and p
  // parts, and the corresponding reflected and transmitted fields:
  //  - circular polarization: the "p" and "s" parts have the same amplitude,
  //    and a phase shift of a quarter period. "FLAG_LRCIRC = +1 or -1" selects
  //    the handedness. The factor "Sign[k1z]" defines the handedness with
  //    respect to the fixed z-axis: the sense of rotation of the field about z
  //    remains the same if the plane wave comes from below (k1z > 0), whereas
  //    its helicity (the sense of rotation about the wave vector) changes. Here
  //    the wave comes from above, "Sign[k1z] = -1", and "FLAG_LRCIRC = 1" gives
  //    a field that rotates clockwise for an observer facing the incoming wave,
  //    i.e. a right-handed polarization in the convention of Born and Wolf;
  //  - linear polarization: "cos(psi0) Ep - sin(psi0) Es".
  Ae = 1;
  If(FLAG_CIRCPOL == 1)
    Ei[] = Ae / Sqrt[2] * (Sign[k1z[]] * Eip[] + FLAG_LRCIRC * I[] * Eis[]);
    Er[] = Ae / Sqrt[2] * (Sign[k1z[]] * Erp[] + FLAG_LRCIRC * I[] * Ers[]);
    Et[] = Ae / Sqrt[2] * (Sign[k1z[]] * Etp[] + FLAG_LRCIRC * I[] * Ets[]);
  Else
    Ei[] = Ae * (Cos[psi0] * Eip[] - Sin[psi0] * Eis[]);
    Er[] = Ae * (Cos[psi0] * Erp[] - Sin[psi0] * Ers[]);
    Et[] = Ae * (Cos[psi0] * Etp[] - Sin[psi0] * Ets[]);
  EndIf

  // The corresponding magnetic fields, from Faraday's law:
  Hi[] = 1 / (om0 * mu0) * k1[]  /\ Ei[];
  Hr[] = 1 / (om0 * mu0) * k1r[] /\ Er[];
  Ht[] = 1 / (om0 * mu0) * k2[]  /\ Et[];

  // Analytical fields, by parts (not defined in the PMLs):
  Eana[ Superstrate ] = Ei[] + Er[];
  Eana[ Substrate ]   = Et[];
  Hana[ Superstrate ] = Hi[] + Hr[];
  Hana[ Substrate ]   = Ht[];

  // Curl of the incident field ("curl E = i k /\ E" for a plane wave), used to
  // compute the magnetic field of the reflected wave:
  curl_Ei[] = I[] * k1[] /\ Ei[];

  // Surface source "f" of the current sheet that creates the incident wave (see
  // the header and the Formulation):
  source_surf_tot[] = -2 * I[] * om0 * mu0 * Vector[0, 0, 1] /\ Hi[];

  // Bloch phase shifts over one period (see photonics tutorial P06):
  bloch_phase_x[] = Exp[I[] * k1x[] * period];
  bloch_phase_y[] = Exp[I[] * k1y[] * period];

  // Analytical energy balance (see the PostProcessing). The power reflectances
  // of the s and p parts are "|rs|^2" and "|rp|^2" (the reflected wave
  // propagates in the same medium as the incident one), and the two parts do
  // not interfere in the power (they are orthogonal):
  If(FLAG_CIRCPOL == 1)
    R_ana[] = (SquNorm[rp[]] + SquNorm[rs[]]) / 2;
  Else
    R_ana[] = Cos[psi0]^2 * SquNorm[rp[]] + Sin[psi0]^2 * SquNorm[rs[]];
  EndIf
  // The power "1 - R" crosses the interface z = 0; in a lossy substrate, it
  // decays as "exp(-2 Im[k2z] z)" (with "Im[k2z] <= 0" and "z < 0"): the
  // power that reaches the lower PML is the transmittance "T", the rest is
  // absorbed in the substrate:
  T_ana[] = (1 - R_ana[]) * Exp[2 * Im[k2z[]] * h_subs];
  A_ana[] = 1 - R_ana[] - T_ana[];
}

Constraint {
  // Bloch conditions in x and y, as in photonics tutorial P06. The edges along
  // the vertical sides of the cell belong to two linked faces: GetDP resolves
  // these chains of links, as for the corners in P06.
  { Name Bloch;
    Case {
      { Region Sur_Bloch_Xp_Wav; Type LinkCplx; RegionRef Sur_Bloch_Xm_Wav;
        Coefficient bloch_phase_x[]; Function Vector[X[] - period, Y[], Z[]]; }
      { Region Sur_Bloch_Yp_Wav; Type LinkCplx; RegionRef Sur_Bloch_Ym_Wav;
        Coefficient bloch_phase_y[]; Function Vector[X[], Y[] - period, Z[]]; }
    }
  }
}

Group {
  Dom_Hcurl_E_Wav = Region[ {Vol_Wav, Sur_Inc_Wav} ];
}

FunctionSpace {
  // Hierarchical edge elements of photonics tutorial P11 (orders 0 to 3), here
  // with Bloch conditions.
  //
  // The Bloch conditions apply to the degrees of freedom of the edges and of
  // the facets of the linked faces. The facet functions require links of
  // facets that account for the orientation of the facets on both sides.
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
  // Weak formulation: as in photonics tutorial P11 (multiplying the vector wave
  // equation by a test function "E'" and integrating by parts), with the
  // materials and the source: find "E" such that
  //
  //   - (nu curl E, curl E')_Vol_Wav + k0^2 (epsr E, E')_Vol_Wav
  //     + (f, E')_Sur_Inc_Wav = 0
  //
  // for all test functions "E'". The boundary terms vanish on the lateral faces
  // (Bloch conditions, as in photonics tutorial P02) and on the outer faces of
  // the PMLs (natural condition, where the field has been damped, see photonics
  // tutorial P05).
  //
  // The surface source "f = i omega mu0 J_s = -2 i omega mu0 z /\ Hi" is the 3D
  // counterpart of the surface source of photonics tutorials P01 and P10: it is
  // the term created by the sheet of electric current "J_s = -2 z /\ Hi" on
  // "Sur_Inc_Wav" (see the header). Integrating by parts on each side of the
  // sheet, the two boundary terms add up to the jump (above minus below) of "z
  // /\ curl E = i omega mu0 z /\ H", i.e. to "i omega mu0 J_s". Such a sheet
  // radiates the same field on both sides, going away from it: below, the
  // incident wave "Ei" (the factor 2 makes the jump of the tangential magnetic
  // field across the sheet equal to the current); above, its mirror image,
  // going up into the PML.
  { Name Maxwell_E; Type FemEquation;
    Quantity {
      { Name E; Type Local; NameOfSpace Hcurl_Bloch_E_Wav; }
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
      Generate[Sys_Wav]; Solve[Sys_Wav]; // SaveSolution[Sys_Wav];
    }
  }
}

// Poynting balance. The time-averaged Poynting vector is "S = Re[E /\
// conj(H)] / 2", with "H = curl E / (i omega mu0)" outside the PMLs. The power
// of the incident wave through the section of the cell (area "period^2") is
// "P_inc = n1 / (2 Z0) cos(theta0) period^2" (for "Ae = 1", with "Z0 =
// Sqrt[mu0 / ep0]"). As in photonics tutorial P01, the reflectance R, the
// transmittance T and the absorbance A are powers normalized by "P_inc", and
// "R + T + A = 1". Normalized, "mu0" and "ep0" disappear, as "omega mu0 / Z0 =
// omega ep0 Z0 = k0":
//
//  - R: flux of the reflected field "Er = E - Ei" through a horizontal plane
//    of the superstrate. On the edge elements of a surface, GetDP only knows
//    the tangential components of "E" (see photonics tutorial P11), hence not
//    "H", which involves the derivatives of "E" across the surface (as the
//    normal derivative in photonics tutorial P05): the flux is computed instead
//    as the average over the volume of the superstrate, where it does not
//    depend on z (lossless medium, single plane wave):
//
//      R = - 1 / (k0 n1 cos(theta0) period^2 h_super)
//            (Im[(Er /\ conj(curl Er)) . z], 1)_Superstrate;
//
//  - A and T: power absorbed in the substrate, and in the lower PML (which
//    absorbs all the power that reaches it, see photonics tutorial P05):
//
//      k0 / (n1 cos(theta0) period^2)
//        (Im[conj(E) . (epsr E)] - Im[conj(curl E) . (nu curl E)] / k0^2, 1)
//
//    (the 3D counterpart of the absorption of photonics tutorial P05, with "nu
//    = 1 / mur" and "curl E" in place of "xi" and "grad u"; outside the PMLs,
//    "nu = 1" and the second term vanishes).
//
// The analytical values (Fresnel) are defined in the Function block.
PostProcessing {
  { Name Wav; NameOfFormulation Maxwell_E;
    Quantity {
      { Name E; Value { Term { [ {E} ]; In Vol_Wav; } } }
      { Name H; Value { Term { [ -I[] / (om0 * mu0) * {d E} ];
            In Vol_Phys_Wav; } } }
      { Name E_ana; Value { Term { [ Eana[] ]; In Vol_Phys_Wav; } } }
      { Name H_ana; Value { Term { [ Hana[] ]; In Vol_Phys_Wav; } } }

      { Name R; Value { Integral {
            [ -CompZ[ Im[ ({E} - Ei[]) /\ Conj[{d E} - curl_Ei[]] ] ]
              / (k0 * n1 * Cos[theta0] * period^2 * h_super) ];
            In Superstrate; } } }
      { Name A; Value { Integral {
            [ k0 / (n1 * Cos[theta0] * period^2)
              * (Im[ Conj[{E}] * (epsr[] * {E}) ]
                 - Im[ Conj[{d E}] * (nu[] * {d E}) ] / k0^2) ];
            In Substrate; } } }
      { Name T; Value { Integral {
            [ k0 / (n1 * Cos[theta0] * period^2)
              * (Im[ Conj[{E}] * (epsr[] * {E}) ]
                 - Im[ Conj[{d E}] * (nu[] * {d E}) ] / k0^2) ];
            In PmlBelow; } } }
      // The analytical values are constants, evaluated at any point:
      { Name R_ana; Value { Term { [ R_ana[] ]; In Vol_Phys_Wav; } } }
      { Name T_ana; Value { Term { [ T_ana[] ]; In Vol_Phys_Wav; } } }
      { Name A_ana; Value { Term { [ A_ana[] ]; In Vol_Phys_Wav; } } }

      // Relative L2 errors on "E" and "H", computed with runtime variables as
      // in photonics tutorial P01 (the region of integration is given in the
      // PostOperation):
      { Name err_E_2; Value { Integral { [ SquNorm[{E} - Eana[]] ];
            In Vol_Phys_Wav; } } }
      { Name ref_E_2; Value { Integral { [ SquNorm[Eana[]] ];
            In Vol_Phys_Wav; } } }
      { Name err_H_2; Value { Integral {
            [ SquNorm[-I[] / (om0 * mu0) * {d E} - Hana[]] ];
            In Vol_Phys_Wav; } } }
      { Name ref_H_2; Value { Integral { [ SquNorm[Hana[]] ];
            In Vol_Phys_Wav; } } }
      { Name err_E; Value { Term { [ Sqrt[$err_E_2 / $ref_E_2] ];
            In Vol_Phys_Wav; } } }
      { Name err_H; Value { Term { [ Sqrt[$err_H_2 / $ref_H_2] ];
            In Vol_Phys_Wav; } } }
      // Mesh size "h" in the substrate, for the convergence study of the
      // driver: the number of tetrahedra, counted as in photonics tutorial
      // P01, gives their mean volume "V", and "h" is the edge of the regular
      // tetrahedron of that volume ("V = h^3 / (6 Sqrt[2])"). In this small
      // cell, the elements do not follow the size "lc_subs" prescribed in the
      // .geo file: on the coarse meshes, they are constrained by the period.
      { Name nb_elem_subs; Value { Integral { [ 1 / ElementVol[] ];
            In Vol_Phys_Wav; } } }
      { Name h_mesh; Value { Term {
            [ (6 * Sqrt[2] * period^2 * h_subs / $nb_elem_subs)^(1 / 3) ];
            In Vol_Phys_Wav; } } }
      { Name sum_RTA; Value { Term { [ $R + $T + $Abs ];
            In Vol_Phys_Wav; } } }
    }
  }
}

PostOperation {
  { Name Map_and_Energy; NameOfPostProcessing Wav;
    Operation {
      // Fields (two steps per view, real and imaginary parts):
      Print[ E, OnElementsOf Vol_Wav, File "E.pos" ];
      Print[ E, OnElementsOf Vol_Phys_Wav, File "E_domain.pos", Name "E_domain" ];
      Print[ E_ana, OnElementsOf Vol_Phys_Wav, File "E_ana.pos" ];

      // Poynting balance, written to text files and sent to the ONELAB GUI
      // (see photonics tutorial P01). The constants (analytical values, sum)
      // are evaluated at the center of the interface, and printed with "Format
      // ValueOnly" (see photonics tutorial P03):
      Print[ R[Superstrate], OnGlobal, Format Table, File "R.txt",
        StoreInVariable $R,
        SendToServer "7Efficiencies/0R (FEM)"{0}, Color "LightGreen" ];
      Print[ T[PmlBelow], OnGlobal, Format Table, File "T.txt",
        StoreInVariable $T,
        SendToServer "7Efficiencies/1T (FEM)"{0}, Color "LightGreen" ];
      // ("$A", "$B" and "$C" are reserved: they are the parameters of "OnGrid",
      // see photonics tutorial P03)
      Print[ A[Substrate], OnGlobal, Format Table, File "A.txt",
        StoreInVariable $Abs,
        SendToServer "7Efficiencies/2A (FEM)"{0}, Color "LightGreen" ];
      Print[ sum_RTA, OnPoint {0, 0, 0}, Format ValueOnly, File "sum_RTA.txt",
        SendToServer "7Efficiencies/3R + T + A (FEM)"{0}, Color "MistyRose" ];
      Print[ R_ana, OnPoint {0, 0, 0}, Format ValueOnly, File "R_ana.txt",
        SendToServer "7Efficiencies/4R (Fresnel)"{0}, Color "Ivory" ];
      Print[ T_ana, OnPoint {0, 0, 0}, Format ValueOnly, File "T_ana.txt",
        SendToServer "7Efficiencies/5T (Fresnel)"{0}, Color "Ivory" ];
      Print[ A_ana, OnPoint {0, 0, 0}, Format ValueOnly, File "A_ana.txt",
        SendToServer "7Efficiencies/6A (Fresnel)"{0}, Color "Ivory" ];

      // Relative L2 errors on "E" and "H" in the substrate only, where the mesh
      // is uniform (see the .geo file), so that their convergence can be
      // studied as a function of its size "h" (see the driver):
      Print[ err_E_2[Substrate], OnGlobal, Format Table, File "",
        StoreInVariable $err_E_2 ];
      Print[ ref_E_2[Substrate], OnGlobal, Format Table, File "",
        StoreInVariable $ref_E_2 ];
      Print[ err_H_2[Substrate], OnGlobal, Format Table, File "",
        StoreInVariable $err_H_2 ];
      Print[ ref_H_2[Substrate], OnGlobal, Format Table, File "",
        StoreInVariable $ref_H_2 ];
      Print[ err_E, OnPoint {0, 0, 0}, Format ValueOnly, File "err_E.txt",
        SendToServer "9Errors/0Relative L2 error on E (substrate)"{0},
        Color "MistyRose" ];
      Print[ err_H, OnPoint {0, 0, 0}, Format ValueOnly, File "err_H.txt",
        SendToServer "9Errors/1Relative L2 error on H (substrate)"{0},
        Color "MistyRose" ];

      // Mesh size "h" in the substrate, for the driver (see the
      // PostProcessing):
      Print[ nb_elem_subs[Substrate], OnGlobal, Format Table, File "",
        StoreInVariable $nb_elem_subs ];
      Print[ h_mesh, OnPoint {0, 0, 0}, Format ValueOnly, File "h.txt" ];
    }
  }
}
