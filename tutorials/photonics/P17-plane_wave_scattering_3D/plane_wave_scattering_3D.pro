// Photonics tutorial P17: scattering of a plane wave by a sphere in 3D, in a
// domain truncated with perfectly matched layers (PMLs), Cartesian or
// spherical. For a sphere, the Mie series gives the solution easily: it is
// the validation case of the model (see the driver). The interest of the
// finite element model, however, is that replacing the sphere by any other
// scatterer (a cylinder, a cube, ...), or by several scatterers, is
// straightforward: only the geometry changes (see "Other scatterers"
// below).
//
// Formulation. The scattered field formulation of photonics tutorial P05 in its
// vector form (see photonics tutorial P11 for the edge elements): with the
// incident plane wave "E_inc", the scattered field "E_s" satisfies
//
//   - curl(nu curl E_s) + k0^2 epsr E_s + k0^2 (epsr - epsr_bg) E_inc = 0,
//
// with "nu = 1 / mur", the source being supported by the sphere. The plane
// wave is that of photonics tutorials P12 and P14 (same angles theta0 and phi0,
// same polarization angle psi0, here in a homogeneous background); it is
// computed for psi0 = 0 (p polarization) and psi0 = 90 degrees (s
// polarization), any other (linear or circular) polarization being a linear
// combination of these two.
//
// Cartesian PMLs. Around the cube of half-side "r_dom", the PMLs of photonics
// tutorial P05 stretch "x" in the layers along the faces normal to x, "y" and
// "z" likewise, and two or three coordinates along the edges and in the
// corners of the cube: "dx -> dx / sx", "dy -> dy / sy", "dz -> dz / sz", with
// "sx = s" where "|x| > r_dom" and "sx = 1" elsewhere (and the same for y and
// z). The equivalent materials are "epsr = epsr_bg L" and "mur = L", with
//
//   L = diag(sy sz / sx, sx sz / sy, sx sy / sz)
//
// (the 3D form of P05, see also photonics tutorial P12).
//
// Spherical PML. Around the ball of radius "r_dom", the spherical PML stretches
// the radial coordinate, as the cylindrical PML of photonics tutorial P05:
// "r -> r~ = r_dom + s (r - r_dom)" for "r > r_dom". The metric coefficients
// of the two angular directions are now both multiplied by "r~ / r", and the
// equivalent materials become "epsr = epsr_bg L" and "mur = L", with
//
//   L = (r~^2 / (s r^2)) e_r e_r + s (I - e_r e_r),
//
// where "e_r" is the radial unit vector, "e_r e_r" the projection on "e_r" (a
// dyadic product, see P05) and "I" the identity. The spherical PML has no
// corners, and the scattered waves reach it at near-normal incidence; the
// Cartesian PMLs fit any box-shaped domain (e.g. a layered background, as in
// photonics tutorial P09), but the waves reach them at oblique incidence. The
// two give the same results up to the discretization error (see the driver).
//
// Two polarizations, one factorization. The two problems (psi0 = 0 and 90
// degrees) share the same matrix: only the right-hand side (the source)
// changes. The Resolution assembles and factorizes the matrix once
// ("Generate" and "Solve", with the direct solver used by default), then
// assembles the second right-hand side alone ("GenerateRHS") and solves with
// the factorization of the first solve ("SolveAgain": a forward and a
// backward substitution only). The polarization of each solve is selected by
// a runtime variable, "$psi0" (see GetDP tutorial 3 and photonics tutorial
// P01), read by the source term at each assembly. For a sphere, the two
// polarizations give the same cross-sections, up to the discretization error
// (the fields differ, rotated by 90 degrees about the direction of incidence).
// For a scatterer of lower symmetry, they differ in general, e.g. for a cube
// at oblique incidence or a cylinder across the incident direction (a
// rotational symmetry of order 3 or more about the direction of incidence,
// as that of a cube or of a cylinder of axis z at normal incidence, gives the
// same cross-sections for all linear polarizations). That the matrix does not
// depend on the incident polarization is particularly interesting from the
// computational point of view, and should be used whenever possible: it also
// applies to the crossed gratings of photonics tutorial P14. Here, the matrix
// does not depend on the direction of incidence either: the same
// factorization serves any incidence (photonics tutorial P19 solves many
// right-hand sides this way). This is not the case of periodic structures, as
// in P14: the Bloch conditions depend on theta0 and phi0, and so does the
// matrix. In short, in periodic problems, the polarization is "free" (no new
// costly factorization, only the assembly of the new right-hand side and the
// substitutions); in non-periodic problems, the polarization and the
// direction of incidence are "free". The wavelength is unfortunately never
// "free": the matrix depends on it, through k0 and through epsr when the
// materials are dispersive (a metal, for instance); here, the PMLs and the
// mesh are also sized in wavelengths.
//
// Cross-sections. As in photonics tutorials P03 and P05, the extinction (from
// the optical theorem in volume form), absorption and scattering
// cross-sections are, for a plane wave of unit amplitude (in the vector form,
// with "nu = 1" outside the PMLs),
//
//   C_ext = k0^2 / k_bg Im[((epsr - epsr_bg) E, Conj[E_inc])_Scatterers],
//   C_abs = k0^2 / k_bg (Im[epsr] |E|^2, 1)_Scatterers,
//   C_sca = 1 / k_bg (k0^2 Im[Conj[E_s] . (epsr E_s)]
//                     - Im[Conj[curl E_s] . (nu curl E_s)], 1)_PMLs,
//
// where "E = E_inc + E_s" is the total field and "k_bg = k0 n_bg". "C_sca" is
// the power absorbed in the PMLs (see P05): the energy balance "C_ext = C_sca
// + C_abs" then holds to round-off, with the Gauss rules of the Formulation
// (see below). The efficiencies are "Q = C / (Pi r_sph^2)", the cross-sections
// divided by the geometrical cross-section of the sphere (the Mie efficiencies,
// see the driver).
//
// Far field. Far from the sphere, the scattered field is "E_s(r) ~
// E_far(theta, phi) exp(i k_bg r) / r", and "|E_far|^2" is the differential
// scattering cross-section (in nm^2 per steradian, for a plane wave of unit
// amplitude). The far-field amplitude "E_far" follows from the tangential
// components of "E_s" and "H_s" on any closed surface surrounding the sphere
// (the Stratton-Chu formula). The Gmsh plugin "NearToFarField" computes it from
// fields given on the elements of such a surface. These fields are printed in
// the volume, on the elements of the shell of the background between the
// sphere of the projection (see below) and the PMLs (see the PostOperation):
// in the tetrahedra, "curl E_s", hence "H_s", is fully defined, whereas on the
// triangles of a surface of the mesh only its normal component is, and the
// plugin needs the tangential ones. The Gmsh script
// "plane_wave_scattering_3D_far_field.geo" then cuts these volume fields with
// the sphere of radius "r_far", in the middle of the shell, with the plugin
// "CutSphere" (which interpolates them on the cut, independently of the
// mesh), runs "NearToFarField" on the two cuts, and displays "|E_far|^2" as a
// radiation pattern.
//
// Multipole expansion. Outside the sphere of radius "r_circ" centered at the
// origin that contains the scatterers (here the sphere itself, "r_circ =
// r_sph"), the scattered field, outgoing solution of the vector wave equation
// of the background, is a sum of outgoing vector spherical wave functions
// (VSWFs, see the definitions of the implementation in GetDP in G. Demésy,
// J.-C. Auger, and B. Stout, "Scattering matrix of arbitrarily shaped objects:
// combining finite elements and vector partial waves," J. Opt. Soc. Am. A 35,
// 1401-1409 (2018), https://arxiv.org/abs/1802.00596):
//
//   E_s = sum_p (f_p^h M_p + f_p^e N_p),
//
// the multipole expansion of the scattered field ("N_p" are the fields of the
// electric multipoles, e.g. an electric dipole for n = 1, "M_p" those of the
// magnetic ones). With the time dependence exp(-i omega t), GetDP provides
//
//   Mnm[type, n, m, XYZ[], k] = z_n(k r) X_nm,
//   Nnm[type, n, m, XYZ[], k] = (1 / k) curl Mnm[type, n, m, XYZ[], k]
//     = (1 / (k r)) (Sqrt[n (n + 1)] z_n(k r) Y_nm + (k r z_n(k r))' Z_nm),
//
// for "n >= 1" and "-n <= m <= n", where the radial function "z_n" is the
// spherical Bessel function "j_n" for "type = 1" (regular VSWFs "RgM" and
// "RgN", which expand the fields regular at the origin, e.g. a plane wave)
// and the spherical Hankel function "h_n = j_n + i y_n" for "type = 3"
// (outgoing VSWFs; "type = 2" gives "y_n", and "type = 4" the function "j_n -
// i y_n", outgoing with the time dependence exp(+i omega t)). The vector
// spherical harmonics (VSHs) "Xnm[n, m, X[], Y[], Z[]]", "Ynm[...]" and
// "Znm[...]" are built on the scalar spherical harmonics "Y_n^m(theta, phi)",
// orthonormal on the unit sphere:
//
//   Y_nm = Y_n^m e_r,  Z_nm = r grad(Y_n^m) / Sqrt[n (n + 1)],
//   X_nm = Z_nm /\ e_r,
//
// where "e_r" is the radial unit vector: "Y_nm" is radial, "X_nm" and "Z_nm"
// are tangent to the spheres centered at the origin. On the unit sphere, each
// family is orthonormal, "int X_p . Conj[X_q] dOmega = delta_pq" (and the
// same for "Y" and "Z"), and the three families are mutually orthogonal, the
// integrals being taken over the directions. The pairs "(n, m)" are
// numbered by "p = n (n + 1) - m", from 1 to "p_max = n_max (n_max + 2)":
// "(1, 1)", "(1, 0)", "(1, -1)", "(2, 2)", ...
//
// Projection on a sphere. On a sphere S_R of radius "R > r_circ", "X_p" is
// orthogonal to all the "N_q" (along "Y" and "Z") and "Z_p" to all the "M_q"
// (along "X"): the orthonormality of the VSHs gives, with "x = k_bg R",
//
//   f_p^h = 1 / (R^2 h_n(x)) int_S_R E_s . Conj[X_p] dS,
//   f_p^e = x / (R^2 (x h_n(x))') int_S_R E_s . Conj[Z_p] dS,
//
// with "(x h_n(x))' / x = h_(n-1)(x) - n h_n(x) / x". Only the tangential
// components of "E_s" are involved, and the result does not depend on R. The
// sphere must belong to the mesh: it is the sphere of radius "R = r_proj",
// halfway between the scatterers and the PMLs, added to the mesh of the
// background (see "plane_wave_scattering_3D.geo"; photonics tutorial P19 uses
// the inner boundary of its spherical PML, a sphere, whereas that of the
// Cartesian PMLs is a cube). The tangential components of "E_s" are
// continuous with edge elements, and defined on the triangles of the sphere,
// which is included in the support of the function space (as the interface
// of photonics tutorial P05). The sum is truncated at the order "n_max"
// ("6Multipole expansion" in the menu).
//
// Mie theory. The plane wave of unit amplitude "E0 exp(i k1 . r)" expands on
// the regular VSWFs,
//
//   E_inc = sum_p (a_p^h RgM_p + a_p^e RgN_p),
//   a_p^h = 4 Pi i^n Conj[X_p(k1 / k_bg)] . E0,
//   a_p^e = 4 Pi i^(n - 1) Conj[Z_p(k1 / k_bg)] . E0,
//
// where the VSHs are evaluated at the point "k1 / k_bg" of the unit sphere.
// A single sphere centered at the origin scatters each term on its own, into
// the outgoing VSWF of the same indices: "f_p^h = -b_n a_p^h" and "f_p^e =
// -a_n a_p^e", with the Mie coefficients "a_n" and "b_n" of C. F. Bohren and
// D. R. Huffman ("Absorption and Scattering of Light by Small Particles",
// Wiley, 1983, ch. 4). The finite element coefficients are compared with
// these, entry by entry, in the driver. (Collecting the coefficients of the
// scattered fields of all the incident VSWFs gives the T-matrix of the
// scatterer, see also photonics tutorial P19.)
//
// Scattering cross-section from the multipoles. Far from the sphere, "M_p"
// and "N_p" behave as "exp(i k_bg r) / (k_bg r)" times "X_p" and "Z_p" (up to
// powers of "i"): the orthonormality of the VSHs then gives
//
//   C_sca = 1 / k_bg^2 sum_p (|f_p^h|^2 + |f_p^e|^2),
//
// a value of the scattering cross-section independent of the PMLs, compared
// with "C_sca" above in the GUI (the orders "n > n_max" are missing from the
// sum: their weight grows with "k_bg r_circ").
//
// Other scatterers. Only the geometry refers to the sphere: the domain, the
// PMLs, and the spheres of the far field and of the projection on the
// multipoles follow from "r_circ", and the source of the scattered field is
// supported by the region "Scatterers", whatever its shape. Replacing the
// sphere by another scatterer, or adding scatterers (e.g. a dimer of spheres
// separated by a narrow gap), takes a few steps:
//  1. in "plane_wave_scattering_3D.geo", create their volumes in place of the
//     sphere or after it, before the domain and the PMLs, with any
//     OpenCASCADE volume (e.g. "Cylinder(newv) = {x, y, z, dx, dy, dz, r};",
//     "Box(newv) = {x, y, z, dx, dy, dz};" or "Sphere(newv) = {x, y, z, r};"),
//     and adapt their mesh size "lc_sph" to their dimensions: "Coherence"
//     makes them conformal with the background, and the volumes are then
//     sorted by their extents, every volume within "r_circ" going to the
//     region "Scatterers";
//  2. in "plane_wave_scattering_3D_common.pro", set "r_circ" to the radius of
//     the smallest sphere centered at the origin that contains them;
//  3. set the geometrical cross-section "C_geo" that normalizes the
//     efficiencies (see the Function block), e.g. the area of the shadow of
//     the scatterers along the incidence ("Pi r^2" per sphere);
//  4. for scatterers of different materials, give each material its own
//     physical region and its own "epsr", all of them in "Vol_Scat_Wav";
//  5. refine the mesh where the field varies faster than the elements can
//     follow, in the gaps narrower than the elements and near sharp edges and
//     corners (of a cube, say), for instance with a mesh size field
//     (photonics tutorial P20 does it for the gaps of a dimer and a trimer);
//  6. raise "n_max" with "k_bg r_circ", for the scattering cross-section from
//     the multipoles.
// The Mie series then no longer applies, but the energy balance and the three
// values of the scattering cross-section (from the PMLs, the multipoles and
// the far field) remain checks of the computation.
//
// Starting point for other models. Single and coupled scatterers in 3D (see
// "Other scatterers" above):
//  - nanoantennas (dimers, bowties, Yagi–Uda arrays) under plane-wave
//    illumination: the geometry, refined in the gaps;
//  - all-dielectric nanophotonics: the multipole content of any particle
//    (cylinders, cubes, disks) and its directional scattering (Huygens
//    particles, the Kerker conditions of the driver);
//  - extinction and scattering spectra of nanoparticles (sizing, colorimetry,
//    plasmonic sensing): tabulated permittivities at each wavelength, as in the
//    driver;
//  - optical forces and torques: the Maxwell stress tensor on a sphere around
//    the scatterers, from the fields printed for the far field.

