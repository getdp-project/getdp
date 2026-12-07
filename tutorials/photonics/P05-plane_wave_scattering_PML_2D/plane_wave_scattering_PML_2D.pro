// Photonics tutorial P05: scattering of a plane wave by a circular cylinder in
// 2D, as in photonics tutorial P03 (both polarizations), in a domain truncated
// with perfectly matched layers (PMLs), Cartesian or cylindrical. The
// scattering efficiency is computed in three ways, one of them from the
// Fourier-Bessel coefficients of the scattered field, which are compared with
// the Mie coefficients in the driver.
//
// See P03 for the decoupling of the polarizations and the scattered field
// formulation, and photonics tutorial P04 for the PMLs in 1D. Unlike in P03,
// the materials are anisotropic: the PMLs are described by tensors (see "From
// tensors epsr and mur to xi and chi" below).
//
// Cartesian PMLs. In 1D (P04), a PML stretches the coordinate normal to the
// boundary, "dx -> dx / s", with "s = 1 + i sigma". Around a square domain,
// Cartesian PMLs stretch "x" in the layers along the left and right sides ("PML
// x"), "y" in the layers along the bottom and top sides ("PML y"), and both in
// the corners:
//
//   dx -> dx / sx,  dy -> dy / sy,
//
// with "sx = s" in the PML x and the corners, "sy = s" in the PML y and the
// corners, and "sx = sy = 1" elsewhere. A wave leaving the domain in any
// direction is damped in the layer it enters (the corners damp the waves
// leaving in both directions). In the background, "div(xi_bg grad u) + k0^2
// chi_bg u = 0" (see P03) becomes
//
//   (1 / sx) dx((xi_bg / sx) dx u) + (1 / sy) dy((xi_bg / sy) dy u)
//     + k0^2 chi_bg u = 0,
//
// and, after multiplication by "sx sy" (constant in each layer), takes the form
// "div(xi grad u) + k0^2 chi u = 0" of P03, with
//
//   xi = xi_bg diag(sy / sx, sx / sy),  chi = chi_bg sx sy.
//
// As in 1D, the PMLs are equivalent to absorbing materials, which are now
// anisotropic: "xi" is a tensor. Equivalently, the PMLs are materials with
// "epsr = epsr_bg L" and "mur = L", with "L = diag(sy / sx, sx / sy, sx sy)":
// this is the form used in 3D. In the corners, "sx = sy = s": "xi = xi_bg" is
// isotropic, and "chi = chi_bg s^2".
//
// Cylindrical PML. Around the circular domain of radius "r_dom" of P03, the
// radial coordinate is stretched instead: "dr -> dr / s" for "r > r_dom", i.e.
// "r -> r~ = r_dom + s (r - r_dom)". In polar coordinates, the equation in the
// background becomes
//
//   (1 / (s r~)) dr((xi_bg r~ / s) dr u) + (xi_bg / r~^2) dphi dphi u
//     + k0^2 chi_bg u = 0,
//
// and, after multiplication by "s r~ / r", takes again the form "div(xi grad u)
// + k0^2 chi u = 0", with
//
//   xi  = xi_bg (a e_r e_r + b e_phi e_phi),  a = r~ / (s r),  b = s r / r~,
//   chi = chi_bg s r~ / r,
//
// where "phi" is the polar angle (the angle "theta0" is the angle of incidence
// of the plane wave, see P03), "e_r" and "e_phi" are the radial and azimuthal
// unit vectors and "e_r e_r" the projection on "e_r" (a dyadic product). In the
// polar basis, "xi" is diagonal; in the Cartesian basis, it has off-diagonal
// (xy, yx) components, and it depends on the position through "r" (unlike the
// Cartesian PMLs, whose coefficients are constant in each layer). Nothing
// changes in the formulation: GetDP handles full tensors in "xi[] * Dof{d u}".
// In both cases, "det(xi / xi_bg) = 1" in the plane (x, y).
//
// The cylindrical PML has no corners, and the waves radiated by the cylinder
// reach it at normal incidence; the Cartesian PMLs fit any rectangular domain
// (e.g. a layered background, photonics tutorial P09), but the waves reach them
// at oblique incidence, up to grazing incidence near the corners. For a single
// cylinder, both give similar accuracies (see the driver).
//
// On the outer boundary of the PMLs, the field has been damped by a factor
// "exp(-k_bg sigma pml_thickness)" (at normal incidence): the boundary
// condition hardly matters. We keep the natural condition of the weak
// formulation, a homogeneous Neumann condition (the boundary term of photonics
// tutorial P01 is simply omitted, no "Constraint"); the homogeneous Dirichlet
// condition of P04 would work as well.
//
// Unlike the Robin condition of P03, whose error decreases only as a power of
// the domain radius, the PMLs can be made as accurate as desired at a fixed
// domain size: their reflection decreases exponentially with "k_bg sigma
// pml_thickness". In practice, the damping must remain resolved by the mesh: a
// large "sigma" damps the waves over a few elements, and the discrete PMLs will
// reflect, whatever their thickness. With the mesh of the background, "sigma"
// of order 1 and a thickness of about one wavelength are a good compromise (see
// the driver).
//
// Scattered field formulation. PMLs damp outgoing waves, but amplify incoming
// ones. The scattered field is outgoing, and the incident field is only needed
// in the cylinder, where it defines the source of the scattered field (see
// P03). The plane wave, on the other hand, comes from infinity: it is incoming
// on one side of the domain, and would be amplified by the PMLs on that side.
// With PMLs, a plane wave therefore requires the scattered field formulation.
// (For a point source, whose field is outgoing, the total field formulation
// works with PMLs: see photonics tutorial P07.)
//
// From tensors "epsr" and "mur" to "xi" and "chi". For a field invariant along
// z, in materials whose tensors do not couple the plane (x, y) with z, i.e. of
// the form
//
//   epsr = | epsr_T  0       |,   mur = | mur_T  0      |,
//          | 0       epsr_zz |          | 0      mur_zz |
//
// where "epsr_T" and "mur_T" are their 2x2 blocks in the plane (x, y) and
// "epsr_zz" and "mur_zz" their zz components (and similarly "L_T" and "L_zz"
// for the tensor "L" of the PMLs), the vector wave equation reduces to the
// scalar equation of photonics tutorial P03 with, for E parallel ("u = Ez"),
//
//   curl(mur^-1 curl(u z)) = -div(xi grad u) z,
//   xi = mur_T^T / det(mur_T),  chi = epsr_zz,
//
// where "^T" is the transpose, and for H parallel ("u = Hz") the same with epsr
// and mur exchanged: "xi = epsr_T^T / det(epsr_T)", "chi = mur_zz". For an
// isotropic material, this is "xi = 1 / mur" (or "1 / epsr") of P03. But "xi"
// is not "mur_T^-1" in general: for "mur_T = diag(a, b)", "xi = diag(1 / b, 1 /
// a)", the components are inverted and swapped. For the PMLs, "mur = L" (the
// background is non-magnetic) and "epsr = epsr_bg L", with "L_T" symmetric and
// "det(L_T) = 1": the formula then gives "xi = xi_bg L_T", the components of
// "L" in the plane written above, which "mur_T^-1" would have swapped. This
// holds for the cylindrical PML as well, although "L_T" has off-diagonal
// components in the Cartesian basis: its transpose and its determinant are the
// same in any orthonormal basis, such as the polar one.
//
// Attention is needed when "xi" is computed from given tensors "epsr" and
// "mur", rather than from a stretching of the coordinates as here:
//  - an anisotropic material with its axes in the plane (e.g. a uniaxial or
//    biaxial crystal; unlike for the PMLs, "det(epsr_T) != 1" in general): for
//    E parallel, only "epsr_zz" enters ("chi"); for H parallel,
//    "xi = epsr_T^T / det(epsr_T)", whose components are swapped with respect
//    to "epsr_T^-1";
//  - a non-symmetric tensor (a gyrotropic medium, e.g. magneto-optic, with
//    antisymmetric off-diagonal components in the plane): the transpose matters
//    as well, and "xi" is non-symmetric;
//  - components coupling the plane with z (e.g. a crystal whose axes are tilted
//    out of the plane): the two polarizations no longer decouple, and the
//    vector formulation is required (in 2D, the conical formulation of
//    photonics tutorial P15).
//
// Starting point for other models. Any 2D scattering problem in a homogeneous
// background: only the geometry changes, the PMLs and the efficiencies follow:
//  - nanowires of any cross-section, or several of them (dimers, photonic
//    molecules, small arrays): all in the region "Cylinder" of the .geo if they
//    share the material, inside the circle of radius "r_dom" where the
//    cross-sections are computed;
//  - plasmonic nanowires, as the silver one of the driver: a tabulated
//    permittivity at each wavelength, and rounded edges (the fields are
//    singular at sharp metal corners);
//  - high-index (Mie) resonators and their directional scattering: the
//    Fourier–Bessel coefficients "a_n" computed here give the multipole content
//    (photonics tutorial P17 does it in 3D);
//  - anisotropic materials (2D transformation optics, cloaks): tensors in the
//    Function block, as the PMLs already are.

