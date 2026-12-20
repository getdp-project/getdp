/* GenerateGroup and GenerateGroupCumulative in a time loop of second order
   (theta = 0.5), with a time derivative in one of the two groups only: the
   result does not depend on the order of the groups. On the mesh of
   time_schemes.geo (two lines, regions 1 and 2):

   gmsh time_schemes.geo -1
   getdp generate_groups.pro -msh time_schemes.msh -solve Check

   The equations of the nodes of the interface between the two groups have a
   time derivative, from the terms of region 1: their terms without time
   derivative are weighted by theta and have a part at the previous time step,
   also those of region 2, and also when region 2 is generated first (they
   were then taken as the terms of algebraic equations at the first time step).

   System 1 is generated as a whole, system 2 with region 1 first, and system
   3 with region 2 first: the three solutions must be the same. */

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
        Integral { DtDof[ Dof{u}, {u} ]; In Left; Jacobian Vol; Integration Int; }
        Integral { [ Dof{u}, {u} ]; In Domain; Jacobian Vol; Integration Int; }
        Integral { [ Dof{d u}, {d u} ]; In Domain; Jacobian Vol; Integration Int; }
        Integral { [ -f[], {u} ]; In Domain; Jacobian Vol; Integration Int; }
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
        GenerateGroup[A_2, Left]; GenerateGroupCumulative[A_2, Right];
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
          Error["The solution depends on the order of the groups"];
        }
      EndFor
    }
  }
}
