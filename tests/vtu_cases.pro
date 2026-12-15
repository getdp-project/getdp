/* More cases of the VTU formats (#245), with v = x t at the times 0.2, 0.4 and
   0.6: the points of a grid, a vector that is only defined in a part of the
   printed region (zero elsewhere), points that are not nodes of the mesh
   (which are not merged with NodeVTU), symmetric and diagonal tensors (written
   with 9 components), and the time of a single step (TimeStep, TimeValue).
   The files are checked by their numbers.

   getdp vtu_cases.pro -msh vtu_cases.msh -solve R -pos Cases */

Group {
  Lower = Region[1];
  Omega = Region[{1, 2}];
}

Jacobian { { Name J; Case { { Region All; Jacobian Vol; } } } }

Integration {
  { Name I; Case { { Type Gauss; Case {
    { GeoElement Triangle; NumberOfPoints 6; } } } } }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef vn; Function BF_Node; Support Omega;
        Entity NodesOf[All]; }
    }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name v; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{v}, {v} ]; In Omega; Jacobian J; Integration I; }
      Integral { [ -X[] * $Time, {v} ]; In Omega; Jacobian J; Integration I; }
    }
  }
}

Resolution {
  { Name R;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      For k In {1:3}
        SetTime[k / 5]; SetTimeStep[k]; Generate[A]; Solve[A]; SaveSolution[A];
      EndFor
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name v; Value { Term { [ {v} ]; In Omega; Jacobian J; } } }
      { Name j; Value { Term { [ -{d v} ]; In Lower; Jacobian J; } } }
      { Name sym; Value { Term { [ TensorSym[11, 12, 13, 22, 23, 33] ];
            In Omega; Jacobian J; } } }
      { Name diag; Value { Term { [ TensorDiag[11, 22, 33] ];
            In Omega; Jacobian J; } } }
    }
  }
}

PostOperation {
  { Name Cases; NameOfPostProcessing P;
    Operation {
      Print[ v, OnPlane {{0, 0, 0}{1, 0, 0}{0, 1, 0}}{4, 4}, LastTimeStepOnly,
        Format ElementVTU, File "plane.vtu" ];
      Print[ j, OnElementsOf Omega, Format ElementVTU, File "part.vtu" ];
      Print[ v, OnLine {{0, 0.4, 0}{1, 0.4, 0}}{10}, LastTimeStepOnly,
        Format NodeVTU, File "line.vtu" ];
      Print[ v, OnElementsOf Omega, Depth 0, LastTimeStepOnly, Format NodeVTU,
        File "centers.vtu" ];
      Print[ sym, OnElementsOf Omega, LastTimeStepOnly, Format ElementVTU,
        File "sym.vtu" ];
      Print[ sym, OnElementsOf Omega, LastTimeStepOnly,
        Format NodeVTUComponent, File "sym_components.vtu" ];
      Print[ diag, OnElementsOf Omega, LastTimeStepOnly, Format ElementVTU,
        File "diag.vtu" ];
      Print[ v, OnElementsOf Omega, TimeStep 1, Format NodeVTU,
        File "step.vtu" ];
      Print[ v, OnElementsOf Omega, TimeValue 0.4, Format NodeVTU,
        File "value.vtu" ];
    }
  }
}
