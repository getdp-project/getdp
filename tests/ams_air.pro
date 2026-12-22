/* Eddy currents with the a-v formulation without gauge, with no conductivity
   in the air, solved with -getdp_solver auto (hypre's AMS, or PRESB in the
   frequency domain): AMS is given the nodes in the regions without mass term
   (the air and the coil), and the right-hand side is made compatible with the
   kernel of the matrix (the gradients of these nodes and of a potential equal
   to 1 on the floating block), see LinAlg_PETSC_AMS.cpp. (After the example of
   GetDP issue #223.)

   Source = 0: a voltage imposed on the bar (with v in the bar: AMS in a
   fieldsplit); Source = 1: a current density imposed in the coil, which is not
   exactly divergence-free once discretized (plain AMS). With Rest = 1, another
   unknown (a global one, with no coupling) makes PRESB a field of a fieldsplit
   in the frequency domain. With Separate = 1, n x a = 0 on the bottom and the
   top of the box only, and the bar that joins them does not conduct: the
   gradient of a potential equal to 1 on one of these planes is also in the
   kernel. A small conductivity in the air (SigmaAir), at a
   low frequency (Freq) or a large time step, gives a mass term in the air
   that is not negligible at all its nodes: nothing is then given to AMS.
   Resolution StaticTransient solves the problem without mass term (static),
   then in the time domain (e.g. with -getdp_reuse_preconditioner, whose
   preconditioner of the static problem must not be kept). With
   Frequencies = 2, Resolution Harmonic is at Freq and 3 Freq: AMS then
   cannot be used (its discrete gradient would be that of one harmonic), and
   -getdp_solver auto keeps the direct solver, which needs SigmaAir > 0 (the
   matrix is singular otherwise). (See also ams_air_self.pro.)

   getdp ams_air.pro -msh ams_air.msh -setnumber Source 1 -solve Transient
     -pos Map -getdp_solver auto */

DefineConstant[
  Source = 0,
  SigmaAir = 0,
  Freq = 50,
  Frequencies = 1,
  Rest = 0,
  Separate = 0
];
Freqs() = {Freq};
If(Frequencies == 2)
  Freqs() += 3 * Freq;
EndIf

Group {
  Bar = Region[1];
  Air = Region[2];
  Coil = Region[3];
  Block = Region[4];
  Bottom = Region[11];
  Top = Region[12];
  If(Separate)
    Boundary = Region[14];
  Else
    Boundary = Region[13];
  EndIf
  Conductors = Region[{Bar, Block}];
  Domain = Region[{Bar, Air, Coil, Block}];
}

Function {
  mu0 = 4e-7 * Pi;
  nu[] = 1 / mu0;
  If(Separate)
    sigma[Bar] = 0;
  Else
    sigma[Bar] = 6e7;
  EndIf
  sigma[Block] = 3.5e7;
  sigma[Region[{Air, Coil}]] = SigmaAir;
  js[] = 1e7 * Vector[-Y[], X[], 0] / Sqrt[X[]^2 + Y[]^2];
}

Constraint {
  { Name A; Case { { Region Boundary; Value 0; } } }
  { Name V; Case { { Region Bottom; Value 1e-3; } { Region Top; Value 0; } } }
}

FunctionSpace {
  { Name Hcurl_a; Type Form1;
    BasisFunction {
      { Name se; NameOfCoef ae; Function BF_Edge; Support Domain;
        Entity EdgesOf[All]; }
    }
    Constraint { { NameOfCoef ae; EntityType EdgesOf; NameOfConstraint A; } }
  }
  { Name Hgrad_v; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef vn; Function BF_Node; Support Bar;
        Entity NodesOf[All]; }
    }
    Constraint { { NameOfCoef vn; EntityType NodesOf; NameOfConstraint V; } }
  }
  { Name Hreg; Type Form0;
    BasisFunction {
      { Name sr; NameOfCoef lam; Function BF_Region; Support Bar;
        Entity Bar; }
    }
  }
}

Jacobian { { Name Vol; Case { { Region All; Jacobian Vol; } } } }

