/* ElementsOf[..., DisjointOf ...] and OnOneSideOf, with a region and with an
   empty group, on the 4 x 4 quadrangles of disjoint_of.geo:

   getdp disjoint_of.pro -msh disjoint_of.msh -solve R

   The elements disjoint of the left side are those of the 3 other columns
   (area 0.75), those that touch it are the first column (0.25). All the
   elements are disjoint of an empty group (area 1), and none touches it (0).
   getdp stops with an error if one of the areas is wrong. */

Group {
  Square = Region[1];
  Left = Region[10];
  Nothing = Region[{}];
  Away = ElementsOf[Square, DisjointOf Left];
  Touching = ElementsOf[Square, OnOneSideOf Left];
  AwayFromNothing = ElementsOf[Square, DisjointOf Nothing];
  TouchingNothing = ElementsOf[Square, OnOneSideOf Nothing];
}

Jacobian {
  { Name J; Case { { Region All; Jacobian Vol; } } }
}

Integration {
  { Name I; Case { { Type Gauss; Case {
          { GeoElement Quadrangle; NumberOfPoints 1; } } } } }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node; Support Square;
        Entity NodesOf[All]; }
    }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Square; Jacobian J; Integration I; }
    }
  }
}

Resolution {
  { Name R; System { { Name A; NameOfFormulation F; } }
    Operation {
      InitSolution[A]; SaveSolution[A];
      PostOperation[Areas];
      Test[Fabs[#1 - 0.75] > 1e-10 || Fabs[#2 - 0.25] > 1e-10 ||
        Fabs[#3 - 1] > 1e-10 || Fabs[#4] > 1e-10] {
        Error["Wrong elements in DisjointOf or OnOneSideOf"];
      }
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name away; Value { Integral { [ 1 ]; In Away; Jacobian J;
            Integration I; } } }
      { Name touching; Value { Integral { [ 1 ]; In Touching; Jacobian J;
            Integration I; } } }
      { Name awayFromNothing; Value { Integral { [ 1 ]; In AwayFromNothing;
            Jacobian J; Integration I; } } }
      { Name touchingNothing; Value { Integral { [ 1 ]; In TouchingNothing;
            Jacobian J; Integration I; } } }
    }
  }
}

PostOperation {
  { Name Areas; NameOfPostProcessing P;
    Operation {
      Print[ away[Square], OnGlobal, Format Table, File "disjoint_of.txt",
        StoreInRegister 1 ];
      Print[ touching[Square], OnGlobal, Format Table, File "disjoint_of.txt",
        AppendToExistingFile 1, StoreInRegister 2 ];
      Print[ awayFromNothing[Square], OnGlobal, Format Table,
        File "disjoint_of.txt", AppendToExistingFile 1, StoreInRegister 3 ];
      Print[ touchingNothing[Square], OnGlobal, Format Table,
        File "disjoint_of.txt", AppendToExistingFile 1, StoreInRegister 4 ];
      Print[ {#1, #2, #3, #4},
        Format "Areas: %.6f, %.6f, disjoint of nothing %.6f, touching nothing %.6f" ];
    }
  }
}
