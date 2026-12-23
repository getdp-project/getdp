// The '%' of the strings printed: "%%" gives a '%' in the formats of Printf,
// Sprintf and Print, with or without values (#250), and a '%' that does not
// start a conversion is an ordinary character, also in the messages (#249, with
// the options of the command line of the test). The text printed is checked by
// the test.

Macro Check
  If(StrCmp[Str[got], Str[expected]])
    Error(StrCat["Got '", got, "' instead of '", expected, "'"]);
  EndIf
Return

got = Sprintf["%g%%", 50]; expected = StrCat["50", "%"]; Call Check;
got = Sprintf["%g %% of %g", 50, 200]; expected = "50 % of 200"; Call Check;
got = Sprintf["%% %g", 1]; expected = "% 1"; Call Check;
got = Sprintf["x = %g, y = %.3f mm", 1.5, 2]; expected = "x = 1.5, y = 2.000 mm";
Call Check;
got = Sprintf["[%-6.2f|%+g|%05g]", 1, 2, 3]; expected = "[1.00  |+2|00003]";
Call Check;
// (the integer conversions, of a value that is always a double)
got = Sprintf["%d %03d", 7, 8]; expected = "7 008"; Call Check;
// (no conversion: the values are listed)
got = Sprintf["values", 1, 2]; expected = "values [0]1 [1]2"; Call Check;

Printf("Load = %g %%", 150);
Printf("Done: 100%%");
Printf("Done: 50% of the steps");

Group { Omega = Region[1]; }

Jacobian { { Name Vol; Case { { Region All; Jacobian Vol; } } } }

Integration {
  { Name I; Case { { Type Gauss;
        Case { { GeoElement Triangle; NumberOfPoints 3; } } } } }
}

FunctionSpace {
  { Name U; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node;
        Support Omega; Entity NodesOf[All]; }
    }
  }
}

Formulation {
  { Name U; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace U; } }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Omega; Jacobian Vol; Integration I; }
      Integral { [ -2, {u} ]; In Omega; Jacobian Vol; Integration I; }
    }
  }
}

PostProcessing {
  { Name U; NameOfFormulation U;
    Quantity {
      { Name u; Value { Term { [ {u} ]; In Omega; Jacobian Vol; } } }
    }
  }
}

PostOperation {
  { Name U; NameOfPostProcessing U;
    Operation {
      Print[ {40, 2}, Format "%g %% and %g", File "print.txt" ];
    }
  }
}

Resolution {
  { Name Run;
    System { { Name A; NameOfFormulation U; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      Print[ {60}, Format "Share = %g %%" ];
      Print[ {60, 3}, Format "%g %% and %g", File "print_resolution.txt" ];
      // (the conversions without value are left out)
      Print[ {1.5, 2.5}, Format "%g %g %g", File "print_surplus.txt" ];
      PostOperation[U];
    }
  }
}
