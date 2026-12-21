/* SaveSolutionWithEntityNum with a group that excludes entities (Not): the
   number of entities at the start of the file is that of the lines that follow
   (it also counted the excluded ones), on the mesh of save_entity_num.geo:

   getdp save_entity_num.pro -msh save_entity_num.msh -solve Save -name entity
   getdp save_entity_num.pro -msh save_entity_num.msh -solve Check

   The first run saves u = 1 + x at the nodes of the line, without its first
   point (entity.txt). The second one reads the file: getdp stops with an error
   if the number of nodes is not 4, if the file does not have as many lines, or
   if the sum of the values is wrong. */

Group {
  Omega = Region[1];
  Left = Region[10];
}

Jacobian {
  { Name J; Case { { Region All; Jacobian Vol; } } }
}

Integration {
  { Name I;
    Case {
      { Type Gauss;
        Case { { GeoElement Line; NumberOfPoints 3; } }
      }
    }
  }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node; Support Omega;
        Entity NodesOf[All]; }
    }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Omega; Jacobian J; Integration I; }
      Integral { [ -(1 + X[]), {u} ]; In Omega; Jacobian J; Integration I; }
    }
  }
}

If(FileExists["entity.txt"])
  list() = ListFromFile["entity.txt"];
Else
  list() = {0};
EndIf
sum = 0;
For i In {2:#list() - 1:2}
  sum += list(i);
EndFor

Resolution {
  { Name Save;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      Generate[A]; Solve[A];
      SaveSolutionWithEntityNum[A, NodesOf[Omega, Not Left]];
    }
  }
  { Name Check;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      Print[{list(0), #list(), sum}, Format "%g nodes, %g numbers, sum %g"];
      Test[list(0) != 4 || #list() != 9] {
        Error["Wrong number of entities"];
      }
      Test[Abs[sum - 6.5] > 1e-10] {
        Error["Wrong values"];
      }
    }
  }
}