Include "plane_wave_scattering_3D_common.pro";

Group {
  // Physical regions:
  Scatterers    = Region[ 1 ];
  BackgroundIn  = Region[ 2 ];
  Pml           = Region[ 3 ];
  BackgroundOut = Region[ 4 ];
  SphereProj    = Region[ 11 ];
  Background    = Region[ {BackgroundIn, BackgroundOut} ];

  // Abstract regions:
  //  - "Vol_Wav": overall domain (including the PMLs)
  //  - "Vol_Phys_Wav": physical domain (without the PMLs)
  //  - "Vol_Pml_Wav": PMLs
  //  - "Vol_Scat_Wav": scatterers, support of the source of the scattered
  //    field
  //  - "Vol_Far_Wav": shell of the background between the sphere of the
  //    projection and the PMLs, where the fields of the far field are printed
  //  - "Sur_Proj_Wav": sphere of the projection on the multipoles
  Vol_Phys_Wav = Region[ {Scatterers, Background} ];
  Vol_Pml_Wav  = Region[ {Pml} ];
  Vol_Wav      = Region[ {Vol_Phys_Wav, Vol_Pml_Wav} ];
  Vol_Scat_Wav = Region[ {Scatterers} ];
  Vol_Far_Wav  = Region[ {BackgroundOut} ];
  Sur_Proj_Wav = Region[ {SphereProj} ];
}

