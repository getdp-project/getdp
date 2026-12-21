/* EdgesOf[..., ConnectedTo ...], on the 4 x 4 quadrangles of disjoint_of.geo:

   getdp edges_connected_to.pro -msh disjoint_of.msh -solve Check

   The group has the 5 horizontal edges with one node on the left side. Their
   edge functions give the exact projection of a horizontal field on the first
   column of elements (one of the edges was missing, depending on its
   orientation). getdp stops with an error if the projection is not exact. */

Group {
  Square = Region[1];
  Left = Region[10];
  Column = ElementsOf[Square, OnOneSideOf Left];
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Vol; } } }
}

Integration {
  { Name Int; Case { { Type Gauss; Case {
          { GeoElement Quadrangle; NumberOfPoints 4; } } } } }
}

FunctionSpace {
  { Name Hcurl; Type Form1;
    BasisFunction { { Name s; NameOfCoef h; Function BF_Edge; Support Square;
        Entity EdgesOf[Square, ConnectedTo Left]; } }
  }
}

Formulation {
  { Name Project; Type FemEquation;
    Quantity { { Name h; Type Local; NameOfSpace Hcurl; } }
    Equation {
      Integral { [ Dof{h}, {h} ]; In Column; Jacobian Vol; Integration Int; }
      Integral { [ -Vector[1, 0, 0], {h} ]; In Column; Jacobian Vol;
        Integration Int; }
    }
  }
}

Resolution {
  { Name Check;
    System { { Name A; NameOfFormulation Project; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      PostOperation[Check];
      Test[Norm[#1 - Vector[0.25, 0, 0]] > 1e-10 || #2 > 1e-15] {
        Error["Wrong edges in ConnectedTo"];
      }
    }
  }
}

PostProcessing {
  { Name Check; NameOfFormulation Project;
    Quantity {
      { Name h; Value { Integral { [ {h} ]; In Column; Jacobian Vol;
            Integration Int; } } }
      { Name error; Value { Integral { [ SquNorm[{h} - Vector[1, 0, 0]] ];
            In Column; Jacobian Vol; Integration Int; } } }
    }
  }
}

PostOperation {
  { Name Check; NameOfPostProcessing Check;
    Operation {
      Print[ h[Square], OnGlobal, Format Table, File "edges_connected_to.txt",
        StoreInRegister 1 ];
      Print[ error[Square], OnGlobal, Format Table, StoreInRegister 2 ];
    }
  }
}