Include "plane_wave_scattering_PML_2D_common.pro";

Group {
  // Physical regions:
  // (with Cartesian PMLs, the background is split by the circle of radius
  // r_dom, see the .geo file)
  Cylinder      = Region[ 1 ];
  BackgroundIn  = Region[ 2 ];
  BackgroundOut = Region[ 7 ];
  PmlX          = Region[ 3 ];
  PmlY          = Region[ 4 ];
  PmlXY         = Region[ 5 ];
  PmlCyl        = Region[ 6 ];
  Circle        = Region[ 10 ];
  Background    = Region[ {BackgroundIn, BackgroundOut} ];

  // Abstract regions:
  //  - "Vol_Wav": overall domain (including the PMLs)
  //  - "Vol_Phys_Wav": physical domain (without the PMLs)
  //  - "Vol_Pml_Wav": PMLs (Cartesian or cylindrical, depending on the mesh)
  //  - "Vol_Scat_Wav": cylinder, support of the source of the scattered field
  //  - "Sur_Flux_Wav": circle of radius r_dom (interface between the
  //    background and the cylindrical PML, or curve inside the background with
  //    Cartesian PMLs), on which the scattered power and the Fourier-Bessel
  //    coefficients are computed
  //  - "Vol_Trace_Wav": elements of the background inside the circle, adjacent
  //    to it (see "Trace" below)
  Vol_Phys_Wav  = Region[ {Cylinder, Background} ];
  Vol_Pml_Wav   = Region[ {PmlX, PmlY, PmlXY, PmlCyl} ];
  Vol_Wav       = Region[ {Vol_Phys_Wav, Vol_Pml_Wav} ];
  Vol_Scat_Wav  = Region[ {Cylinder} ];
  Sur_Flux_Wav  = Region[ {Circle} ];
  Vol_Trace_Wav = ElementsOf[ BackgroundIn, ConnectedTo Sur_Flux_Wav ];
}

