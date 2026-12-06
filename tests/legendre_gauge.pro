/* The gradients and the other functions of BF_HcurlLegendre
   (BF_HcurlLegendreGrad and BF_HcurlLegendreNoGrad), in a magnetostatic
   problem in the vector potential with a source of zero divergence:

   - the whole space with a Coulomb gauge (a Lagrange multiplier in
     BF_H1Legendre of order p + 1) is the reference (F_0);
   - the same with the space made of its two parts gives the same potential
     (F_1);
   - the space without the gradients, with a tree gauge on its Whitney
     functions, gives the same curl: as a space (F_2), as a space on each type
     of entity (F_3), and on tetrahedra as individual functions (F_4, with
     tets = 1).

   gmsh legendre.geo -3 -setnumber dim 3 -setnumber shape 3
   getdp legendre_gauge.pro -msh legendre.msh -setnumber p 2 -solve Check */

DefineConstant[ p = 2, tets = 0 ];

Group {
  Omega = Region[1]; Bnd = Region[2];
}

Function {
  j[] = Vector[Y[] - 0.5, 0.5 - X[], 0.2];
}

Constraint {
  { Name Zero; Case { { Region Bnd; Value 0; } } }
  { Name Gauge; Case { { Region Omega; SubRegion Bnd; Value 0; } } }
}

// the number of functions without gradients on a triangle and in a
// tetrahedron, at order p
nf = (p - 1) * (p + 1) - (p - 1) * p / 2;
nv = (p - 2) * (p - 1) * (p + 1) / 2 - (p - 2) * (p - 1) * p / 6;

FunctionSpace {
  { Name H_0; Type Form1;
    BasisFunction {
      { Name s; NameOfCoef a; Function BF_HcurlLegendre; Order p;
        Support Omega; Entity Auto; }
    }
    Constraint {
      { NameOfCoef a; EntityType Auto; NameOfConstraint Zero; }
    }
  }
  { Name H_1; Type Form1;
    BasisFunction {
      { Name s; NameOfCoef a; Function BF_HcurlLegendreNoGrad; Order p;
        Support Omega; Entity Auto; }
      { Name sg; NameOfCoef ag; Function BF_HcurlLegendreGrad; Order p;
        Support Omega; Entity Auto; }
    }
    Constraint {
      { NameOfCoef a; EntityType Auto; NameOfConstraint Zero; }
      { NameOfCoef ag; EntityType Auto; NameOfConstraint Zero; }
    }
  }
  { Name H_2; Type Form1;
    BasisFunction {
      { Name s; NameOfCoef a; Function BF_HcurlLegendreNoGrad; Order p;
        Support Omega; Entity Auto; }
    }
    Constraint {
      { NameOfCoef a; EntityType Auto; NameOfConstraint Zero; }
      { NameOfCoef a; EntityType EdgesOfTreeIn; EntitySubType StartingOn;
        NameOfConstraint Gauge; }
    }
  }
  { Name H_3; Type Form1;
    BasisFunction {
      { Name se; NameOfCoef ae; Function BF_HcurlLegendreNoGrad; Order p;
        Support Omega; Entity EdgesOf[All]; }
      { Name sf; NameOfCoef af; Function BF_HcurlLegendreNoGrad; Order p;
        Support Omega; Entity FacetsOf[All]; }
      { Name sv; NameOfCoef av; Function BF_HcurlLegendreNoGrad; Order p;
        Support Omega; Entity VolumesOf[All]; }
    }
    Constraint {
      { NameOfCoef ae; EntityType EdgesOf; NameOfConstraint Zero; }
      { NameOfCoef af; EntityType FacetsOf; NameOfConstraint Zero; }
      { NameOfCoef ae; EntityType EdgesOfTreeIn; EntitySubType StartingOn;
        NameOfConstraint Gauge; }
    }
  }
  If(tets)
  { Name H_4; Type Form1;
    BasisFunction {
      { Name se; NameOfCoef ae; Function BF_HcurlLegendreNoGrad_E0;
        Support Omega; Entity EdgesOf[All]; }
      For k In {0:nf-1}
        { Name sf~{k}; NameOfCoef af~{k}; Function BF_HcurlLegendreNoGrad_F~{k};
          Support Omega; Entity FacetsOf[All]; }
      EndFor
      For k In {0:nv-1}
        { Name sv~{k}; NameOfCoef av~{k}; Function BF_HcurlLegendreNoGrad_V~{k};
          Support Omega; Entity VolumesOf[All]; }
      EndFor
    }
    Constraint {
      { NameOfCoef ae; EntityType EdgesOf; NameOfConstraint Zero; }
      For k In {0:nf-1}
        { NameOfCoef af~{k}; EntityType FacetsOf; NameOfConstraint Zero; }
      EndFor
      { NameOfCoef ae; EntityType EdgesOfTreeIn; EntitySubType StartingOn;
        NameOfConstraint Gauge; }
    }
  }
  EndIf
  // the Lagrange multiplier of the Coulomb gauge
  { Name Hphi; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef phi; Function BF_H1Legendre; Order p + 1;
        Support Omega; Entity Auto; }
    }
    Constraint {
      { NameOfCoef phi; EntityType Auto; NameOfConstraint Zero; }
    }
  }
}

n = tets ? 4 : 3;

Formulation {
  For i In {0:n}
    { Name F~{i}; Type FemEquation;
      Quantity {
        { Name a; Type Local; NameOfSpace H~{i}; }
        If(i < 2)
          { Name phi; Type Local; NameOfSpace Hphi; }
        EndIf
      }
      Equation {
        Integral { [ Dof{d a}, {d a} ]; In Omega; }
        Integral { [ -j[], {a} ]; In Omega; }
        If(i < 2)
          Integral { [ Dof{d phi}, {a} ]; In Omega; }
          Integral { [ Dof{a}, {d phi} ]; In Omega; }
        EndIf
      }
    }
  EndFor
}

PostProcessing {
  For i In {0:n}
    { Name P~{i}; NameOfFormulation F~{i};
      Quantity {
        // the energy, which only depends on the curl, and the norm of the
        // potential, which depends on the gauge
        { Name W; Value { Integral { [ SquNorm[{d a}] ]; In Omega; } } }
        { Name N; Value { Integral { [ SquNorm[{a}] ]; In Omega; } } }
      }
    }
  EndFor
}

PostOperation {
  For i In {0:n}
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
      For i In {0:n}
        { Name A~{i}; NameOfFormulation F~{i}; }
      EndFor
    }
    Operation {
      // (more memory for the pivoting of MUMPS in the saddle point problems
      // of the Coulomb gauge)
      SetGlobalSolverOptions["-mat_mumps_icntl_14 200"];
      For i In {0:n}
        Generate[A~{i}]; Solve[A~{i}]; SaveSolution[A~{i}]; PostOperation[P~{i}];
      EndFor
      // (written so that a nan fails)
      Test[(Fabs[$W_1 - $W_0] <= 1e-9 * $W_0 &&
            Fabs[$N_1 - $N_0] <= 1e-9 * $N_0) == 0] {
        Error["NoGrad and Grad do not make BF_HcurlLegendre (see W*.txt)"];
      }
      For i In {2:n}
        Test[(Fabs[$W~{i} - $W_0] <= 1e-9 * $W_0) == 0] {
          Error["The curl of NoGrad with a tree gauge is wrong (see W*.txt)"];
        }
      EndFor
    }
  }
}
