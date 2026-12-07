// Photonics tutorial P01: scattering of a plane wave by a slab in 1D, in a
// domain truncated with an exact absorbing (Robin) boundary condition.
//
// This first photonics tutorial computes the "diffraction" of a plane wave in
// time-harmonic regime at normal incidence by a homogeneous layer of finite
// thickness (aka the "slab" problem), embedded in a homogeneous background. It
// assumes that GetDP tutorials 1 to 5 have been studied: the general structure
// of a ".pro" file (Group, Function, Constraint, FunctionSpace, Jacobian,
// Integration, Formulation, Resolution, PostProcessing, PostOperation) is not
// explained again here, only what is new. The automatic Jacobian and
// integration used below are those of GetDP tutorial 5, and the hierarchical
// basis functions of high order those of GetDP tutorial 11.
//
// Time convention. We consider time-harmonic fields with the convention used in
// physics and optics textbooks (see J. A. Kong, "Electromagnetic Wave Theory",
// W. C. Chew, "Waves and Fields in Inhomogeneous Media", L. Novotny and B.
// Hecht, "Principles of Nano-Optics", J. D. Jackson, "Classical
// Electrodynamics"...), where the time dependence is "exp(-i omega t)":
//
//   E(x, y, z, t) = Re( E(x, y, z) exp(-i omega t) ),
//
// which is the opposite of the convention of GetDP tutorials 4 and 5 ("exp(+i
// omega t)", common in electrical and microwave engineering). With "exp(-i
// omega t)", a plane wave propagating towards increasing x reads "exp(+i k x)",
// and a passive (lossy) medium with Joule losses has a permittivity with
// positive imaginary part. The built-in operators and functions of GetDP that
// involve time ("DtDof", "Dt", "F_Cos_wt_p", the "Frequency" of a complex
// system) assume "exp(+i omega t)": we never use them in the photonics
// tutorials, and write all the frequency dependence explicitly through the
// free-space wavenumber "k0 = omega / c = 2 Pi / lambda0".
//
// Physical model. In a non-magnetic medium (relative permeability equal to 1)
// with relative permittivity "epsr", without any sources "J", the electric
// field satisfies the vector wave equation (obtained from the Faraday and
// Maxwell-Ampere equations, see GetDP tutorial 5)
//
//   - curl curl E + k0^2 epsr E = 0.
//
// Throughout the photonics tutorials we write the equations as in these
// textbooks, where the Helmholtz equation in a homogeneous medium reads
// "Laplacian u + k^2 u = 0" (since "- curl curl = Laplacian - grad div"). GetDP
// tutorial 5 writes the same equation with the opposite overall sign: this only
// changes the signs of the terms in the Formulation, not the solution. Note
// that with a relative permeability different from 1 and a current density J,
// the wave equation would read "- curl [ mu_r^-1 curl E ] + k0^2 epsr E = -i
// omega mu0 J".
//
// In this 1D problem, the permittivity only depends on "x", and the incident
// plane wave propagates along x with its electric field along y (or z, it does
// not matter at normal incidence). The field then reads "E = (0, u(x), 0)", and
// the vector wave equation reduces to the 1D Helmholtz equation
//
//   dx dx u + k0^2 epsr(x) u = 0,
//
// with "dx" the derivative with respect to x (so that "dx dx u" is the second
// derivative), "epsr = epsr_bg" in the background and "epsr = epsr_slab" in the
// slab. (We keep the prime for test functions, written "u'" as in the GetDP
// tutorials.) There is no source term "J" in this equation, which holds in a
// bounded domain containing the slab: the sources of the incident plane wave
// lie outside it, at -infinity. This 1D problem describes a 3D plane wave at
// normal incidence on an infinite slab, and in 3D a plane wave is the idealized
// field of sources infinitely far away: far from a localized source (a laser,
// an antenna), the outgoing spherical wave is locally plane, and over a region
// of given size its wavefronts become flat as the source moves away. (A plane
// wave is also, exactly, the field radiated by an infinite current sheet: this
// is how the incident wave is created in photonics tutorial P12.) The incident
// wave therefore enters the problem not through the equation but through the
// conditions imposed on the solution: on the boundary through which it enters
// (total field formulation), or through the decomposition "u = ui + us", the
// radiation condition applying to the scattered field "us" only (scattered
// field formulation), as explained below.
//
// Total and scattered fields. There are usually two approaches to deal with
// direct problems in electromagnetism: the numerical unknown can be the total
// or the scattered field. The unknown total field "u" is the sum of the known
// incident field "ui" (field that exists when removing the slab, defined
// everywhere in space) and of the unknown scattered field "us":
//
//   u = ui + us,  with  ui(x) = exp(i k_bg x)  and  k_bg = k0 Sqrt[epsr_bg].
//
// The incident plane wave solves the Helmholtz equation in the background
// alone, "dx dx ui + k0^2 epsr_bg ui = 0". Note that this last equation does
// not have any source "J" either: plane waves are (generalized) eigenmodes of
// the homogeneous background. They are not square integrable: a plane wave
// carries a finite power per unit area, but an infinite energy over the whole
// space, which makes it an idealization (the limit of a wide beam, or of the
// field of a distant source). In other words, we are shining the slab with a
// mode of the background, a concept that extends to other incident fields,
// such as the regular spherical waves that excite the scatterer of photonics
// tutorial P19. Subtracting it from the equation for "u" gives the equation
// for the scattered field:
//
//   dx dx us + k0^2 epsr us = k0^2 (epsr_bg - epsr) ui.
//
// The scattered field is thus radiated by an equivalent source that vanishes
// outside the slab, where "epsr = epsr_bg". In 1D, this radiation from the slab
// consists of "outgoing" plane waves (propagating towards +/- infinity on the
// right/left), which can be truncated exactly using a Robin condition.
//
// We implement both the total field and the scattered field formulations
// (available under "2Plane wave/1Formulation" in the ONELAB menu): they lead to
// the same total field, but the way the incident wave enters the problem
// differs (a volume source in the slab, or a surface source on the left
// boundary, which is detailed in the Formulation below). Depending on the
// problem, the choice of total/scattered field formulation is often dictated by
// its ease of implementation. For instance, the scattered field formulation is
// the one that generalizes easily to 2D and 3D isolated scatterers (photonics
// tutorials P03, P05, ...), and the total field formulation is easy to
// implement in grating problems (P10, P12, P14).
//
// Radiation condition and truncation of the domain. The background extends to
// infinity on both sides of the slab and obviously cannot be meshed entirely.
// Outside the slab the scattered field is "outgoing": it is a plane wave
// propagating away from the slab, proportional to "exp(-i k_bg x)" on the left
// and to "exp(+i k_bg x)" on the right. Both satisfy a first-order differential
// relation, which can be imposed at any point of the background to truncate the
// domain:
//
//   dx us = -i k_bg us  on the left boundary, dx us = +i k_bg us  on the right
//   boundary.
//
// This is a Robin boundary condition (as the convection condition of GetDP
// tutorial 2), called an absorbing boundary condition (ABC). In 1D it is exact:
// the truncated problem has exactly the same solution as the infinite one,
// wherever the boundaries are placed (since dx (exp(-i k_bg x)) = -i k_bg
// exp(-i k_bg x)). This is no longer true in 2D and 3D, where ABCs are only
// approximations (photonics tutorial P03), and where we will use perfectly
// matched layers instead (introduced in 1D in photonics tutorial P04, and used
// in 2D from photonics tutorial P05).
//
// Starting point for other models. Any stack of layers at normal incidence, by
// adding regions to the .geo and their permittivities to the Function block:
//  - anti-reflection coatings, Bragg mirrors and thin-film filters (photonics
//    tutorial P02 gives the band gaps of the periodic stacks);
//  - absorption in thin films (photovoltaic absorbers, metallic films): a
//    tabulated permittivity at each wavelength, from refidx as in the drivers
//    of photonics tutorials P14 and P17;
//  - graded-index layers (gradual anti-reflection coatings, holographic notch
//    filters): a permittivity that depends on "X[]" in the Function block;
//  - oblique incidence: the layer limit of photonics tutorial P10 (2D), and
//    photonics tutorial P12 (3D, any polarization).