Function {
  I[] = Complex[0, 1];
  deg2rad = Pi / 180;

  k0 = 2 * Pi / lambda0;
  k_bg = k0 * n_bg;

  epsr_scat[] = Complex[epsr_scat_re, epsr_scat_im];
  mur_scat[]  = Complex[mur_scat_re, mur_scat_im];

  // The functions "xi" and "chi" of photonics tutorial P03, with their values
  // "xi_bg" and "chi_bg" in the background:
  If(polarization == 0) // E parallel
    xi[ Cylinder ]    = 1 / mur_scat[];
    chi[ Cylinder ]   = epsr_scat[];
    xi_bg = 1;
    chi_bg = epsr_bg;
  Else // H parallel
    xi[ Cylinder ]    = 1 / epsr_scat[];
    chi[ Cylinder ]   = mur_scat[];
    xi_bg = 1 / epsr_bg;
    chi_bg = 1;
  EndIf
  xi[ Background ]  = xi_bg;
  chi[ Background ] = chi_bg;

  // PMLs (see above). The z component of the tensor "xi" plays no role ("grad
  // u" has no z component):
  s_pml[] = Complex[1, pml_sigma];
  // Radius and radial unit vector (also used for the cross-sections below):
  r[] = Norm[XYZ[]];
  e_r[] = XYZ[] / r[];
  If(pml_type == 0)
    sx[ Region[{PmlX, PmlXY}] ] = s_pml[];
    sx[ PmlY ]                  = 1;
    sy[ Region[{PmlY, PmlXY}] ] = s_pml[];
    sy[ PmlX ]                  = 1;
    xi[ Vol_Pml_Wav ]  = xi_bg * TensorDiag[sy[] / sx[], sx[] / sy[], 1];
    chi[ Vol_Pml_Wav ] = chi_bg * sx[] * sy[];
  Else
    // "SquDyadicProduct[v]" is the dyadic product "v v" of a vector by itself:
    e_phi[] = Vector[-CompY[e_r[]], CompX[e_r[]], 0];
    r_t[] = r_dom + s_pml[] * (r[] - r_dom);
    xi[ Vol_Pml_Wav ] = xi_bg * (r_t[] / (s_pml[] * r[]) * SquDyadicProduct[e_r[]]
      + s_pml[] * r[] / r_t[] * SquDyadicProduct[e_phi[]]);
    chi[ Vol_Pml_Wav ] = chi_bg * s_pml[] * r_t[] / r[];
  EndIf

  // Incident plane wave and its gradient, as in photonics tutorial P03. They
  // are only evaluated outside the PMLs, where they are not stretched:
  theta0 = theta0_deg * deg2rad;
  k1x = -k_bg * Sin[theta0];
  k1y = -k_bg * Cos[theta0];
  k1[] = Vector[k1x, k1y, 0];
  ui[] = Exp[I[] * k1[] * XYZ[]];
  grad_ui[] = I[] * k1[] * ui[];
}

