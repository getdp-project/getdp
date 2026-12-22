// A quantity whose function space only belongs to a system of a
// pre-resolution: the main resolution R solves -Laplacian u = q with u = g on
// the boundary, where both the boundary values (system P, transferred with
// TransferSolution: AssignFromResolution) and the source q = 3 (system Q, on
// the space Hq that no system of R has) come from the pre-resolution Proj. The
// system Q must be kept after the pre-resolution, for the term with {q} and
// for the post-processing of q.

Group { Omega = Region[1]; Bnd = Region[10]; }
Function { g[] = X[] + 2 * Y[]; }
Constraint {
  { Name Dir; Case {
      { Region Bnd; Type AssignFromResolution; NameOfResolution Proj; } } }
}
Jacobian { { Name Vol; Case { { Region Bnd; Jacobian Sur; }
                              { Region All; Jacobian Vol; } } } }
Integration { { Name I; Case { { Type Gauss; Case {
  { GeoElement Triangle; NumberOfPoints 7; }
  { GeoElement Line; NumberOfPoints 4; } } } } } }
FunctionSpace {
  { Name H; Type Form0;
    BasisFunction { { Name sn; NameOfCoef un; Function BF_Node;
        Support Region[{Omega, Bnd}]; Entity NodesOf[All]; } }
    Constraint { { NameOfCoef un; EntityType NodesOf; NameOfConstraint Dir; } }
  }
  { Name Hq; Type Form0;
    BasisFunction { { Name sq; NameOfCoef uq; Function BF_Node;
        Support Omega; Entity NodesOf[All]; } }
  }
}
Formulation {
  { Name FP; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Bnd; Jacobian Vol; Integration I; }
      Integral { [ -g[], {u} ]; In Bnd; Jacobian Vol; Integration I; }
    }
  }
  { Name FQ; Type FemEquation;
    Quantity { { Name q; Type Local; NameOfSpace Hq; } }
    Equation {
      Integral { [ Dof{q}, {q} ]; In Omega; Jacobian Vol; Integration I; }
      Integral { [ -3, {q} ]; In Omega; Jacobian Vol; Integration I; }
    }
  }
  { Name F; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; }
               { Name q; Type Local; NameOfSpace Hq; } }
    Equation {
      Integral { [ Dof{d u}, {d u} ]; In Omega; Jacobian Vol; Integration I; }
      Integral { [ -{q}, {u} ]; In Omega; Jacobian Vol; Integration I; }
    }
  }
  // (q without terms: it must not be given to the system of this formulation)
  { Name F0; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; }
               { Name q; Type Local; NameOfSpace Hq; } }
    Equation {
      Integral { [ Dof{d u}, {d u} ]; In Omega; Jacobian Vol; Integration I; }
    }
  }
}
Resolution {
  { Name Proj;
    System { { Name P; NameOfFormulation FP; DestinationSystem A; }
             { Name Q; NameOfFormulation FQ; } }
    Operation {
      Generate[P]; Solve[P]; TransferSolution[P]; Generate[Q]; Solve[Q];
    }
  }
  For i In {0:1}
  { Name R~{i};
    If(i == 0)
      System { { Name A; NameOfFormulation F; } }
    Else
      System { { Name A; NameOfFormulation F0; } }
    EndIf
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A]; PostOperation[P~{i}];
      // u = g + 3 w with -Laplacian w = 1, w = 0 on the boundary:
      // w(0.3, 0.4) = 0.0605, g(0.3, 0.4) = 1.1
      If(i == 0)
        Test[Fabs[$u - 1.1 - 3 * 0.0605] > 1e-3]{
          Error["Wrong solution with the source of the pre-resolution"];
        }
      Else
        Test[Fabs[$u - 1.1] > 1e-12]{ Error["Wrong solution without source"]; }
      EndIf
      Test[Fabs[$q - 3] > 1e-12 || Fabs[$intq - 3] > 1e-12]{
        Error["Wrong quantity of the pre-resolution"];
      }
    }
  }
  EndFor
}
PostProcessing {
  For i In {0:1}
  { Name P~{i};
    If(i == 0) NameOfFormulation F; Else NameOfFormulation F0; EndIf
    Quantity {
      { Name u; Value { Term { [ {u} ]; In Omega; Jacobian Vol; } } }
      { Name q; Value { Term { [ {q} ]; In Omega; Jacobian Vol; } } }
      { Name intq; Value { Integral { [ {q} ]; In Omega; Jacobian Vol;
            Integration I; } } }
    }
  }
  EndFor
}
PostOperation {
  For i In {0:1}
  { Name P~{i}; NameOfPostProcessing P~{i};
    Operation {
      Print[ u, OnPoint{0.3, 0.4, 0}, Format Table, StoreInVariable $u,
        File Sprintf("pre_resolution_space_u%g.txt", i) ];
      Print[ q, OnPoint{0.3, 0.4, 0}, Format Table, StoreInVariable $q,
        File Sprintf("pre_resolution_space_q%g.txt", i) ];
      Print[ intq[Omega], OnGlobal, Format Table, StoreInVariable $intq,
        File Sprintf("pre_resolution_space_intq%g.txt", i) ];
    }
  }
  EndFor
}
