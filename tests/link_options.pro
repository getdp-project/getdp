/* A Link with a FunctionRef, a Coefficient that depends on the position and a
   Filter, on the cube of facet_link.geo, periodic along x:

   gmsh facet_link.geo -3
   getdp link_options.pro -msh facet_link.msh -solve Check

   The Coefficient is evaluated at the master entity at its position in the
   mesh, not at the one given by FunctionRef, for the nodes, the edges and the
   facets: here 1 + X[] = 1 (it was 11 for the edges and the facets). The nodes
   left out by the Filter are not linked (they took the link of another node).
   The fields are periodic along x and belong to the function spaces: their
   projections are exact, and getdp stops with an error if they are not. */

Group {
  Omega = Region[1];
  Master = Region[10];
  Slave = Region[11];
}

Function {
  v[] = 1 + Y[];
  w[] = Vector[1, 0.3, 0.5];
}

Constraint {
  { Name Periodic;
    Case {
      { Region Slave; Type Link; RegionRef Master; Coefficient 1 + X[];
        Function Vector[X[] + 9, Y[], Z[]];
        FunctionRef Vector[X[] + 10, Y[], Z[]]; }
    }
  }
  { Name PeriodicInside;
    Case {
      { Region Slave; Type Link; RegionRef Master; Coefficient 1;
        Function Vector[X[] - 1, Y[], Z[]];
        Filter Y[] > 0.2 && Y[] < 0.8; }
    }
  }
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Vol; } } }
}

Integration {
  { Name Int;
    Case { { Type Gauss; Case { { GeoElement Tetrahedron; NumberOfPoints 5; } } } }
  }
}

FunctionSpace {
  { Name Hgrad; Type Form0;
    BasisFunction { { Name s; NameOfCoef u; Function BF_Node; Support Omega;
        Entity NodesOf[All]; } }
    Constraint { { NameOfCoef u; EntityType NodesOf;
        NameOfConstraint Periodic; } }
  }
  { Name HgradInside; Type Form0;
    BasisFunction { { Name s; NameOfCoef u; Function BF_Node; Support Omega;
        Entity NodesOf[All]; } }
    Constraint { { NameOfCoef u; EntityType NodesOf;
        NameOfConstraint PeriodicInside; } }
  }
  { Name Hcurl; Type Form1;
    BasisFunction { { Name s; NameOfCoef h; Function BF_Edge; Support Omega;
        Entity EdgesOf[All]; } }
    Constraint { { NameOfCoef h; EntityType EdgesOf;
        NameOfConstraint Periodic; } }
  }
  { Name Hdiv; Type Form2;
    BasisFunction { { Name s; NameOfCoef b; Function BF_Facet; Support Omega;
        Entity FacetsOf[All]; } }
    Constraint { { NameOfCoef b; EntityType FacetsOf;
        NameOfConstraint Periodic; } }
  }
}

Formulation {
  { Name Project; Type FemEquation;
    Quantity {
      { Name u; Type Local; NameOfSpace Hgrad; }
      { Name ui; Type Local; NameOfSpace HgradInside; }
      { Name h; Type Local; NameOfSpace Hcurl; }
      { Name b; Type Local; NameOfSpace Hdiv; }
    }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Omega; Jacobian Vol; Integration Int; }
      Integral { [ -v[], {u} ]; In Omega; Jacobian Vol; Integration Int; }
      Integral { [ Dof{ui}, {ui} ]; In Omega; Jacobian Vol; Integration Int; }
      Integral { [ -v[], {ui} ]; In Omega; Jacobian Vol; Integration Int; }
      Integral { [ Dof{h}, {h} ]; In Omega; Jacobian Vol; Integration Int; }
      Integral { [ -w[], {h} ]; In Omega; Jacobian Vol; Integration Int; }
      Integral { [ Dof{b}, {b} ]; In Omega; Jacobian Vol; Integration Int; }
      Integral { [ -w[], {b} ]; In Omega; Jacobian Vol; Integration Int; }
    }
  }
}

Resolution {
  { Name Check;
    System { { Name A; NameOfFormulation Project; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      PostOperation[Check];
      Test[#1 > 1e-15 || #2 > 1e-15 || #3 > 1e-15 || #4 > 1e-15] {
        Error["Wrong projection with a Link"];
      }
    }
  }
}

PostProcessing {
  { Name Check; NameOfFormulation Project;
    Quantity {
      { Name nodes; Value { Integral { [ SquNorm[{u} - v[]] ]; In Omega;
            Jacobian Vol; Integration Int; } } }
      { Name filter; Value { Integral { [ SquNorm[{ui} - v[]] ]; In Omega;
            Jacobian Vol; Integration Int; } } }
      { Name edges; Value { Integral { [ SquNorm[{h} - w[]] ]; In Omega;
            Jacobian Vol; Integration Int; } } }
      { Name facets; Value { Integral { [ SquNorm[{b} - w[]] ]; In Omega;
            Jacobian Vol; Integration Int; } } }
      { Name norms; Value {
          Integral { [ Vector[{ui}, CompX[{h}], CompX[{b}]] ]; In Omega;
            Jacobian Vol; Integration Int; } } }
    }
  }
}

PostOperation {
  { Name Check; NameOfPostProcessing Check;
    Operation {
      Print[ nodes[Omega], OnGlobal, Format Table, StoreInRegister 1 ];
      Print[ filter[Omega], OnGlobal, Format Table, StoreInRegister 2 ];
      Print[ edges[Omega], OnGlobal, Format Table, StoreInRegister 3 ];
      Print[ facets[Omega], OnGlobal, Format Table, StoreInRegister 4 ];
      Print[ norms[Omega], OnGlobal, Format Table, File "link_options.txt" ];
    }
  }
}
