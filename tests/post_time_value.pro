// The selection of the solutions by their time (TimeValue, TimeInterval) when
// only some time steps are saved (#229):
//
//   getdp post_time_value.pro -solve Run
//   getdp post_time_value.pro -solve Check -restart
//
// v = t on [0, 1], so that the value of v is the time of the solution. Run
// makes 150 time steps of 0.1 and saves one out of three (t = 0.3, 0.6, ...,
// 15: 50 solutions in the .res file); Check reads them (-restart) and prints v
// at the given times. The solution at a time was that at the position of its
// time step in the list (TimeValue 0.6 gave the time step 6, the solution at
// position 6, of t = 2.1), and a time that is a sum of many time steps (14.1)
// was not found (all the solutions were printed).

Group { Omega = Region[1]; }

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef vn; Function BF_Node; Support Omega;
        Entity NodesOf[All]; }
    }
  }
}

Jacobian { { Name J; Case { { Region All; Jacobian Vol; } } } }

Integration {
  { Name I; Case { { Type Gauss;
        Case { { GeoElement Line; NumberOfPoints 2; } } } } }
}

Formulation {
  { Name L; Type FemEquation;
    Quantity { { Name v; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{v}, {v} ]; In Omega; Jacobian J; Integration I; }
      Integral { [ -$Time, {v} ]; In Omega; Jacobian J; Integration I; }
    }
  }
}

Resolution {
  { Name Run;
    System { { Name A; NameOfFormulation L; } }
    Operation {
      InitSolution[A];
      TimeLoopTheta[0, 15, 0.1, 1] {
        Generate[A]; Solve[A];
        Test[$TimeStep % 3 == 0] { SaveSolution[A]; }
      }
    }
  }
  { Name Check;
    System { { Name A; NameOfFormulation L; } }
    Operation {
      PostOperation[Values];
      Test[Abs[$v1 - 0.6] > 1e-10] {
        Error["TimeValue 0.6: not the solution of t = 0.6 (see v.txt)"]; }
      Test[Abs[$v2 - 0.9] > 1e-10] {
        Error["TimeInterval: not the solutions of t = 0.6, 0.9 (see v.txt)"]; }
      Test[Abs[$v3 - 14.1] > 1e-10] {
        Error["TimeValue 14.1: not the solution of t = 14.1 (see v.txt)"]; }
    }
  }
}

PostProcessing {
  { Name L; NameOfFormulation L;
    Quantity { { Name v; Value { Term { [ {v} ]; In Omega; Jacobian J; } } } }
  }
}

PostOperation {
  { Name Values; NameOfPostProcessing L;
    Operation {
      Print[ v, OnPoint {1, 0, 0}, TimeValue 0.6, Format TimeTable,
        File "v.txt", StoreInVariable $v1 ];
      Print[ v, OnPoint {1, 0, 0}, TimeInterval {0.5, 1}, Format TimeTable,
        File > "v.txt", StoreInVariable $v2 ];
      Print[ v, OnPoint {1, 0, 0}, TimeValue 14.1, Format TimeTable,
        File > "v.txt", StoreInVariable $v3 ];
    }
  }
}
