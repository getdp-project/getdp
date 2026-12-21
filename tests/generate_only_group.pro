/* GenerateGroup after a GenerateOnly in a time loop of second order (theta =
   0.5): the blocks that are kept are in the system as a whole, whatever the
   group, with their terms at the previous time step (#207). On the mesh of
   time_schemes.geo (two lines, regions 1 and 2):

   gmsh time_schemes.geo -1
   getdp generate_only_group.pro -msh time_schemes.msh -solve Check

   Block 0, in region 2, is generated again at each iteration, block 1 (the
   source) once per time step and block 2, with the time derivative in region
   1, only once. System 1 is generated as a whole. In system 2, block 0 is
   generated again with region 2 only (the terms of block 2 in region 1 at the
   previous time step were left out), and in system 3 region 1 is then added,
   which must not add these terms twice. The three solutions must be the same. */

Group {
  Left = Region[1];
  Right = Region[2];
  Domain = Region[{Left, Right}];
}

Function {
  f[] = Sin[2 * $Time];
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Lin; } } }
}

Integration {
  { Name Int;
    Case { { Type Gauss; Case { { GeoElement Line; NumberOfPoints 4; } } } }
  }
}

For i In {1:3}
  FunctionSpace {
    { Name H~{i}; Type Form0;
      BasisFunction {
        { Name s; NameOfCoef u; Function BF_Node;
          Support Domain; Entity NodesOf[All]; }
      }
    }
  }
  Formulation {
    { Name F~{i}; Type FemEquation;
      Quantity { { Name u; Type Local; NameOfSpace H~{i}; } }
      Equation {
        Integral { [ Dof{u}, {u} ]; In Right; Jacobian Vol; Integration Int; }
        Integral { [ -f[], {u} ]; In Domain; Jacobian Vol; Integration Int;
          MatrixIndex[1]; }
        Integral { DtDof[ Dof{u}, {u} ]; In Left; Jacobian Vol; Integration Int;
          MatrixIndex[2]; }
        Integral { [ Dof{u}, {u} ]; In Left; Jacobian Vol; Integration Int;
          MatrixIndex[2]; }
        Integral { [ Dof{d u}, {d u} ]; In Domain; Jacobian Vol; Integration Int;
          MatrixIndex[2]; }
      }
    }
  }
  PostProcessing {
    { Name P~{i}; NameOfFormulation F~{i};
      Quantity { { Name u; Value { Term { [ {u} ]; In Domain; Jacobian Vol; } } } }
    }
  }
  PostOperation {
    { Name P~{i}; NameOfPostProcessing P~{i};
      Operation {
        Print[ u, OnPoint {0.1, 0, 0}, Format Table, LastTimeStepOnly,
          StoreInVariable $left~{i}, File Sprintf["left_%g.txt", i] ];
        Print[ u, OnPoint {0.9, 0, 0}, Format Table, LastTimeStepOnly,
          StoreInVariable $right~{i}, File Sprintf["right_%g.txt", i] ];
      }
    }
  }
EndFor

Resolution {
  { Name Check;
    System {
      For i In {1:3}
        { Name A~{i}; NameOfFormulation F~{i}; }
      EndFor
    }
    Operation {
      For i In {1:3}
        InitSolution[A~{i}];
      EndFor
      TimeLoopTheta[0, 1, 0.1, 0.5] {
        Generate[A_1]; Solve[A_1];
        For i In {2:3}
          Test[$TimeStep == 1] { GenerateOnly[A~{i}, {0, 1, 2}]; }
          { GenerateOnly[A~{i}, {0, 1}]; }
        EndFor
        GenerateGroup[A_2, Right];
        Solve[A_2];
        GenerateGroup[A_3, Right]; GenerateGroupCumulative[A_3, Left];
        Solve[A_3];
      }
      For i In {1:3}
        PostOperation[P~{i}];
      EndFor
      For i In {2:3}
        Test[Fabs[$left~{i} - $left_1] > 1e-10 ||
             Fabs[$right~{i} - $right_1] > 1e-10] {
          Error["The solution depends on the blocks and on the groups"];
        }
      EndFor
    }
  }
}
