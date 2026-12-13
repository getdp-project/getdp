/* AddVector[A, a, "x", b, "y", "z"] (z = a x + b y) when some of the vectors
   are the same, on a Poisson problem on the unit square of parallel.geo:

   getdp add_vector.pro -msh parallel.msh -solve Combine

   x is the solution, of norm n (written in norm.txt); each combination is
   copied back into the solution, whose norm is checked (getdp stops with an
   error otherwise). */

Group {
  Domain = Region[1];
  Left = Region[2];
  Right = Region[3];
  Everything = Region[{Domain, Left, Right}];
}

Function {
  f[] = 10 * Sin[3 * X[]] * Cos[2 * Y[]];
}

Jacobian {
  { Name Vol; Case { { Region Everything; Jacobian Vol; } } }
}

Integration {
  { Name Int; Case { { Type Gauss; Case {
    { GeoElement Triangle; NumberOfPoints 3; }
    { GeoElement Line; NumberOfPoints 2; } } } } }
}

Constraint {
  { Name Dirichlet; Case { { Region Left; Value 0; } } }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node; Support Everything;
        Entity NodesOf[All]; }
    }
    Constraint {
      { NameOfCoef un; EntityType NodesOf; NameOfConstraint Dirichlet; }
    }
  }
}

Formulation {
  { Name Poisson; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{d u}, {d u} ]; In Domain; Jacobian Vol; Integration Int; }
      Integral { [ -f[], {u} ]; In Domain; Jacobian Vol; Integration Int; }
    }
  }
}

// the norm of the solution (a vector copied into it) must be $c times n
Macro Check
  GetNormSolution[A, $norm];
  Test[Fabs[$norm - $c * $n] > 1e-12 * $n] {
    Print[{$norm, $c * $n}, Format "AddVector: norm %g instead of %g"];
    Error["AddVector: wrong combination"];
  }
Return

Resolution {
  { Name Combine;
    System { { Name A; NameOfFormulation Poisson; } }
    Operation {
      Generate[A]; Solve[A];
      GetNormSolution[A, $n];
      CopySolution[A, "x"];
      // three different vectors: z = x + 2 x2, with x2 a copy of x
      CopySolution[A, "x2"];
      AddVector[A, 1, "x", 2, "x2", "z"];
      CopySolution["z", A]; Evaluate[$c = 3]; Call Check;
      // the same vector twice: z = x - x and z = x + x
      AddVector[A, 1, "x", -1, "x", "z"];
      CopySolution["z", A]; Evaluate[$c = 0]; Call Check;
      AddVector[A, 1, "x", 1, "x", "z"];
      CopySolution["z", A]; Evaluate[$c = 2]; Call Check;
      // the result in the first or the second vector: y = 2 y + x, y = x + 3 y
      CopySolution["x", A];
      CopySolution[A, "y"];
      AddVector[A, 2, "y", 1, "x", "y"];
      CopySolution["y", A]; Evaluate[$c = 3]; Call Check;
      AddVector[A, 1, "x", 3, "y", "y"];
      CopySolution["y", A]; Evaluate[$c = 10]; Call Check;
      // the three are the same vector: w = w + w
      CopySolution["x", A];
      CopySolution[A, "w"];
      AddVector[A, 1, "w", 1, "w", "w"];
      CopySolution["w", A]; Evaluate[$c = 2]; Call Check;
      // (for the comparison of the runs on several ranks with the serial one)
      Print[{$n}, Format "%.12g", File "norm.txt"];
    }
  }
}
