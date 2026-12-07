// Photonics tutorial P20: field radiated by an electric dipole near one, two or
// three spheres in 3D (the sphere of photonics tutorial P17, a dimer or an
// L-shaped trimer), in a domain truncated with PMLs (Cartesian or spherical,
// see P17), computed with the total and the scattered field formulations, as
// for the point source of photonics tutorial P07 in 2D: dyadic Green
// function, and local density of optical states (LDOS) at the dipole.
//
// See photonics tutorial P07 for the two formulations and the emitted power in
// 2D, and P17 for the spheres, the PMLs and the far field.
//
// Dyadic Green function. With the sign convention of the series, the field
// radiated in the background by the source "p delta(r - r_src)",
// solution of "curl curl E - k_bg^2 E = p delta(r - r_src)" (i.e. the weak
// form "-(curl E, curl E') + k_bg^2 (E, E') + (p delta, E') = 0"), is "E = G
// p", with the dyadic Green function of the background
//
//   G(r, r_src) = (I + grad grad / k_bg^2) exp(i k_bg R) / (4 Pi R),
//
// where "R = |r - r_src|", "k_bg = k0 n_bg" and "I" is the identity. GetDP
// provides it as "DyadGreenHom[x_src, y_src, z_src, XYZ[], k_bg, -1]" (the last
// argument, -1, selects the outgoing wave of the time dependence exp(-i omega
// t)), and its curl as "CurlDyadGreenHom[...]". (For a physical dipole of
// moment "p_d", the current density is "-i omega p_d delta" and the source of
// the equation "omega^2 mu0 p_d delta": the field is "(k0^2 / ep0) G p_d". The
// unit source "p" of unit amplitude is used here; the factor cancels in the
// normalized quantities below.) "G" is singular at the source, as "1 / R^3"
// for its real part, whereas its imaginary part is regular: "Im[G(r_src,
// r_src)] = k_bg / (6 Pi) I". The columns of "G" are the fields of the
// dipoles "p = e_x", "e_y" and "e_z"; in the presence of the spheres, "G"
// includes their scattered field.
//
// Total field formulation. The source "p delta" acts on the edge functions
// through their values at the source point, which is not defined for edge
// elements (only their tangential components along the edges are). As the
// small disk of P07, the dipole is represented by a short current element: a
// uniform current of density "p / l_src" along a segment of length "l_src"
// parallel to "p", centered at the source, whose dipole moment is "p". Its
// field differs from "G p" only within a distance of the order of "l_src" (by
// a relative amount "(k_bg l_src)^2" farther). The segments along x, y and z
// are part of the mesh (they are edges of the tetrahedra): the source term is
// "(p / l_src, E')" on the three segments, the edge functions reducing on a
// segment to their component along it ("p . E'" vanishes on the two segments
// orthogonal to "p"). As in P07, the PMLs absorb the total field, which is
// outgoing: no boundary term is needed.
//
// Scattered field formulation. As in photonics tutorial P17, with "E_inc = G
// p" as the incident field: the source of the scattered field is supported by
// the spheres, where "G" is regular (the dipole lies outside the spheres).
//
// Three dipoles, one factorization. As for the two polarizations of P17, the
// three dipoles (along x, y and z, selected by the runtime variable "$dir")
// share the same matrix: the first solve factorizes it, the two others reuse
// the factorization ("GenerateRHS" and "SolveAgain").
//
// LDOS. The power emitted by the dipole depends on its environment: relative
// to the power it would emit in the background alone, it is (as in P07)
//
//   P / P_bg = Im[p . E(r_src)] / Im[p . G p] = 6 Pi / k_bg Im[p . E(r_src)]
//            = 1 + 6 Pi / k_bg Im[p . E_s(r_src)],
//
// for a dipole of unit amplitude, where "E = G p + E_s" is the total field at
// the source and "E_s" the scattered field, regular there. For an emitter
// (molecule, quantum dot), this ratio is the decay rate relative to that in the
// background, i.e. the LDOS (projected on "p") normalized by that of the
// background. The emitted power is either radiated to infinity or absorbed in
// the spheres: "P = P_rad + P_abs" (the ratio "P_rad / P" is the quantum
// efficiency of the emitter, decreased by the losses of the spheres).
//  - In the scattered field formulation, "E_s(r_src)" gives "P". The radiated
//    power is the flux of the total field through any sphere of radius r
//    surrounding the spheres and the dipole: its average over the radii
//    between "r_circ" and "r_dom", with a weight "g(r)" of integral 1 (an arch
//    of sine), is a volume integral on the background, which needs no sphere
//    in the mesh and averages the discretization error,
//
//      P_rad / P_bg
//        = 6 Pi / k_bg (g Im[e_r . (conj(E) /\ curl E)], 1)_Background,
//
//    and "P_abs = P - P_rad". (The absorption in the spheres could also be
//    computed from "E = G p + E_s" in the spheres, but, near the dipole, the
//    scattered field there nearly cancels "G p", which is large: their sum, and
//    hence the absorption, is then much less accurate than "E_s" itself.)
//  - In the total field formulation, "Im[p . E(r_src)]" is replaced by the
//    average of "Im[p . E]" over the current element, "Im[(p / l_src, E)]",
//    which is finite (as in P07, the real part is meaningless, the imaginary
//    part converges). Testing the weak formulation with "conj(E)" shows that it
//    equals, exactly, the power absorbed in the spheres and in the PMLs (as the
//    energy balance of photonics tutorial P01):
//
//      Im[(p / l_src, E)] = (k0^2 Im[conj(E) . (epsr E)]
//                            - Im[conj(curl E) . (nu curl E)], 1)_Vol_Wav,
//
//    the power absorbed in the PMLs being the radiated power (see P17): this
//    gives "P_rad" and "P_abs" separately, and their sum balances "P" to
//    round-off (see the Formulation).
//
// Far field. As in P17, with the total field: the far field "E_far" of "E =
// G p + E_s" is computed by the plugin "NearToFarField" from the fields on a
// sphere surrounding the spheres and the dipole. The fields given to the
// plugin are multiplied by "4 Pi", so that the far field of the dipole alone
// is "|E_far|^2 = |p /\ e_r|^2" (1 in the directions normal to "p"): the
// displayed radiation pattern is relative to that maximum.
//
// Free space. With "FLAG_FREE_SPACE", the spheres are replaced by the
// background: the total field must be "G p", and its relative L2 error outside
// a ball of radius "r_ball" (a tenth of the wavelength in the background)
// around the source (in the physical domain) is displayed in the GUI (in the
// scattered field formulation, the scattered field is then zero and the error
// vanishes trivially).
//
// Starting point for other models. Emitters near 3D nanostructures:
//  - Purcell factor and quantum emitters in the gaps of nanoantennas (the
//    dimers and trimers of the model, bowties): the position and orientation of
//    the dipole;
//  - fluorescence enhancement and quenching: the radiated and absorbed powers
//    computed here (quantum efficiency), with tabulated permittivities;
//  - directional single-photon sources (Yagi–Uda antennas, emitters near Mie
//    resonators): the far field already computed;
//  - energy transfer and resonant dipole–dipole interaction between two
//    emitters (Förster): the Green tensor between the source and another point,
//    from the field computed here.

