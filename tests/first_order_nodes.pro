/* The first order nodal functions of an element of order 2: those of a group
   of nodes (BF_GroupOfNodes_1N) and of the edges perpendicular to the plane
   (BF_PerpendicularEdge_1N, BF_GroupOfPerpendicularEdges_1N) must be the sums
   and the components of BF_Node_1N; they were functions of order 2. On the
   unit square of legendre.geo, in triangles and quadrangles of order 2:

   gmsh legendre.geo -2 -order 2 -setnumber dim 2 -setnumber shape 3
     -setnumber per 2
   getdp first_order_nodes.pro -msh legendre.msh -solve R

   v (a scalar potential) and a (the component along z of a vector potential)
   are linked between x = 0 and x = 1, zero at y = 1, and constant ("floating")
   at y = 0:

   - Linear: with a unit flux through y = 0 and no other source,
     v = a = 1 - y, which the functions contain;
   - Source: with a source f and no flux, v and a must be equal, and have the
     same values at x = 0 and x = 1.

   getdp stops with an error if one of these is not true to rounding errors. */

Group {
  Omega = Region[1];
  Left = Region[3];
  Right = Region[4];
  Bottom = Region[5];
  Top = Region[6];
  Dom = Region[{Omega, Left, Right, Bottom, Top}];
}

Function {
  // the sources of the problem $p: 0 (Linear), 1 (Source)
  q[] = 1 - $p;
  f[] = $p * (Sin[2*Pi*X[]] * (1 + 3*Y[]) + Cos[2*Pi*X[]] + Y[]^2);
}

Jacobian {
  { Name J; Case { { Region All; Jacobian Vol; } } }
}

Integration {
  { Name I; Case { { Type Gauss; Case {
          { GeoElement Triangle2; NumberOfPoints 6; }
          { GeoElement Quadrangle2; NumberOfPoints 7; } } } } }
}

Constraint {
  { Name Zero; Case { { Region Top; Value 0; } } }
  { Name Periodic; Case {
      { Region Right; Type Link; RegionRef Left; Coefficient 1;
        Function Vector[X[] - 1, Y[], Z[]]; } } }
}

FunctionSpace {
  { Name V; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef vn; Function BF_Node_1N; Support Dom;
        Entity NodesOf[All, Not Bottom]; }
      { Name sf; NameOfCoef vf; Function BF_GroupOfNodes_1N; Support Dom;
        Entity GroupsOfNodesOf[Bottom]; }
    }
    GlobalQuantity { { Name U; Type AliasOf; NameOfCoef vf; } }
    Constraint {
      { NameOfCoef vn; EntityType NodesOf; NameOfConstraint Zero; }
      { NameOfCoef vn; EntityType NodesOf; NameOfConstraint Periodic; }
    }
  }
  { Name A; Type Form1P;
    BasisFunction {
      { Name sn; NameOfCoef an; Function BF_PerpendicularEdge_1N; Support Dom;
        Entity NodesOf[All, Not Bottom]; }
      { Name sf; NameOfCoef af; Function BF_GroupOfPerpendicularEdges_1N;
        Support Dom; Entity GroupsOfNodesOf[Bottom]; }
    }
    GlobalQuantity { { Name U; Type AliasOf; NameOfCoef af; } }
    Constraint {
      { NameOfCoef an; EntityType NodesOf; NameOfConstraint Zero; }
      { NameOfCoef an; EntityType NodesOf; NameOfConstraint Periodic; }
    }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity {
      { Name v; Type Local; NameOfSpace V; }
      { Name Uv; Type Global; NameOfSpace V[U]; }
      { Name a; Type Local; NameOfSpace A; }
      { Name Ua; Type Global; NameOfSpace A[U]; }
    }
    Equation {
      Integral { [ Dof{d v}, {d v} ]; In Omega; Jacobian J; Integration I; }
      Integral { [ -f[], {v} ]; In Omega; Jacobian J; Integration I; }
      GlobalTerm { [ -q[], {Uv} ]; In Bottom; }
      Integral { [ Dof{d a}, {d a} ]; In Omega; Jacobian J; Integration I; }
      Integral { [ -Vector[0, 0, f[]], {a} ]; In Omega; Jacobian J;
        Integration I; }
      GlobalTerm { [ -q[], {Ua} ]; In Bottom; }
    }
  }
}

