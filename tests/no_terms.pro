/* A quantity without terms (g, in no term of its formulation, and whose
   function space is in no system) gets the Dofs that its constraints fix, and
   only those (it has no unknowns), also with UpdateConstraint and with
   rank-local Dofs. (After the review of the commit that introduced them.)

   Variant = 0: g = 2 (1 + $Time) on the left side
   Variant = 1: Init on the left side (no Dof: g = 0)
   Variant = 2: a Link from the right side to the left side, where g is not fixed
             (no Dof: g = 0, not the values of another space)
   Variant = 3: g = 2 on the left side, and the Link (g = 2 on both sides)
   Variant = 4: as 0, with a basis function of extended support (BF_GroupOfNodes,
             as the "gamma" of an eggshell), which only the ranks whose
             partition touches the left side define: the others get it (and
             with UpdateConstraint, WithUpdate = 1, its new value)

   getdp no_terms.pro -msh no_terms.msh -setnumber Variant 4 -setnumber WithUpdate 1
     -solve R -pos P */

DefineConstant[ Variant = 0, WithUpdate = 0 ];

Group {
  Omega = Region[1];
  Left = Region[11];
  Right = Region[12];
  Dom = Region[{Omega, Left, Right}];
}

Function {
  tf[] = 1 + $Time;
}

Constraint {
  { Name u; Case { { Region Left; Value 0; } { Region Right; Value 1; } } }
  { Name g; Case {
      If(Variant == 0 || Variant == 4)
        { Region Left; Value 2; TimeFunction tf[]; }
      ElseIf(Variant == 1)
        { Region Left; Type Init; Value 3; }
      ElseIf(Variant == 2)
        { Type Link; Region Right; RegionRef Left; Coefficient 1;
          Function Vector[X[] - 1, Y[], Z[]]; }
      ElseIf(Variant == 3)
        { Region Left; Value 2; }
        { Type Link; Region Right; RegionRef Left; Coefficient 1;
          Function Vector[X[] - 1, Y[], Z[]]; }
      EndIf
    }
  }
}

Jacobian { { Name Vol; Case { { Region All; Jacobian Vol; } } } }

Integration {
  { Name I; Case { { Type Gauss; Case {
    { GeoElement Triangle; NumberOfPoints 3; }
    { GeoElement Quadrangle; NumberOfPoints 4; } } } } }
}

FunctionSpace {
  { Name Hu; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node; Support Dom;
        Entity NodesOf[Dom]; }
    }
    Constraint { { NameOfCoef un; EntityType NodesOf; NameOfConstraint u; } }
  }
  { Name Hg; Type Form0;
    If(Variant == 4)
      BasisFunction {
        { Name sg; NameOfCoef gg; Function BF_GroupOfNodes; Support Dom;
          Entity GroupsOfNodesOf[Left]; }
      }
      Constraint {
        { NameOfCoef gg; EntityType GroupsOfNodesOf; NameOfConstraint g; }
      }
    Else
      BasisFunction {
        { Name sn; NameOfCoef gn; Function BF_Node; Support Dom;
          Entity NodesOf[Dom]; }
      }
      Constraint { { NameOfCoef gn; EntityType NodesOf; NameOfConstraint g; } }
    EndIf
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity {
      { Name u; Type Local; NameOfSpace Hu; }
      { Name g; Type Local; NameOfSpace Hg; }
    }
    Equation {
      Integral { [ Dof{d u}, {d u} ]; In Omega; Jacobian Vol; Integration I; }
    }
  }
}

Resolution {
  { Name R;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      InitSolution[A];
      Generate[A]; Solve[A]; SaveSolution[A];
      If(WithUpdate)
        SetTime[1]; UpdateConstraint[A];
        Generate[A]; Solve[A]; SaveSolution[A];
      EndIf
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name g; Value {
          Integral { [ {g} ]; In Omega; Jacobian Vol; Integration I; } } }
    }
  }
}

PostOperation {
  { Name P; NameOfPostProcessing P;
    Operation {
      Print[ g[Omega], OnGlobal, Format Table, File "g.txt" ];
    }
  }
}