Include "plane_wave_scattering_slab_ABC_1D_common.pro";

Group {
  // Physical regions:
  BackgroundLeft  = Region[ 1 ];
  Slab            = Region[ 2 ];
  BackgroundRight = Region[ 3 ];
  BndLeft         = Region[ 10 ];
  BndRight        = Region[ 11 ];

  // Abstract regions (see GetDP tutorial 1); the suffix "_Wav" refers to wave
  // problems, as in GetDP tutorial 5:
  //  - "Vol_Wav": overall domain
  //  - "Vol_Scat_Wav": region where "epsr" differs from "epsr_bg", i.e. support
  //    of the source of the scattered field
  //  - "Sur_Robin_Wav": boundaries with the absorbing boundary condition, a
  //    Robin condition
  //  - "Sur_Inc_Wav": boundary through which the incident wave enters the
  //    domain (used by the total field formulation)
  Vol_Wav       = Region[ {BackgroundLeft, Slab, BackgroundRight} ];
  Vol_Scat_Wav  = Region[ {Slab} ];
  Sur_Robin_Wav = Region[ {BndLeft, BndRight} ];
  Sur_Inc_Wav   = Region[ {BndLeft} ];
}

Function {
  // We conveniently define the imaginary unit i:
  I[] = Complex[0, 1];

  // Free-space wavenumber:
  k0 = 2 * Pi / lambda0;

  // the background optical index is assumed to be real in this tutorial, so
  // that the reflection and transmission coefficients are well defined:
  k_bg = k0 * Sqrt[epsr_bg];

  epsr_slab[] = Complex[epsr_slab_re, epsr_slab_im];
  epsr[ Region[{BackgroundLeft, BackgroundRight}] ] = epsr_bg;
  epsr[ Slab ] = epsr_slab[];

  // Incident plane wave of unit amplitude, propagating towards increasing x.
  // "X[]" is the built-in function returning the x-coordinate of the current
  // evaluation point:
  ui[] = Exp[I[] * k_bg * X[]];

  // Analytical solution (see e.g. M. Born and E. Wolf, "Principles of Optics",
  // chap. 1). In each medium the field is a sum of two counter-propagating
  // plane waves; the continuity of "u" and "dx u" at the two faces of the slab
  // ("x = 0" and "x = thick_slab") determines their amplitudes. With "k_slab"
  // the wavenumber in the slab, the Fresnel coefficients of the two interfaces
  // at normal incidence are
  //
  //  r12 = (k_bg - k_slab) / (k_bg + k_slab),  t12 = 2 k_bg / (k_bg + k_slab),
  //  r23 = (k_slab - k_bg) / (k_slab + k_bg),  t23 = 2 k_slab / (k_slab + k_bg)
  //
  // The square root of a complex number is taken on its principal branch, so
  // that "Im[k_slab] >= 0" and the waves decay in the direction of propagation
  // in a lossy slab:
  k_slab[] = k0 * Sqrt[epsr_slab[]];
  r12[] = (k_bg - k_slab[]) / (k_bg + k_slab[]);
  t12[] = 2 * k_bg / (k_bg + k_slab[]);
  r23[] = (k_slab[] - k_bg) / (k_slab[] + k_bg);
  t23[] = 2 * k_slab[] / (k_slab[] + k_bg);
  phase[] = Exp[I[] * k_slab[] * thick_slab];
  denom[] = 1 + r12[] * r23[] * phase[]^2;

  // Reflection and transmission coefficients, relative to the incident field
  // at "x = 0", and amplitudes of the forward and backward waves in the slab:
  r_ana[] = (r12[] + r23[] * phase[]^2) / denom[];
  t_ana[] = t12[] * t23[] * phase[] / denom[];
  a_fwd[] = t12[] / denom[];
  a_bwd[] = t12[] * r23[] * phase[]^2 / denom[];

  // Define the analytical (_ana) solution by part
  ut_ana[ BackgroundLeft ]  = ui[] + r_ana[] * Exp[-I[] * k_bg * X[]];
  ut_ana[ Slab ]            = a_fwd[] * Exp[I[] * k_slab[] * X[]] +
                              a_bwd[] * Exp[-I[] * k_slab[] * X[]];
  ut_ana[ BackgroundRight ] = t_ana[] * Exp[I[] * k_bg * (X[] - thick_slab)];
  us_ana[] = ut_ana[] - ui[];
}