Resolution {
  { Name R; System { { Name S; NameOfFormulation F; } }
    Operation {
      For p In {0:1}
        Evaluate[ $p = p ];
        Generate[S]; Solve[S]; SaveSolution[S];
        PostOperation[P~{p}];
        If(p == 0)
          Test[ $ev > 1e-20 || $ea > 1e-20 || Fabs[$Uv - 1] > 1e-10 ||
                Fabs[$Ua - 1] > 1e-10 ] {
            Error["The first order functions do not contain 1 - y"];
          }
        Else
          Test[ $eva > 1e-20 * $v2 || $edva > 1e-20 * $dv2 ||
                Fabs[$Uv - $Ua] > 1e-10 * Fabs[$Uv] ] {
            Error["BF_PerpendicularEdge_1N is not BF_Node_1N"];
          }
          Test[ Fabs[$vl - $vr] > 1e-7 || Fabs[$al - $ar] > 1e-7 ] {
            Error["The solution is not periodic"];
          }
        EndIf
      EndFor
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name v; Value { Term { [ {v} ]; In Omega; Jacobian J; } } }
      { Name az; Value { Term { [ CompZ[{a}] ]; In Omega; Jacobian J; } } }
      { Name Uv; Value { Term { [ {Uv} ]; In Bottom; } } }
      { Name Ua; Value { Term { [ {Ua} ]; In Bottom; } } }
      { Name v2; Value { Integral { [ SquNorm[{v}] ];
            In Omega; Jacobian J; Integration I; } } }
      { Name dv2; Value { Integral { [ SquNorm[{d v}] ];
            In Omega; Jacobian J; Integration I; } } }
      { Name ev; Value { Integral { [ SquNorm[{v} - (1 - Y[])] ];
            In Omega; Jacobian J; Integration I; } } }
      { Name ea; Value { Integral { [ SquNorm[CompZ[{a}] - (1 - Y[])] ];
            In Omega; Jacobian J; Integration I; } } }
      { Name eva; Value { Integral { [ SquNorm[{v} - CompZ[{a}]] ];
            In Omega; Jacobian J; Integration I; } } }
      // (curl a = grad v x z)
      { Name edva; Value { Integral {
            [ SquNorm[({d v} /\ Vector[0, 0, 1]) - {d a}] ];
            In Omega; Jacobian J; Integration I; } } }
    }
  }
}

PostOperation {
  For p In {0:1}
    { Name P~{p}; NameOfPostProcessing P; Format Table;
      Operation {
        Print[ v2[Omega], OnGlobal, File Sprintf("first_order_nodes_%g.txt", p),
          StoreInVariable $v2 ];
        Print[ dv2[Omega], OnGlobal,
          File > Sprintf("first_order_nodes_%g.txt", p), StoreInVariable $dv2 ];
        Print[ Uv, OnRegion Bottom,
          File > Sprintf("first_order_nodes_%g.txt", p), StoreInVariable $Uv ];
        Print[ Ua, OnRegion Bottom,
          File > Sprintf("first_order_nodes_%g.txt", p), StoreInVariable $Ua ];
        If(p == 0)
          Print[ ev[Omega], OnGlobal, StoreInVariable $ev ];
          Print[ ea[Omega], OnGlobal, StoreInVariable $ea ];
        Else
          Print[ eva[Omega], OnGlobal, StoreInVariable $eva ];
          Print[ edva[Omega], OnGlobal, StoreInVariable $edva ];
          Print[ v, OnPoint {0, 0.4, 0}, StoreInVariable $vl ];
          Print[ v, OnPoint {1, 0.4, 0}, StoreInVariable $vr ];
          Print[ az, OnPoint {0, 0.4, 0}, StoreInVariable $al ];
          Print[ az, OnPoint {1, 0.4, 0}, StoreInVariable $ar ];
        EndIf
      }
    }
  EndFor
}