Function {
  I[] = Complex[0, 1];
  k0 = 2 * Pi / lambda0;
  k_bg = k0 * n_bg;

  // Materials: scalars in the physical domain (as in photonics tutorial P05),
  // tensors in the PMLs:
  epsr[ Scatterers ] = Complex[epsr_sph_re, epsr_sph_im];
  epsr[ Background ] = epsr_bg;
  nu[ Vol_Phys_Wav ] = 1;

  // PMLs (see above):
  s_pml[] = Complex[1, pml_sigma];
  If(pml_type == CARTESIAN)
    // Stretching factors, given by the position of the box of the PMLs (each
    // element of the PMLs lies in a single box):
    sx[] = (Fabs[X[]] > r_dom) ? s_pml[] : 1;
    sy[] = (Fabs[Y[]] > r_dom) ? s_pml[] : 1;
    sz[] = (Fabs[Z[]] > r_dom) ? s_pml[] : 1;
    epsr[ Vol_Pml_Wav ] = epsr_bg * TensorDiag[sy[] * sz[] / sx[],
      sx[] * sz[] / sy[], sx[] * sy[] / sz[]];
    nu[ Vol_Pml_Wav ] = TensorDiag[sx[] / (sy[] * sz[]), sy[] / (sx[] * sz[]),
      sz[] / (sx[] * sy[])];
  Else
    // Radius, projections "P_r[] = e_r e_r" and "P_t[] = I - e_r e_r", and
    // "nu", the inverse of "L" (the two projections are inverted separately):
    r[] = Norm[XYZ[]];
    P_r[] = SquDyadicProduct[XYZ[] / r[]];
    P_t[] = TensorDiag[1, 1, 1] - P_r[];
    r_t[] = r_dom + s_pml[] * (r[] - r_dom);
    epsr[ Vol_Pml_Wav ] = epsr_bg * (r_t[]^2 / (s_pml[] * r[]^2) * P_r[]
      + s_pml[] * P_t[]);
    nu[ Vol_Pml_Wav ] = s_pml[] * r[]^2 / r_t[]^2 * P_r[] + P_t[] / s_pml[];
  EndIf

  // Plane wave of photonics tutorials P12 and P14: wave vector "k1", unit
  // vector "spol" normal to the plane of incidence, electric fields "E_s" of
  // the s wave and "E_p" of the p wave (written here without the vacuum
  // constants: "E_p = -(k1 /\ spol) / k_bg"), and polarization psi0 given by
  // the runtime variable "$psi0":
  k1x = -k_bg * Sin[theta0] * Cos[phi0];
  k1y = -k_bg * Sin[theta0] * Sin[phi0];
  k1z = -k_bg * Cos[theta0];
  k1[] = Vector[k1x, k1y, k1z];
  spol[] = Vector[Sin[phi0], -Cos[phi0], 0];
  phase[] = Exp[I[] * k1[] * XYZ[]];
  Eis[] = spol[] * phase[];
  Eip[] = -(k1[] /\ spol[]) / k_bg * phase[];
  E_inc[] = Cos[$psi0] * Eip[] - Sin[$psi0] * Eis[];

  // Impedance of vacuum "Z0 = Sqrt[mu0 / ep0]", for the magnetic field "H =
  // curl E / (i omega mu0) = curl E / (i k0 Z0)", with the value "120 Pi"
  // ohms of the far-field plugin (see the PostProcessing; with the exact
  // value, 376.73 ohms, the far field would be biased by 7e-4):
  Z0 = 120 * Pi;

  // Normalization of the efficiencies, the geometrical cross-section of the
  // sphere (see "Other scatterers" above):
  C_geo = Pi * r_sph^2;

  // Multipole expansion (see above): for each index p, the indices "(n, m)",
  // the radial factors "h_n(x)" and "(x h_n(x))' / x" at "x = k_bg r_proj",
  // and the conjugate VSHs:
  x_proj = k_bg * r_proj;
  For p In {1 : p_max}
    n~{p} = Floor[Sqrt[p]];
    m~{p} = n~{p} * (n~{p} + 1) - p;
    h~{p}[] = Complex[JnSph[n~{p}, x_proj], YnSph[n~{p}, x_proj]];
    dh~{p}[] = Complex[JnSph[n~{p} - 1, x_proj], YnSph[n~{p} - 1, x_proj]]
      - n~{p} * h~{p}[] / x_proj;
    Xc~{p}[] = Conj[Xnm[n~{p}, m~{p}, X[], Y[], Z[]]];
    Zc~{p}[] = Conj[Znm[n~{p}, m~{p}, X[], Y[], Z[]]];
  EndFor

  // Scattering efficiency from the coefficients, stored in runtime variables
  // by the PostOperation (see above):
  sum_f~{0}[] = 0;
  For p In {1 : p_max}
    sum_f~{p}[] = sum_f~{p - 1}[] + SquNorm[$fh~{p}] + SquNorm[$fe~{p}];
  EndFor
  Q_sca_mult[] = sum_f~{p_max}[] / (k_bg^2 * C_geo);
}