Include "green_function_scattering_3D_common.pro";

Group {
  // Physical regions:
  Spheres    = Region[ 1 ];
  Background = Region[ 2 ];
  Pml        = Region[ 3 ];
  SphereFar  = Region[ 10 ];
  SourceX    = Region[ 21 ];
  SourceY    = Region[ 22 ];
  SourceZ    = Region[ 23 ];

  // Abstract regions:
  //  - "Vol_Wav", "Vol_Phys_Wav", "Vol_Pml_Wav", "Vol_Scat_Wav" and
  //    "Sur_Far_Wav": as in photonics tutorial P17
  //  - "Lin_Src_Wav": the three segments of the current elements (total field
  //    formulation)
  Vol_Phys_Wav = Region[ {Spheres, Background} ];
  Vol_Pml_Wav  = Region[ {Pml} ];
  Vol_Wav      = Region[ {Vol_Phys_Wav, Vol_Pml_Wav} ];
  Vol_Scat_Wav = Region[ {Spheres} ];
  Sur_Far_Wav  = Region[ {SphereFar} ];
  Lin_Src_Wav  = Region[ {SourceX, SourceY, SourceZ} ];
}

Function {
  I[] = Complex[0, 1];
  k0 = 2 * Pi / lambda0;
  k_bg = k0 * n_bg;

  // Materials (the spheres take the permittivity of the background in free
  // space) and PMLs of photonics tutorial P17:
  If(FLAG_FREE_SPACE)
    epsr[ Spheres ] = epsr_bg;
  Else
    epsr[ Spheres ] = Complex[epsr_sph_re, epsr_sph_im];
  EndIf
  epsr[ Background ] = epsr_bg;
  nu[ Vol_Phys_Wav ] = 1;
  s_pml[] = Complex[1, pml_sigma];
  If(pml_type == CARTESIAN)
    sx[] = (Fabs[X[]] > r_dom) ? s_pml[] : 1;
    sy[] = (Fabs[Y[]] > r_dom) ? s_pml[] : 1;
    sz[] = (Fabs[Z[]] > r_dom) ? s_pml[] : 1;
    epsr[ Vol_Pml_Wav ] = epsr_bg * TensorDiag[sy[] * sz[] / sx[],
      sx[] * sz[] / sy[], sx[] * sy[] / sz[]];
    nu[ Vol_Pml_Wav ] = TensorDiag[sx[] / (sy[] * sz[]), sy[] / (sx[] * sz[]),
      sz[] / (sx[] * sy[])];
  Else
    r[] = Norm[XYZ[]];
    P_r[] = SquDyadicProduct[XYZ[] / r[]];
    P_t[] = TensorDiag[1, 1, 1] - P_r[];
    r_t[] = r_dom + s_pml[] * (r[] - r_dom);
    epsr[ Vol_Pml_Wav ] = epsr_bg * (r_t[]^2 / (s_pml[] * r[]^2) * P_r[]
      + s_pml[] * P_t[]);
    nu[ Vol_Pml_Wav ] = s_pml[] * r[]^2 / r_t[]^2 * P_r[] + P_t[] / s_pml[];
  EndIf

  // Dipole of the current solve, along x, y or z ("$dir = 0, 1 or 2"), its
  // field in the background (the incident field of the scattered field
  // formulation, see above) and the curl of that field:
  p_dip[] = Vector[$dir == 0, $dir == 1, $dir == 2];

  // "DyadGreenHom" and "CurlDyadGreenHom" are defined in the GetDP source code,
  // in "src/functions/F_Analytic.cpp". Their arguments are the coordinates of
  // the source ("x_src", "y_src", "z_src"), the coordinates of the evaluation
  // point ("XYZ[]"), the wavenumber of the background and the sign of the time
  // dependence (-1 for exp(-i omega t), the outgoing wave "exp(i k_bg R)").
  // They return 3 x 3 tensors: the dyadic Green function "G" of the background
  // and its curl with respect to the evaluation point. Multiplied by the vector
  // "p_dip[]", they give the field radiated in the background by the dipole
  // "p_dip delta(r - r_src)" and its curl, i.e. the column of "G" (and of its
  // curl) of the direction "$dir". The wavenumber must be real (lossless
  // background: GetDP ignores its imaginary part), and only -1 is consistent
  // as the last argument (the near-field terms in "i / (k_bg R)" are written
  // for exp(-i omega t); only the exponential follows the sign).
  E_inc[] = DyadGreenHom[x_src, y_src, z_src, XYZ[], k_bg, -1] * p_dip[];
  curl_E_inc[] = CurlDyadGreenHom[x_src, y_src, z_src, XYZ[], k_bg, -1]
    * p_dip[];

  // Normalization of the emitted powers by "Im[p . G p] = k_bg / (6 Pi)":
  P_norm = 6 * Pi / k_bg;

  // Weight of the volume flux (see above), an arch of sine of integral 1
  // between the radii "r_circ" and "r_dom", and radial unit vector:
  r_xyz[] = Norm[XYZ[]];
  g_flux[] = (r_xyz[] > r_circ && r_xyz[] < r_dom) ?
    Pi / (2 * (r_dom - r_circ)) * Sin[Pi * (r_xyz[] - r_circ) / (r_dom - r_circ)] : 0;
  e_r[] = XYZ[] / r_xyz[];

  // Ball around the source left out of the error in free space (see above):
  out_ball[] = (Norm[XYZ[] - Vector[x_src, y_src, z_src]] > r_ball) ? 1 : 0;

  // Factor of the fields given to the far-field plugin: "4 Pi" (see above),
  // and "1 / (120 Pi)" for the magnetic field (see photonics tutorial P17):
  Z_ratio = 1 / (120 * Pi);
  ff_scale = 4 * Pi;
}

