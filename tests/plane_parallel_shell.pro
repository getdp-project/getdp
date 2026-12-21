/* VolPlpdX and VolAxiPlpdX{1, 2}, the shell transformation along x, on the
   mesh of plane_parallel_shell.geo:

   getdp plane_parallel_shell.pro -msh plane_parallel_shell.msh -solve R

   The strip 1 < x < 1.5 (height 1) is mapped to 1 < X < 2: its area is 1, and
   the integral of the radius X over it (the axisymmetric measure, without
   2 Pi) is (4 - 1) / 2 = 1.5. getdp stops with an error if they are off by
   more than 1e-10. */

Group { Strip = Region[1]; }

Jacobian {
  { Name J; Case { { Region All; Jacobian VolPlpdX{1, 2}; } } }
  { Name JA; Case { { Region All; Jacobian VolAxiPlpdX{1, 2}; } } }
}

Integration {
  { Name I; Case { { Type Gauss; Case { { GeoElement Triangle; NumberOfPoints 12; } } } } }
}

FunctionSpace {
  { Name V; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef vn; Function BF_Node; Support Strip;
        Entity NodesOf[All]; }
    }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name v; Type Local; NameOfSpace V; } }
    Equation { Integral { [ Dof{v}, {v} ]; In Strip; Jacobian J; Integration I; } }
  }
}

Resolution {
  { Name R; System { { Name A; NameOfFormulation F; } }
    Operation {
      InitSolution[A]; PostOperation[P];
      Print[{#1, #2}, Format "Area %.12g (exact 1), axisymmetric measure %.12g (exact 1.5)"];
      Test[Fabs[#1 - 1] > 1e-10 || Fabs[#2 - 1.5] > 1e-10] {
        Error["Wrong VolPlpdX or VolAxiPlpdX"];
      }
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name area; Value { Integral { [ 1 ]; In Strip; Jacobian J; Integration I; } } }
      { Name axi; Value { Integral { [ 1 ]; In Strip; Jacobian JA; Integration I; } } }
    }
  }
}

PostOperation {
  { Name P; NameOfPostProcessing P;
    Operation {
      Print[ area[Strip], OnGlobal, Format Table, File "plpd.txt", StoreInRegister 1 ];
      Print[ axi[Strip], OnGlobal, Format Table, File >> "plpd.txt", StoreInRegister 2 ];
    }
  }
}