Group {
  Dom_H1_u_Wav = Region[ {Vol_Wav, Sur_Robin_Wav} ];
}

FunctionSpace {
  // The unknown "u" (the scattered or the total field, depending on the chosen
  // formulation) is a scalar field in H1 ("Form0", see GetDP tutorial 1). There
  // is no Dirichlet or periodicity condition in this problem, hence no
  // Constraint.
  //
  // GetDP tutorial 1 uses first-order Lagrange elements on a first-order mesh:
  // the nodal basis functions "BF_Node" are piecewise linear. It also notes
  // that on a second-order mesh ("gmsh -order 2"), the same "BF_Node" become
  // piecewise quadratic: the order of the Lagrange elements then follows the
  // order of the mesh (isoparametric elements).
  //
  // Here we keep a first-order mesh (see P03 for curved mesh, useless here in
  // 1D), and raise the order with *hierarchical* basis functions: the basis of
  // order "p" is obtained by adding to the basis of order "p - 1" new functions
  // of degree "p", associated with the edges of the mesh (in 1D the edges are
  // the line elements themselves):
  //  - the usual piecewise-linear functions, one per node;
  //  - one quadratic function per edge, vanishing at its two nodes;
  //  - one cubic function per edge, also vanishing at the nodes;
  //  - and so on, one function of degree "k" per edge for each "k <= p" (the
  //    edge functions are integrated Legendre polynomials).
  // All these functions are given by a single basis function of GetDP, of type
  // "BF_H1Legendre" (the space H1) with "Order p" (see GetDP tutorial 11):
  // with "Entity Auto", each of its functions is associated with its own type
  // of entity (the nodes or the edges).
  //
  // The order is a parameter of the model ("5Discretization/1Finite element
  // order", from 1 to 8). Raising it on a given mesh is the alternative to
  // refining the mesh at a given order: for a solution as smooth as this one
  // in each layer, the error then decreases exponentially with the order,
  // instead of as a power of the element size, and a given accuracy is
  // reached with far fewer unknowns (see the studies "convergence" and
  // "orders" of the driver).
  //
  // On each element these functions span all the polynomials of degree "p": the
  // discrete space (continuous, piecewise polynomial functions of degree "p")
  // is the same as with Lagrange elements of order "p", and so is the FEM
  // solution. The basis, however, is different. It is *hierarchical*: going
  // from order "p - 1" to order "p" only adds new functions, and keeps the
  // lower-order ones unchanged (the functions of the nodes are the same
  // piecewise-linear functions at all orders). With a nodal (Lagrange) basis,
  // on the contrary, all the functions change with the order: e.g. at order 2
  // the function attached to a node is quadratic, "(1 - xi) (1 - 2 xi)" on the
  // reference segment "[0, 1]", instead of the linear "1 - xi". As a
  // consequence, only the coefficients of the nodal functions are nodal values
  // of "u"; those of the edge functions measure the deviation from the
  // lower-order interpolant (e.g. the coefficient of the quadratic function is
  // proportional to "u(1/2) - (u(0) + u(1)) / 2" on each element, at orders 2
  // and 3). This is a nice property in the context of p-adaptivity, where the
  // order of the elements is raised or lowered locally, and the lower-order
  // coefficients are kept unchanged.
  //
  // In 1D the boundary regions are points, which have no edges: the edge
  // functions do not enter the boundary terms (consistently, they vanish at the
  // ends of their edge). Their support could thus be restricted to "Vol_Wav"
  // without changing the result; we nevertheless use "Dom_H1_u_Wav", as needed
  // in 2D and 3D where the boundary elements are edges (or faces made of
  // edges) and the edge functions contribute to the boundary terms.
  { Name H1_u_Wav; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_H1Legendre; Order FE_order;
        Support Dom_H1_u_Wav; Entity Auto; }
    }
  }
}

