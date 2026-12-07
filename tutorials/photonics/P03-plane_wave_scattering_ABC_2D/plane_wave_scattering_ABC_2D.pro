// Photonics tutorial P03: scattering of a plane wave by a circular cylinder in
// 2D, for both polarizations, in a circular domain truncated with a Robin
// (absorbing) boundary condition.
//
// TE/TM decoupling. The geometry is invariant along z, and so are the sources.
// Maxwell's equations then split into two independent scalar problems, one for
// each polarization. The names TE and TM are used with opposite meanings in
// different communities (e.g. gratings and waveguides): to avoid any ambiguity,
// we name the polarizations after the field component along z:
//
//  - "E parallel": E = (0, 0, Ez), and "u = Ez" satisfies div(mur^-1 grad u) +
//      k0^2 epsr u = 0;
//  - "H parallel": H = (0, 0, Hz), and "u = Hz" satisfies div(epsr^-1 grad u) +
//      k0^2 mur u = 0.
//
// Both are of the form
//
//   div(xi grad u) + k0^2 chi u = 0,
//
// with "(xi, chi) = (mur^-1, epsr)" for E parallel and "(epsr^-1, mur)" for H
// parallel (the two problems are dual: epsr and mur exchange their roles). A
// single formulation handles both cases, through the functions "xi[]" and
// "chi[]". In 1D at normal incidence (photonics tutorial P01), the two
// polarizations are equivalent (they differ by a rotation of the field about
// the direction of propagation), and P01 solves the E parallel problem, with
// "xi = 1/mur = 1"; in 2D, they differ.
//
// For a non-magnetic cylinder ("mur = 1"), the E parallel problem has no
// coefficient in front of the derivatives: "u = Ez" and its normal derivative
// are continuous across the boundary of the cylinder. The H parallel problem
// involves "epsr^-1" in front of the derivatives: "u = Hz" is continuous, but
// not its normal derivative, which jumps with "epsr" (the tangential electric
// field, proportional to "epsr^-1 dn Hz", is continuous). The same happens to
// E parallel with "mur^-1" for a magnetic cylinder.
//
// Materials. In this tutorial, the cylinder and the background are isotropic:
// "epsr" and "mur" are scalars, and so are "xi" and "chi". The decoupling of
// the two polarizations still holds for anisotropic materials whose tensors do
// not couple the plane (x, y) with z, but "xi" is then a 2x2 tensor, which is
// not simply the inverse of the in-plane block of "mur" (or "epsr"): see
// photonics tutorial P05, where the perfectly matched layers are such
// anisotropic materials.
//
// Incident plane wave. The scattered field formulation of photonics tutorial
// P01 extends to 2D: "u = ui + us", where the incident field "ui" solves the
// problem without the cylinder, here the plane wave
//
//   ui = exp(i k1 . r),   k1 = (k1x, k1y) = -k_bg (sin(theta0), cos(theta0)),
//
// with "k_bg = k0 n_bg" the wavenumber in the background. The plane wave comes
// from the top: the angle of incidence "theta0" is measured from the y-axis,
// and gives the direction from which the wave comes. The wave travels towards
// -y for theta0 = 0, and towards negative x for theta0 > 0. The same
// convention is used in the following 2D scattering and diffraction tutorials
// (P05, P09 and P10), where the top is the side of the superstrate. The
// direction of propagation makes the angle "-pi/2 - theta0" with the x-axis,
// which gives the phase of the harmonics of the Mie series (see the driver).
//
// The total field formulation of P01 is not used: with the Robin condition
// below, the incident field would have to enter through a source term on the
// whole outer boundary (the 2D analogue of the surface source of P01). The
// total field formulation comes back in photonics tutorial P07, for a point
// source in a domain truncated with perfectly matched layers.
//
// Notation. In the code, a plane wave is written with its signed wave vector,
// "exp(i k . r)": the incident wave is "Exp[I[] * k1[] * XYZ[]]", with "k1[] =
// Vector[k1x, k1y, 0]" ("*" between two vectors is their scalar product, and
// "XYZ[]" is the position vector), so that a wave going down has "k1y < 0".
// All the following tutorials write their plane waves in this way, in 2D as in
// 3D.
//
// Robin boundary condition. The domain is truncated by a circle of radius
// "r_dom". Far from the cylinder, the scattered field behaves as an outgoing
// cylindrical wave, "us ~ exp(i k_bg r) / Sqrt[r]", which suggests the Robin
// condition
//
//   dn us = (i k_bg - kappa / (2 r_dom)) us,
//
// with "kappa = 0" (the 1D condition of P01) or "kappa = 1" (the curvature
// term, from the derivative of "1 / Sqrt[r]"), set by the parameter
// "robin_curvature". Unlike in 1D, this condition is not exact: it is only
// satisfied asymptotically by the scattered field, and spurious reflections
// occur on the boundary. They decrease as "r_dom" increases (see the driver),
// and they motivate the perfectly matched layers of photonics tutorials P04 and
// P05.
//
// Reference solution. The Mie series gives the exact solution of the scattering
// of a plane wave by a circular cylinder in 2D, for both polarizations (J.-M.
// Jin, "Theory and Computation of Electromagnetic Fields", Wiley-IEEE, chap.
// 6, written there with "exp(+j omega t)": its Hankel functions of the second
// kind are those of the first kind here). It is used in the driver to check the
// accuracy of the finite element solution, and to compute the reference values
// of the scattering, absorption and extinction efficiencies.
//
// Starting point for other models. For new scattering models, start from
// photonics tutorial P05, the same cylinder with PMLs: the Robin condition of
// this tutorial needs a large domain. This one remains the starting point for:
//  - other absorbing boundary conditions on the circle (higher-order
//    Bayliss–Turkel conditions), compared with the Mie series as here;
//  - quick estimates in a large domain, e.g. the scattering of fibers or
//    nanowires, magnetic materials included (the permeability is a parameter).

