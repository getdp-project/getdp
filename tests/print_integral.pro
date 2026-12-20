/* Integrals printed at a point on several ranks, on the mesh of
   on_positive_side.geo:

   gmsh on_positive_side.geo -2
   getdp print_integral.pro -msh on_positive_side.msh -solve Steps -pos Outside
   getdp print_integral.pro -msh on_positive_side.msh -solve Steps -pos Single

   Outside: an Integral of Type Global printed at a point outside the mesh,
   which no rank finds in its partition: the first rank evaluates it alone,
   with the integral that all the ranks have computed together before the
   Print (it waited for the other ranks to sum the integral with it).

   Single: a quantity integrated over a support, in a Print with
   SingleProcess: the rank that does the Print integrates alone (it waited for
   the others as well). */

Group {
  Omega = Region[{1, 2}];
  Inside = Region[1];
}

Function {
  f[] = X[] * (1 + $Time);
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Vol; } } }
}

Integration {
  { Name Int;
    Case { { Type Gauss; Case { { GeoElement Triangle; NumberOfPoints 3; } } } }
  }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name s; NameOfCoef u; Function BF_Node;
        Support Omega; Entity NodesOf[All]; }
    }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Omega; Jacobian Vol; Integration Int; }
      Integral { [ -f[], {u} ]; In Omega; Jacobian Vol; Integration Int; }
    }
  }
}

Resolution {
  { Name Steps;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      InitSolution[A]; SaveSolution[A];
      TimeLoopTheta[0, 3, 1, 1] {
        Generate[A]; Solve[A]; SaveSolution[A];
      }
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name total; Value { Integral { Type Global; [ {u} ]; In Omega;
            Jacobian Vol; Integration Int; } } }
      { Name integral; Value { Integral { [ {u} ]; In Omega;
            Jacobian Vol; Integration Int; } } }
    }
  }
}

PostOperation {
  { Name Outside; NameOfPostProcessing P;
    Operation {
      Print[ total, OnPoint {5, 5, 0}, Format Table, File "outside.txt" ];
      Print[ total, OnPoint {0.4, 0.5, 0}, Format Table, File "inside.txt" ];
      Print[ total, OnLine { {0.5, 0.5, 0} {5, 0.5, 0} } {4}, Format Table,
        LastTimeStepOnly, File "line.txt" ];
    }
  }
  { Name Single; NameOfPostProcessing P;
    Operation {
      Print[ integral[Omega], OnPoint {0.4, 0.5, 0}, Format Table,
        SingleProcess, File "single.txt" ];
      Print[ integral[Omega], OnElementsOf Inside, Format Table,
        LastTimeStepOnly, SingleProcess, File "single_elements.txt" ];
    }
  }
}
