/* GenerateSeparate and Update of two systems of different sizes in the same
   time loop, on the mesh of time_schemes.geo (two lines, regions 1 and 2):

   gmsh time_schemes.geo -1
   getdp update_two_systems.pro -msh time_schemes.msh -solve Check

   The same equation, du/dt + u = 1, in region 1 (system 1) and in both
   regions (system 2): the two solutions are uniform and equal. (The work
   vectors of Update had the size of the first system that was updated, and
   the second one stopped on vectors of different sizes.) */

Group {
  Left = Region[1];
  Domain = Region[{1, 2}];
  Dom_1 = Region[Left];
  Dom_2 = Region[Domain];
}

Function {
  one[] = 1;
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Lin; } } }
}

Integration {
  { Name Int;
    Case { { Type Gauss; Case { { GeoElement Line; NumberOfPoints 4; } } } }
  }
}

For i In {1:2}
  FunctionSpace {
    { Name H~{i}; Type Form0;
      BasisFunction {
        { Name s; NameOfCoef u; Function BF_Node;
          Support Dom~{i}; Entity NodesOf[All]; }
      }
    }
  }
  Formulation {
    { Name F~{i}; Type FemEquation;
      Quantity { { Name u; Type Local; NameOfSpace H~{i}; } }
      Equation {
        Integral { DtDof[ Dof{u}, {u} ]; In Dom~{i}; Jacobian Vol;
          Integration Int; }
        Integral { [ Dof{u}, {u} ]; In Dom~{i}; Jacobian Vol;
          Integration Int; }
        Integral { [ -1, {u} ]; In Dom~{i}; Jacobian Vol; Integration Int; }
      }
    }
  }
  PostProcessing {
    { Name P~{i}; NameOfFormulation F~{i};
      Quantity {
        { Name u; Value { Term { [ {u} ]; In Dom~{i}; Jacobian Vol; } } }
      }
    }
  }
  PostOperation {
    { Name P~{i}; NameOfPostProcessing P~{i};
      Operation {
        Print[ u, OnPoint {0.1, 0, 0}, Format Table, LastTimeStepOnly,
          StoreInVariable $u~{i}, File Sprintf["u_%g.txt", i] ];
      }
    }
  }
EndFor

Resolution {
  { Name Check;
    System {
      { Name A_1; NameOfFormulation F_1; }
      { Name A_2; NameOfFormulation F_2; }
    }
    Operation {
      InitSolution[A_1]; InitSolution[A_2];
      GenerateSeparate[A_1]; GenerateSeparate[A_2];
      TimeLoopTheta[0, 1, 0.1, 0.5] {
        Update[A_1, one[]]; Solve[A_1];
        Update[A_2, one[]]; Solve[A_2];
      }
      PostOperation[P_1]; PostOperation[P_2];
      // (1 - exp(-1) = 0.632, with the error of the scheme)
      Test[Fabs[$u_1 - $u_2] > 1e-10 || Fabs[$u_1 - 0.632] > 0.01] {
        Error["Wrong solution after the Update of two systems"];
      }
    }
  }
}
