// Photonics tutorial P11: fundamental mode of a closed cavity with perfectly
// conducting (PEC) walls, a rectangular box, computed with hierarchical edge
// elements on a structured mesh, and compared with the analytical mode to
// measure the convergence rates of the edge elements of orders 0 to 3, on the
// electric field, the magnetic field and the eigenfrequency. This tutorial
// introduces the vector wave equation and the edge elements of all the 3D
// tutorials that follow.
//
// Vector wave equation. In 3D, in the absence of sources, the electric field
// "E" satisfies
//
//   - curl(mur^-1 curl E) + k0^2 epsr E = 0,
//
// and the magnetic field follows from Faraday's law, "H = curl E / (i omega
// mu0 mur)".
//
// Edge elements. "E" is discretized with edge elements (Form1, see GetDP
// tutorial 5): their degrees of freedom are associated with the edges (and, at
// higher orders, with the facets and the volumes) of the mesh, and they ensure
// the continuity of the tangential components of "E" across the interfaces,
// while its normal component may jump, as required by Maxwell's equations. The
// hierarchical edge elements of arbitrary order used here are introduced in
// GetDP tutorial 11, and described at the definition of the function space
// below. Their construction follows S. Zaglmayr, "High order finite element
// methods for electromagnetic field computation", PhD thesis, Johannes Kepler
// University Linz (2006). Hierarchical edge elements are also described in the
// papers of J. P. Webb (1993), in C. Geuzaine's PhD thesis, and in J.-M. Jin,
// "The Finite Element Method in Electromagnetics", 3rd edition, section 8.7.3
// ("Vector hierarchical basis functions").
//
// Eigenvalue problem. In the empty box "[0, a] x [0, b] x [0, c]" (vacuum,
// "epsr = mur = 1"), the modes satisfy the vector wave equation without source,
//
//   - curl(curl E) + k0^2 E = 0,
//
// with the PEC condition "n x E = 0" on the walls: the tangential components of
// "E" vanish, a homogeneous Dirichlet condition on the edge and facet functions
// of the walls (see the Constraint). The gradient fields "E = grad phi" (with
// "phi = 0" on the walls) are eigenmodes with "k0 = 0", contained exactly in
// the edge elements (a null space of large multiplicity, but no spurious
// nonzero eigenvalue), and the eigensolver returns the eigenvalue closest to a
// target (see the Resolution and photonics tutorial P02).
//
// Analytical modes. The modes of the box are known in closed form, with
// eigenvalues "k0^2 = (m Pi / a)^2 + (n Pi / b)^2 + (p Pi / c)^2" (m, n, p
// integers, at least two of them nonzero). With "a > b > c", the fundamental
// mode is the mode (1, 1, 0), whose electric field is along the shortest side:
//
//   E = sin(Pi x / a) sin(Pi y / b) z,   k0^2 = (Pi / a)^2 + (Pi / b)^2,
//
// and whose magnetic field follows from the Maxwell-Faraday equation, "curl E =
// i omega mu0 H" (with the time dependence "exp(-i omega t)" of photonics
// tutorial P01):
//
//   H = 1 / (i omega mu0) curl E,   curl E = ((Pi / b) sin(Pi x / a) cos(Pi y /
//       b), - (Pi / a) cos(Pi x / a) sin(Pi y / b), 0).
//
// The magnetic field of the finite element solution is computed in the same
// way, from the curl of "E" (in the post-processing): it is less accurate than
// "E" itself, as the curl of the edge functions is a polynomial of lower degree
// (see the expected rates in the driver).
//
// Normalization of the eigenvector. An eigenvector is defined up to a complex
// factor: the eigensolver returns "E_h" with an arbitrary amplitude and phase,
// which must be fixed before comparing it with the analytical mode. We take the
// factor "alpha" that minimizes the L2 distance between "alpha E_h" and "E",
// i.e. the projection of "E" on "E_h":
//
//   alpha = (E, E_h)_Vol_Wav / (E_h, E_h)_Vol_Wav,
//
// with "(u, v) = Integral of u . conj(v)", and the relative L2 errors
//
//   err_E = ||alpha E_h - E|| / ||E||, err_H = ||alpha curl E_h - curl E|| /
//   ||curl E||,
//
// the factor "1 / (i omega mu0)" of "H" being common to both fields (the
// difference between the computed and exact eigenfrequencies only adds an error
// of higher order). This only works for a non-degenerate mode: for a degenerate
// one, the eigensolver returns an arbitrary vector of the eigenspace, and the
// analytical field should be projected on the whole eigenspace. Here the
// dimensions of the box make the fundamental mode non-degenerate: its field has
// a single polarization (along z, since "p = 0"), and no other mode has the
// same eigenvalue as long as "c" is the shortest side ("b = c", for instance,
// would give the mode (1, 0, 1) the same eigenvalue).
//
// Starting point for other models. Closed 3D cavities:
//  - microwave cavities and filters (rectangular, cylindrical, with irises):
//    the geometry in the .geo, on an unstructured mesh;
//  - dielectric-loaded cavities: regions of permittivity "epsr", a factor of
//    the mass term ("curl curl E = k0^2 epsr E");
//  - convergence studies of the edge elements on other geometries (the order
//    is a parameter).