Group {
  // The segments of the current elements belong to the support of the edge
  // functions, the source term being integrated on them (see the
  // FunctionSpace):
  Dom_Hcurl_E_Wav = Region[ {Vol_Wav, Lin_Src_Wav} ];
}

FunctionSpace {
  // Hierarchical edge elements of photonics tutorial P11 (see P17 for the
  // curved elements). The source of the total field formulation, a uniform
  // current along an edge of the mesh, only acts on the lowest order function
  // of that edge (the Whitney function): the functions of higher order of an
  // edge are gradients of functions that vanish at its ends (see photonics
  // tutorial P11), with a zero integral along the edge. On the line elements
  // of the source, the functions are the traces of those of the tetrahedra.
  { Name Hcurl_E_Wav; Type Form1;
    BasisFunction {
      { Name se; NameOfCoef ue; Function BF_HcurlLegendre; Order FE_order;
        Support Dom_Hcurl_E_Wav; Entity Auto; }
    }
  }
}

Formulation {
  // Weak forms of the two formulations (see above):
  { Name Maxwell_E; Type FemEquation;
    Quantity {
      { Name E; Type Local; NameOfSpace Hcurl_E_Wav; }
    }
    Equation {
      // As in photonics tutorial P17, the degrees of the Gauss rules of the
      // first two terms are raised to that of the PostProcessing, for the
      // spherical PMLs and the balance of the powers:
      Integral { [ -nu[] * Dof{d E} , {d E} ];
        In Vol_Wav; Integration Auto{4}; }
      Integral { [ k0^2 * epsr[] * Dof{E} , {E} ];
        In Vol_Wav; Integration Auto{2}; }
      If(FLAG_TOTAL)
        Integral { [ p_dip[] / l_src , {E} ];
          In Lin_Src_Wav; }
      Else
        Integral { [ k0^2 * (epsr[] - epsr_bg) * E_inc[] , {E} ];
          In Vol_Scat_Wav; }
      EndIf
    }
  }
}

