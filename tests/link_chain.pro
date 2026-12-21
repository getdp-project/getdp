/* A LinkCplx to a Link to a LinkCplx, on the cube of link_chain.geo, periodic
   along x, y and z:

   gmsh link_chain.geo -3
   getdp link_chain.pro -solve Check

   The field exp(i (k x + q z)) is projected on nodal functions, with phase
   shifts along x and z (LinkCplx) and plain periodicity along y (Link). The
   node at the corner (1, 1, 1) is linked to (1, 1, 0), linked to (1, 0, 0),
   itself linked to (0, 0, 0): reading its value stopped with an error. getdp
   stops with an error if the value there is not the phase shift between the
   two corners times that at (0, 0, 0). */

Group {
  Omega = Region[1];
}

Function {
  k = 1; q = 0.5;
  field[] = Complex[Cos[k * X[] + q * Z[]], Sin[k * X[] + q * Z[]]];
}

Constraint {
  { Name Periodic;
    Case {
      { Region Region[31]; Type LinkCplx; RegionRef Region[30];
        Coefficient Complex[Cos[q], Sin[q]];
        Function Vector[X[], Y[], Z[] - 1]; }
      { Region Region[21]; Type Link; RegionRef Region[20]; Coefficient 1;
        Function Vector[X[], Y[] - 1, Z[]]; }
      { Region Region[11]; Type LinkCplx; RegionRef Region[10];
        Coefficient Complex[Cos[k], Sin[k]];
        Function Vector[X[] - 1, Y[], Z[]]; }
    }
  }
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Vol; } } }
}

Integration {
  { Name Int;
    Case { { Type Gauss; Case { { GeoElement Tetrahedron; NumberOfPoints 15; } } } }
  }
}

FunctionSpace {
  { Name Hgrad; Type Form0;
    BasisFunction { { Name s; NameOfCoef u; Function BF_Node; Support Omega;
        Entity NodesOf[All]; } }
    Constraint { { NameOfCoef u; EntityType NodesOf;
        NameOfConstraint Periodic; } }
  }
}

Formulation {
  { Name Project; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace Hgrad; } }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Omega; Jacobian Vol; Integration Int; }
      Integral { [ -field[], {u} ]; In Omega; Jacobian Vol; Integration Int; }
    }
  }
}

Resolution {
  { Name Check;
    System { { Name A; NameOfFormulation Project; Type Complex; Frequency 1; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      PostOperation[Check];
      Test[Norm[#2 - Complex[Cos[k + q], Sin[k + q]] * #1] > 1e-10 ||
        Norm[#1 - 1] > 0.02] {
        Error["Wrong value at the end of a chain of links"];
      }
    }
  }
}

PostProcessing {
  { Name Check; NameOfFormulation Project;
    Quantity {
      { Name u; Value { Term { [ {u} ]; In Omega; Jacobian Vol; } } }
    }
  }
}

PostOperation {
  { Name Check; NameOfPostProcessing Check;
    Operation {
      Print[ u, OnPoint {0, 0, 0}, Format Table, File "link_chain.txt",
        StoreInRegister 1 ];
      Print[ u, OnPoint {1, 1, 1}, Format Table, File > "link_chain.txt",
        StoreInRegister 2 ];
    }
  }
}
