/* What the ranks must share when each one only has the degrees of freedom and
   the mesh of its partition, on the unit square of parallel.geo. Each
   resolution is run without MPI and on several ranks, and the files must be
   the same:

   getdp parallel_outputs.pro -solve Converge
     the PostOperation convergence criteria of IterativeLoopN, whose Prints
     (on elements, at a point) are formatted by the first rank: all the ranks
     get the values, and stop at the same iteration

   getdp parallel_outputs.pro -solve FromTable
     a NodeTable, used by ValueFromTable in the constraint of a second system
     on all the ranks

   getdp parallel_outputs.pro -solve Fields
     a field stored by each rank for its partition (StoreInField): GmshWrite
     writes the whole field, BroadcastFields gives it to all the ranks, and
     GmshWrite then writes it once (the files, whose elements are in another
     order on several ranks, are read back under other tags)

   getdp parallel_outputs.pro -solve Variables -pos Variables
     run-time variables set for each element during the assembly, in the
     Prints that the first rank does alone (Skin, Smoothing); GetNumNodes;
     one element out of 3 (Depth -3); the element numbers of an Iso table

   The Printf below are written once, by the first rank. */

Printf("parsed") > "parallel_outputs_parsed.txt";
Printf("%g", 2) >> "parallel_outputs_parsed.txt";

Group {
  Domain = Region[1];
  Left = Region[2];
  Right = Region[3];
  Everything = Region[{Domain, Left, Right}];
}

Function {
  k[] = 1 + 0.5 * $1^2;
  f[] = 10 * Sin[3 * X[]] * Cos[2 * Y[]];
  g[] = 1 + 2 * X[] + 3 * Y[];
}

Jacobian {
  { Name Vol; Case { { Region Everything; Jacobian Vol; } } }
}

Integration {
  { Name Int;
    Case {
      { Type Gauss;
        Case {
          { GeoElement Triangle; NumberOfPoints 4; }
          { GeoElement Line; NumberOfPoints 2; }
        }
      }
    }
  }
}

Constraint {
  { Name Dirichlet;
    Case {
      { Region Left; Value 0; }
      { Region Right; Value 1; }
    }
  }
  { Name Given; Case { { Region Region[{Left, Right}]; Value g[]; } } }
  { Name FromTable;
    Case {
      { Region Region[{Left, Right}]; Value ValueFromTable[-100]{"table"}; }
    }
  }
}

FunctionSpace {
  For i In {0:2}
    { Name H~{i}; Type Form0;
      BasisFunction {
        { Name sn; NameOfCoef un; Function BF_Node; Support Domain;
          Entity NodesOf[Everything]; }
      }
      Constraint {
        If(i == 0)
          { NameOfCoef un; EntityType NodesOf; NameOfConstraint Dirichlet; }
        ElseIf(i == 1)
          { NameOfCoef un; EntityType NodesOf; NameOfConstraint Given; }
        Else
          { NameOfCoef un; EntityType NodesOf; NameOfConstraint FromTable; }
        EndIf
      }
    }
  EndFor
}

Formulation {
  { Name Nonlinear; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H_0; } }
    Equation {
      Integral { [ k[{u}] * Dof{d u}, {d u} ]; In Domain; Jacobian Vol;
        Integration Int; }
      Integral { [ -f[], {u} ]; In Domain; Jacobian Vol; Integration Int; }
    }
  }
  For i In {1:2}
    { Name Laplace~{i}; Type FemEquation;
      Quantity { { Name u; Type Local; NameOfSpace H~{i}; } }
      Equation {
        Integral { [ Dof{d u}, {d u} ]; In Domain; Jacobian Vol;
          Integration Int; }
      }
    }
  EndFor
  { Name Variables; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H_0; } }
    Equation {
      Integral { [ SetVariable[1 + X[]^2, ElementNum[]]{$k} * Dof{d u}, {d u} ];
        In Domain; Jacobian Vol; Integration Int; }
    }
  }
}