// The circle is included in the support of the scattered field, so that "us"
// can be evaluated on its elements (see the cross-sections below):
Group {
  Dom_H1_u_Wav = Region[ {Vol_Wav, Sur_Flux_Wav} ];
}

FunctionSpace {
  // Hierarchical functions of order "FE_order", on straight or curved
  // elements, as in photonics tutorial P03:
  { Name H1_u_Wav; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_H1Legendre; Order FE_order;
        Support Dom_H1_u_Wav; Entity Auto; }
    }
  }
}

Formulation {
  // Weak formulation of photonics tutorial P03, without the boundary term of
  // the Robin condition: find the scattered field "us" such that
  //
  //   - (xi grad us, grad u')_Vol_Wav + k0^2 (chi us, u')_Vol_Wav
  //     + (f, u')_Vol_Wav = 0
  //
  // for all test functions "u'", where "xi" is a tensor in the PMLs and "f" is
  // the source of the scattered field of P03, supported by the cylinder.
  { Name Helmholtz_u; Type FemEquation;
    Quantity {
      { Name u; Type Local; NameOfSpace H1_u_Wav; }
    }
    Equation {
      // The degrees of the automatic Gauss rules are raised to that of the
      // integrals of the PostProcessing, "2 p + 2", as required by the energy
      // balance (see below and photonics tutorial P03): for the first two
      // terms because the coefficients of the cylindrical PMLs vary with "r"
      // and are not counted in the degree of a term (see photonics tutorial
      // P01), for the source terms because of the incident field, as in P03:
      Integral { [ -xi[] * Dof{d u} , {d u} ];
        In Vol_Wav; Integration Auto{4}; }
      Integral { [ k0^2 * chi[] * Dof{u} , {u} ];
        In Vol_Wav; Integration Auto{2}; }
      Integral { [ -(xi[] - xi_bg) * grad_ui[] , {d u} ];
        In Vol_Scat_Wav; Integration Auto{2}; }
      Integral { [ k0^2 * (chi[] - chi_bg) * ui[] , {u} ];
        In Vol_Scat_Wav; Integration Auto{1}; }
    }
  }
}

