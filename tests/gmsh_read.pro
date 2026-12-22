/* A field that is printed and read back at once with GmshRead, GmshMerge or
   GmshOpen, with the name of the file as it is, or as a format completed with
   the value of an expression or of a run-time variable:

   gmsh gmsh_read.geo -2
   mpiexec -n 3 getdp gmsh_read.pro -msh gmsh_read.msh -solve Check

   In parallel, no rank reads a file before all of them have written their part.

   The field v = 1 + x + 2 y is printed, multiplied by i, in the i-th file;
   getdp stops with an error if a value read back is wrong. */

Group {
  Domain = Region[1];
}

Function {
  exact[] = 1 + X[] + 2 * Y[];
}

Jacobian {
  { Name J; Case { { Region All; Jacobian Vol; } } }
}

Integration {
  { Name I;
    Case { { Type Gauss; Case { { GeoElement Triangle; NumberOfPoints 3; } } } }
  }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name s; NameOfCoef u; Function BF_Node; Support Domain;
        Entity NodesOf[All]; }
    }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name v; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{v}, {v} ]; In Domain; Jacobian J; Integration I; }
      Integral { [ -exact[], {v} ]; In Domain; Jacobian J; Integration I; }
    }
  }
}

nbFiles = 6;

Resolution {
  { Name Check;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      For i In {1:nbFiles}
        Evaluate[ $i = i ];
        PostOperation[Map~{i}];
        If(i == 1)
          GmshRead["gmsh_read_1.pos", 10 + i];
        ElseIf(i == 2)
          GmshRead["gmsh_read_%g.pos", 10 + i, $i];
        ElseIf(i == 3)
          GmshRead["gmsh_read_%g.pos", 10 + i, 1 + 2];
        ElseIf(i == 4)
          GmshMerge["gmsh_read_4.pos", 10 + i];
        ElseIf(i == 5)
          GmshMerge["gmsh_read_%g.pos", 10 + i, 2 + 3];
        Else
          GmshOpen["gmsh_read_%g.pos", 10 + i, 2 * 3];
        EndIf
        For k In {0:4}
          Evaluate[ $x = 0.1 + 0.2 * k, $y = 0.9 - 0.17 * k ];
          Test[!(Norm[ScalarField[Vector[$x, $y, 0]]{10 + i} -
                      i * (1 + $x + 2 * $y)] < 1e-4)] {
            Error[Sprintf["Wrong value read back from the file %g", i]]; }
        EndFor
      EndFor
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      For i In {1:nbFiles}
        { Name v~{i}; Value { Term { [ i * {v} ]; In Domain; Jacobian J; } } }
      EndFor
    }
  }
}

PostOperation {
  For i In {1:nbFiles}
    { Name Map~{i}; NameOfPostProcessing P;
      Operation {
        Print[ v~{i}, OnElementsOf Domain, File Sprintf["gmsh_read_%g.pos", i] ];
      }
    }
  EndFor
}