Resolution {
  { Name Wav_dipoles;
    System {
      { Name Sys_Wav; NameOfFormulation Maxwell_E; Type Complex; }
    }
    Operation {
      // Dipole along x: assembly, factorization and solve; dipoles along y and
      // z: new right-hand sides, solves with the same factorization:
      For d In {0 : 2}
        Evaluate[ $dir = d ];
        If(d == 0)
          Generate[Sys_Wav];
          Solve[Sys_Wav];
        Else
          GenerateRHS[Sys_Wav];
          SolveAgain[Sys_Wav];
        EndIf
        PostOperation[Map_and_LDOS~{d}];
      EndFor
      // Far field of the three dipoles (see photonics tutorial P17):
      PostOperation[Far_field];
    }
  }
}

PostProcessing {
  { Name Wav; NameOfFormulation Maxwell_E;
    Quantity {
      // Total field (the incident field "G p" is only evaluated in the
      // physical domain, away from the source):
      If(FLAG_TOTAL)
        { Name E_tot; Value { Local { [ {E} ]; In Vol_Wav; } } }
        { Name norm_E_tot; Value { Local { [ Norm[{E}] ];
              In Vol_Wav; } } }
        { Name E_plugin; Value { Local { [ ff_scale * {E} ];
              In Vol_Phys_Wav; } } }
        { Name H_plugin; Value { Local {
              [ ff_scale * {d E} / (I[] * k_bg) * Z_ratio ];
              In Vol_Phys_Wav; } } }
      Else
        { Name E_tot; Value { Local { [ {E} + E_inc[] ];
              In Vol_Phys_Wav; } } }
        { Name norm_E_tot; Value { Local { [ Norm[{E} + E_inc[]] ];
              In Vol_Phys_Wav; } } }
        { Name E_plugin; Value { Local { [ ff_scale * ({E} + E_inc[]) ];
              In Vol_Phys_Wav; } } }
        { Name H_plugin; Value { Local {
              [ ff_scale * ({d E} + curl_E_inc[]) / (I[] * k_bg) * Z_ratio ];
              In Vol_Phys_Wav; } } }
      EndIf

      // Emitted, radiated and absorbed powers, normalized by the power
      // emitted in the background (see above):
      If(FLAG_TOTAL)
        { Name P_emitted; Value { Integral {
              [ P_norm * Im[p_dip[] * {E}] / l_src ];
              In Lin_Src_Wav; } } }
        { Name P_radiated; Value { Integral {
              [ P_norm * (k0^2 * Im[Conj[{E}] * (epsr[] * {E})]
                - Im[Conj[{d E}] * (nu[] * {d E})]) ];
              In Vol_Pml_Wav; } } }
        { Name P_absorbed; Value { Integral {
              [ P_norm * k0^2 * Im[epsr[]] * SquNorm[{E}] ];
              In Vol_Scat_Wav; } } }
        { Name balance; Value { Term { Type Global;
              [ $P_radiated + $P_absorbed - $P_emitted ];
              In Vol_Wav; } } }
      Else
        { Name P_emitted; Value { Local {
              [ 1 + P_norm * Im[p_dip[] * {E}] ];
              In Vol_Wav; } } }
        { Name P_radiated; Value { Integral {
              [ P_norm * g_flux[] * Im[e_r[] * (Conj[{E} + E_inc[]]
                /\ ({d E} + curl_E_inc[]))] ];
              In Background; } } }
        { Name P_absorbed; Value { Term { Type Global;
              [ $P_emitted - $P_radiated ]; In Vol_Wav; } } }
      EndIf

      // Error in free space (see above):
      { Name err_free_2; Value { Integral {
            [ out_ball[] * SquNorm[(FLAG_TOTAL == 1 ? {E} : {E} + E_inc[])
              - E_inc[]] ];
            In Background; } } }
      { Name ref_free_2; Value { Integral { [ out_ball[] * SquNorm[E_inc[]] ];
            In Background; } } }
      { Name err_free; Value { Term { Type Global;
            [ Sqrt[$err_free_2 / $ref_free_2] ]; In Vol_Wav; } } }
    }
  }
}