// No Jacobian and no Integration objects are needed (see GetDP tutorial 5):
// a term of a Formulation or of a PostProcessing that does not specify them
// uses the Jacobian of its elements (in 1D, the one mapping the reference line
// segment onto the line elements, and the reference point onto the boundary
// points), and a Gauss rule chosen for each element: the one with the fewest
// points that integrates exactly the polynomials of the degree of the term. A
// Gauss rule with "n" points integrates polynomials of degree up to "2 n - 1"
// exactly on a line, and an integral over a point is the value at that point:
//  - in the Formulation, the degree is that of the test functions times the
//    shape functions, "2 p" for basis functions of order "p". Given data, as
//    the non-polynomial incident field in the source terms, is integrated as
//    if it were a polynomial of one degree more than the test functions;
//  - in the PostProcessing, it is twice the order of the quantities of the
//    term, plus two (the integrand is not a polynomial in general). E.g. the
//    L2 error integrates "|u - ut_ana|^2", whose leading part on each element
//    is of degree "2 p + 2".
// "Integration Auto{n}" instead of nothing adds "n" degrees, where more
// accuracy is needed. Jacobian and Integration objects can still be defined
// for special cases (see GetDP tutorials 1 to 5), e.g. the axisymmetric
// Jacobian of photonics tutorial P22.