Resolution {
  { Name Converge;
    System { { Name A; NameOfFormulation Nonlinear; } }
    Operation {
      InitSolution[A];
      IterativeLoopN[50, 1, PostOperation { { CritElements, 1e-6, 1e-8, LinfNorm }
                                             { CritPoint, 1e-6, 1e-8, LinfNorm } } ] {
        Generate[A]; Solve[A];
        Evaluate[ $n = $Iteration ];
      }
      SaveSolution[A];
      Print[ {$n}, Format "%g", File "parallel_outputs_iterations.txt" ];
      PostOperation[Nonlinear];
    }
  }
  { Name FromTable;
    System {
      { Name A; NameOfFormulation Laplace_1; }
      { Name B; NameOfFormulation Laplace_2; }
    }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      PostOperation[StoreTable];
      UpdateConstraint[B]; Generate[B]; Solve[B]; SaveSolution[B];
      PostOperation[FromTable];
    }
  }
  { Name Fields;
    System { { Name A; NameOfFormulation Laplace_1; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      PostOperation[StoreField];
      GmshWrite["parallel_outputs_parts.pos", 10];
      BroadcastFields[{10}];
      GmshWrite["parallel_outputs_whole.pos", 10];
      GmshRead["parallel_outputs_parts.pos", 11];
      GmshRead["parallel_outputs_whole.pos", 12];
      For i In {10:12}
        Evaluate[ $a = ScalarField[Vector[0.1, 0.5, 0]]{i},
                  $b = ScalarField[Vector[0.9, 0.5, 0]]{i},
                  $c = ScalarField[Vector[0.5, 0.1, 0]]{i},
                  $d = ScalarField[Vector[0.5, 0.9, 0]]{i} ];
        Print[ {$a, $b, $c, $d}, Format "%.12g %.12g %.12g %.12g",
          File "parallel_outputs_field.txt" ];
      EndFor
    }
  }
  { Name Variables;
    System { { Name A; NameOfFormulation Variables; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      Print[ {GetNumNodes[]}, Format "%g", File "parallel_outputs_nodes.txt" ];
    }
  }
}

PostProcessing {
  { Name Nonlinear; NameOfFormulation Nonlinear;
    Quantity {
      { Name u; Value { Term { [ {u} ]; In Domain; Jacobian Vol; } } }
    }
  }
  For i In {1:2}
    { Name Laplace~{i}; NameOfFormulation Laplace~{i};
      Quantity {
        { Name u; Value { Term { [ {u} ]; In Domain; Jacobian Vol; } } }
      }
    }
  EndFor
  { Name Variables; NameOfFormulation Variables;
    Quantity {
      { Name u; Value { Term { [ {u} ]; In Domain; Jacobian Vol; } } }
      { Name k;
        Value { Term { [ GetVariable[ElementNum[]]{$k} ]; In Domain;
            Jacobian Vol; } } }
    }
  }
}

PostOperation {
  // (the point on the left side has a constant value: the criteria must use the
  // values of both Prints)
  { Name CritElements; NameOfPostProcessing Nonlinear; LastTimeStepOnly;
    Operation {
      Print[ u, OnElementsOf Domain, Format Table ];
      Print[ u, OnPoint {0, 0.47, 0}, Format Table ];
    }
  }
  { Name CritPoint; NameOfPostProcessing Nonlinear; LastTimeStepOnly;
    Operation {
      Print[ u, OnPoint {0.31, 0.47, 0}, Format Table ];
      Print[ u, OnPoint {0, 0.47, 0}, Format Table ];
    }
  }
  { Name Nonlinear; NameOfPostProcessing Nonlinear;
    Operation {
      Print[ u, OnPoint {0.31, 0.47, 0}, Format Table,
        File "parallel_outputs_criterion.txt" ];
    }
  }
  { Name StoreTable; NameOfPostProcessing Laplace_1;
    Operation {
      Print[ u, OnElementsOf Domain, Format NodeTable, Name "table",
        File "parallel_outputs_table.txt" ];
    }
  }
  { Name FromTable; NameOfPostProcessing Laplace_2;
    Operation {
      Print[ u, OnPoint {0.9, 0.9, 0}, Format Table,
        File "parallel_outputs_from_table.txt" ];
    }
  }
  { Name StoreField; NameOfPostProcessing Laplace_1;
    Operation { Print[ u, OnElementsOf Domain, StoreInField 10 ]; }
  }
  { Name Variables; NameOfPostProcessing Variables;
    Operation {
      Print[ k, OnElementsOf Domain, Skin, Format Table,
        File "parallel_outputs_skin.txt" ];
      Print[ k, OnElementsOf Domain, Smoothing, Format Table,
        File "parallel_outputs_smoothing.txt" ];
      Print[ u, OnElementsOf Domain, Depth -3, Format Table,
        File "parallel_outputs_depth.txt" ];
      Print[ u, OnElementsOf Domain, Iso {0.2, 0.4, 0.6}, Format Table,
        File "parallel_outputs_iso.txt" ];
    }
  }
}