// The sphere of the projection is included in the support of the scattered
// field, so that "E" can be evaluated on its triangles (see above):
Group {
  Dom_Hcurl_E_Wav = Region[ {Vol_Wav, Sur_Proj_Wav} ];
}

FunctionSpace {
  // Hierarchical edge elements of photonics tutorial P11. On a curved mesh
  // ("geom_order" 2 or 3), these functions, defined on the reference
  // tetrahedron, are mapped by the curved geometrical transformation: the
  // order of the approximation is set by the functions, the curvature by the
  // mesh (see photonics tutorial P13 and GetDP tutorial 11).
  { Name Hcurl_E_Wav; Type Form1;
    BasisFunction {
      { Name se; NameOfCoef ue; Function BF_HcurlLegendre; Order FE_order;
        Support Dom_Hcurl_E_Wav; Entity Auto; }
    }
  }
}

Formulation {
  // Weak form of the scattered field formulation (see above), as in photonics
  // tutorial P12 with the source of P05; the natural condition of the weak
  // form applies on the outer boundary of the PMLs (see P05):
  { Name Maxwell_E; Type FemEquation;
    Quantity {
      { Name E; Type Local; NameOfSpace Hcurl_E_Wav; }
    }
    Equation {
      // The coefficients of the spherical PMLs vary in each element, and are
      // not counted in the degree of the automatic Gauss rules (see photonics
      // tutorial P01): for basis functions of degree "p" (1 for the Whitney
      // functions), "2 p - 2" for the first term below and "2 p" for the second
      // one. "Auto{4}" and "Auto{2}" raise both to the degree "2 p + 2" of the
      // integrals of the PostProcessing, which the source term already has: the
      // energy balance then holds to round-off (see photonics tutorial P03),
      // and the PMLs are integrated accurately (with the automatic rules, the
      // efficiencies of the default mesh would be off by up to 1 % with
      // straight elements):
      Integral { [ -nu[] * Dof{d E} , {d E} ];
        In Vol_Wav; Integration Auto{4}; }
      Integral { [ k0^2 * epsr[] * Dof{E} , {E} ];
        In Vol_Wav; Integration Auto{2}; }
      Integral { [ k0^2 * (epsr[] - epsr_bg) * E_inc[] , {E} ];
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
      // Files of the multipole coefficients, appended to by the
      // PostOperations:
      DeleteFile["multipoles_p.txt"];
      DeleteFile["multipoles_s.txt"];
      // p polarization (psi0 = 0): assembly, factorization and solve:
      Evaluate[ $psi0 = 0 ];
      Generate[Sys_Wav];
      Solve[Sys_Wav];
      PostOperation[Map_and_Cross_sections~{0}];
      // s polarization (psi0 = 90 degrees): new right-hand side, solve with
      // the same factorization:
      Evaluate[ $psi0 = Pi / 2 ];
      GenerateRHS[Sys_Wav];
      SolveAgain[Sys_Wav];
      PostOperation[Map_and_Cross_sections~{1}];
      // Far field of both polarizations (see above):
      PostOperation[Far_field];
    }
  }
}

PostProcessing {
  { Name Wav; NameOfFormulation Maxwell_E;
    Quantity {
      // The incident field, and hence the total field, are only defined in the
      // physical domain:
      { Name E_sca; Value { Local { [ {E} ]; In Vol_Wav; } } }
      { Name E_tot; Value { Local { [ {E} + E_inc[] ];
            In Vol_Phys_Wav; } } }
      { Name norm_E_tot; Value { Local { [ Norm[{E} + E_inc[]] ];
            In Vol_Phys_Wav; } } }
      // Total field for the cuts (see the PostOperation), set to zero in the
      // PMLs, where it is not defined (with the spherical PML, the corners of
      // the cuts lie in the PML; otherwise, GetDP would print scalar zeros
      // there, in a view of vectors):
      { Name E_tot_cut; Value {
          Local { [ {E} + E_inc[] ]; In Vol_Phys_Wav; }
          Local { [ Vector[0, 0, 0] ]; In Vol_Pml_Wav; } } }
      // Fields given to the far-field plugin (see "Far field" above). With
      // the exp(-i omega t) time dependence (option "NegativeTime"), the
      // plugin "NearToFarField" computes, after P. Monk (Finite Element
      // Methods for Maxwell's Equations, Oxford, 2003, p. 233),
      //
      //   E_far = i k / (4 Pi) x^ /\ int_S (n /\ E + Z0 (n /\ H) /\ x^)
      //                                  exp(-i k x^ . y) dS(y),
      //
      // where "x^" is the direction of observation, "n" the normal to the
      // surface "S" and "Z0 = 120 Pi" (see "src/plugin/NearToFarField.cpp" in
      // the sources of Gmsh): the formula of vacuum. In the background, "k"
      // must be its wavenumber "k_bg" (see the far-field script) and "Z0" its
      // impedance "Z0 / Sqrt[epsr_bg]" (with "mur = 1"): the plugin is given
      // "H / Sqrt[epsr_bg]" instead of "H":
      { Name H_sca_scaled; Value { Local {
            [ {d E} / (I[] * k0 * Z0) / Sqrt[epsr_bg] ];
            In Vol_Phys_Wav; } } }
      // Efficiencies (see above):
      { Name Q_ext; Value { Integral {
            [ k0^2 / k_bg * Im[(epsr[] - epsr_bg) * ({E} + E_inc[])
                * Conj[E_inc[]]] / C_geo ];
            In Vol_Scat_Wav; } } }
      { Name Q_abs; Value { Integral {
            [ k0^2 / k_bg * Im[epsr[]] * SquNorm[{E} + E_inc[]] / C_geo ];
            In Vol_Scat_Wav; } } }
      { Name Q_sca; Value { Integral {
            [ (k0^2 * Im[Conj[{E}] * (epsr[] * {E})]
               - Im[Conj[{d E}] * (nu[] * {d E})]) / k_bg / C_geo ];
            In Vol_Pml_Wav; } } }
      // The energy balance is a combination of runtime variables, as in
      // photonics tutorial P03. "Type Global" makes the term a global quantity,
      // evaluated once, without interpolation in the element that contains the
      // point where it is printed (a plain "Term", as in photonics tutorial
      // P03, gives the same value, since it does not depend on the point):
      { Name balance; Value { Term { Type Global;
            [ $Q_sca + $Q_abs - $Q_ext ]; In Vol_Wav; } } }
      // Coefficients of the multipole expansion of the scattered field (see
      // above), and scattering efficiency from them:
      For p In {1 : p_max}
        { Name fh~{p}; Value { Integral {
              [ {E} * Xc~{p}[] / (r_proj^2 * h~{p}[]) ];
              In Sur_Proj_Wav; } } }
        { Name fe~{p}; Value { Integral {
              [ {E} * Zc~{p}[] / (r_proj^2 * dh~{p}[]) ];
              In Sur_Proj_Wav; } } }
      EndFor
      { Name Q_sca_mult; Value { Term { Type Global; [ Q_sca_mult[] ];
            In Vol_Wav; } } }
    }
  }
}

// Cuts of the total field (see the PostOperation), as in photonics tutorial
// P14: squares of half-side "c_cut", just inside the cube of half-side "r_dom"
// (a point on the boundary of the PMLs may be located in an element of the
// PMLs), with "npts_cut" intervals along each side:
npts_cut = 100;
c_cut = (1 - 1e-3) * r_dom;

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
        // Total field in the physical domain (two steps in the view, real
        // and imaginary parts; use a cutting plane in Gmsh, e.g. the plane
        // z = 0, through the center of the sphere):
        Print[ E_tot, OnElementsOf Vol_Phys_Wav,
          File StrCat["E_tot_", name_pol, ".pos"],
          Name StrCat["E_tot, ", name_pol, " polarization"] ];
        // Cuts of the total field through the center of the sphere, in the
        // planes y = 0 and x = 0, which contain the z-axis (the direction of
        // incidence for theta0 = 0), over the physical domain (see "npts_cut"
        // above, and "E_tot_cut" in the PostProcessing). On a curved mesh,
        // GetDP locates each point by inverting the curved transformation of
        // the elements with Newton iterations, which do not converge for a
        // few points near the curved interfaces (warnings "Maximum number of
        // iterations exceeded in xyz2uvwInAnElement"): a point found in no
        // element is printed as a scalar zero (one point per cut with the
        // default mesh, none with straight elements):
        Print[ E_tot_cut, OnPlane { {-c_cut, 0, -c_cut} {c_cut, 0, -c_cut}
            {-c_cut, 0, c_cut} } {npts_cut, npts_cut},
          File StrCat["E_tot_cut_y0_", name_pol, ".pos"],
          Name StrCat["E_tot, cut y = 0, ", name_pol, " polarization"] ];
        Print[ E_tot_cut, OnPlane { {0, -c_cut, -c_cut} {0, c_cut, -c_cut}
            {0, -c_cut, c_cut} } {npts_cut, npts_cut},
          File StrCat["E_tot_cut_x0_", name_pol, ".pos"],
          Name StrCat["E_tot, cut x = 0, ", name_pol, " polarization"] ];
        // Total field on a segment parallel to x, slightly off the axes,
        // across the sphere, for the comparison with the Mie series in the
        // driver (one line per point: coordinates, then real and imaginary
        // parts of the three components):
        Print[ E_tot, OnLine {{-r_far, 0.2 * r_sph, 0.1 * r_sph}
            {r_far, 0.2 * r_sph, 0.1 * r_sph}} {200}, Format Table,
          File StrCat["E_line_", name_pol, ".txt"] ];
        Print[ Q_ext[Vol_Scat_Wav], OnGlobal, Format Table,
          File StrCat["Q_ext_", name_pol, ".txt"], StoreInVariable $Q_ext,
          SendToServer StrCat["7Efficiencies/", name_pol, " polarization/0Q_ext"]{0},
          Color "LightGreen" ];
        Print[ Q_abs[Vol_Scat_Wav], OnGlobal, Format Table,
          File StrCat["Q_abs_", name_pol, ".txt"], StoreInVariable $Q_abs,
          SendToServer StrCat["7Efficiencies/", name_pol, " polarization/1Q_abs"]{0},
          Color "LightGreen" ];
        Print[ Q_sca[Vol_Pml_Wav], OnGlobal, Format Table,
          File StrCat["Q_sca_", name_pol, ".txt"], StoreInVariable $Q_sca,
          SendToServer StrCat["7Efficiencies/", name_pol, " polarization/2Q_sca"]{0},
          Color "LightGreen" ];
        Print[ balance, OnPoint {0, 0, 0}, Format ValueOnly,
          File StrCat["balance_", name_pol, ".txt"],
          SendToServer StrCat["7Efficiencies/", name_pol,
            " polarization/3Q_sca + Q_abs - Q_ext"]{0},
          Color "MistyRose" ];
        // Coefficients of the multipole expansion, one line "0 Re Im" per
        // coefficient, "f^h" then "f^e" (p = 1 ... p_max each), appended to
        // the file (emptied by the Resolution), and stored in runtime
        // variables for the scattering efficiency from the multipoles:
        For p In {1 : p_max}
          Print[ fh~{p}[Sur_Proj_Wav], OnGlobal, Format Table,
            File > StrCat["multipoles_", name_pol, ".txt"],
            StoreInVariable $fh~{p} ];
        EndFor
        For p In {1 : p_max}
          Print[ fe~{p}[Sur_Proj_Wav], OnGlobal, Format Table,
            File > StrCat["multipoles_", name_pol, ".txt"],
            StoreInVariable $fe~{p} ];
        EndFor
        Print[ Q_sca_mult, OnPoint {0, 0, 0}, Format ValueOnly,
          File StrCat["Q_sca_mult_", name_pol, ".txt"],
          SendToServer StrCat["7Efficiencies/", name_pol,
            " polarization/4Q_sca from the multipoles"]{0},
          Color "LightGreen" ];
        // Scattered fields "E_s" and "H_s / Sqrt[epsr_bg]" in the shell of the
        // background, on its tetrahedra, where "curl E_s" is fully defined
        // (see "Far field" above), for the far field (not merged in the GUI:
        // see "Far_field" below). By default, "Print" writes the values at
        // the vertices of each element, which Gmsh, and hence the cut of the
        // far-field script, interpolates linearly: "Depth 3" subdivides the
        // elements recursively before printing, so that the interpolation
        // follows the field of the edge elements (with the default mesh, the
        // radiation pattern agrees with the Mie series within about 3e-3,
        // instead of 4e-2 without subdivision, for files of 20 MB each):
        Print[ E_sca, OnElementsOf Vol_Far_Wav, Depth 3,
          File StrCat["E_shell_", name_pol, ".pos"], SendToServer "No" ];
        Print[ H_sca_scaled, OnElementsOf Vol_Far_Wav, Depth 3,
          File StrCat["H_shell_", name_pol, ".pos"], SendToServer "No" ];
      }
    }
  EndFor

  // Far field: the Gmsh script "plane_wave_scattering_3D_far_field.geo" merges
  // the fields on the sphere and runs the plugin. "SendMergeFileRequest" asks
  // the GUI (if any) to merge the script once the fields are written:
  { Name Far_field; NameOfPostProcessing Wav;
    Operation {
      SendMergeFileRequest[ "plane_wave_scattering_3D_far_field.geo" ];
    }
  }
}

// Options used when the model is run from the ONELAB GUI: "-solve" alone, the
// PostOperations being called by the Resolution:
DefineConstant[
  C_ = {"-solve", Name "GetDP/9ComputeCommand", Visible 1},
  P_ = {"", Name "GetDP/2PostOperationChoices", Visible 0}
];
