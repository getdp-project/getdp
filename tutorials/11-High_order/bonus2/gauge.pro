// This bonus tutorial revisits the two gauges of tutorial 10, tree-cotree and
// Coulomb, with the high order function spaces of tutorial 11.
//
// In 3D the curl-curl equation of magnetostatics, "curl(nu curl a) = j", does
// not determine the vector potential "a": adding the gradient of any scalar
// field gives the same "b = curl a". With the Whitney edge functions
// ("BF_Edge") of tutorial 10, these gradients are the gradients of the nodal
// functions "BF_Node". The space of order "p" of "BF_HcurlLegendre" contains
// many more gradients: those of all the functions of "BF_H1Legendre" of order
// "p + 1" (the derivatives of the polynomials of degree "p + 1" are of degree
// "p"). Both gauges must take them into account:
//  - the tree-cotree gauge only removes the gradients of the nodal functions:
//    the other gradients must be left out of the space. "BF_HcurlLegendre" is
//    made of these gradients ("BF_HcurlLegendreGrad") and of the other
//    functions ("BF_HcurlLegendreNoGrad"), which include the Whitney
//    functions. The space without the gradients has the same curls: it gives
//    the same "b", with fewer unknowns;
//  - the Lagrange multiplier of the Coulomb gauge must have the order "p + 1",
//    so that its gradients are exactly the gradients of the space of "a".
//
// In order to measure the error, we consider a problem whose solution is
// known: in the unit cube, with "nu = 1" and the tangential component of "a"
// set to zero on the boundary (which makes the boundary a magnetic wall:
// "b . n = 0"), the source
//
//   j = 2 pi^2 a_exact,
//   a_exact = (sin(pi y) sin(pi z), sin(pi z) sin(pi x), sin(pi x) sin(pi y))
//
// gives "a = a_exact" with the Coulomb gauge: "a_exact" has a zero divergence
// and a zero tangential component on the boundary, and "curl curl a_exact =
// -Laplacian a_exact = 2 pi^2 a_exact". (A source of zero divergence is needed
// for the problem to have a solution: "j" must be orthogonal to the gradients
// with a zero trace on the boundary, which leave the energy unchanged.)

Group {
  Box = Region[ 1 ];
  Bnd = Region[ 2 ];
  Vol_Mag = Region[ Box ];
}

Include "gauge_common.pro";

Function {
  DefineConstant[
    GaugeType = {0, Choices {0="Tree-cotree", 1="Coulomb"},
      Name "Parameters/1Gauge type"}
    p = {2, Min 0, Max 6, Step 1,
      Name "Parameters/2Order of the basis functions"}
  ];
  nu[] = 1;
  aExact[] = Vector[ Sin[Pi * Y[]] * Sin[Pi * Z[]],
                     Sin[Pi * Z[]] * Sin[Pi * X[]],
                     Sin[Pi * X[]] * Sin[Pi * Y[]] ];
  bExact[] = Pi * Vector[ Sin[Pi * X[]] * (Cos[Pi * Y[]] - Cos[Pi * Z[]]),
                          Sin[Pi * Y[]] * (Cos[Pi * Z[]] - Cos[Pi * X[]]),
                          Sin[Pi * Z[]] * (Cos[Pi * X[]] - Cos[Pi * Y[]]) ];
  j[] = 2 * Pi^2 * aExact[];
}

Constraint {
  { Name a_Mag;
    Case {
      { Region Bnd; Value 0; }
    }
  }
  // The tree of edges, anchored on the boundary (see tutorial 10):
  { Name a_Gauge_Mag;
    Case {
      { Region Vol_Mag; SubRegion Bnd; Value 0; }
    }
  }
  { Name xi_Mag;
    Case {
      { Region Bnd; Value 0; }
    }
  }
}

