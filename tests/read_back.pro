/* Files written by GetDP and read back, on a mesh of order 2 of
   on_positive_side.geo:

   gmsh on_positive_side.geo -2 -order 2
   getdp read_back.pro -msh on_positive_side.msh -solve Write
   getdp read_back.pro -msh on_positive_side.msh -solve Check

   (also with -bin for the first run). u = x + 2 y at the time 1, 2 u at the
   time 2. The first run writes, and the second one reads:

   - value.txt, with Format GetDP: the integral of a constant, as a definition
     that is included here;

   - nodes.pos: u at the nodes, in a list-based view of points (Print OnRegion
     NodesOf);

   - field.pos: u on the elements of order 2, that are kept as such for a field
     (StoreInField) and written with their vertices, at the two times.

   getdp stops with an error if a file cannot be read, or if the values that
   are read are wrong. legend.pos, with Format GmshParsed, has a TimeLegend. */

DefineConstant[ e = 0 ];
If(FileExists["value.txt"])
  Include "value.txt";
EndIf

Group {
  Omega = Region[{1, 2}];
}

Function {
  f[] = (X[] + 2 * Y[]) * $Time;
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Vol; } } }
}

Integration {
  { Name Int;
    Case { { Type Gauss; Case { { GeoElement Triangle2; NumberOfPoints 6; } } } }
  }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name s; NameOfCoef u; Function BF_Node; Support Omega;
        Entity NodesOf[All]; }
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
  { Name Write;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      For k In {1:2}
        SetTime[k]; SetTimeStep[k]; Generate[A]; Solve[A]; SaveSolution[A];
      EndFor
      PostOperation[Write];
    }
  }
  { Name Check;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      Test[Fabs[e - 9] > 1e-9] {
        Error["Wrong value in value.txt"];
      }
      GmshRead["nodes.pos", 1];
      GmshRead["field.pos", 2];
      SetTime[1]; Generate[A]; Solve[A];
      PostOperation[Check];
      Test[#1 > 1e-9] {
        Error["Wrong values in field.pos"];
      }
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name u; Value { Term { [ {u} ]; In Omega; Jacobian Vol; } } }
      { Name area; Value { Integral { [ 1 ]; In Omega; Jacobian Vol;
            Integration Int; } } }
      { Name error; Value { Integral {
            [ Fabs[ScalarField[XYZ[], 0]{2} - {u}] +
              Fabs[ScalarField[XYZ[], 1]{2} - 2 * {u}] ];
            In Omega; Jacobian Vol; Integration Int; } } }
    }
  }
}

PostOperation {
  { Name Write; NameOfPostProcessing P;
    Operation {
      Print[ area[Omega], OnGlobal, TimeStep 0, Format GetDP, ValueName "e",
        File "value.txt" ];
      Print[ u, OnRegion NodesOf[Omega], Format Gmsh, File "nodes.pos" ];
      Print[ u, OnElementsOf Omega, StoreInField 1, File "field.pos" ];
      Print[ u, OnElementsOf Omega, Format GmshParsed, TimeLegend,
        File "legend.pos" ];
    }
  }
  { Name Check; NameOfPostProcessing P;
    Operation {
      Print[ error[Omega], OnGlobal, Format Table, File "error.txt",
        StoreInRegister 1 ];
    }
  }
}