PostOperation {
  For d In {0 : 2}
    If(d == 0)
      name_dir = "x";
    ElseIf(d == 1)
      name_dir = "y";
    Else
      name_dir = "z";
    EndIf
    menu = StrCat["7Emitted power/Dipole along ", name_dir, "/"];
    { Name Map_and_LDOS~{d}; NameOfPostProcessing Wav;
      Operation {
        // Total field in the physical domain (two steps in the view, real
        // and imaginary parts; use a cutting plane in Gmsh, e.g. the plane
        // z = 0):
        Print[ E_tot, OnElementsOf Vol_Phys_Wav,
          File StrCat["E_tot_", name_dir, ".pos"],
          Name StrCat["E_tot, dipole along ", name_dir] ];

        // Powers (see above), in text files and in the GUI:
        If(FLAG_TOTAL)
          Print[ P_emitted[Lin_Src_Wav], OnGlobal, Format Table,
            File StrCat["P_emitted_", name_dir, ".txt"], StoreInVariable $P_emitted,
            SendToServer StrCat[menu, "0P / P_bg (LDOS)"]{0}, Color "LightGreen" ];
          Print[ P_radiated[Vol_Pml_Wav], OnGlobal, Format Table,
            File StrCat["P_radiated_", name_dir, ".txt"], StoreInVariable $P_radiated,
            SendToServer StrCat[menu, "1P_rad / P_bg"]{0}, Color "LightGreen" ];
          Print[ P_absorbed[Vol_Scat_Wav], OnGlobal, Format Table,
            File StrCat["P_absorbed_", name_dir, ".txt"], StoreInVariable $P_absorbed,
            SendToServer StrCat[menu, "2P_abs / P_bg"]{0}, Color "LightGreen" ];
          Print[ balance, OnPoint {0, 0, 0}, Format ValueOnly,
            File StrCat["balance_", name_dir, ".txt"],
            SendToServer StrCat[menu, "3P_rad + P_abs - P"]{0}, Color "MistyRose" ];
        Else
          Print[ P_emitted, OnPoint {x_src, y_src, z_src}, Format ValueOnly,
            File StrCat["P_emitted_", name_dir, ".txt"], StoreInVariable $P_emitted,
            SendToServer StrCat[menu, "0P / P_bg (LDOS)"]{0}, Color "LightGreen" ];
          Print[ P_radiated[Background], OnGlobal, Format Table,
            File StrCat["P_radiated_", name_dir, ".txt"], StoreInVariable $P_radiated,
            SendToServer StrCat[menu, "1P_rad / P_bg"]{0}, Color "LightGreen" ];
          Print[ P_absorbed, OnPoint {0, 0, 0}, Format ValueOnly,
            File StrCat["P_absorbed_", name_dir, ".txt"],
            SendToServer StrCat[menu, "2P_abs / P_bg"]{0}, Color "LightGreen" ];
        EndIf

        // Error in free space:
        If(FLAG_FREE_SPACE)
          Print[ err_free_2[Background], OnGlobal, Format Table, File "",
            StoreInVariable $err_free_2 ];
          Print[ ref_free_2[Background], OnGlobal, Format Table, File "",
            StoreInVariable $ref_free_2 ];
          Print[ err_free, OnPoint {0, 0, 0}, Format ValueOnly,
            File StrCat["err_free_", name_dir, ".txt"],
            SendToServer StrCat["9Errors/Relative L2 error in free space, ",
              "dipole along ", name_dir]{0}, Color "MistyRose" ];
        EndIf

        // Total field along a segment parallel to x, across the single sphere,
        // for the comparison with the Mie series in the driver (one line per
        // point: coordinates, then real and imaginary parts of the three
        // components):
        If(cluster == SINGLE)
          Print[ E_tot, OnLine {{-r_far, 0.4 * r_sph, 0.2 * r_sph}
              {r_far, 0.4 * r_sph, 0.2 * r_sph}} {200}, Format Table,
            File StrCat["E_line_", name_dir, ".txt"] ];
        EndIf

        // Total fields at the nodes of the sphere of the far field, a surface
        // mesh independent of the volume mesh (see the .geo file): "OnGrid"
        // locates each node in the tetrahedra, where "curl E" is fully
        // defined (see "Far field" in photonics tutorial P17, which cuts the
        // fields printed in a shell of the volume instead):
        Print[ E_plugin, OnGrid Sur_Far_Wav,
          File StrCat["E_sphere_far_", name_dir, ".pos"], SendToServer "No" ];
        Print[ H_plugin, OnGrid Sur_Far_Wav,
          File StrCat["H_sphere_far_", name_dir, ".pos"], SendToServer "No" ];
      }
    }
  EndFor

  { Name Far_field; NameOfPostProcessing Wav;
    Operation {
      SendMergeFileRequest[ "green_function_scattering_3D_far_field.geo" ];
    }
  }
}

// Options used when the model is run from the ONELAB GUI: "-solve" alone, the
// PostOperations being called by the Resolution:
DefineConstant[
  C_ = {"-solve", Name "GetDP/9ComputeCommand", Visible 1},
  P_ = {"", Name "GetDP/2PostOperationChoices", Visible 0}
];
