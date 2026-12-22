/* All as the main list of a group of entities that is generated: ElementsOf
   [All], ElementsOf[All, OnOneSideOf ...] and DisjointOf (which were empty),
   EdgesOf[All, ConnectedTo ...] (which was all the edges) and
   ChangeOfCoordinates[NodesOf[All], ...] (which moved no node), on the 2 x 2
   quadrangles of group_all.geo:

   getdp group_all.pro -msh group_all.msh -solve R

   The trapezoid (0,0), (2,0), (1,1), (0,1) has the area 1.5; its two columns
   of quadrangles have the area 0.75 each (0.4375 + 0.3125), and the left one
   touches the left side. The integral of x over it is 7/6.

   - The integrals of 1 over the elements of All, of All on one side of the
     left side and of All disjoint of it, in the trapezoid, are 1.5, 0.75 and
     0.75.
   - The edges connected to the corner (2,0) are the 2 edges of the lower
     right quadrangle that end there: the projection of the field (1, 0, 0)
     on their functions is zero in the left column, and not in the trapezoid.
   - After the shift of all the nodes by 1 along x, the integral of x over the
     trapezoid is 7/6 + 1.5 = 8/3.

   getdp stops with an error if one of these values is wrong.

   ElementsOf[..., ConnectedTo ...] holds pairs of elements for Trace: as the
   domain of a term it was silently empty, and is now an error:

   getdp group_all.pro -msh group_all.msh -solve R -pos Domain */

Group {
  Trapezoid = Region[1];
  Left = Region[10];
  Corner = Region[20];
  Everything = ElementsOf[All];
  Touching = ElementsOf[All, OnOneSideOf Left];
  Away = ElementsOf[All, DisjointOf Left];
  LeftColumn = ElementsOf[Trapezoid, OnOneSideOf Left];
  Connected = ElementsOf[Trapezoid, ConnectedTo Left];
}

Jacobian {
  { Name J; Case { { Region All; Jacobian Vol; } } }
}

Integration {
  { Name I; Case { { Type Gauss; Case {
          { GeoElement Quadrangle; NumberOfPoints 4; } } } } }
}

FunctionSpace {
  { Name H; Type Form1;
    BasisFunction {
      { Name se; NameOfCoef ee; Function BF_Edge; Support Trapezoid;
        Entity EdgesOf[All, ConnectedTo Corner]; }
    }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name e; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{e}, {e} ]; In Trapezoid; Jacobian J; Integration I; }
      Integral { [ -Vector[1, 0, 0], {e} ]; In Trapezoid; Jacobian J;
        Integration I; }
    }
  }
}

Resolution {
  { Name R; System { { Name A; NameOfFormulation F; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      PostOperation[Check];
      Test[Fabs[#1 - 1.5] > 1e-10 || Fabs[#2 - 0.75] > 1e-10 ||
        Fabs[#3 - 0.75] > 1e-10] {
        Error["Wrong elements in ElementsOf[All, ...]"];
      }
      Test[Fabs[#4] > 1e-10 || Fabs[#5] < 1e-3] {
        Error["Wrong edges in EdgesOf[All, ConnectedTo ...]"];
      }
      Test[Fabs[#6 - 7/6] > 1e-10] { Error["Wrong integral of x"]; }
      ChangeOfCoordinates[NodesOf[All], Vector[X[] + 1, Y[], Z[]]];
      PostOperation[Moved];
      Test[Fabs[#6 - 8/3] > 1e-10] {
        Error["ChangeOfCoordinates[NodesOf[All], ...] did not move the nodes"];
      }
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name everything; Value { Integral { [ 1 ]; In Everything; Jacobian J;
            Integration I; } } }
      { Name touching; Value { Integral { [ 1 ]; In Touching; Jacobian J;
            Integration I; } } }
      { Name away; Value { Integral { [ 1 ]; In Away; Jacobian J;
            Integration I; } } }
      { Name e2Left; Value { Integral { [ SquNorm[{e}] ]; In LeftColumn;
            Jacobian J; Integration I; } } }
      { Name e2; Value { Integral { [ SquNorm[{e}] ]; In Trapezoid;
            Jacobian J; Integration I; } } }
      { Name x; Value { Integral { [ X[] ]; In Trapezoid; Jacobian J;
            Integration I; } } }
      { Name connected; Value { Integral { [ 1 ]; In Connected; Jacobian J;
            Integration I; } } }
    }
  }
}

PostOperation {
  { Name Check; NameOfPostProcessing P;
    Operation {
      Print[ everything[Trapezoid], OnGlobal, Format Table,
        File "group_all.txt", StoreInRegister 1 ];
      Print[ touching[Trapezoid], OnGlobal, Format Table,
        File "group_all.txt", AppendToExistingFile 1, StoreInRegister 2 ];
      Print[ away[Trapezoid], OnGlobal, Format Table,
        File "group_all.txt", AppendToExistingFile 1, StoreInRegister 3 ];
      Print[ e2Left[Trapezoid], OnGlobal, Format Table,
        File "group_all.txt", AppendToExistingFile 1, StoreInRegister 4 ];
      Print[ e2[Trapezoid], OnGlobal, Format Table,
        File "group_all.txt", AppendToExistingFile 1, StoreInRegister 5 ];
      Print[ x[Trapezoid], OnGlobal, Format Table,
        File "group_all.txt", AppendToExistingFile 1, StoreInRegister 6 ];
    }
  }
  { Name Moved; NameOfPostProcessing P;
    Operation {
      Print[ x[Trapezoid], OnGlobal, Format Table,
        File "group_all.txt", AppendToExistingFile 1, StoreInRegister 6 ];
    }
  }
  { Name Domain; NameOfPostProcessing P;
    Operation {
      Print[ connected[Trapezoid], OnGlobal, Format Table ];
    }
  }
}