// Cross-sections. See photonics tutorial P03 for the definitions, and for the
// absorption and extinction efficiencies "Q_abs" and "Q_ext" (optical theorem):
// this is the same problem, with another truncation method. There remains the
// scattering efficiency "Q_sca", the flux of the scattered field through a
// curve surrounding the cylinder, here the circle "Sur_Flux_Wav" of radius
// r_dom:
//
//   Q_sca = 1 / (2 r_scat k_bg) Integral of Im[conj(us) dn us] on the circle,
//
// where "dn us = n . grad us" is the normal derivative, with "n" the outward
// unit normal. In P03, "dn us" was given by the Robin condition, and inherited
// its approximation. In general, the normal derivative is not directly
// available: the gradient of the finite element field is discontinuous across
// the elements. Three ways of computing "Q_sca" follow.
//
// 1. Flux of the normal derivative. In a formulation (but not in a
//    post-processing), "Trace[{d u}, Vol_Trace_Wav]" evaluates "grad us", at a
//    point of an element of the circle, in the adjacent element of the
//    background inside the circle (the group "Vol_Trace_Wav" defined above),
//    where it is fully defined. The normal derivative "dnu" is then obtained
//    on the circle by solving an auxiliary problem after the main one: the
//    projection (in the L2 sense) of "n . grad us" on the space "H1_dnu_Wav"
//    of the nodal functions of the circle,
//
//   (dnu, u')_Sur_Flux_Wav = (n . grad us, u')_Sur_Flux_Wav
//
// for all test functions "u'" of "H1_dnu_Wav". On the circle, "conj(us)"
// belongs to this space (same functions as for "us"): "(dnu, conj(us))" is
// exactly the integral of "conj(us) dn us", and the projection loses nothing.
// The resulting "Q_sca_trace" is nevertheless the least accurate of the three
// values: it relies on the normal derivative on a curve, which, like the
// gradient, only converges as "h^p" (with "h" the size of the elements and "p"
// their order), whereas the power absorbed in the PMLs and the Fourier-Bessel
// coefficients below (integrals of "us" itself, not of its gradient) converge
// as "h^2p".
//
// 2. Power absorbed in the PMLs. The scattered field enters the PMLs and is
//    absorbed there (no power leaves through the outer boundary of the PMLs,
//    where "dn us = 0"): the scattered power is the power absorbed in the PMLs,
//    given by the same formula as the absorption in the cylinder, with the
//    tensor "xi" (with "a . b" the scalar product of two vectors):
//
//   Q_sca_pml = 1 / (2 r_scat xi_bg k_bg) (k0^2 Im[chi] |us|^2 - Im[conj(grad
//               us) . (xi grad us)], 1)_Vol_Pml_Wav.
//
// The PMLs are not ordinary absorbing materials: the integrand is not positive
// everywhere, as "Im[xi]" has positive components in some directions. Its
// integral, however, is the power that enters the PMLs through their inner
// boundary: it is exactly (to round-off) the flux given by the weak
// formulation itself, i.e. the boundary term of photonics tutorial P01,
// obtained by writing the formulation in the physical domain only, with the
// test functions of the nodes of that boundary. It is also a volume integral,
// which converges as "h^2p". Consequently, the energy balance "Q_ext =
// Q_sca_pml + Q_abs" holds to round-off, as with the Robin condition in P03
// (the PMLs take the place of the boundary term), since the formulation and
// the PostProcessing use the same Gauss rules (see the Formulation). With the
// automatic rules of the formulation, it would only hold up to the integration
// errors: about 1e-9 with the default parameters, but only 1e-4 to 1e-6 with
// the cylindrical PMLs, whose coefficients vary within the elements.
// "Q_sca_trace" and "Q_sca_fb" (below) satisfy it up to their discretization
// error (and, for "Q_sca_fb", the truncation of the series at "n_max").
//
// 3. Fourier-Bessel coefficients. Outside of the cylinder, the scattered field
//    can be expanded in a Fourier-Bessel series, as the Mie series of the
//    driver of P03 (the analytical solution, whose coefficients are those
//    computed here for the exact field):
//
//      us = sum_n (-1)^n a_n H_n(k_bg r) exp(i n (phi + theta0)),
//
//    with "H_n" the Hankel function of the first kind (outgoing waves), "phi"
//    the polar angle and "theta0" the angle of incidence of the plane wave. By
//    orthogonality of the "exp(i n phi)" on a circle of radius "r", the
//    coefficients follow from an integral of "us" (and not of its normal
//    derivative) on the circle:
//
//      a_n = (-1)^n exp(-i n theta0) / (2 Pi r H_n(k_bg r)) Integral of us
//            exp(-i n phi) on the circle,
//
//    (the length element on the circle is "r dphi"), and the scattering
//    efficiency follows as in the Mie series ("fb" for Fourier-Bessel):
//
//      Q_sca_fb = 2 / (k_bg r_scat) sum_n |a_n|^2,
//
//    the sum being truncated to "|n| <= n_max" (the coefficients decrease
//    quickly once "n" exceeds "k_bg r_scat"). Two strategies can be used:
//
//      a. Export the values of "us" on a circle between the cylinder and the
//         PMLs as a text file (see "Print[ u_sca, OnGrid ... ]" below), and
//         compute the integrals, e.g. in Python. The circle does not need to
//         be a curve of the mesh, but the integrals are then computed from
//         sampled values (e.g. with the trapezoidal rule).
//      b. Compute the integrals in GetDP, as done here: they are computed with
//         Gauss points on the elements of the circle, from the finite element
//         field itself, which is more accurate. The circle must then be a
//         curve of the mesh: it is the inner boundary of the cylindrical PML,
//         or a curve inside the background with Cartesian PMLs (see the .geo
//         file). With straight elements, the circle is approximated by a
//         polygon, and the accuracy of the coefficients is limited by this
//         approximation: curved elements are much more accurate (see the
//         driver).
//
//    As integrals of "us" against smooth functions, the coefficients converge
//    faster than the field itself, as "h^2p" (see the driver).

