/* A problem on a small part of the mesh of parallel_small.geo, run without MPI
   and on several ranks (see run_test.py): only one rank has degrees of freedom.

   getdp parallel_small.pro -solve Small -pos Small
     the second Print is done by the first rank alone, for which it gets the
     degrees of freedom of all the ranks */

Group {
  Small = Region[1];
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
  { Name H_u; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node; Support Small;
        Entity NodesOf[All]; }
    }
  }
}

Formulation {
  // - Laplacian(u) + u = x
  { Name Small; Type FemEquation;
    Quantity {
      { Name u; Type Local; NameOfSpace H_u; }
    }
    Equation {
      Integral { [ Dof{d u}, {d u} ]; In Small; Jacobian Vol; Integration Int; }
      Integral { [ Dof{u}, {u} ]; In Small; Jacobian Vol; Integration Int; }
      Integral { [ -X[], {u} ]; In Small; Jacobian Vol; Integration Int; }
    }
  }
}

Resolution {
  { Name Small;
    System {
      { Name A; NameOfFormulation Small; }
    }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
    }
  }
}

PostProcessing {
  { Name Small; NameOfFormulation Small;
    Quantity {
      { Name u; Value { Term { [ {u} ]; In Small; Jacobian Vol; } } }
    }
  }
}

PostOperation {
  { Name Small; NameOfPostProcessing Small;
    Operation {
      Print[ u, OnElementsOf Small, Format Table, File "u.txt" ];
      Print[ u, OnElementsOf Small, Skin, Format Table, File "u_skin.txt" ];
    }
  }
}