Include "plane_wave_scattering_ABC_2D_common.pro";

Group {
  // Physical regions:
  Cylinder   = Region[ 1 ];
  Background = Region[ 2 ];
  BndOuter   = Region[ 10 ];

  // Abstract regions:
  //  - "Vol_Wav": overall domain
  //  - "Vol_Scat_Wav": cylinder, support of the source of the scattered field
  //  - "Sur_Robin_Wav": outer boundary, with the Robin condition
  Vol_Wav       = Region[ {Cylinder, Background} ];
  Vol_Scat_Wav  = Region[ {Cylinder} ];
  Sur_Robin_Wav = Region[ {BndOuter} ];
}

Function {
  I[] = Complex[0, 1];
  deg2rad = Pi / 180;

  k0 = 2 * Pi / lambda0;
  n_bg = Sqrt[epsr_bg];
  k_bg = k0 * n_bg;

  epsr_scat[] = Complex[epsr_scat_re, epsr_scat_im];
  mur_scat[]  = Complex[mur_scat_re, mur_scat_im];

  // The functions "xi" and "chi" handle both polarizations (scalars here, see
  // the header). "xi_bg" and "chi_bg" are their values in the background:
  If(polarization == 0) // E parallel
    xi[ Cylinder ]    = 1 / mur_scat[];
    xi[ Background ]  = 1;
    chi[ Cylinder ]   = epsr_scat[];
    chi[ Background ] = epsr_bg;
    xi_bg = 1;
    chi_bg = epsr_bg;
  Else // H parallel
    xi[ Cylinder ]    = 1 / epsr_scat[];
    xi[ Background ]  = 1 / epsr_bg;
    chi[ Cylinder ]   = mur_scat[];
    chi[ Background ] = 1;
    xi_bg = 1 / epsr_bg;
    chi_bg = 1;
  EndIf

  // Incident plane wave and its gradient (needed in the scattered field
  // formulation when "xi" differs in the cylinder: H parallel, or magnetic
  // cylinder):
  theta0 = theta0_deg * deg2rad;
  k1x = -k_bg * Sin[theta0];
  k1y = -k_bg * Cos[theta0];
  k1[] = Vector[k1x, k1y, 0];
  ui[] = Exp[I[] * k1[] * XYZ[]];
  grad_ui[] = I[] * k1[] * ui[];

  // Robin condition "dn us = (i k_bg - kappa / (2 r_dom)) us" of the header,
  // with "kappa" given by the parameter "robin_curvature":
  robin[] = I[] * k_bg - robin_curvature / (2 * r_dom);
}