Function {
  // Outward unit normal on the circle. GetDP provides "Normal[]" on the
  // elements of a curve, but its orientation depends on that of the element,
  // it is computed from the end points of the element (the chord, for curved
  // elements), and it is not available for curved elements of order 3 or 4: the
  // exact normal of the circle is used instead.
  n_out[] = e_r[];
  // Polar angle, for the Fourier-Bessel coefficients:
  phi[] = Atan2[Y[], X[]];
}

FunctionSpace {
  // Normal derivative of the scattered field on the circle: functions of the
  // circle, of the same order as "us" (straight or curved elements):
  { Name H1_dnu_Wav; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_H1Legendre; Order FE_order;
        Support Sur_Flux_Wav; Entity Auto; }
    }
  }
}

Formulation {
  // Auxiliary problem: projection of the normal derivative on the circle (see
  // above). The quantity "u" is not an unknown of this formulation (there
  // is no "Dof{u}"): it is the solution of the system "Sys_Wav", computed
  // before (see the resolution).
  //
  // "Vol_Trace_Wav" must be defined with "ConnectedTo" (see the groups): it
  // gives, for each element of the circle, the element of the background inside
  // the circle that shares its nodes. With other groups (e.g. "OnOneSideOf"),
  // GetDP searches for the adjacent elements geometrically (this is meant for
  // non-conforming meshes), and adds the contributions of all the elements
  // close to the element of the circle, which is wrong here.
  { Name Projection_dnu; Type FemEquation;
    Quantity {
      { Name u; Type Local; NameOfSpace H1_u_Wav; }
      { Name dnu; Type Local; NameOfSpace H1_dnu_Wav; }
    }
    Equation {
      Integral { [ Dof{dnu} , {dnu} ];
        In Sur_Flux_Wav; }
      Integral { [ -n_out[] * Trace[{d u}, Vol_Trace_Wav] , {dnu} ];
        In Sur_Flux_Wav; }
    }
  }
}

