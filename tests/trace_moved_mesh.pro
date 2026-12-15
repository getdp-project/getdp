// Trace on a group whose elements are moved by ChangeOfCoordinates (#231), as
// for two parts in relative motion coupled on their common interface: the
// elements of the group must be searched at their new positions (the search
// tree was built once, at the first evaluation, and the trace was then zero
// as soon as the elements had moved by more than about one element).
//
// The curve Moving, of length 4, where v goes from 0 to 4, slides to the left
// on the curve Fixed, of length 1, by a displacement d = 0, 1, 2, 3. At each
// position w is the projection on Fixed of the trace of v: w = x + d on Fixed,
// and its integral is d + 0.5 (it was 0 for d > 0). In parallel, all the
// ranks define all the Dofs, as the elements of Moving are not those of the
// partition of a rank (the result depended on the number of ranks).
Group {
  Moving = Region[1];
  Fixed = Region[2];
  MovingLeft = Region[3];
  MovingRight = Region[4];
}

Constraint {
  { Name Voltage;
    Case {
      { Region MovingLeft; Value 0; }
      { Region MovingRight; Value 4; }
    }
  }
}

FunctionSpace {
  { Name H1_v; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef vn; Function BF_Node;
        Support Moving; Entity NodesOf[All]; }
    }
    Constraint {
      { NameOfCoef vn; EntityType NodesOf; NameOfConstraint Voltage; }
    }
  }
  { Name H1_w; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef wn; Function BF_Node;
        Support Fixed; Entity NodesOf[All]; }
    }
  }
}

Jacobian {
  { Name Lin; Case { { Region All; Jacobian Lin; } } }
}

Integration {
  { Name Gauss;
    Case { { Type Gauss;
        Case { { GeoElement Line; NumberOfPoints 4; } } } }
  }
}

Formulation {
  { Name Coupled; Type FemEquation;
    Quantity {
      { Name v; Type Local; NameOfSpace H1_v; }
      { Name w; Type Local; NameOfSpace H1_w; }
    }
    Equation {
      Integral { [ Dof{d v}, {d v} ];
        In Moving; Jacobian Lin; Integration Gauss; }
      Integral { [ Dof{w}, {w} ];
        In Fixed; Jacobian Lin; Integration Gauss; }
      Integral { [ -Trace[Dof{v}, Moving], {w} ];
        In Fixed; Jacobian Lin; Integration Gauss; }
    }
  }
}

Resolution {
  { Name Run;
    System { { Name A; NameOfFormulation Coupled; } }
    Operation {
      DeleteFile["trace_moved_mesh.txt"];
      // the time is the displacement d
      For d In {0:3}
        If(d > 0)
          ChangeOfCoordinates[ NodesOf[Moving], Vector[X[] - 1, Y[], Z[]] ];
        EndIf
        SetTime[d];
        Generate[A]; Solve[A];
        PostOperation[Integral_w];
        Test[Fabs[$w - (d + 0.5)] > 1e-10] {
          Error[Sprintf["Integral of w not %g for d = %g (see the .txt file)",
                        d + 0.5, d]];
        }
      EndFor
    }
  }
}

PostProcessing {
  { Name Coupled; NameOfFormulation Coupled;
    Quantity {
      { Name w;
        Value {
          Integral { [ {w} ]; In Fixed; Jacobian Lin; Integration Gauss; }
        }
      }
    }
  }
}

PostOperation {
  { Name Integral_w; NameOfPostProcessing Coupled;
    Operation {
      Print[ w[Fixed], OnGlobal, Format Table, LastTimeStepOnly,
        File > "trace_moved_mesh.txt", StoreInVariable $w ];
    }
  }
}
