/* Small things of the language, on the mesh of time_schemes.geo:

   getdp parse_nested.pro -msh time_schemes.msh -solve Check

   - the end of a string is parsed after a Parse or a string macro in it (it
     was dropped);
   - LinSpace and LogSpace with one point give the first value (nan);
   - Round and Modulo with run-time arguments (unknown functions);
   - a SubSpace appended to a function space takes the basis functions of this
     space (those of the last space defined);
   - Exit[] is the same as Exit (a syntax error).

   getdp stops with an error if one of them is wrong. */

Macro['Inner', 'inside = 1;'];
Macro['Outer', 'Call Inner; after = 2;'];
Call Outer;
Parse["a = 1; Parse['b = 2;']; c = 3;"];

one() = {LinSpace[2, 5, 1], LogSpace[1, 2, 1]};
three() = LinSpace[0, 1, 3];

Group {
  Omega = Region[1];
}

FunctionSpace {
  { Name First; Type Form0;
    BasisFunction {
      { Name sa; NameOfCoef ua; Function BF_Node; Support Omega;
        Entity NodesOf[All]; }
      { Name sb; NameOfCoef ub; Function BF_Node_2E; Support Omega;
        Entity EdgesOf[All]; }
    }
  }
  { Name Second; Type Form0;
    BasisFunction {
      { Name sc; NameOfCoef uc; Function BF_Node; Support Omega;
        Entity NodesOf[All]; }
    }
  }
}

FunctionSpace {
  { Append; Name First;
    SubSpace { { Name Linear; NameOfBasisFunction { sa }; } }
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
    Quantity { { Name u; Type Local; NameOfSpace First[Linear]; } }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Omega; Jacobian Vol; Integration Int; }
    }
  }
}

Resolution {
  { Name Check;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      Evaluate[ $round = Round[$Time + 2.5] ];
      Evaluate[ $negative = Round[$Time - 1.2] ];
      Evaluate[ $modulo = Modulo[$Time + 7, 3] ];
      Print[ {inside, after, a, b, c}, Format "%g %g %g %g %g",
        File "parse_nested.txt" ];
      Print[ {one(0), one(1), three(0), three(1), three(2)},
        Format "%g %g %g %g %g", File "parse_nested.txt" ];
      Print[ {$round, $negative, $modulo}, Format "%g %g %g",
        File "parse_nested.txt" ];
      Test[inside == 1 && after == 2 && a == 1 && b == 2 && c == 3 &&
        one(0) == 2 && one(1) == 10 && three(1) == 0.5 &&
        $round == 3 && $negative == -1 && $modulo == 1] {
        Exit[];
      }
      Error["Wrong value"];
    }
  }
}