Resolution {
  // The two systems are solved one after the other: the auxiliary system
  // "Projection_dnu" (whose unknowns are the values of "dnu" on the circle)
  // uses the solution of "Sys_Wav":
  { Name Wav;
    System {
      { Name Sys_Wav; NameOfFormulation Helmholtz_u; Type Complex; }
      { Name Projection_dnu; NameOfFormulation Projection_dnu; Type Complex; }
    }
    Operation {
      Generate[Sys_Wav]; Solve[Sys_Wav]; // SaveSolution[Sys_Wav];
      Generate[Projection_dnu]; Solve[Projection_dnu];
      // SaveSolution[Projection_dnu];
    }
  }
}

PostProcessing {
  // Post-processing of the formulation "Projection_dnu", which involves
  // both "u" and "dnu":
  { Name Wav; NameOfFormulation Projection_dnu;
    Quantity {
      // The incident field, and hence the total field, are only defined in the
      // physical domain:
      { Name u_sca; Value { Term { [ {u} ]; In Vol_Wav; } } }
      { Name u_inc; Value { Term { [ ui[] ]; In Vol_Phys_Wav; } } }
      { Name u_tot; Value { Term { [ {u} + ui[] ]; In Vol_Phys_Wav; } } }
      // Fourier-Bessel coefficients of the scattered field (see above; "Jn +
      // i Yn" is the Hankel function "H_n"). In the loop of the parser "For ...
      // EndFor" (see photonics tutorial P02), "~{n}" appends "_" and the value
      // of "n" to a name, which gives one quantity per coefficient ("a_n_0",
      // "a_n_1", ...; see GetDP tutorial 10):
      For n In {-n_max : n_max}
        { Name a_n~{n}; Value { Integral {
              [ Exp[I[] * n * (Pi - theta0 - phi[])] * {u}
                / (2 * Pi * r[] * (Jn[n, k_bg * r[]] + I[] * Yn[n, k_bg * r[]])) ];
              In Sur_Flux_Wav; } } }
      EndFor
      // Scattering efficiency from the coefficients, stored in runtime
      // variables by the PostOperation: GetDP adds the terms of a quantity, so
      // the sum over "n" is a loop over its terms:
      { Name Q_sca_fb; Value {
          For n In {-n_max : n_max}
            Term { [ 2 / (k_bg * r_scat) * SquNorm[$a_n~{n}] ];
              In Vol_Wav; }
          EndFor } }
      { Name Q_sca_trace; Value { Integral {
            [ Im[Conj[{u}] * {dnu}] / (2 * r_scat * k_bg) ];
            In Sur_Flux_Wav; } } }
      { Name Q_sca_pml; Value { Integral {
            [ (k0^2 * Im[chi[]] * SquNorm[{u}] - Im[Conj[{d u}] * (xi[] * {d u})])
              / (2 * r_scat * xi_bg * k_bg) ];
            In Vol_Pml_Wav; } } }
      { Name Q_abs; Value { Integral {
            [ (k0^2 * Im[chi[]] * SquNorm[{u} + ui[]] - Im[xi[]] * SquNorm[{d u} + grad_ui[]])
              / (2 * r_scat * xi_bg * k_bg) ];
            In Vol_Scat_Wav; } } }
      { Name Q_ext; Value { Integral {
            [ Im[k0^2 * (chi[] - chi_bg) * Conj[ui[]] * ({u} + ui[])
                 - (xi[] - xi_bg) * Conj[grad_ui[]] * ({d u} + grad_ui[])]
              / (2 * r_scat * xi_bg * k_bg) ];
            In Vol_Scat_Wav; } } }
      { Name balance; Value { Term { [ $Q_sca_pml + $Q_abs - $Q_ext ];
            In Vol_Wav; } } }
    }
  }
}