Include "modes_PEC_cavity_3D_common.pro";

Group {
  // Physical regions:
  Cavity = Region[ 1 ];
  Walls  = Region[ 2 ];

  // Abstract regions:
  //  - "Vol_Wav": interior of the cavity
  //  - "Sur_Dir_Wav": PEC walls
  Vol_Wav     = Region[ {Cavity} ];
  Sur_Dir_Wav = Region[ {Walls} ];
}

Function {
  // Analytical fundamental mode (see above), its curl and its eigenvalue:
  E_ana[] = Vector[0, 0, Sin[Pi * X[] / a] * Sin[Pi * Y[] / b]];
  curl_E_ana[] = Vector[Pi / b * Sin[Pi * X[] / a] * Cos[Pi * Y[] / b],
                        -Pi / a * Cos[Pi * X[] / a] * Sin[Pi * Y[] / b], 0];
  k0_ana = Sqrt[(Pi / a)^2 + (Pi / b)^2];

  // Eigenvalue of the computed mode, "k0" (see photonics tutorial P02):
  k0_fem[] = $EigenvalueReal;
}

Constraint {
  // PEC walls: the tangential components of "E", i.e. the coefficients of the
  // edge and facet functions of the walls, vanish:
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
  // Hierarchical edge elements, given as the hierarchical nodal elements of
  // photonics tutorial P01: the basis function "BF_HcurlLegendre" of GetDP
  // (the space H(curl), see GetDP tutorial 11) with its order "p" ("Order
  // FE_order"). Each space contains the previous one exactly.
  //  - order 0: Whitney (lowest order Nedelec) elements, one function per
  //    edge (the "BF_Edge" of GetDP), 6 per tetrahedron. The field is
  //    incomplete of degree 1, its curl constant;
  //  - order 1: a second function per edge (the gradient of a quadratic
  //    function), 12 per tetrahedron: all the vector polynomials of degree 1.
  //    It improves the field, but not its curl;
  //  - order 2: a third function per edge (the gradient of a cubic function)
  //    and three functions per facet, 30 per tetrahedron: all the vector
  //    polynomials of degree 2. The curl is now of degree 1;
  //  - order "p": "p + 1" functions per edge, "(p - 1)(p + 1)" per facet and
  //    "(p - 2)(p - 1)(p + 1) / 2" per tetrahedron (60 in all for "p = 3"):
  //    all the vector polynomials of degree "p", with a curl of degree "p - 1".
  // GetDP tutorial 11 also defines such spaces by type of entity (e.g. with
  // other orders on the edges, the facets or the volumes) and function by
  // function. The built-in functions of GetDP give intermediate spaces as
  // well, e.g. the incomplete space of degree 2 ("order 1.5": "BF_Edge",
  // "BF_Edge_2E", "BF_Edge_3F_a" and "_b", 20 per tetrahedron), whose curl is
  // of degree 1 as that of the order 2. The PEC condition applies to all the
  // functions of the edges and facets of the walls (with the default
  // "EntityType Auto").
  { Name Hcurl_E_Wav; Type Form1;
    BasisFunction {
      { Name se; NameOfCoef ue; Function BF_HcurlLegendre; Order FE_order;
        Support Dom_Hcurl_E_Wav; Entity Auto; }
    }
    Constraint {
      { NameOfCoef ue; NameOfConstraint Dirichlet; }
    }
  }
}

Formulation {
  // Weak formulation: multiplying the vector wave equation by a test function
  // "E'" (in the same space as "E") and integrating by parts (with "curl" in
  // place of the derivative of photonics tutorial P01, see GetDP tutorial 5)
  // gives, in vacuum: find "E" in "Hcurl_E_Wav" and "k0" such that
  //
  //   - (curl E, curl E')_Vol_Wav + k0^2 (E, E')_Vol_Wav = 0
  //
  // for all test functions "E'" (the boundary term vanishes, as "E'" has no
  // tangential component on the walls).
  { Name Maxwell_Eig_omega; Type FemEquation;
    Quantity {
      { Name E; Type Local; NameOfSpace Hcurl_E_Wav; }
    }
    Equation {
      Integral { [ -Dof{d E} , {d E} ];
        In Vol_Wav; }
      Integral { Eig[ -Dof{E} , {E} ]; Order 2;
        In Vol_Wav; }
    }
  }
}

Resolution {
  // Linear eigenvalue problem in "k0^2" (see photonics tutorial P02). The
  // target is the analytical eigenvalue: the eigensolver returns the computed
  // eigenvalue closest to it, i.e. the approximation of the fundamental mode,
  // far from the null space (k0 = 0) and from the next mode.
  { Name Wav_Eig;
    System {
      { Name Sys_Wav_Eig; NameOfFormulation Maxwell_Eig_omega; Type Complex; }
    }
    Operation {
      // Relative tolerance of the eigensolver (see photonics tutorial P02):
      SetGlobalSolverOptions[ Sprintf("-eps_tol %g", eig_tol) ];
      GenerateSeparate[Sys_Wav_Eig];
      EigenSolve[Sys_Wav_Eig, 1, k0_ana^2, 0];
    }
  }
}