Formulation {
  // Multiplying the Helmholtz equation for the scattered field by a test
  // function "u'" and integrating by parts over the domain "Vol_Wav" = [a, b]
  // gives
  //
  //   - (dx us, dx u')_Vol_Wav + [(dx us) u']_a^b + k0^2 (epsr us, u')_Vol_Wav
  //     = k0^2 ((epsr_bg - epsr) ui, u')_Vol_Scat_Wav,
  //
  // where the boundary term "[(dx us) u']_a^b = (dx us)(b) u'(b) - (dx us)(a)
  // u'(a)" is a sum of point values in 1D. Inserting the ABC "(dx us)(b) = i
  // k_bg us(b)" and "(dx us)(a) = -i k_bg us(a)" turns it into "i k_bg (us,
  // u')_Sur_Robin_Wav", hence the weak formulation: find "us" such that
  //
  //   - (dx us, dx u')_Vol_Wav + k0^2 (epsr us, u')_Vol_Wav
  //     + i k_bg (us, u')_Sur_Robin_Wav
  //     = k0^2 ((epsr_bg - epsr) ui, u')_Vol_Scat_Wav
  //
  // holds for all test functions "u'".
  //
  // For the total field "u = ui + us", the incident wave is also outgoing on
  // the right boundary ("dx u = i k_bg u" there), but not on the left one,
  // where it enters the domain: "dx u = dx ui + dx us = i k_bg ui - i k_bg (u -
  // ui) = -i k_bg u + 2 i k_bg ui". The weak formulation becomes: find "u" such
  // that
  //
  //   - (dx u, dx u')_Vol_Wav + k0^2 (epsr u, u')_Vol_Wav
  //     + i k_bg (u, u')_Sur_Robin_Wav - 2 i k_bg (ui, u')_Sur_Inc_Wav = 0
  //
  // holds for all "u'". The incident wave now enters through a surface source
  // on the left boundary, and the slab does not appear in the right-hand side.
  //
  // Each "Integral" term below is one term of these weak formulations, with all
  // the terms moved to the left-hand side (GetDP adds the terms of an
  // "Equation" and considers an implicit "= 0", see GetDP tutorial 1). As in
  // GetDP tutorial 2, the Robin terms are split into a bilinear term (with
  // "Dof") and a source term (without "Dof" in the total field formulation).
  { Name Helmholtz_u; Type FemEquation;
    Quantity {
      { Name u; Type Local; NameOfSpace H1_u_Wav; }
    }
    Equation {
      // Common volume propagator
      Integral { [ -Dof{d u} , {d u} ];
        In Vol_Wav; }
      Integral { [ k0^2 * epsr[] * Dof{u} , {u} ];
        In Vol_Wav; }

      // Robin outgoing point condition
      Integral { [ I[] * k_bg * Dof{u} , {u} ];
        In Sur_Robin_Wav; }
      If(FLAG_TOTAL)
        // Robin ingoing (source) point condition in total field formulation
        Integral { [ -2 * I[] * k_bg * ui[] , {u} ];
          In Sur_Inc_Wav; }
      Else
        // Volume source term in scattered field formulation
        Integral { [ -k0^2 * (epsr_bg - epsr[]) * ui[] , {u} ];
          In Vol_Scat_Wav; }
      EndIf
    }
  }
}

