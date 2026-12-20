/* Automatic integration of functions that are derivatives (BF_GradNode,
   BF_GradNode_2E), on hexahedra and prisms:

   getdp auto_hexahedra.pro -msh auto_hexahedra.msh -solve Check -pos Check

   The field h = grad phi of a magnetostatic h-phi problem, with phi = 0 on the
   bottom and a given source, is computed with an explicit quadrature, more
   accurate than needed, and with the automatic one. On the elements that are
   not simplices these functions keep the degree of phi in the other variables:
   with too few points, the solution would have hourglass modes. The comparison
   stops getdp with an error if the two solutions differ. */

Group {
  Hexahedra = Region[1];
  Prisms = Region[2];
  Bottom = Region[3];
  Domain = Region[{Hexahedra, Prisms}];
}

Function {
  mu[Hexahedra] = 1;
  mu[Prisms] = 3;
  j[] = Vector[Sin[X[]] + Z[], Y[] * Z[], X[]^2];
}

Integration {
  { Name Int;
    Case {
      { Type GaussLegendre;
        Case {
          { GeoElement Hexahedron; NumberOfPoints 64; }
          { GeoElement Prism; NumberOfPoints 64; }
        }
      }
    }
  }
}

Constraint {
  { Name Zero; Case { { Region Bottom; Value 0; } } }
}

FunctionSpace {
  For i In {1:2}
    { Name H~{i}; Type Form1;
      BasisFunction {
        { Name sn; NameOfCoef phin; Function BF_GradNode;
          Support Domain; Entity NodesOf[All]; }
        { Name se; NameOfCoef phie; Function BF_GradNode_2E;
          Support Domain; Entity EdgesOf[All]; }
      }
      Constraint {
        { NameOfCoef phin; EntityType NodesOf; NameOfConstraint Zero; }
        { NameOfCoef phie; EntityType EdgesOf; NameOfConstraint Zero; }
      }
    }
  EndFor
}

Formulation {
  For i In {1:2}
    { Name F~{i}; Type FemEquation;
      Quantity { { Name h; Type Local; NameOfSpace H~{i}; } }
      Equation {
        // explicit quadrature for i = 1, automatic for i = 2
        If(i == 1)
          Integral { [ mu[] * Dof{h}, {h} ]; In Domain; Integration Int; }
        Else
          Integral { [ mu[] * Dof{h}, {h} ]; In Domain; }
        EndIf
        Integral { [ -j[], {h} ]; In Domain; Integration Int; }
      }
    }
  EndFor
}

Resolution {
  { Name Check;
    System {
      For i In {1:2}
        { Name A~{i}; NameOfFormulation F~{i}; }
      EndFor
    }
    Operation {
      Generate[A_1]; Solve[A_1]; CopySolution[A_1, "x_1"];
      Generate[A_2]; Solve[A_2];
      // stops with an error if the solution differs from the first one by
      // more than the relative tolerance 1e-8
      CopySolution[A_2, "x"];
      AddVector[A_2, 1, "x", -1, "x_1", "diff"];
      GetNormSolution[A_2, $norm];
      CopySolution["diff", A_2];
      GetNormSolution[A_2, $diff];
      CopySolution["x", A_2];
      Test[$diff > 1e-8 * $norm] {
        Error["The solution with automatic integration differs"];
      }
      SaveSolution[A_2];
    }
  }
}

PostProcessing {
  { Name Check; NameOfFormulation F_2;
    Quantity {
      { Name energy;
        Value { Integral { [ mu[] * SquNorm[{h}] ]; In Domain;
            Integration Int; } } }
    }
  }
}

PostOperation {
  { Name Check; NameOfPostProcessing Check;
    Operation {
      Print[ energy[Domain], OnGlobal, Format Table, File "energy.txt" ];
    }
  }
}