PostProcessing {
  { Name Wav_Eig; NameOfFormulation Maxwell_Eig_omega;
    Quantity {
      { Name E; Value { Term { [ {E} ]; In Vol_Wav; } } }
      { Name E_ana; Value { Term { [ E_ana[] ]; In Vol_Wav; } } }
      // Integrals of the normalization factor "alpha" (see above):
      { Name proj_E; Value { Integral { [ E_ana[] * Conj[{E}] ];
            In Vol_Wav; } } }
      { Name norm2_E_fem; Value { Integral { [ SquNorm[{E}] ];
            In Vol_Wav; } } }
      // Squared L2 norms of the errors and of the analytical fields, with
      // "alpha = $proj_E / $norm2_E_fem" (runtime variables, see the
      // PostOperation):
      { Name err2_E; Value { Integral {
            [ SquNorm[$proj_E / $norm2_E_fem * {E} - E_ana[]] ];
            In Vol_Wav; } } }
      { Name err2_H; Value { Integral {
            [ SquNorm[$proj_E / $norm2_E_fem * {d E} - curl_E_ana[]] ];
            In Vol_Wav; } } }
      { Name ref2_E; Value { Integral { [ SquNorm[E_ana[]] ];
            In Vol_Wav; } } }
      { Name ref2_H; Value { Integral { [ SquNorm[curl_E_ana[]] ];
            In Vol_Wav; } } }
      // Relative errors (constants, evaluated at any point, see photonics
      // tutorial P03):
      { Name err_E; Value { Term { [ Sqrt[$err2_E / $ref2_E] ];
            In Vol_Wav; } } }
      { Name err_H; Value { Term { [ Sqrt[$err2_H / $ref2_H] ];
            In Vol_Wav; } } }
      { Name err_k0; Value { Term { [ Fabs[k0_fem[] / k0_ana - 1] ];
            In Vol_Wav; } } }
    }
  }
}

PostOperation {
  { Name Mode_and_Errors; NameOfPostProcessing Wav_Eig;
    Operation {
      // Computed and analytical modes (the computed one with its arbitrary
      // amplitude and phase, and the legend of its eigenvalue), exported at
      // the order "post_order" (see photonics tutorial P02, and P04 for the
      // view with a legend):
      Print[ E, OnElementsOf Vol_Wav, Order post_order, File "E.pos",
        EigenvalueLegend ];
      Print[ E_ana, OnElementsOf Vol_Wav, Order post_order, File "E_ana.pos" ];

      // Normalization and errors, written to text files and sent to the ONELAB
      // GUI:
      Print[ proj_E[Vol_Wav], OnGlobal, Format Table, File "",
        StoreInVariable $proj_E ];
      Print[ norm2_E_fem[Vol_Wav], OnGlobal, Format Table, File "",
        StoreInVariable $norm2_E_fem ];
      Print[ err2_E[Vol_Wav], OnGlobal, Format Table, File "",
        StoreInVariable $err2_E ];
      Print[ err2_H[Vol_Wav], OnGlobal, Format Table, File "",
        StoreInVariable $err2_H ];
      Print[ ref2_E[Vol_Wav], OnGlobal, Format Table, File "",
        StoreInVariable $ref2_E ];
      Print[ ref2_H[Vol_Wav], OnGlobal, Format Table, File "",
        StoreInVariable $ref2_H ];
      Print[ err_E, OnPoint {a / 2, b / 2, c / 2}, Format ValueOnly,
        File "err_E.txt",
        SendToServer "9Errors/0Relative L2 error on E"{0}, Color "MistyRose" ];
      Print[ err_H, OnPoint {a / 2, b / 2, c / 2}, Format ValueOnly,
        File "err_H.txt",
        SendToServer "9Errors/1Relative L2 error on H"{0}, Color "MistyRose" ];
      Print[ err_k0, OnPoint {a / 2, b / 2, c / 2}, Format ValueOnly,
        File "err_k0.txt",
        SendToServer "9Errors/2Relative error on the eigenfrequency"{0},
        Color "MistyRose" ];

      // Parameters of the run, for the driver (see photonics tutorial P02):
      Echo[ Sprintf("%.16g %.16g %.16g %.16g %.16g", a, b, c, nb_div, h),
        Format Table, File "params.txt" ];
    }
  }
}

// Options used when the model is run from the ONELAB GUI, or with "gmsh
// model.pro -": "-slepc" selects SLEPc as eigensolver (see photonics tutorial
// P02). When GetDP is run on the command line, the options must be given
// explicitly.
DefineConstant[
  C_ = {"-solve -pos -slepc", Name "GetDP/9ComputeCommand", Visible 1}
];
