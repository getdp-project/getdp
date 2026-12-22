/* The language again, on the mesh of time_schemes.geo (two lines of length
   0.5, regions 1 and 2):

   getdp parser_scripting.pro -msh time_schemes.msh -solve Check

   - Include with the name in a string variable and no ';': the lines up to
     the next statement are read (they were skipped): kept = 1;
   - ranges and For loops with a fractional step have their last value
     ({0:0.3:0.1} had 3 values), which is the bound itself, and exact ranges
     gain none: 4, 0.3, 11 iterations, 10 and 4 values;
   - '-=' on a group removes all the occurrences of the regions and keeps the
     order of the others ({3, 1, 2, 1} minus 1 gave {1, 2, 3}): {3, 2};
   - For loops in a parsed string (they ran once): 1 + 2 + 3 = 6, 2 x 2 = 4
     nested iterations; a file macro called in a parsed string runs before the
     rest of the string (it ran after): (1 + 1) * 2 = 4;
   - Sprintf without values gives '%' for '%%' (it gave '%%');
   - a constraint Type given after the Case applies to the cases (it was
     ignored: Init became Assign): the solution of u = 5 with the constraint
     'Init 2' on all the nodes is 5 (it was 2), i.e. an integral of 5;
   - a group defined again keeps its own number (it took the number of the
     last group defined, here Other, as the support of the integral): the
     integral of 1 on Whole, redefined as the whole line, is 1 (it was 0.5).

   getdp stops with an error if one of them is wrong. */

DefineConstant[ kept = 0 ];
name = "parser_scripting_inc.pro";
Include name

kept = 1;

r() = {0:0.3:0.1};
iterations = 0;
For f In {1:2:0.1}
  iterations += 1;
EndFor
ten() = {1:10};
four() = {0:1:0.3};

Group {
  Minus = Region[{3, 1, 2, 1}];
  Minus -= Region[1];
}
minus() = GetRegions[Minus];

Macro AddOne
  order = order + 1;
Return
order = 1;
Parse['Call AddOne; order = order * 2;'];
sum = 0; nested = 0;
Parse['For i In {1:3} sum += i; EndFor'];
Macro('Loops', 'For i In {1:2} For j In {1:2} nested += 1; EndFor EndFor');
Call Loops;

percent = StrCmp[Sprintf["100%%"], "100%"];

Group {
  Left = Region[1];
  Right = Region[2];
  Omega = Region[{Left, Right}];
  Whole = ElementsOf[Left];
  Other = ElementsOf[Right];
  Whole = ElementsOf[Omega];
}

Constraint {
  { Name Start;
    Case {
      { Region Omega; Value 2; }
    }
    Type Init;
  }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name s; NameOfCoef u; Function BF_Node; Support Omega;
        Entity NodesOf[All]; }
    }
    Constraint {
      { NameOfCoef u; EntityType NodesOf; NameOfConstraint Start; }
    }
  }
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Vol; } } }
}

Integration {
  { Name Int; Case { { Type Gauss; Case {
          { GeoElement Line; NumberOfPoints 3; } } } } }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Omega; Jacobian Vol; Integration Int; }
      Integral { [ -5, {u} ]; In Omega; Jacobian Vol; Integration Int; }
    }
  }
}

PostProcessing {
  { Name Integrals; NameOfFormulation F;
    Quantity {
      { Name length; Value {
          Integral { [ 1 ]; In Omega; Jacobian Vol; Integration Int; } } }
      { Name u; Value {
          Integral { [ {u} ]; In Omega; Jacobian Vol; Integration Int; } } }
    }
  }
}

PostOperation {
  { Name Integrals; NameOfPostProcessing Integrals;
    Operation {
      Print[ length[Whole], OnGlobal, Format Table,
        StoreInVariable $length, File "parser_scripting_integrals.txt" ];
      Print[ u[Whole], OnGlobal, Format Table,
        StoreInVariable $u, File > "parser_scripting_integrals.txt" ];
    }
  }
}

Resolution {
  { Name Check;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      InitSolution[A]; Generate[A]; Solve[A]; SaveSolution[A];
      PostOperation[Integrals];
      Print[ {included, kept, #r(), r(3), iterations, #ten(), #four()},
        Format "%g %g %g %g %g %g %g", File "parser_scripting.txt" ];
      Print[ {#minus(), minus(0), minus(1), order, sum, nested, percent},
        Format "%g %g %g %g %g %g %g", File "parser_scripting.txt" ];
      Print[ {$length, $u}, Format "%.12g %.12g",
        File "parser_scripting.txt" ];
      Test[included == 1 && kept == 1 && #r() == 4 && r(3) == 0.3 &&
        iterations == 11 && #ten() == 10 && #four() == 4 &&
        #minus() == 2 && minus(0) == 3 && minus(1) == 2 &&
        order == 4 && sum == 6 && nested == 4 && percent == 0 &&
        Fabs[$length - 1] < 1e-12 && Fabs[$u - 5] < 1e-10] {
        Exit[];
      }
      Error["Wrong value"];
    }
  }
}