Resolution {
  // The system is complex-valued ("Type Complex", see GetDP tutorial 4), but
  // without "Frequency": as explained above, the frequency is written
  // explicitly in the Formulation, through "k0^2 = omega^2 / c^2".
  { Name Wav;
    System {
      { Name Sys_Wav; NameOfFormulation Helmholtz_u; Type Complex; }
    }
    Operation {
      // "SaveSolution[Sys_Wav]" would write the solution vector to the file
      // "plane_wave_scattering_slab_ABC_1D.res", from which the post-processing
      // could be rerun later without solving the system again ("getdp ... -pos
      // ...", without "-solve"). It is not used in the photonics tutorials,
      // which solve and post-process in the same run ("-solve ... -pos ..."),
      // and is left commented:
      Generate[Sys_Wav]; Solve[Sys_Wav]; // SaveSolution[Sys_Wav];
    }
  }
}

// Energy balance. The time-averaged power flux density of a plane wave of
// complex amplitude "E0" in a lossless medium of index "n" is "n |E0|^2 / (2
// Z0)", with "Z0" the impedance of vacuum. In the background, the reflected and
// transmitted waves have the same index as the incident one: normalized by the
// incident power, the reflection and transmission coefficients are simply the
// squared moduli of their amplitudes,
//
//   R = |us|^2 on the left boundary,  T = |u|^2 on the right boundary
//
// (the incident wave has a unit amplitude, and the modulus of a plane wave is
// the same at every point of a lossless medium). The power absorbed per unit
// volume is "omega eps0 Im[epsr] |u|^2 / 2"; with "omega eps0 Z0 = k0", its
// integral over the slab normalized by the incident power is
//
//   A = k0 / Sqrt[epsr_bg] (Im[epsr] |u|^2, 1)_Vol_Wav.
//
// Energy conservation requires "R + T + A = 1". This balance is a useful check
// when no analytical solution is available, but it must be interpreted with
// care, as it is not always a measure of the accuracy of the solution:
//
//  - With the total field formulation, it is satisfied exactly (up to round-off
//    errors), whatever the mesh and the finite element order, even when the
//    solution is far from the analytical one. Indeed, the basis functions are
//    real-valued, so the complex conjugate "conj(u)" of the FEM solution is
//    itself an admissible test function. Choosing "u' = conj(u)" in the weak
//    formulation of the total field and taking the imaginary part gives
//
//      k0^2 (Im[epsr] |u|^2, 1)_Vol_Wav + k_bg (|u(a)|^2 + |u(b)|^2) - 2 k_bg
//        Re[ui(a) conj(u(a))] = 0,
//
//    which, divided by "k_bg" and using "|ui(a)| = 1", is exactly "A + T + R -
//    1 = 0" with the definitions above: a discrete version of Poynting's
//    theorem. (The integral of "Im[epsr] |u|^2" is a polynomial of degree "2 p"
//    on each element, computed exactly by the Gauss rules of the Formulation
//    and of the PostProcessing.)
//
//  - With the scattered field formulation, the same manipulation involves the
//    incident field in the slab, and does not reproduce the definitions of "R",
//    "T" and "A". Its deviation from 1 is of the order of the discretization
//    error.
//
// Run the model with the total field formulation and very few elements per
// wavelength: "R + T + A" remains equal to 1, while "R" and "T" differ
// significantly from their analytical values.


