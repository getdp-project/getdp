/* The orientation of the functions of a function space without links, on a
   mesh where another function space has a Link constraint, when the
   post-processing is run on its own. On the square of legendre.geo, periodic
   along x:

   gmsh legendre.geo -2 -setnumber per 1
   getdp link_orientation.pro -msh legendre.msh -solve Project
   getdp link_orientation.pro -msh legendre.msh -pos Check

   The functions of the facets of the edge elements of third order
   (BF_Edge_3F_a and _b) are oriented by the order of the nodes of the facet,
   in which a node on the slave side of a Link is taken as its master: the
   periodic nodes belong to the mesh, and order the nodes in all the function
   spaces. A vector field is projected on such a space, without links, in a
   resolution that has another system with links: its error must be the same
   when it is computed in the resolution and by the post-processing alone,
   which only uses the space without links (its functions were then oriented
   without the periodic nodes, and the field was wrong next to the slave
   side). */

Group {
  Omega = Region[1];
  Left = Region[3];
  Right = Region[4];
  Domain = Region[{Omega, Left, Right}];
}

Function {
  v[] = Vector[Sin[3 * Y[]] + X[] * Y[], Cos[2 * X[]] + X[]^2, 0];
  f[] = Sin[2 * Pi * X[]];
}

Constraint {
  { Name Periodic;
    Case {
      { Region Right; Type Link; RegionRef Left; Coefficient 1;
        Function Vector[X[] - 1, Y[], Z[]]; }
    }
  }
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Vol; } } }
}

Integration {
  { Name Int;
    Case { { Type Gauss; Case { { GeoElement Triangle; NumberOfPoints 12; } } } }
  }
}

FunctionSpace {
  { Name Hcurl; Type Form1;
    BasisFunction {
      { Name s; NameOfCoef u; Function BF_Edge;
        Support Domain; Entity EdgesOf[All]; }
      { Name s2; NameOfCoef u2; Function BF_Edge_2E;
        Support Domain; Entity EdgesOf[All]; }
      { Name sa; NameOfCoef ua; Function BF_Edge_3F_a;
        Support Omega; Entity FacetsOf[All]; }
      { Name sb; NameOfCoef ub; Function BF_Edge_3F_b;
        Support Omega; Entity FacetsOf[All]; }
    }
  }
  { Name H1; Type Form0;
    BasisFunction {
      { Name s; NameOfCoef p; Function BF_Node;
        Support Domain; Entity NodesOf[All]; }
    }
    Constraint {
      { NameOfCoef p; EntityType NodesOf; NameOfConstraint Periodic; }
    }
  }
}

Formulation {
  { Name Project; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace Hcurl; } }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Omega; Jacobian Vol; Integration Int; }
      Integral { [ -v[], {u} ]; In Omega; Jacobian Vol; Integration Int; }
    }
  }
  { Name Periodic; Type FemEquation;
    Quantity { { Name p; Type Local; NameOfSpace H1; } }
    Equation {
      Integral { [ Dof{d p}, {d p} ]; In Omega; Jacobian Vol; Integration Int; }
      Integral { [ Dof{p}, {p} ]; In Omega; Jacobian Vol; Integration Int; }
      Integral { [ -f[], {p} ]; In Omega; Jacobian Vol; Integration Int; }
    }
  }
}

Resolution {
  { Name Project;
    System {
      { Name A; NameOfFormulation Project; }
      { Name B; NameOfFormulation Periodic; }
    }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      Generate[B]; Solve[B]; SaveSolution[B];
      PostOperation[ErrorInResolution];
    }
  }
}

PostProcessing {
  { Name Check; NameOfFormulation Project; NameOfSystem A;
    Quantity {
      { Name error; Value { Integral { [ SquNorm[{u} - v[]] ]; In Omega;
            Jacobian Vol; Integration Int; } } }
    }
  }
}

PostOperation {
  { Name ErrorInResolution; NameOfPostProcessing Check;
    Operation {
      Print[ error[Omega], OnGlobal, Format Table, File "error_resolution.txt" ];
    }
  }
  { Name Check; NameOfPostProcessing Check;
    Operation {
      Print[ error[Omega], OnGlobal, Format Table, File "error.txt" ];
    }
  }
}
