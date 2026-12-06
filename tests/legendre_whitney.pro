/* The Legendre functions of H(curl) of order 0 are the Whitney functions
   BF_Edge: a magnetostatic problem in the vector potential, with a tree gauge
   and a non-zero value on the boundary, gives the same energy with
   BF_HcurlLegendre (Order 0, Entity Auto, the constraints on EntityType Auto
   and on the tree) as with BF_Edge, and the same norm of the potential (which
   depends on the gauge).

   gmsh legendre.geo -3 -setnumber dim 3 -setnumber shape 0
   getdp legendre_whitney.pro -msh legendre.msh -solve Check

   (The value of the constraint is the circulation along the edge, given to
   the Whitney functions: the functions of Gmsh, of circulation 2, are scaled
   to be those of GetDP. A tree gauge of a Legendre space applies to its
   Whitney functions.) */

Group {
  Omega = Region[1]; Bnd = Region[2];
}

Function {
  j[] = Vector[Y[] - 0.5, 0.5 - X[], 0.2];
}

Constraint {
  { Name A; Case { { Region Bnd; Value 0.01; } } }
  { Name Gauge; Case { { Region Omega; SubRegion Bnd; Value 0; } } }
}

FunctionSpace {
  { Name H_0; Type Form1; // BF_Edge
    BasisFunction {
      { Name s; NameOfCoef a; Function BF_Edge;
        Support Omega; Entity EdgesOf[All]; }
    }
    Constraint {
      { NameOfCoef a; EntityType EdgesOf; NameOfConstraint A; }
      { NameOfCoef a; EntityType EdgesOfTreeIn; EntitySubType StartingOn;
        NameOfConstraint Gauge; }
    }
  }
  { Name H_1; Type Form1; // Legendre
    BasisFunction {
      { Name s; NameOfCoef a; Function BF_HcurlLegendre; Order 0;
        Support Omega; Entity Auto; }
    }
    Constraint {
      { NameOfCoef a; EntityType Auto; NameOfConstraint A; }
      { NameOfCoef a; EntityType EdgesOfTreeIn; EntitySubType StartingOn;
        NameOfConstraint Gauge; }
    }
  }
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Vol; } } }
}

Integration {
  { Name I; Case { { Type Gauss; Case {
    { GeoElement Tetrahedron; NumberOfPoints 4; }
    { GeoElement Hexahedron; NumberOfPoints 6; }
    { GeoElement Prism; NumberOfPoints 9; } } } } }
}

Formulation {
  For i In {0:1}
    { Name F~{i}; Type FemEquation;
      Quantity { { Name a; Type Local; NameOfSpace H~{i}; } }
      Equation {
        Integral { [ Dof{d a}, {d a} ]; In Omega; Jacobian Vol; Integration I; }
        Integral { [ -j[], {a} ]; In Omega; Jacobian Vol; Integration I; }
      }
    }
  EndFor
}

PostProcessing {
  For i In {0:1}
    { Name P~{i}; NameOfFormulation F~{i};
      Quantity {
        { Name W; Value { Integral { [ SquNorm[{d a}] ]; In Omega;
              Jacobian Vol; Integration I; } } }
        { Name N; Value { Integral { [ SquNorm[{a}] ]; In Omega;
              Jacobian Vol; Integration I; } } }
      }
    }
  EndFor
}

PostOperation {
  For i In {0:1}
    { Name P~{i}; NameOfPostProcessing P~{i};
      Operation {
        Print[ W[Omega], OnGlobal, Format Table, File Sprintf["W%g.txt", i],
          StoreInVariable $W~{i} ];
        Print[ N[Omega], OnGlobal, Format Table, File > Sprintf["W%g.txt", i],
          StoreInVariable $N~{i} ];
      }
    }
  EndFor
}

Resolution {
  { Name Check;
    System {
      { Name A0; NameOfFormulation F_0; }
      { Name A1; NameOfFormulation F_1; }
    }
    Operation {
      Generate[A0]; Solve[A0]; SaveSolution[A0]; PostOperation[P_0];
      Generate[A1]; Solve[A1]; SaveSolution[A1]; PostOperation[P_1];
      Test[Fabs[$W_1 - $W_0] > 1e-10 * Fabs[$W_0] ||
           Fabs[$N_1 - $N_0] > 1e-10 * Fabs[$N_0]] {
        Error["BF_HcurlLegendre of order 0 is not BF_Edge (see W0.txt and W1.txt)"];
      }
    }
  }
}
