/* A quantity evaluated at given coordinates, {u}[x, y, z], in an expression
   or a term that also uses the quantity in the current element. On the mesh
   of on_positive_side.geo:

   gmsh on_positive_side.geo -2
   getdp quantity_at_point.pro -msh on_positive_side.msh -solve Check

   The value at the point is that of the quantity in the element that contains
   the point: its basis functions take the place of those of the current
   element while it is interpolated, and are put back afterwards (they were
   not: what came next in the expression used the quantity in the other
   element, and the terms of the equations went to its unknowns).

   u is the projection of f, a linear function, then of f + u(P) - f(P), which
   is the same; and u(P) - u + (u - u(P)) is zero. */

Group {
  Omega = Region[{1, 2}];
}

Function {
  f[] = X[] + 2 * Y[];
  fP = 0.5 + 2 * 0.25; // at P = (0.5, 0.25)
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
      Integral { [ -f[], {u} ]; In Omega; Jacobian Vol; Integration Int; }
      // (in the second generation only; the term with the value at P last:
      // a term after it would go to the same unknowns as it does)
      Integral { [ $second * fP, {u} ]; In Omega;
        Jacobian Vol; Integration Int; }
      Integral { [ -$second * {u}[0.5, 0.25, 0], {u} ]; In Omega;
        Jacobian Vol; Integration Int; }
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name error; Value { Integral { [ SquNorm[{u} - f[]] ]; In Omega;
            Jacobian Vol; Integration Int; } } }
      { Name sum; Value { Integral { [
              Fabs[({u}[0.5, 0.25, 0] - {u}) + ({u} - {u}[0.5, 0.25, 0])] ];
            In Omega; Jacobian Vol; Integration Int; } } }
      { Name difference; Value { Term { [ {u}[0.5, 0.25, 0] - {u} ];
            In Omega; Jacobian Vol; } } }
    }
  }
}

PostOperation {
  { Name Values; NameOfPostProcessing P;
    Operation {
      // (a rounding error: checked, not written in a file)
      Print[ error[Omega], OnGlobal, Format Table, StoreInVariable $error ];
      Print[ sum[Omega], OnGlobal, Format Table,
        StoreInVariable $sum, File "sum.txt" ];
      // fP - f = 1 - 1.5 - 1 = -1.5
      Print[ difference, OnPoint {1.5, 0.5, 0}, Format Table,
        StoreInVariable $difference, File "difference.txt" ];
    }
  }
}

Resolution {
  { Name Check;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      Evaluate[ $second = 0 ];
      Generate[A]; Solve[A];
      Evaluate[ $second = 1 ];
      Generate[A]; Solve[A]; SaveSolution[A];
      PostOperation[Values];
      Test[$error > 1e-20] {
        Error["Wrong projection with the value of the quantity at a point"];
      }
      Test[$sum > 1e-12 || Fabs[$difference + 1.5] > 1e-12] {
        Error["Wrong value of a quantity after its value at a point"];
      }
    }
  }
}