FunctionSpace {
  { Name Hcurl_a_Mag; Type Form1;
    BasisFunction {
      If(GaugeType == 0)
        // The functions of order "p" that are not gradients, defined
        // automatically as in tutorial 11. Their curls are the curls of all
        // the functions of "BF_HcurlLegendre" of order "p". (On tetrahedra
        // the functions of order 1 that are added to the Whitney functions
        // are all gradients: "BF_HcurlLegendreNoGrad" of order 1 is
        // "BF_Edge", and order 2 is needed to improve "b".)
        { Name se; NameOfCoef ae; Function BF_HcurlLegendreNoGrad; Order p;
          Support Vol_Mag; }
        // The same functions can be given by type of entity or one by one
        // ("BF_HcurlLegendreNoGrad_E0", "_F<j>", "_V<j>", the "j"-th
        // function of an entity that is not a gradient), as in tutorial 11.
        // The two parts of the space can also be combined, e.g. to keep the
        // gradients in a conductor, where they are needed in a
        // magneto-quasistatic problem (the gauge is then only needed outside
        // the conductor): the functions of "BF_HcurlLegendreGrad" on the
        // entities of the conductor that are not on its boundary
        //
        //   { Name sg; NameOfCoef ag; Function BF_HcurlLegendreGrad; Order p;
        //     Support Cond; Entity EdgesOf[Cond, Not SurfCond]; }
        //
        // (and the same with "FacetsOf" and "VolumesOf[Cond]") are added to
        // the space.
      Else
        // The whole space of order "p", as in tutorial 11:
        { Name se; NameOfCoef ae; Function BF_HcurlLegendre; Order p;
          Support Vol_Mag; }
      EndIf
    }
    Constraint {
      { NameOfCoef ae; NameOfConstraint a_Mag; }
      If(GaugeType == 0)
        // The tree applies to the Whitney functions only, which are the only
        // ones with a circulation along the edges. (With the whole space of
        // "BF_HcurlLegendre" and this constraint, the gradients of order 1 to
        // "p" would remain: the system would be singular for "p > 0".)
        { NameOfCoef ae; EntityType EdgesOfTreeIn; EntitySubType StartingOn;
          NameOfConstraint a_Gauge_Mag; }
      EndIf
    }
  }

  If(GaugeType == 1)
    // The Lagrange multiplier "xi" of the Coulomb gauge (see tutorial 10), in
    // "H1" of order "p + 1": the gradients of its functions are the gradients
    // in the space of "a". With a lower order (e.g. "BF_Node", as in tutorial
    // 10), "div a = 0" would only be imposed against some of them, and the
    // other gradients would remain in the solution.
    { Name H1_xi_Mag; Type Form0;
      BasisFunction {
        { Name sn; NameOfCoef xin; Function BF_H1Legendre; Order p + 1;
          Support Vol_Mag; }
      }
      Constraint {
        { NameOfCoef xin; NameOfConstraint xi_Mag; }
      }
    }
  EndIf
}

// The formulation is that of tutorial 10, without the circuit: nothing in it
// depends on the order of the function spaces.
Formulation {
  { Name Magnetostatics_a; Type FemEquation;
    Quantity {
      { Name a; Type Local; NameOfSpace Hcurl_a_Mag; }
      If(GaugeType == 1)
        { Name xi; Type Local; NameOfSpace H1_xi_Mag; }
      EndIf
    }
    Equation {
      Integral { [ nu[] * Dof{d a} , {d a} ];
        In Vol_Mag; }
      Integral { [ -j[] , {a} ];
        In Vol_Mag; }
      If(GaugeType == 1)
        Integral { [ Dof{a} , {d xi} ];
          In Vol_Mag; }
        Integral { [ Dof{d xi} , {a} ];
          In Vol_Mag; }
      EndIf
    }
  }
}

