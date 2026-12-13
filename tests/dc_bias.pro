/* A static field read in a harmonic formulation: a nonlinear magnetostatic
   problem (a_dc, real) followed by a linear harmonic problem (a, complex) with
   the reluctivity of the DC field (incremental permeability).

   getdp dc_bias.pro -msh dc_bias.msh -solve DC_AC -pos Check_DC Check_AC
     -setnumber Cast 0 (or 1)

   With Cast = 0 the DC field is read as {d a_dc} in the harmonic formulation,
   with Cast = 1 as <a_dc>[{d a_dc}], in real arithmetic: the results are the
   same (the harmonic part of the DC field that its system does not have is
   zero; it was read in the next degree of freedom, #222). */

CORE = 1; COIL_POS = 2; COIL_NEG = 3; AIR = 4; OUTER_BND = 11;

DefineConstant[
  Incremental = {1, Choices {0, 1}, Name "Parameters/Incremental permeability"},
  Cast = {0, Choices {0, 1}, Name "Parameters/Cast of the DC field"}
];

Group {
  Core = Region[CORE];
  CoilP = Region[COIL_POS];
  CoilN = Region[COIL_NEG];
  Air = Region[AIR];
  Boundary = Region[OUTER_BND];
  Coil = Region[{CoilP, CoilN}];
  Linear = Region[{Air, Coil}];
  Domain = Region[{Core, Linear}];
}

Function {
  nu0 = 1 / (4e-7 * Pi);
  js_dc[CoilP] = Vector[0, 0, 1e5];
  js_dc[CoilN] = Vector[0, 0, -1e5];
  js_ac[CoilP] = Vector[0, 0, 1e3];
  js_ac[CoilN] = Vector[0, 0, -1e3];
  sigma[Core] = 1e3;
  nu[Linear] = nu0;
  nu[Core] = 100 + 10 * Exp[1.8 * SquNorm[$1]];
  dnudb2[Core] = 18 * Exp[1.8 * SquNorm[$1]];
  dhdb_NL[Core] = 2 * dnudb2[$1] * SquDyadicProduct[$1];
}

Constraint {
  { Name a;
    Case {
      { Region Boundary; Value 0; }
    }
  }
}

FunctionSpace {
  { Name Hcurl_a_dc; Type Form1P;
    BasisFunction {
      { Name se; NameOfCoef ae; Function BF_PerpendicularEdge;
        Support Domain; Entity NodesOf[All]; }
    }
    Constraint {
      { NameOfCoef ae; EntityType NodesOf; NameOfConstraint a; }
    }
  }
  { Name Hcurl_a; Type Form1P;
    BasisFunction {
      { Name se; NameOfCoef ae; Function BF_PerpendicularEdge;
        Support Domain; Entity NodesOf[All]; }
    }
    Constraint {
      { NameOfCoef ae; EntityType NodesOf; NameOfConstraint a; }
    }
  }
}

Jacobian {
  { Name Vol;
    Case {
      { Region All; Jacobian Vol; }
    }
  }
}

Integration {
  { Name Int;
    Case {
      { Type Gauss;
        Case {
          { GeoElement Triangle; NumberOfPoints 3; }
        }
      }
    }
  }
}

Formulation {
  { Name MagSta_a; Type FemEquation;
    Quantity {
      { Name a_dc; Type Local; NameOfSpace Hcurl_a_dc; }
    }
    Equation {
      Integral { [ nu[{d a_dc}] * Dof{d a_dc}, {d a_dc} ];
        In Domain; Jacobian Vol; Integration Int; }
      Integral { JacNL[ dhdb_NL[{d a_dc}] * Dof{d a_dc}, {d a_dc} ];
        In Core; Jacobian Vol; Integration Int; }
      Integral { [ -js_dc[], {a_dc} ];
        In Coil; Jacobian Vol; Integration Int; }
    }
  }
  { Name MagDyn_a; Type FemEquation;
    Quantity {
      { Name a; Type Local; NameOfSpace Hcurl_a; }
      { Name a_dc; Type Local; NameOfSpace Hcurl_a_dc; }
    }
    Equation {
      If(Cast)
        Integral { [ nu[<a_dc>[{d a_dc}]] * Dof{d a}, {d a} ];
          In Domain; Jacobian Vol; Integration Int; }
      Else
        Integral { [ nu[{d a_dc}] * Dof{d a}, {d a} ];
          In Domain; Jacobian Vol; Integration Int; }
      EndIf
      If(Incremental && Cast)
        Integral { [ dhdb_NL[<a_dc>[{d a_dc}]] * Dof{d a}, {d a} ];
          In Core; Jacobian Vol; Integration Int; }
      ElseIf(Incremental)
        Integral { [ dhdb_NL[{d a_dc}] * Dof{d a}, {d a} ];
          In Core; Jacobian Vol; Integration Int; }
      EndIf
      Integral { DtDof[ sigma[] * Dof{a}, {a} ];
        In Core; Jacobian Vol; Integration Int; }
      Integral { [ -js_ac[], {a} ];
        In Coil; Jacobian Vol; Integration Int; }
    }
  }
}

Resolution {
  { Name DC_AC;
    System {
      { Name DC; NameOfFormulation MagSta_a; }
      { Name AC; NameOfFormulation MagDyn_a; Type Complex; Frequency 50; }
    }
    Operation {
      InitSolution[DC];
      IterativeLoop[30, 1e-8, 1] {
        GenerateJac[DC];
        SolveJac[DC];
      }
      Test[ $Residual > 1e-8 ]{ Error["Newton did not converge"]; }
      Generate[AC];
      Solve[AC];
      SaveSolution[DC];
      SaveSolution[AC];
    }
  }
}

PostProcessing {
  { Name MagSta_a; NameOfFormulation MagSta_a;
    Quantity {
      { Name b_dc; Value { Term { [ {d a_dc} ]; In Domain; Jacobian Vol; } } }
    }
  }
  { Name MagDyn_a; NameOfFormulation MagDyn_a;
    Quantity {
      { Name b_dc; Value { Term { [ {d a_dc} ]; In Domain; Jacobian Vol; } } }
      { Name b; Value { Term { [ {d a} ]; In Domain; Jacobian Vol; } } }
    }
  }
}

PostOperation {
  // middle of the left leg of the core
  { Name Check_DC; NameOfPostProcessing MagSta_a;
    Operation {
      Print[ b_dc, OnPoint {0.01, 0.05, 0}, Format Table, File "b_dc.txt" ];
    }
  }
  { Name Check_AC; NameOfPostProcessing MagDyn_a;
    Operation {
      // the DC field read in the harmonic problem, and the AC field
      Print[ b_dc, OnPoint {0.01, 0.05, 0}, Format Table, File "b_dc_ac.txt" ];
      Print[ b, OnPoint {0.01, 0.05, 0}, Format Table, File "b_ac.txt" ];
    }
  }
}
