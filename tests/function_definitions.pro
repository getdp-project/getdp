/* Definitions of functions, on the mesh of time_schemes.geo:

   gmsh time_schemes.geo -1
   getdp function_definitions.pro -msh time_schemes.msh -solve Check

   - A function of two regions defined on lists of regions is defined for
     all the pairs (the second list was read with the index of the first one:
     the definition was refused, as a redefinition or with a wrong index).
   - A function that was declared with DefineFunction and is then defined as
     another one, f[] = Function[g], leaves the other functions as they are
     (the last function defined was removed, and the next one took its place:
     here sum[], the sum of g[] and f[], called itself). */

Group {
  A = Region[1];
  B = Region[2];
  AB = Region[{A, B}];
  Domain = Region[{A, B}];
}

Function {
  pair[A, AB] = 3;
  pair[B, AB] = 4;
  other[AB, A] = 5;

  DefineFunction[ f ];
  g[] = 1;
  f[] = Function[g];
  sum[] = g[] + f[];
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Lin; } } }
}

Integration {
  { Name Int;
    Case { { Type Gauss; Case { { GeoElement Line; NumberOfPoints 2; } } } }
  }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name s; NameOfCoef u; Function BF_Node;
        Support Domain; Entity NodesOf[All]; }
    }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Domain; Jacobian Vol; Integration Int; }
      Integral { [ -sum[], {u} ]; In Domain; Jacobian Vol; Integration Int; }
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name u; Value { Term { [ {u} ]; In Domain; Jacobian Vol; } } }
    }
  }
}

PostOperation {
  { Name P; NameOfPostProcessing P;
    Operation {
      Print[ u, OnPoint {0.3, 0, 0}, Format Table, StoreInVariable $u,
        File "u.txt" ];
    }
  }
}

Resolution {
  { Name Check;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      PostOperation[P];
      Test[Fabs[$u - 2] > 1e-10] {
        Error["Wrong sum of a function and of a function defined as it"];
      }
    }
  }
}
