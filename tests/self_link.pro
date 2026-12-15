/* A Link of coefficient -1 that links an entity with itself (#239): the node
   at the center, on the axis of rotation of an anti-periodic half disk, linked
   with itself, must be zero (it was left free). On the mesh of self_link.geo:

   gmsh self_link.geo -2
   getdp self_link.pro -solve Check

   2D magnetostatics (nu = 1) in the disk of unit radius, with az = 0 on its
   boundary and a current density j = x + y, odd by a rotation of 180 degrees:
   only its upper half is modeled, with az(-x, 0) = -az(x, 0) on the cut (Link
   of coefficient -1). The exact solution is az = (x + y) (1 - r^2) / 8, zero at
   the center (and at most 0.068): az must be zero there (it was 0.0089), and
   the error on the half disk small. */

Group {
  Disk = Region[1];
  Boundary = Region[2];
  CutRight = Region[3];
  CutLeft = Region[4];
  Axis = Region[5];
  Domain = Region[{Disk, Boundary, CutRight, CutLeft, Axis}];
}

Function {
  js[] = Vector[0, 0, X[] + Y[]];
  az[] = (X[] + Y[]) * (1 - X[]^2 - Y[]^2) / 8;
}

Constraint {
  { Name Potential;
    Case {
      { Region Boundary; Value 0; }
      { Region CutLeft; Type Link; RegionRef CutRight;
        Coefficient -1; Function Vector[-X[], -Y[], Z[]]; }
    }
  }
}

FunctionSpace {
  { Name Hcurl; Type Form1P;
    BasisFunction {
      { Name sn; NameOfCoef an; Function BF_PerpendicularEdge;
        Support Domain; Entity NodesOf[All]; }
    }
    Constraint {
      { NameOfCoef an; EntityType NodesOf; NameOfConstraint Potential; }
    }
  }
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Vol; } } }
}

Integration {
  { Name I; Case { { Type Gauss; Case {
    { GeoElement Triangle; NumberOfPoints 6; } } } } }
}

Formulation {
  { Name Magnetostatics; Type FemEquation;
    Quantity { { Name a; Type Local; NameOfSpace Hcurl; } }
    Equation {
      Integral { [ Dof{d a}, {d a} ]; In Disk; Jacobian Vol; Integration I; }
      Integral { [ -js[], {a} ]; In Disk; Jacobian Vol; Integration I; }
    }
  }
}

PostProcessing {
  { Name Magnetostatics; NameOfFormulation Magnetostatics;
    Quantity {
      { Name az; Value { Term { [ CompZ[{a}] ]; In Disk; Jacobian Vol; } } }
      { Name e; Value { Integral { [ SquNorm[CompZ[{a}] - az[]] ];
            In Disk; Jacobian Vol; Integration I; } } }
      { Name n; Value { Integral { [ SquNorm[az[]] ];
            In Disk; Jacobian Vol; Integration I; } } }
    }
  }
}

PostOperation {
  { Name Values; NameOfPostProcessing Magnetostatics;
    Operation {
      Print[ az, OnPoint {0, 0, 0}, Format Table, File "self_link.txt",
        StoreInVariable $center ];
      Print[ az, OnPoint {0.5, 0, 0}, Format Table, File > "self_link.txt" ];
      Print[ az, OnPoint {-0.5, 0, 0}, Format Table, File > "self_link.txt" ];
      Print[ e[Disk], OnGlobal, Format Table, File > "self_link.txt",
        StoreInVariable $e ];
      Print[ n[Disk], OnGlobal, Format Table, File > "self_link.txt",
        StoreInVariable $n ];
    }
  }
}

Resolution {
  { Name Check;
    System { { Name A; NameOfFormulation Magnetostatics; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      PostOperation[Values];
      Test[Fabs[$center] > 1e-12] {
        Error["az is not zero at the center (see self_link.txt)"];
      }
      Test[$e > 1e-3 * $n] {
        Error["Wrong solution (see self_link.txt)"];
      }
    }
  }
}