// Point values are computed as "Integral" quantities over the boundary points,
// which are equal to the point values (see the integration above). This gives
// global values that can be printed "OnGlobal", sent to the ONELAB GUI and
// written to files read by the Python driver.
PostProcessing {
  { Name Wav; NameOfFormulation Helmholtz_u;
    Quantity {
      // Total and scattered fields, irrespective of the formulation:
      If(FLAG_TOTAL)
        { Name ut; Value { Term { [ {u} ]; In Vol_Wav; } } }
        { Name us; Value { Term { [ {u} - ui[] ]; In Vol_Wav; } } }
      Else
        { Name ut; Value { Term { [ {u} + ui[] ]; In Vol_Wav; } } }
        { Name us; Value { Term { [ {u} ]; In Vol_Wav; } } }
      EndIf
      { Name ut_ana; Value { Term { [ ut_ana[] ]; In Vol_Wav; } } }
      { Name us_ana; Value { Term { [ us_ana[] ]; In Vol_Wav; } } }

      // Energy balance (FEM). "SquNorm[z]" is the squared modulus of "z":
      If(FLAG_TOTAL)
        { Name R; Value { Integral { [ SquNorm[{u} - ui[]] ];
              In BndLeft; } } }
        { Name T; Value { Integral { [ SquNorm[{u}] ];
              In BndRight; } } }
        { Name A; Value { Integral { [ k0 / Sqrt[epsr_bg] * Im[epsr[]] * SquNorm[{u}] ];
              In Vol_Wav; } } }
        { Name err_L2_2; Value { Integral { [ SquNorm[{u} - ut_ana[]] ];
              In Slab; } } }
      Else
        { Name R; Value { Integral { [ SquNorm[{u}] ];
              In BndLeft; } } }
        { Name T; Value { Integral { [ SquNorm[{u} + ui[]] ];
              In BndRight; } } }
        { Name A; Value { Integral { [ k0 / Sqrt[epsr_bg] * Im[epsr[]] * SquNorm[{u} + ui[]] ];
              In Vol_Wav; } } }
        { Name err_L2_2; Value { Integral { [ SquNorm[{u} + ui[] - ut_ana[]] ];
              In Slab; } } }
      EndIf

      // Energy balance (analytical; "A" follows from "R + T + A = 1"):
      { Name R_ana; Value { Integral { [ SquNorm[r_ana[]] ];
            In BndLeft; } } }
      { Name T_ana; Value { Integral { [ SquNorm[t_ana[]] ];
            In BndRight; } } }

      // Relative L2 error on the total field, for textbook FEM convergence
      // studies. It is the square root of the ratio of two integrals: the
      // squared norm of the error ("err_L2_2", defined above with the energy
      // balance) and that of the analytical solution ("ref_L2_2"). A
      // post-processing quantity cannot combine two integrals directly: their
      // values are first stored in the runtime variables "$err_L2_2" and
      // "$ref_L2_2" by the PostOperation (see below), then used in
      // "err_L2_rel".
      // The a priori error estimates are expressed in terms of the element size
      // "h": for smooth solutions and elements of order "p", the L2 error
      // behaves as "h^(p+1)" once the mesh is fine enough (the "asymptotic
      // regime"). We compute the error in the slab only, where the mesh is
      // uniform (both slab faces have the same target mesh size, see
      // "plane_wave_scattering_slab_ABC_1D.geo"), so that "h" is well defined.
      // In the background the element size varies from "lc_bg" to "lc_slab".
      // The element size in the slab is obtained as the slab thickness divided
      // by the number of elements, itself computed by integrating "1 /
      // ElementVol[]" over the slab: the built-in function "ElementVol[]"
      // returns the measure of the current element (its length in 1D), so that
      // each element contributes exactly 1 to the integral. Gmsh rounds the
      // number of elements to an integer, so "h" can differ slightly from the
      // target size "lc_slab".
      { Name ref_L2_2; Value { Integral { [ SquNorm[ut_ana[]] ];
            In Slab; } } }
      { Name err_L2_rel; Value { Integral { [ Sqrt[$err_L2_2 / $ref_L2_2] ];
            In BndLeft; } } }
      { Name nb_elem_slab; Value { Integral { [ 1 / ElementVol[] ];
            In Slab; } } }
      { Name h_slab; Value { Integral { [ thick_slab / $nb_elem_slab ];
            In BndLeft; } } }
    }
  }
}

