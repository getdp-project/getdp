/* Options of Print and of the command line, on the mesh of
   on_positive_side.geo:

   gmsh on_positive_side.geo -2
   getdp print_options.pro -msh on_positive_side.msh -setlist L 1 7 -solve Write
   getdp print_options.pro -msh new_coordinates.msh -setlist L 1 7 -solve Check

   (also with -list-based for the first run). getdp stops with an error if:

   - a list of one number given with -setlist is not a list (it was a number);

   - NewCoordinates, in a Print on a part of the mesh (the square, region 1,
     scaled by 0.9 around its center), moves the other nodes: the area of the
     square must be 0.81, and that of region 2, around it, 8.19 (in a
     mesh-based view the other nodes were moved to the origin; in a list-based
     one it was an error);

   - Print["string", {...}] does not write all its expressions (it wrote the
     first one only).

   The file value_name.txt has one value per line, at each of the time steps
   (the last value of a step and the first one of the next were on the same
   line), which the reference of the test checks. */

DefineConstant[ L() = {7} ];
If(#L() != 1 || L(0) != 7)
  Error("-setlist L 1 7 does not give the list {7}");
EndIf

// (written by the first run)
values() = {};
If(FileExists["string.txt"])
  values() = ListFromFile["string.txt"];
EndIf
nbValues = #values();

Group {
  Square = Region[1];
  Around = Region[2];
  Omega = Region[{Square, Around}];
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
      Integral { [ -$Time, {u} ]; In Omega; Jacobian Vol; Integration Int; }
    }
  }
}

Resolution {
  { Name Write;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      InitSolution[A]; SaveSolution[A];
      TimeLoopTheta[0, 2, 1, 1] {
        Generate[A]; Solve[A]; SaveSolution[A];
      }
      PostOperation[Write];
    }
  }
  { Name Check;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      InitSolution[A];
      PostOperation[Areas];
      Test[Fabs[$square - 0.81] > 1e-8 || Fabs[$around - 8.19] > 1e-8] {
        Error["Wrong areas in the mesh written by NewCoordinates"];
      }
      // 3 time steps, with the values of the 3 expressions
      Test[nbValues != 9] {
        Error["Print of a string does not write all the expressions"];
      }
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name position; Value { Term {
            [ Vector[0.5, 0.5, 0] + 0.9 * (XYZ[] - Vector[0.5, 0.5, 0]) ];
            In Omega; Jacobian Vol; } } }
      { Name w; Value { Term { [ Vector[1, 2, 3] + {u} * Vector[1, 1, 1] ];
            In Omega; Jacobian Vol; } } }
      { Name area; Value { Integral { [ 1 ]; In Omega; Jacobian Vol;
            Integration Int; } } }
    }
  }
}

PostOperation {
  { Name Write; NameOfPostProcessing P;
    Operation {
      Print[ position, OnElementsOf Square, LastTimeStepOnly,
        File "position.pos", NewCoordinates "new_coordinates.msh" ];
      Print[ w, OnPoint {0.5, 0.5, 0}, Format ValueOnly, ValueName "w",
        ValueIndex 7, File "value_name.txt" ];
      Print[ "", {$Time, 5, 6}, File "string.txt" ];
    }
  }
  { Name Areas; NameOfPostProcessing P;
    Operation {
      Print[ area[Square], OnGlobal, Format Table, StoreInVariable $square,
        File "areas.txt" ];
      Print[ area[Around], OnGlobal, Format Table, StoreInVariable $around,
        File > "areas.txt" ];
    }
  }
}
