/* The evaluation at a point of a field on a mesh of lines that is not along
   x, or on a mesh of surfaces that is not in a plane z = constant: no element
   was found ("Zero determinant in 'xyz2uvwInAnElement'") and the value was 0
   (point_search_embedded.geo):

   getdp point_search_embedded.pro -solve R
   getdp point_search_embedded.pro -setnumber Shape 1 -solve R

   The field u = x + 2 y + 3 z is in the space of the nodal functions: on the
   line along z, u = 0.9 at (0, 0, 0.3); on the square of the plane y = 0,
   u = 2.1 at (0.3, 0, 0.6). getdp stops with an error if the value at the
   point is wrong. */

DefineConstant[ Shape = 0 ];

Group {
  Domain = Region[1];
}

Function {
  uExact[] = X[] + 2 * Y[] + 3 * Z[];
  If(Shape == 0)
    xp = 0; zp = 0.3;
  Else
    xp = 0.3; zp = 0.6;
  EndIf
}

Jacobian {
  If(Shape == 0)
    { Name J; Case { { Region All; Jacobian Lin; } } }
  Else
    { Name J; Case { { Region All; Jacobian Sur; } } }
  EndIf
}

Integration {
  { Name I; Case { { Type Gauss; Case {
          { GeoElement Line; NumberOfPoints 2; }
          { GeoElement Triangle; NumberOfPoints 3; } } } } }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node; Support Domain;
        Entity NodesOf[All]; }
    }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Domain; Jacobian J; Integration I; }
      Integral { [ -uExact[], {u} ]; In Domain; Jacobian J; Integration I; }
    }
  }
}

Resolution {
  { Name R; System { { Name A; NameOfFormulation F; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      PostOperation[Point];
      Test[Fabs[#1 - (xp + 3 * zp)] > 1e-10] {
        Error["Wrong value at the point"];
      }
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name u; Value { Term { [ {u} ]; In Domain; Jacobian J; } } }
    }
  }
}

PostOperation {
  { Name Point; NameOfPostProcessing P;
    Operation {
      Print[ u, OnPoint {xp, 0, zp}, Format Table,
        File Sprintf["point_search_embedded_%g.txt", Shape],
        StoreInRegister 1 ];
    }
  }
}