PostOperation {
  { Name Map_and_Energy; NameOfPostProcessing Wav;
    Operation {
      // Fields: the complex values are saved as two steps in each view (real
      // and imaginary parts, see GetDP tutorial 4). Without "Order", a field
      // is exported at the nodes of the mesh, which are too few to show it on
      // the coarse meshes that the high orders allow: with "Order FE_order",
      // it is exported on elements of the order of the basis functions (see
      // GetDP tutorial 11; in Gmsh, select "Adapt visualization grid" in the
      // options of the view and raise its maximum recursion level to see
      // more than the values at the vertices):
      Print[ us_ana, OnElementsOf Vol_Wav, Order FE_order, File "us_ana.pos" ];
      Print[ us, OnElementsOf Vol_Wav, Order FE_order, File "u_sca.pos" ];
      Print[ ut_ana, OnElementsOf Vol_Wav, Order FE_order, File "ut_ana.pos" ];
      Print[ ut, OnElementsOf Vol_Wav, Order FE_order, File "u_tot.pos" ];

      // Global values, written to text files and sent to the ONELAB GUI (see
      // GetDP tutorial 6), FEM values in green, analytical values in ivory and
      // checks in pink (see the color conventions in
      // "plane_wave_scattering_slab_ABC_1D_common.pro").
      // "{0}" only sends the first component, i.e. the real part:
      Print[ R[BndLeft], OnGlobal, Format Table, File "R.txt",
        SendToServer "7Efficiencies/0R (FEM)"{0}, Color "LightGreen" ];
      Print[ R_ana[BndLeft], OnGlobal, Format Table, File "R_ana.txt",
        SendToServer "7Efficiencies/1R (analytical)"{0}, Color "Ivory" ];
      Print[ T[BndRight], OnGlobal, Format Table, File "T.txt",
        SendToServer "7Efficiencies/2T (FEM)"{0}, Color "LightGreen" ];
      Print[ T_ana[BndRight], OnGlobal, Format Table, File "T_ana.txt",
        SendToServer "7Efficiencies/3T (analytical)"{0}, Color "Ivory" ];
      Print[ A[Vol_Wav], OnGlobal, Format Table, File "A.txt",
        SendToServer "7Efficiencies/4A (FEM)"{0}, Color "LightGreen" ];

      // Relative L2 error in the slab and element size in the slab. Runtime
      // variables (names starting with "$") were introduced in GetDP tutorial
      // 3, where they were set in the Resolution with "Evaluate[]". Here they
      // are set in the PostOperation: the "StoreInVariable" option of "Print[]"
      // stores the printed global value in the given variable, in addition to
      // printing it. Since the operations of a PostOperation are performed in
      // order, "$err_L2_2" and "$ref_L2_2" are available when "err_L2_rel" is
      // evaluated in the third "Print[]" (and the same goes for "$nb_elem_slab"
      // and "h_slab"). (Not to be confused with the registers "#1", "#2", ...
      // of GetDP tutorial 3, which store a value to reuse it within an
      // expression.)
      Print[ err_L2_2[Slab], OnGlobal, Format Table, File "err_L2_2.txt",
        StoreInVariable $err_L2_2 ];
      Print[ ref_L2_2[Slab], OnGlobal, Format Table, File "ref_L2_2.txt",
        StoreInVariable $ref_L2_2 ];
      Print[ err_L2_rel[BndLeft], OnGlobal, Format Table, File "err_L2.txt",
        SendToServer "9Errors/0Relative field L2 error in the slab"{0},
        Color "MistyRose" ];
      Print[ nb_elem_slab[Slab], OnGlobal, Format Table, File "nb_elem_slab.txt",
        StoreInVariable $nb_elem_slab ];
      Print[ h_slab[BndLeft], OnGlobal, Format Table, File "h_slab.txt"];

      // In 1D, a scalar view is drawn by default as colors along the x-axis. To
      // draw it as a curve, we ask Gmsh to displace each point along y by the
      // value of the field ("generalized raise"). Gmsh options are written to a
      // ".opt" file, merged automatically by Gmsh after the views (as in GetDP
      // tutorial 6):
      Echo[ Str[
          "For i In {0 : PostProcessing.NbViews - 1}",
          "  View[i].GeneralizedRaiseX = '0';",
          "  View[i].GeneralizedRaiseY = 'v0';",
          "  View[i].GeneralizedRaiseZ = '0';",
          Sprintf("  View[i].GeneralizedRaiseFactor = %g;",
            (thick_left + thick_slab + thick_right) / 5),
          "  View[i].UseGeneralizedRaise = 1;",
          "EndFor"], File "plane_wave_scattering_slab_ABC_1D.opt" ];
    }
  }
}