PostOperation {
  { Name Map_and_Cross_sections; NameOfPostProcessing Wav;
    Operation {
      // Fields (see photonics tutorial P03); the scattered field is also
      // printed in the PMLs, where it is damped:
      Print[ u_inc, OnElementsOf Vol_Phys_Wav, Order FE_order,
        File "u_inc.pos" ];
      Print[ u_sca, OnElementsOf Vol_Wav, Order FE_order, File "u_sca.pos" ];
      Print[ u_tot, OnElementsOf Vol_Phys_Wav, Order FE_order,
        File "u_tot.pos" ];

      // Scattered field on the circle of radius "r_obs", for the driver (see
      // photonics tutorial P03):
      Print[ u_sca, OnGrid {r_obs * Cos[$A], r_obs * Sin[$A], 0}
        {0 : 2 * Pi * 359 / 360 : 2 * Pi / 360, 0, 0}, Format Table,
        File "u_sca_circle.txt" ];

      // Fourier-Bessel coefficients, in the files "a_n_<n + n_max>.txt", and
      // scattering efficiency computed from them. "Q_sca_fb" is a "Term" (a
      // constant, from the runtime variables): it is evaluated at a point, as
      // "balance" below ("OnGlobal" applies to integrals, and would give 0):
      For n In {-n_max : n_max}
        Print[ a_n~{n}[Sur_Flux_Wav], OnGlobal, Format Table,
          File Sprintf["a_n_%g.txt", n_max + n], StoreInVariable $a_n~{n} ];
      EndFor
      Print[ Q_sca_fb, OnPoint {0, 0, 0}, Format ValueOnly, File "Q_sca_fb.txt",
        SendToServer "7Efficiencies/3Scattering, Fourier-Bessel coefficients (FEM)"{0},
        Color "LightGreen" ];

      // Efficiencies and residual of the energy balance:
      Print[ Q_abs[Vol_Scat_Wav], OnGlobal, Format Table, File "Q_abs.txt",
        StoreInVariable $Q_abs,
        SendToServer "7Efficiencies/1Absorption (FEM)"{0}, Color "LightGreen" ];
      Print[ Q_ext[Vol_Scat_Wav], OnGlobal, Format Table, File "Q_ext.txt",
        StoreInVariable $Q_ext,
        SendToServer "7Efficiencies/2Extinction (FEM)"{0}, Color "LightGreen" ];
      Print[ Q_sca_trace[Sur_Flux_Wav], OnGlobal, Format Table,
        File "Q_sca_trace.txt",
        SendToServer "7Efficiencies/4Scattering, normal derivative (FEM)"{0},
        Color "LightGreen" ];
      Print[ Q_sca_pml[Vol_Pml_Wav], OnGlobal, Format Table, File "Q_sca_pml.txt",
        StoreInVariable $Q_sca_pml,
        SendToServer "7Efficiencies/5Scattering, PML absorption (FEM)"{0},
        Color "LightGreen" ];
      Print[ balance, OnPoint {0, 0, 0}, Format ValueOnly, File "balance.txt",
        SendToServer "7Efficiencies/6Q_sca_pml + Q_abs - Q_ext"{0},
        Color "MistyRose" ];

      // Parameters of the run, for the Mie series in the driver (see photonics
      // tutorial P02):
      Echo[ Sprintf(StrCat["%.16g %.16g %.16g %.16g %.16g %.16g %.16g %.16g",
          " %.16g %.16g %.16g %.16g %.16g %.16g"], r_scat, r_dom, r_obs, lambda0,
          epsr_bg, epsr_scat_re, epsr_scat_im, mur_scat_re, mur_scat_im,
          polarization, theta0_deg, pml_type, pml_sigma, n_max),
        Format Table, File "params.txt" ];
    }
  }
}
