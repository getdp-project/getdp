/* ElementVol[] on quadrangles that are not parallelograms, where it was 4
   times the determinant of the Jacobian at the evaluation point instead of
   the area of the element (group_all.geo):

   getdp element_vol.pro -msh group_all.msh -solve R

   The 2 x 2 quadrangles of the trapezoid (0,0), (2,0), (1,1), (0,1) have the
   areas 0.4375 (lower row) and 0.3125 (upper row). The integral of
   ElementVol[] over the trapezoid is thus the sum of the squares of the
   areas, 2 (0.4375^2 + 0.3125^2) = 0.578125 (it was 0.583333), and
   ElementVol[] at the point (1.9, 0.05) of the lower right quadrangle is
   0.4375 (it was 0.4875). getdp stops with an error if one of them is
   wrong. */

Group {
  Trapezoid = Region[1];
}

Jacobian {
  { Name J; Case { { Region All; Jacobian Vol; } } }
}

Integration {
  { Name I; Case { { Type Gauss; Case {
          { GeoElement Quadrangle; NumberOfPoints 4; } } } } }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node; Support Trapezoid;
        Entity NodesOf[All]; }
    }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Trapezoid; Jacobian J; Integration I; }
    }
  }
}

Resolution {
  { Name R; System { { Name A; NameOfFormulation F; } }
    Operation {
      InitSolution[A]; SaveSolution[A];
      PostOperation[Areas];
      Test[Fabs[#1 - 0.578125] > 1e-10 || Fabs[#2 - 0.4375] > 1e-10] {
        Error["ElementVol is not the area of the quadrangles"];
      }
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name sumOfSquares; Value { Integral { [ ElementVol[] ]; In Trapezoid;
            Jacobian J; Integration I; } } }
      { Name area; Value { Term { [ ElementVol[] ]; In Trapezoid;
            Jacobian J; } } }
    }
  }
}

PostOperation {
  { Name Areas; NameOfPostProcessing P;
    Operation {
      Print[ sumOfSquares[Trapezoid], OnGlobal, Format Table,
        File "element_vol.txt", StoreInRegister 1 ];
      Print[ area, OnPoint {1.9, 0.05, 0}, Format Table,
        File "element_vol.txt", AppendToExistingFile 1, StoreInRegister 2 ];
    }
  }
}
