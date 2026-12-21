/* An empty group of entities in the .pre file: the section that follows it was
   skipped, here the edges of the second mesh. The tree of the system A, on the
   mesh pre_empty_group_a.msh, is empty, as there is no region 77; the system
   B, on pre_empty_group_b.msh, projects the uniform field (1, 2, 0) on
   BF_Edge:

   gmsh pre_empty_group.geo -2 -o pre_empty_group_a.msh
   gmsh pre_empty_group.geo -2 -setnumber lc 0.2 -o pre_empty_group_b.msh
   getdp pre_empty_group.pro -msh pre_empty_group_a.msh -pre R -cal
   getdp pre_empty_group.pro -msh pre_empty_group_a.msh -pos P

   The last run, which needs the edges of the .pre file, must find (1, 2, 0) at
   the point, and a zero error. The edges were created again, in the order of
   the elements that it evaluates: they did not have the numbers of the
   unknowns any more, and the field was wrong, without a message. */

Group {
  Omega = Region[1];
  Empty = Region[77];
}

Constraint {
  { Name Gauge; Case { { Region Empty; Value 0; } } }
}

Jacobian {
  { Name J; Case { { Region All; Jacobian Vol; } } }
}

Integration {
  { Name I; Case { { Type Gauss; Case {
          { GeoElement Triangle; NumberOfPoints 3; } } } } }
}

FunctionSpace {
  { Name HA; Type Form1;
    BasisFunction {
      { Name s; NameOfCoef a; Function BF_Edge; Support Omega;
        Entity EdgesOf[All]; }
    }
    Constraint {
      { NameOfCoef a; EntityType EdgesOfTreeIn; EntitySubType StartingOn;
        NameOfConstraint Gauge; }
    }
  }
  { Name HB; Type Form1;
    BasisFunction {
      { Name s; NameOfCoef b; Function BF_Edge; Support Omega;
        Entity EdgesOf[All]; }
    }
  }
}

Formulation {
  { Name A; Type FemEquation;
    Quantity { { Name h; Type Local; NameOfSpace HA; } }
    Equation {
      Integral { [ Dof{h}, {h} ]; In Omega; Jacobian J; Integration I; }
      Integral { [ -Vector[1, 0, 0], {h} ]; In Omega; Jacobian J;
        Integration I; }
    }
  }
  { Name B; Type FemEquation;
    Quantity { { Name h; Type Local; NameOfSpace HB; } }
    Equation {
      Integral { [ Dof{h}, {h} ]; In Omega; Jacobian J; Integration I; }
      Integral { [ -Vector[1, 2, 0], {h} ]; In Omega; Jacobian J;
        Integration I; }
    }
  }
}

Resolution {
  { Name R;
    System {
      { Name A; NameOfFormulation A; NameOfMesh "pre_empty_group_a.msh"; }
      { Name B; NameOfFormulation B; NameOfMesh "pre_empty_group_b.msh"; }
    }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      Generate[B]; Solve[B]; SaveSolution[B];
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation B; NameOfSystem B;
    Quantity {
      { Name h; Value { Term { [ {h} ]; In Omega; Jacobian J; } } }
      { Name e; Value { Integral { [ SquNorm[{h} - Vector[1, 2, 0]] ];
            In Omega; Jacobian J; Integration I; } } }
      { Name h2; Value { Integral { [ SquNorm[{h}] ];
            In Omega; Jacobian J; Integration I; } } }
    }
  }
}

PostOperation {
  { Name P; NameOfPostProcessing P;
    Operation {
      // (first, in an element that is not the first one)
      Print[ h, OnPoint {0.3, 0.4, 0}, Format Table,
        File "pre_empty_group.txt" ];
      Print[ h2[Omega], OnGlobal, Format Table, File > "pre_empty_group.txt" ];
      Print[ e[Omega], OnGlobal, Format Table, File > "pre_empty_group.txt" ];
    }
  }
}