Group {
  Dom_H1_u_Wav = Region[ {Vol_Wav, Sur_Robin_Wav} ];
}

FunctionSpace {
  // Two types of mesh elements are available ("5Discretization/2Elements"):
  //
  //  - Straight elements, with the hierarchical basis functions of photonics
  //    tutorial P01, on a first-order mesh. The boundaries of the cylinder and
  //    of the domain are then approximated by polygons. This geometrical error
  //    decreases only as "h^2": from order 2 on, it eventually dominates and
  //    limits the convergence to "h^2" (see the driver).
  //
  //  - Curved (isoparametric) elements: the mesh has the order of the elements
  //    ("Mesh.ElementOrder" in "plane_wave_scattering_ABC_2D.geo"), so that the
  //    curved boundaries are represented by polynomials of the same order as
  //    the field. The basis functions are the same: the hierarchical functions
  //    are polynomials of degree "p" on the reference element whatever the
  //    order of the mesh, which maps them onto the curved elements (unlike the
  //    nodal functions "BF_Node" of GetDP tutorial 1, whose order is that of
  //    the mesh). The order of the mesh and that of the basis functions are
  //    independent choices (see GetDP tutorial 11). They are the same here up
  //    to order 4, the highest order of the meshes that GetDP reads; beyond,
  //    the mesh remains of order 4, whose geometrical error is far smaller
  //    than that of the polygons (see the study "orders" of the driver).
  //
  // On triangles, the order "p" has one function per node, "p - 1" per edge
  // and "(p - 1)(p - 2) / 2" per face (triangle), i.e. one at order 3 and 21
  // at order 8:
  { Name H1_u_Wav; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_H1Legendre; Order FE_order;
        Support Dom_H1_u_Wav; Entity Auto; }
    }
  }
}

// The Jacobian and the integration are automatic (see photonics tutorial P01).
// On a curved element, the Jacobian of the mapping from the reference element
// is not constant: the automatic Gauss rules take the order of the mesh into
// account, and use more points than on a straight element for the same basis
// functions.

