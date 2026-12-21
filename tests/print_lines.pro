/* Options of Print on the elements of a line, on the mesh of print_lines.geo:

   getdp print_lines.pro -msh print_lines.msh -solve R -onelab print_lines.onelab

   u = x + 2 i x. getdp stops with an error if one of these values is wrong:
   - the minimum and the maximum of 1e-9 {u - 1, 2 (u - 1), 2 (u - 1)}, whose norm
     is 0 at x = 1 and 1.5e-8 at x = 6, and those of 1e-17 (u - 1), with their
     position (values so small were all found equal), and those of a group
     without elements (0);
   - the harmonics of a vector sent to ONELAB with Format ValueOnly.
   In sorted.txt, with Sort Connection, the curvilinear coordinate of a node is
   x, also on the second line, which has the opposite orientation. */

Group {
  Omega = Region[1];
  Empty = Region[{}];
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Lin; } } }
}

Integration {
  { Name Int;
    Case { { Type Gauss; Case { { GeoElement Line; NumberOfPoints 3; } } } }
  }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name s; NameOfCoef u; Function BF_Node; Support Omega;
        Entity NodesOf[All]; }
    }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Omega; Jacobian Vol; Integration Int; }
      Integral { [ -Complex[X[], 2 * X[]], {u} ]; In Omega; Jacobian Vol;
        Integration Int; }
    }
  }
}

Resolution {
  { Name R;
    System { { Name A; NameOfFormulation F; Type Complex; Frequency 1; } }
    Operation {
      Generate[A]; Solve[A];
      PostOperation[Lines];
      Test[Norm[Re[#11]] > 1e-16 || Fabs[Re[#12] - 1] > 1e-12 ||
           Fabs[1e9 * CompX[Re[#13]] - 5] > 1e-6 || Fabs[Re[#14] - 6] > 1e-12] {
        Error["Wrong minimum or maximum of a small vector"];
      }
      Test[Fabs[1e17 * Re[#21] + 1] > 1e-6 || Fabs[Re[#22]] > 1e-12 ||
           Fabs[1e17 * Re[#23] - 5] > 1e-6 || Fabs[Re[#24] - 6] > 1e-12] {
        Error["Wrong minimum or maximum of a small scalar"];
      }
      Test[Re[#31] != 0 || Re[#32] != 0] {
        Error["Wrong maximum on an empty group"];
      }
      // (sent by the first rank, which prints the value)
      If(MPI_Rank == 0)
        Test[Fabs[Re[GetNumberRunTime[]{"Lines/Re"}] - 4.5] > 1e-9 ||
             Fabs[Re[GetNumberRunTime[]{"Lines/Im"}] - 9] > 1e-9] {
          Error["Wrong harmonic sent to ONELAB"];
        }
      EndIf
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name u; Value { Term { [ {u} ]; In Omega; Jacobian Vol; } } }
      { Name v; Value { Term { [ 1e-9 * Vector[{u} - 1, 2 * ({u} - 1),
                2 * ({u} - 1)] ]; In Omega; Jacobian Vol; } } }
      { Name s; Value { Term { [ 1e-17 * ({u} - 1) ]; In Omega;
            Jacobian Vol; } } }
      { Name w; Value { Term { [ Vector[{u}, 5 * {u}, 3 * {u}] ]; In Omega;
            Jacobian Vol; } } }
    }
  }
}

PostOperation {
  { Name Lines; NameOfPostProcessing P;
    Operation {
      Print[ v, OnElementsOf Omega, Format Table, File "small.txt",
        StoreMinInRegister 11, StoreMinXinRegister 12,
        StoreMaxInRegister 13, StoreMaxXinRegister 14 ];
      Print[ s, OnElementsOf Omega, Format Table, File > "small.txt",
        StoreMinInRegister 21, StoreMinXinRegister 22,
        StoreMaxInRegister 23, StoreMaxXinRegister 24 ];
      Print[ u, OnElementsOf Empty, Format Table, File "empty.txt",
        StoreMaxInRegister 31, StoreMaxXinRegister 32 ];
      Print[ w, OnPoint {4.5, 0, 0}, Format ValueOnly, File "value.txt",
        SendToServer "Lines/Re" {0} ];
      Print[ w, OnPoint {4.5, 0, 0}, Format ValueOnly, File > "value.txt",
        SendToServer "Lines/Im" {1} ];
      Print[ u, OnElementsOf Omega, Format Table, Sort Connection,
        File "sorted.txt" ];
      Print[ u, OnElementsOf Omega, Format Gnuplot, Sort Connection,
        File > "sorted.txt" ];
    }
  }
}
