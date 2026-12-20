/* A Link to a node that is itself linked by a LinkCplx, on the square of
   link_floquet.geo, periodic along x and y:

   gmsh link_floquet.geo -2
   getdp link_floquet.pro -solve Project -pos Check

   The field exp(i k x) is projected on nodal functions, with a phase shift
   between the right and the left sides (LinkCplx with the coefficient
   exp(i k)) and plain periodicity between the top and the bottom (Link). The
   node at the top right corner is linked to the bottom right one, which is
   itself linked to the bottom left one with the phase shift: its value is
   complex (reading the solution stopped with an error, depending on the
   order of the two cases of the constraint). */

Group {
  Omega = Region[1];
  Left = Region[10];
  Right = Region[11];
  Bottom = Region[20];
  Top = Region[21];
}

Function {
  k = 1;
  field[] = Complex[Cos[k * X[]], Sin[k * X[]]];
  shift[] = Complex[Cos[k], Sin[k]];
}

Constraint {
  { Name Periodic;
    Case {
      { Region Top; Type Link; RegionRef Bottom; Coefficient 1;
        Function Vector[X[], Y[] - 1, Z[]]; }
      { Region Right; Type LinkCplx; RegionRef Left; Coefficient shift[];
        Function Vector[X[] - 1, Y[], Z[]]; }
    }
  }
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Vol; } } }
}

Integration {
  { Name Int;
    Case { { Type Gauss; Case { { GeoElement Triangle; NumberOfPoints 6; } } } }
  }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name s; NameOfCoef u; Function BF_Node;
        Support Omega; Entity NodesOf[All]; }
    }
    Constraint {
      { NameOfCoef u; EntityType NodesOf; NameOfConstraint Periodic; }
    }
  }
}

Formulation {
  { Name Project; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Omega; Jacobian Vol; Integration Int; }
      Integral { [ -field[], {u} ]; In Omega; Jacobian Vol; Integration Int; }
    }
  }
}

Resolution {
  { Name Project;
    System { { Name A; NameOfFormulation Project; Type Complex; } }
    Operation { Generate[A]; Solve[A]; SaveSolution[A]; }
  }
}

PostProcessing {
  { Name Check; NameOfFormulation Project;
    Quantity {
      { Name error; Value { Integral { [ SquNorm[{u} - field[]] ]; In Omega;
            Jacobian Vol; Integration Int; } } }
      { Name u; Value { Term { [ {u} ]; In Omega; Jacobian Vol; } } }
    }
  }
}

PostOperation {
  { Name Check; NameOfPostProcessing Check;
    Operation {
      Print[ error[Omega], OnGlobal, Format Table, File "error.txt" ];
      // (at the top right corner: exp(i k))
      Print[ u, OnPoint {1, 1, 0}, Format Table, File "corner.txt" ];
    }
  }
}
