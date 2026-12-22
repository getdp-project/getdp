// Prints appended to a Gmsh file (File >>) at each step of a time loop:
// - the mesh-based file must start with $MeshFormat (no blank lines), so that
//   Gmsh can read it (resolution Check, which reads the first step back);
// - once the mesh has moved (ChangeOfCoordinates, resolution Moving) the
//   appended Prints are list-based, as a mesh-based file has one mesh for all
//   its steps;
// - the elements on which a vector quantity is not defined (here the lines of
//   the boundary) do not make a second view, of scalar zeros.
// v = (1 + 2 x + 3 y) (t + 1) at t = 2 and 3 (and on the boundary for the
// initial solution, at t = 0).

Group {
  Om = Region[{1, 2}]; Bnd = Region[10];
}
Function {
  f[] = 1 + 2 * X[] + 3 * Y[];
  g[] = $Time + 1;
  shift[] = Vector[$X + 0.1, $Y, $Z];
}
Constraint {
  { Name D; Case { { Region Bnd; Value f[]; TimeFunction g[]; } } }
}
Jacobian { { Name J; Case { { Region All; Jacobian Vol; } } } }
Integration { { Name I; Case { { Type Gauss; Case {
  { GeoElement Line; NumberOfPoints 4; }
  { GeoElement Triangle; NumberOfPoints 6; } } } } } }
FunctionSpace {
  { Name H; Type Form0;
    BasisFunction { { Name sn; NameOfCoef vn; Function BF_Node; Support Om;
        Entity NodesOf[All]; } }
    Constraint { { NameOfCoef vn; EntityType NodesOf; NameOfConstraint D; } }
  }
}
Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name v; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{d v}, {d v} ]; In Om; Jacobian J; Integration I; }
    }
  }
}
Resolution {
  { Name Fixed;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      DeleteFile["print_append_v.pos"]; DeleteFile["print_append_dv.pos"];
      InitSolution[A]; PostOperation[Fixed];
      TimeLoopTheta[1, 3, 1, 1] {
        Generate[A]; Solve[A]; SaveSolution[A]; PostOperation[Fixed];
      }
    }
  }
  { Name Moving;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      DeleteFile["print_append_moving.pos"];
      InitSolution[A];
      TimeLoopTheta[1, 3, 1, 1] {
        ChangeOfCoordinates[NodesOf[Om], shift[]];
        Generate[A]; Solve[A]; SaveSolution[A]; PostOperation[Moving];
      }
    }
  }
  { Name Check;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      GmshRead["print_append_v.pos", 1];
      // (the first step of the view: the initial solution, at t = 0, which
      // has the values of the constraint on the boundary)
      Print[{ScalarField[Vector[0.5, 0, 0]]{1}}, Format "%.12g",
        File "print_append_check.txt"];
      Test[Fabs[ScalarField[Vector[0.5, 0, 0]]{1} - 2] > 1e-8] {
        Error["Wrong values read back from the appended file"];
      }
    }
  }
}
PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name v; Value { Local { [ {v} ]; In Om; Jacobian J; } } }
      { Name dv; Value { Local { [ {d v} ]; In Om; Jacobian J; } } }
    }
  }
}
PostOperation {
  { Name Fixed; NameOfPostProcessing P;
    Operation {
      Print[ v, OnElementsOf Om, File >> "print_append_v.pos",
        LastTimeStepOnly ];
      Print[ dv, OnElementsOf Region[{Om, Bnd}],
        File >> "print_append_dv.pos", LastTimeStepOnly ];
    }
  }
  { Name Moving; NameOfPostProcessing P;
    Operation {
      Print[ v, OnElementsOf Om, File >> "print_append_moving.pos",
        LastTimeStepOnly ];
    }
  }
}