Integration {
  { Name Gauss; Case { { Type Gauss; Case {
    { GeoElement Tetrahedron; NumberOfPoints 4; } } } } }
}

Formulation {
  { Name AV; Type FemEquation;
    Quantity {
      { Name a; Type Local; NameOfSpace Hcurl_a; }
      If(Source == 0)
        { Name v; Type Local; NameOfSpace Hgrad_v; }
      EndIf
      If(Rest)
        { Name lam; Type Local; NameOfSpace Hreg; }
      EndIf
    }
    Equation {
      Integral { [ nu[] * Dof{d a}, {d a} ];
        In Domain; Jacobian Vol; Integration Gauss; }
      // (the conductivity of the air is not 0 if SigmaAir is given)
      Integral { DtDof[ sigma[] * Dof{a}, {a} ];
        In Domain; Jacobian Vol; Integration Gauss; }
      If(Source == 0)
        Integral { [ sigma[] * Dof{d v}, {a} ];
          In Bar; Jacobian Vol; Integration Gauss; }
        Integral { DtDof[ sigma[] * Dof{a}, {d v} ];
          In Bar; Jacobian Vol; Integration Gauss; }
        Integral { [ sigma[] * Dof{d v}, {d v} ];
          In Bar; Jacobian Vol; Integration Gauss; }
      Else
        Integral { [ -js[], {a} ];
          In Coil; Jacobian Vol; Integration Gauss; }
      EndIf
      If(Rest)
        Integral { [ Dof{lam}, {lam} ]; In Bar; Jacobian Vol;
          Integration Gauss; }
        Integral { [ -1, {lam} ]; In Bar; Jacobian Vol; Integration Gauss; }
      EndIf
    }
  }
}

Resolution {
  { Name Transient;
    System { { Name S; NameOfFormulation AV; } }
    Operation {
      InitSolution[S];
      TimeLoopTheta[0, 1e-3, 1e-3, 1] { Generate[S]; Solve[S]; SaveSolution[S]; }
    }
  }
  { Name Harmonic;
    System { { Name S; NameOfFormulation AV; Type Complex;
        Frequency {Freqs()}; } }
    Operation { Generate[S]; Solve[S]; SaveSolution[S]; }
  }
  { Name StaticTransient;
    System { { Name S; NameOfFormulation AV; } }
    Operation {
      InitSolution[S];
      Generate[S]; Solve[S]; SaveSolution[S];
      TimeLoopTheta[0, 2e-3, 1e-3, 1] { Generate[S]; Solve[S]; SaveSolution[S]; }
    }
  }
}

PostProcessing {
  { Name AV; NameOfFormulation AV;
    Quantity {
      { Name b; Value { Term { [ {d a} ]; In Domain; Jacobian Vol; } } }
      // (the Joule losses, or twice their mean in the frequency domain)
      { Name P; Value {
          If(Source == 0)
            Integral { [ sigma[] * SquNorm[Dt[{a}] + {d v}] ];
              In Bar; Jacobian Vol; Integration Gauss; }
          Else
            Integral { [ sigma[] * SquNorm[Dt[{a}]] ];
              In Bar; Jacobian Vol; Integration Gauss; }
          EndIf
          Integral { [ sigma[] * SquNorm[Dt[{a}]] ];
            In Block; Jacobian Vol; Integration Gauss; } } }
      If(Source == 0)
        // (the current through the bar: the average over its height)
        { Name I; Value {
            Integral { [ -sigma[] * CompZ[Dt[{a}] + {d v}] / 20e-3 ];
              In Bar; Jacobian Vol; Integration Gauss; } } }
      EndIf
    }
  }
}

PostOperation {
  { Name Map; NameOfPostProcessing AV;
    Operation {
      If(Source == 0)
        Print[ I[Bar], OnGlobal, Format Table, File "I.txt" ];
      EndIf
      Print[ P[Bar], OnGlobal, Format Table, File "P.txt" ];
      Print[ P[Block], OnGlobal, Format Table,
        File > "P.txt" ];
      Print[ b, OnPoint {20e-3, 0, 10e-3}, Format Table,
        File "b.txt" ];
    }
  }
}
