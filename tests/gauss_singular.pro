/* The Gauss quadratures with a 1/R singularity at the first node (SubType
   Singular) on the triangle of gauss_singular.geo, which is the reference
   triangle:

   getdp gauss_singular.pro -msh gauss_singular.msh -solve R

   The integrals of x^i y^j / R, with R the distance to the origin, are in
   polar coordinates those of cos(t)^i sin(t)^j / (cos(t) + sin(t))^(i+j+1) /
   (i + j + 1) for 0 < t < Pi/2. The quadratures must be exact up to the degree
   1 (1 point), 2 (3 points) and 3 (4 points): getdp stops with an error if an
   integral is off by more than 1e-6. */

Group {
  Tri = Region[1];
}

Jacobian {
  { Name J; Case { { Region All; Jacobian Vol; } } }
}

Integration {
  For n In {1:4}
    If(n != 2)
      { Name I~{n}; Case { { Type Gauss; SubType Singular; Case {
              { GeoElement Triangle; NumberOfPoints n; } } } } }
    EndIf
  EndFor
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node; Support Tri;
        Entity NodesOf[All]; }
    }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Tri; Jacobian J; Integration I_1; }
    }
  }
}

// the exact integrals
m_1 = 1.2464504803;
m_x = 0.3116126201;
m_xx = 0.1352687700;
m_xy = 0.0724729767;
m_xxx = 0.0742742112;
m_xxy = 0.0271773663;

Resolution {
  { Name R; System { { Name A; NameOfFormulation F; } }
    Operation {
      InitSolution[A]; SaveSolution[A];
      PostOperation[Degree1];
      Test[Fabs[#1 - m_1] > 1e-6 || Fabs[#2 - m_x] > 1e-6 ||
        Fabs[#3 - m_x] > 1e-6] {
        Error["Wrong singular quadrature with 1 point"];
      }
      PostOperation[Degree2];
      Test[Fabs[#1 - m_1] > 1e-6 || Fabs[#2 - m_x] > 1e-6 ||
        Fabs[#3 - m_x] > 1e-6 || Fabs[#4 - m_xx] > 1e-6 ||
        Fabs[#5 - m_xy] > 1e-6] {
        Error["Wrong singular quadrature with 3 points"];
      }
      PostOperation[Degree3];
      Test[Fabs[#1 - m_1] > 1e-6 || Fabs[#2 - m_x] > 1e-6 ||
        Fabs[#3 - m_x] > 1e-6 || Fabs[#4 - m_xx] > 1e-6 ||
        Fabs[#5 - m_xy] > 1e-6 || Fabs[#6 - m_xxx] > 1e-6 ||
        Fabs[#7 - m_xxy] > 1e-6] {
        Error["Wrong singular quadrature with 4 points"];
      }
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      For n In {1:4}
        If(n != 2)
          { Name c~{n}; Value { Integral { [ 1 ]; In Tri; Jacobian J;
                Integration I~{n}; } } }
          { Name x~{n}; Value { Integral { [ X[] ]; In Tri; Jacobian J;
                Integration I~{n}; } } }
          { Name y~{n}; Value { Integral { [ Y[] ]; In Tri; Jacobian J;
                Integration I~{n}; } } }
          { Name xx~{n}; Value { Integral { [ X[]^2 ]; In Tri; Jacobian J;
                Integration I~{n}; } } }
          { Name xy~{n}; Value { Integral { [ X[] * Y[] ]; In Tri; Jacobian J;
                Integration I~{n}; } } }
          { Name xxx~{n}; Value { Integral { [ X[]^3 ]; In Tri; Jacobian J;
                Integration I~{n}; } } }
          { Name xxy~{n}; Value { Integral { [ X[]^2 * Y[] ]; In Tri; Jacobian J;
                Integration I~{n}; } } }
        EndIf
      EndFor
    }
  }
}

PostOperation {
  { Name Degree1; NameOfPostProcessing P; Format Table;
    Operation {
      Print[ c_1[Tri], OnGlobal, File "gauss_singular.txt", StoreInRegister 1 ];
      Print[ x_1[Tri], OnGlobal, File > "gauss_singular.txt",
        StoreInRegister 2 ];
      Print[ y_1[Tri], OnGlobal, File > "gauss_singular.txt",
        StoreInRegister 3 ];
      Print[ {#1, #2, #3}, Format "1 point: %.8f %.8f %.8f" ];
    }
  }
  { Name Degree2; NameOfPostProcessing P; Format Table;
    Operation {
      Print[ c_3[Tri], OnGlobal, File > "gauss_singular.txt",
        StoreInRegister 1 ];
      Print[ x_3[Tri], OnGlobal, File > "gauss_singular.txt",
        StoreInRegister 2 ];
      Print[ y_3[Tri], OnGlobal, File > "gauss_singular.txt",
        StoreInRegister 3 ];
      Print[ xx_3[Tri], OnGlobal, File > "gauss_singular.txt",
        StoreInRegister 4 ];
      Print[ xy_3[Tri], OnGlobal, File > "gauss_singular.txt",
        StoreInRegister 5 ];
      Print[ {#1, #2, #3, #4, #5},
        Format "3 points: %.8f %.8f %.8f %.8f %.8f" ];
    }
  }
  { Name Degree3; NameOfPostProcessing P; Format Table;
    Operation {
      Print[ c_4[Tri], OnGlobal, File > "gauss_singular.txt",
        StoreInRegister 1 ];
      Print[ x_4[Tri], OnGlobal, File > "gauss_singular.txt",
        StoreInRegister 2 ];
      Print[ y_4[Tri], OnGlobal, File > "gauss_singular.txt",
        StoreInRegister 3 ];
      Print[ xx_4[Tri], OnGlobal, File > "gauss_singular.txt",
        StoreInRegister 4 ];
      Print[ xy_4[Tri], OnGlobal, File > "gauss_singular.txt",
        StoreInRegister 5 ];
      Print[ xxx_4[Tri], OnGlobal, File > "gauss_singular.txt",
        StoreInRegister 6 ];
      Print[ xxy_4[Tri], OnGlobal, File > "gauss_singular.txt",
        StoreInRegister 7 ];
      Print[ {#1, #2, #3, #4, #5, #6, #7},
        Format "4 points: %.8f %.8f %.8f %.8f %.8f %.8f %.8f" ];
    }
  }
}