Formulation {
  // Weak formulation of "div(xi grad us) + k0^2 chi us = -f" for the scattered
  // field (see photonics tutorial P01 for the derivation in 1D): find "us" such
  // that
  //
  //   - (xi grad us, grad u')_Vol_Wav + k0^2 (chi us, u')_Vol_Wav
  //     + (xi_bg dn us, u')_Sur_Robin_Wav + (f, u')_Vol_Wav = 0
  //
  // for all test functions "u'". The outer boundary lies in the background,
  // where "xi = xi_bg", and the Robin condition gives "dn us = robin us" there.
  // The source of the scattered field is "f = div((xi - xi_bg) grad ui) + k0^2
  // (chi - chi_bg) ui", which vanishes outside the cylinder. Its first part is
  // integrated by parts over the whole domain, hence the minus sign in front of
  // "(xi - xi_bg) grad ui" in the first source term below. There is no boundary
  // term: "xi - xi_bg" vanishes on the outer boundary. On the boundary of the
  // cylinder, where "(xi - xi_bg) grad ui" jumps, its divergence contains a
  // surface source, which this volume term includes: it creates the jump of the
  // normal flux of the scattered field, "xi_c dn us(inside) - xi_bg dn
  // us(outside) = -(xi_c - xi_bg) dn ui", required by the continuity of "xi dn
  // u" for the total field.

  { Name Helmholtz_u; Type FemEquation;
    Quantity {
      { Name u; Type Local; NameOfSpace H1_u_Wav; }
    }
    Equation {
      Integral { [ -xi[] * Dof{d u} , {d u} ];
        In Vol_Wav; }
      Integral { [ k0^2 * chi[] * Dof{u} , {u} ];
        In Vol_Wav; }
      Integral { [ xi_bg * robin[] * Dof{u} , {u} ];
        In Sur_Robin_Wav; }
      // The two source terms involve the incident field, which is not a
      // polynomial. The degree of their automatic Gauss rules is "2 p" for the
      // term with "grad u'" and "2 p + 1" for the term with "u'" (see
      // photonics tutorial P01), while the integrals of the PostProcessing use
      // "2 p + 2". "Integration Auto{n}" adds "n" degrees: both source terms
      // then use the same rule as the PostProcessing, as required by the
      // energy balance (see below):
      Integral { [ -(xi[] - xi_bg) * grad_ui[] , {d u} ];
        In Vol_Scat_Wav; Integration Auto{2}; }
      Integral { [ k0^2 * (chi[] - chi_bg) * ui[] , {u} ];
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

// Cross-sections and efficiencies. In 3D electromagnetic scattering, a power
// "P" [W] and the intensity "I_inc" [W/m^2] of the incident wave define the
// cross-section "sigma = P / I_inc" [m^2]. The dimensionless efficiencies
// normalize it by the geometric cross-section "A_geom", the area of the shadow
// of the particle: "Q_sca = sigma_sca / A_geom", "Q_abs = sigma_abs / A_geom"
// and "Q_ext = sigma_ext / A_geom" (e.g. "A_geom = Pi r_scat^2" for a sphere).
//
// In 2D:
//   - the power "P" is a power per unit length along the axis of the cylinder
//     [W/m];
//   - the incident intensity "I_inc" is still a power per unit area [W/m^2];
//   - the cross-sections "sigma = P / I_inc" are therefore widths [m];
//   - the shadow of the cylinder is its diameter "2 r_scat" [m]: the
//     efficiencies "Q = sigma / (2 r_scat)" are dimensionless, with the same
//     physical meaning as in 3D.
//
// Poynting vector. Splitting the total fields into incident and scattered
// parts, "E = Ei + Es" and "H = Hi + Hs", the time-averaged Poynting vector "S
// = (1/2) Re[E x conj(H)]" (with the time dependence "exp(-i omega t)" of
// photonics tutorial P01) is the sum of three terms, "S = S_i + S_s + S_ext":
//
//   - incident:     "S_i   = (1/2) Re[Ei x conj(Hi)]",
//   - scattered:    "S_s   = (1/2) Re[Es x conj(Hs)]",
//   - interference: "S_ext = (1/2) Re[Ei x conj(Hs) + Es x conj(Hi)]".
//
// Consider a closed curve surrounding the cylinder in the lossless background,
// with outward unit normal "n". The flux of "S_i" through it is zero: the plane
// wave carries as much power into the enclosed domain as out of it. The
// scattered power is the flux of "S_s", "P_sca = Integral of S_s . n", and the
// power absorbed in the cylinder is the power that enters through the curve,
// "P_abs = - Integral of S . n". The extinction power, defined as the flux of
// the interference term entering the curve, therefore satisfies
//
//   P_ext = - Integral of S_ext . n = P_sca + P_abs.
//
// From the vector fields to "u". For E parallel, "u = Ez", and "H" follows from
// Maxwell's equations ("curl E = i omega mu0 mur H"): on the curve,
//
//   S . n = 1 / (2 omega mu0) Im[conj(u) xi dn u],
//
// with "dn u = n . grad u" the normal derivative. For H parallel, "u = Hz", and
// the same expression holds with "epsilon0" in place of "mu0" (and "xi =
// epsr^-1", see above). The incident plane wave has a unit amplitude, "|ui| =
// 1", so its intensity is "I_inc = k_bg xi_bg / (2 omega mu0)" (or "epsilon0").
// Dividing the powers by "2 r_scat I_inc", the factor "1 / (2 omega mu0)" (or
// "1 / (2 omega epsilon0)") cancels, and the three efficiencies below carry the
// factor "1 / (2 r_scat xi_bg k_bg)". Below, "us" is the scattered field (the
// unknown "{u}" of the formulation) and "u = us + ui" the total field.
//
// Scattering efficiency "Q_sca": flux of "S_s" through the outer boundary
// "Sur_Robin_Wav",
//
//   Q_sca = 1 / (2 r_scat xi_bg k_bg) Integral of Im[xi_bg conj(us) dn us] on
//           Sur_Robin_Wav.
//
// On this boundary, the Robin condition gives the normal derivative, "dn us =
// robin us". Only the imaginary part of "robin", "k_bg", contributes (the
// curvature term is real), so "Im[xi_bg conj(us) dn us] = xi_bg k_bg |us|^2",
// and
//
//   Q_sca = 1 / (2 r_scat) Integral of |us|^2 on Sur_Robin_Wav.
//
// This value inherits the approximation of the Robin condition.
//
// Absorption efficiency "Q_abs": power dissipated in the lossy cylinder
// "Vol_Scat_Wav" (Poynting's theorem; with "exp(-i omega t)", losses correspond
// to "Im[chi] > 0" and "Im[xi] < 0"):
//
//   Q_abs = 1 / (2 r_scat xi_bg k_bg) Integral of [k0^2 Im[chi] |u|^2 - Im[xi]
//           |grad u|^2] in Vol_Scat_Wav.
//
// Extinction efficiency "Q_ext" and the optical theorem. The classical optical
// theorem gives the extinction from the amplitude of the field scattered in the
// forward direction; we use an equivalent form, a volume integral over the
// cylinder:
//
//   1. By definition, "P_ext = - Integral of S_ext . n" on the curve.
//   2. By the divergence theorem, this flux is the volume integral "P_ext = -
//      Integral of div(S_ext)" over the domain enclosed by the curve.
//   3. Both fields are defined everywhere, also inside the cylinder: "ui"
//      satisfies the equation of the background, "div(xi_bg grad ui) + k0^2
//      chi_bg ui = 0", and the total field "u" the true equation, "div(xi grad
//      u) + k0^2 chi u = 0". Combining both, the integral only involves the
//      differences between the two equations, i.e. the contrasts of the
//      materials:
//
//        P_ext = 1 / (2 omega mu0) Integral of Im[k0^2 (chi - chi_bg) conj(ui)
//                u - (xi - xi_bg) conj(grad ui) . grad u].
//
//   4. In the background, "chi = chi_bg" and "xi = xi_bg": the contrasts "chi -
//      chi_bg" and "xi - xi_bg" vanish everywhere outside the cylinder.
//   5. The integral therefore reduces to the cylinder "Vol_Scat_Wav":
//
//        Q_ext = 1 / (2 r_scat xi_bg k_bg) Integral of Im[k0^2 (chi - chi_bg)
//                conj(ui) u - (xi - xi_bg) conj(grad ui) . grad u] in
//                Vol_Scat_Wav.
//
// NB: the three efficiencies are computed independently. Energy conservation,
// "Q_ext = Q_sca + Q_abs", holds exactly for the finite element solution, up to
// the integration errors: testing the discrete weak formulation with
// "conj(us)" gives the same identity, as for the energy balance of photonics
// tutorial P01 in total field formulation (the boundary term gives "Q_sca",
// since "Im[robin] = k_bg"). Unlike with the scattered field formulation of
// P01, the incident field in the cylinder, which this manipulation involves,
// appears in the definitions themselves: "Q_ext" is computed from the same
// source terms as the formulation. The identity is exact if these terms are
// integrated with the same Gauss rule in the formulation and in the
// PostProcessing, hence the "Integration Auto{...}" of the source terms (see
// the Formulation): the balance then holds to round-off. (With the automatic
// rules of the source terms, which have fewer points than those of the
// PostProcessing, it would only hold up to the integration error of the
// non-polynomial incident field, here a few 1e-6 with the elements of order 1
// of the default mesh, 1e-9 with order 2.) The balance checks the consistency
// of the computation (source, signs, normalizations), not its accuracy: it
// would also hold with too few Gauss points, if they were the same on both
// sides. The accuracy is checked by comparison with the reference values of the
// Mie series, computed by the Python driver.

PostProcessing {
  { Name Wav; NameOfFormulation Helmholtz_u;
    Quantity {
      { Name u_sca; Value { Term { [ {u} ]; In Vol_Wav; } } }
      { Name u_inc; Value { Term { [ ui[] ]; In Vol_Wav; } } }
      { Name u_tot; Value { Term { [ {u} + ui[] ]; In Vol_Wav; } } }
      { Name Q_sca; Value { Integral { [ SquNorm[{u}] / (2 * r_scat) ];
            In Sur_Robin_Wav; } } }
      { Name Q_abs; Value { Integral {
            [ (k0^2 * Im[chi[]] * SquNorm[{u} + ui[]] - Im[xi[]] * SquNorm[{d u} + grad_ui[]])
              / (2 * r_scat * xi_bg * k_bg) ];
            In Vol_Scat_Wav; } } }
      { Name Q_ext; Value { Integral {
            [ Im[k0^2 * (chi[] - chi_bg) * Conj[ui[]] * ({u} + ui[])
                 - (xi[] - xi_bg) * Conj[grad_ui[]] * ({d u} + grad_ui[])]
              / (2 * r_scat * xi_bg * k_bg) ];
            In Vol_Scat_Wav; } } }
      // A combination of runtime variables is a constant, evaluated at any
      // point:
      { Name balance; Value { Term { [ $Q_sca + $Q_abs - $Q_ext ];
            In Vol_Wav; } } }
    }
  }
}

PostOperation {
  { Name Map_and_Cross_sections; NameOfPostProcessing Wav;
    Operation {
      // Fields, on elements of the order of the basis functions (see photonics
      // tutorial P01):
      Print[ u_inc, OnElementsOf Vol_Wav, Order FE_order, File "u_inc.pos" ];
      Print[ u_sca, OnElementsOf Vol_Wav, Order FE_order, File "u_sca.pos" ];
      Print[ u_tot, OnElementsOf Vol_Wav, Order FE_order, File "u_tot.pos" ];

      // Scattered field on a circle of radius "r_obs", for the comparison with
      // the Mie series in the driver. "OnGrid" with the runtime variables "$A",
      // "$B", "$C" samples a parametrized grid, here the circle "(r_obs
      // cos($A), r_obs sin($A))" with 360 points:
      Print[ u_sca, OnGrid {r_obs * Cos[$A], r_obs * Sin[$A], 0}
        {0 : 2 * Pi * 359 / 360 : 2 * Pi / 360, 0, 0}, Format Table,
        File "u_sca_circle.txt" ];

      // Efficiencies, written to text files, stored in runtime variables and
      // sent to the ONELAB GUI, and the energy balance check, obtained from the
      // runtime variables, as the relative error in photonics tutorial P01. It
      // is printed at a point, with "Format ValueOnly" (only its real and
      // imaginary parts, without the coordinates of the point):
      Print[ Q_sca[Sur_Robin_Wav], OnGlobal, Format Table, File "Q_sca.txt",
        StoreInVariable $Q_sca,
        SendToServer "7Efficiencies/0Scattering (FEM)"{0}, Color "LightGreen" ];
      Print[ Q_abs[Vol_Scat_Wav], OnGlobal, Format Table, File "Q_abs.txt",
        StoreInVariable $Q_abs,
        SendToServer "7Efficiencies/1Absorption (FEM)"{0}, Color "LightGreen" ];
      Print[ Q_ext[Vol_Scat_Wav], OnGlobal, Format Table, File "Q_ext.txt",
        StoreInVariable $Q_ext,
        SendToServer "7Efficiencies/2Extinction (FEM)"{0}, Color "LightGreen" ];
      Print[ balance, OnPoint {0, 0, 0}, Format ValueOnly, File "balance.txt",
        SendToServer "7Efficiencies/3Q_sca + Q_abs - Q_ext"{0},
        Color "MistyRose" ];

      // Parameters of the run, for the Mie series in the driver (see photonics
      // tutorial P02):
      Echo[ Sprintf(StrCat["%.16g %.16g %.16g %.16g %.16g %.16g %.16g %.16g",
          " %.16g %.16g %.16g"], r_scat, r_dom, r_obs, lambda0, epsr_bg,
          epsr_scat_re, epsr_scat_im, mur_scat_re, mur_scat_im, polarization,
          theta0_deg),
        Format Table, File "params.txt" ];
    }
  }
}
