/* Quantities in the coefficient of a term, mapped from the reference element
   with the Jacobian of the element and its inverse, which must be computed at
   each integration point for this term. They were only computed for the terms
   with 1-forms as test or shape functions, or with a quantity other than these;
   the others used those left by the previous term, wrong on elements whose
   Jacobian is not constant (the distorted hexahedra of the .geo file).

   gmsh coefficient_inverse_jacobian.geo -3
   getdp coefficient_inverse_jacobian.pro -msh coefficient_inverse_jacobian.msh
     -solve Check -pos Check

   {h} in [ rho[{h}] * Dof{d h}, {d h} ] and [ -s[{h}] * {d h}, {d h} ]: the
   same problem, with two fixed point iterations, is solved with {h} in the
   coefficients (A_1) and with {hp}, a second quantity of the same function
   space (A_2), which was right.

   getdp coefficient_inverse_jacobian.pro -msh coefficient_inverse_jacobian.msh
     -solve Mixed

   {h} in [ -SquNorm[{h}] * Dof{u}, {p} ], a 0-form tested by a 3-form, for
   which neither the Jacobian nor its inverse were computed: u = 1, and p is
   also computed with {u} instead of Dof{u} (A_2), a term without Dof.

   In each case the two solutions must be the same up to rounding errors, and
   getdp stops with an error otherwise. */

Group {
  Omega = Region[1];
}

Function {
  g[] = Vector[1 + Y[], X[]^2, Z[]];
  rho[] = 1 + SquNorm[$1];
  s[] = 0.5 * SquNorm[$1];
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Vol; } } }
}

Integration {
  { Name Int;
    Case {
      { Type Gauss;
        Case {
          { GeoElement Hexahedron; NumberOfPoints 14; }
        }
      }
    }
  }
}

FunctionSpace {
  For i In {1:2}
    { Name Hcurl~{i}; Type Form1;
      BasisFunction {
        { Name se; NameOfCoef he; Function BF_Edge; Support Omega;
          Entity EdgesOf[All]; }
      }
    }
    { Name H1~{i}; Type Form0;
      BasisFunction {
        { Name sn; NameOfCoef un; Function BF_Node; Support Omega;
          Entity NodesOf[All]; }
      }
    }
    { Name L2~{i}; Type Form3;
      BasisFunction {
        { Name sv; NameOfCoef pv; Function BF_Volume; Support Omega;
          Entity VolumesOf[All]; }
      }
    }
  EndFor
}

Formulation {
  // (the first term computes the Jacobian and its inverse, at its own
  // integration points)
  { Name H_1; Type FemEquation;
    Quantity {
      { Name h; Type Local; NameOfSpace Hcurl_1; }
    }
    Equation {
      Integral { [ Dof{h}, {h} ]; In Omega; Jacobian Vol; Integration Int; }
      Integral { [ rho[{h}] * Dof{d h}, {d h} ]; In Omega; Jacobian Vol;
        Integration Int; }
      Integral { [ -s[{h}] * {d h}, {d h} ]; In Omega; Jacobian Vol;
        Integration Int; }
      Integral { [ -g[], {h} ]; In Omega; Jacobian Vol; Integration Int; }
    }
  }
  { Name H_2; Type FemEquation;
    Quantity {
      { Name h; Type Local; NameOfSpace Hcurl_2; }
      { Name hp; Type Local; NameOfSpace Hcurl_2; }
    }
    Equation {
      Integral { [ Dof{h}, {h} ]; In Omega; Jacobian Vol; Integration Int; }
      Integral { [ rho[{hp}] * Dof{d h}, {d h} ]; In Omega; Jacobian Vol;
        Integration Int; }
      Integral { [ -s[{hp}] * {d h}, {d h} ]; In Omega; Jacobian Vol;
        Integration Int; }
      Integral { [ -g[], {h} ]; In Omega; Jacobian Vol; Integration Int; }
    }
  }
  For i In {1:2}
    { Name M~{i}; Type FemEquation;
      Quantity {
        { Name h; Type Local; NameOfSpace Hcurl~{i}; }
        { Name u; Type Local; NameOfSpace H1~{i}; }
        { Name p; Type Local; NameOfSpace L2~{i}; }
      }
      Equation {
        Integral { [ Dof{h}, {h} ]; In Omega; Jacobian Vol; Integration Int; }
        Integral { [ Dof{d h}, {d h} ]; In Omega; Jacobian Vol;
          Integration Int; }
        Integral { [ -g[], {h} ]; In Omega; Jacobian Vol; Integration Int; }
        Integral { [ Dof{u}, {u} ]; In Omega; Jacobian Vol; Integration Int; }
        Integral { [ -1, {u} ]; In Omega; Jacobian Vol; Integration Int; }
        Integral { [ Dof{p}, {p} ]; In Omega; Jacobian Vol; Integration Int; }
        If(i == 1)
          Integral { [ -SquNorm[{h}] * Dof{u}, {p} ]; In Omega; Jacobian Vol;
            Integration Int; }
        Else
          Integral { [ -SquNorm[{h}] * {u}, {p} ]; In Omega; Jacobian Vol;
            Integration Int; }
        EndIf
      }
    }
  EndFor
}

Macro Compare
  Generate[A_1]; Solve[A_1]; Generate[A_1]; Solve[A_1];
  CopySolution[A_1, "x_1"];
  Generate[A_2]; Solve[A_2]; Generate[A_2]; Solve[A_2];
  CopySolution[A_2, "x_2"];
  GetNormSolution[A_2, $norm];
  AddVector[A_2, 1, "x_2", -1, "x_1", "diff"];
  CopySolution["diff", A_2];
  GetNormSolution[A_2, $diff];
  Print[{$diff / $norm}, Format "Relative difference: %g"];
  Test[$diff > 1e-10 * $norm] {
    Error["The two solutions differ"];
  }
  CopySolution["x_2", A_2];
  SaveSolution[A_2];
Return

Resolution {
  { Name Check;
    System {
      { Name A_1; NameOfFormulation H_1; }
      { Name A_2; NameOfFormulation H_2; }
    }
    Operation { Call Compare; }
  }
  { Name Mixed;
    System {
      { Name A_1; NameOfFormulation M_1; }
      { Name A_2; NameOfFormulation M_2; }
    }
    Operation { Call Compare; }
  }
}

PostProcessing {
  { Name Check; NameOfFormulation H_2; NameOfSystem A_2;
    Quantity {
      { Name norm;
        Value {
          Integral { [ SquNorm[{h}] ]; In Omega; Jacobian Vol;
            Integration Int; }
        }
      }
    }
  }
}

PostOperation {
  { Name Check; NameOfPostProcessing Check;
    Operation {
      Print[ norm[Omega], OnGlobal, Format Table, File "norm.txt" ];
    }
  }
}