Resolution {
  { Name Mag;
    System {
      { Name Sys_Mag; NameOfFormulation Magnetostatics_a; }
    }
    Operation {
      If(GaugeType == 1)
        // The system of the Coulomb gauge is a saddle point problem: its
        // diagonal block for "xi" is zero, so that the direct solver must
        // pivot more than usual (delaying the pivots that are too small),
        // which needs more memory than it reserves by default.
        SetSolverOptions["-mat_mumps_icntl_14 200"];
      EndIf
      Generate[Sys_Mag]; Solve[Sys_Mag]; SaveSolution[Sys_Mag];
    }
  }
}

PostProcessing {
  { Name Mag; NameOfFormulation Magnetostatics_a;
    Quantity {
      { Name a; Value { Term { [ {a} ]; In Vol_Mag; } } }
      { Name b; Value { Term { [ {d a} ]; In Vol_Mag; } } }
      { Name error2_b;
        Value { Integral { [ SquNorm[{d a} - bExact[]] ]; In Vol_Mag; } } }
      { Name norm2_b;
        Value { Integral { [ SquNorm[bExact[]] ]; In Vol_Mag; } } }
      { Name error_b;
        Value { Term { [ Sqrt[$error2_b / $norm2_b] ]; In Vol_Mag; } } }
      { Name error2_a;
        Value { Integral { [ SquNorm[{a} - aExact[]] ]; In Vol_Mag; } } }
      { Name norm2_a;
        Value { Integral { [ SquNorm[aExact[]] ]; In Vol_Mag; } } }
      { Name error_a;
        Value { Term { [ Sqrt[$error2_a / $norm2_a] ]; In Vol_Mag; } } }
    }
  }
}

PostOperation {
  { Name Map; NameOfPostProcessing Mag;
    Operation {
      // The fields, on elements of their order, with the views adapted (see
      // tutorial 11):
      Print [ a, OnElementsOf Vol_Mag, Order Auto, File "a.pos" ];
      Echo[ StrCat["View[-1].AdaptVisualizationGrid = 1; ",
                   "View[-1].MaxRecursionLevel = 1;"],
            File "a.opt" ];
      Print [ b, OnElementsOf Vol_Mag, Order Auto, File "b.pos" ];
      Echo[ StrCat["View[-1].AdaptVisualizationGrid = 1; ",
                   "View[-1].MaxRecursionLevel = 1;"],
            File "b.opt" ];
      Print [ error2_b[Vol_Mag], OnGlobal, Format Table,
        StoreInVariable $error2_b, File "error.txt" ];
      Print [ norm2_b[Vol_Mag], OnGlobal, Format Table,
        StoreInVariable $norm2_b, File > "error.txt" ];
      Print [ error2_a[Vol_Mag], OnGlobal, Format Table,
        StoreInVariable $error2_a, File > "error.txt" ];
      Print [ norm2_a[Vol_Mag], OnGlobal, Format Table,
        StoreInVariable $norm2_a, File > "error.txt" ];
      // The relative errors on "b" and on "a". Both gauges give the same "b",
      // with the same error: with the default mesh of tetrahedra, 28% at
      // orders 0 and 1 (the same "b", as explained above), 4.5% at order 2,
      // 0.46% at order 3 and 0.047% at order 4. (On hexahedra, where the
      // functions of order 1 are not all gradients, the error is already
      // divided by 10 at order 1.) The tree-cotree gauge needs fewer unknowns,
      // as it adds no multiplier and leaves the gradients out: 1633 instead
      // of 4163 at order 2 on tetrahedra. The potentials differ: the Coulomb
      // gauge gives the approximation of "a_exact", which has a zero
      // divergence, and the error on "a" decreases with the order as the
      // error on "b"; the tree-cotree gauge gives another potential, which
      // differs from "a_exact" by a gradient (the error on "a" is then more
      // than 100%, whatever the order).
      Print [ error_b, OnRegion Vol_Mag, Format Table,
        SendToServer "Output/Relative L2 error on b", File > "error.txt" ];
      Print [ error_a, OnRegion Vol_Mag, Format Table,
        SendToServer "Output/Relative L2 error on a", File > "error.txt" ];
    }
  }
}
