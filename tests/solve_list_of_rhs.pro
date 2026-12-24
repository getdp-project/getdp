/* SolveListOfRHS: the Helmholtz equation with an absorbing condition for
   several sources, solved together, on the mesh of helmholtz_oras.geo:

     getdp solve_list_of_rhs.pro -msh helmholtz_oras.msh -solve R

   Source s is on a small disk centered on the line y = 0.4. GenerateListOfRHS
   generates the right-hand side of each source, SolveListOfRHS solves the
   system for all of them at once and stores one solution per source. The
   system is then solved for each source with Solve and SolveAgain: getdp stops
   with an error if a solution differs by more than Tol (relative to its norm).
   With an iterative solver, -ksp_type hpddm solves them by blocks.

   On several ranks, the term on Sigma is the transmission condition of the
   subdomains (see helmholtz_oras.pro), a Pade condition with NbrPade auxiliary
   unknowns if NbrPade > 0. */

DefineConstant[ NbrSources = 5, k0 = 30, Tol = 1e-6, NbrPade = 0 ];

Group {
  Left = Region[1]; Right = Region[2];
  BoundaryLeft = Region[3]; BoundaryRight = Region[4];
  Boundary = Region[{BoundaryLeft, BoundaryRight}];
  Domain = Region[{Left, Right}];
  Sigma = SubdomainBoundary[Domain];
}

Function {
  k[Region[{Left, BoundaryLeft}]] = k0;
  k[Region[{Right, BoundaryRight}]] = 2 * k0;
  i[] = Complex[0, 1];
  // $source is the number of the current source
  f[] = (SquNorm[XYZ[] - Vector[0.15 + 0.15 * $source, 0.4, 0]] < 0.05^2) ?
    1 : 0;
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Vol; } } }
  { Name Sur; Case { { Region All; Jacobian Sur; } } }
}

Integration {
  { Name I; Case { { Type Gauss; Case {
    { GeoElement Line; NumberOfPoints 2; }
    { GeoElement Triangle; NumberOfPoints 3; } } } } }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node;
        Support Region[{Domain, Boundary}]; Entity NodesOf[All]; }
    }
  }
  For h In {1:NbrPade}
    { Name H~{h}; Type Form0;
      BasisFunction {
        { Name sn; NameOfCoef un; Function BF_Node;
          Support Region[{Domain, Boundary}]; Entity NodesOf[Sigma]; }
      }
    }
  EndFor
}

Formulation {
  { Name F; Type FemEquation;
    Quantity {
      { Name u; Type Local; NameOfSpace H; }
      For h In {1:NbrPade}
        { Name phi~{h}; Type Local; NameOfSpace H~{h}; }
      EndFor
    }
    Equation {
      Integral { [ Dof{d u}, {d u} ]; In Domain; Jacobian Vol; Integration I; }
      Integral { [ -k[]^2 * Dof{u}, {u} ]; In Domain; Jacobian Vol;
        Integration I; }
      Integral { [ -f[], {u} ]; In Domain; Jacobian Vol; Integration I; }
      Integral { [ -i[] * k[] * Dof{u}, {u} ]; In Boundary; Jacobian Sur;
        Integration I; }
      If(!NbrPade)
        Integral { [ -i[] * k[] * Dof{u}, {u} ]; In Sigma; Jacobian Sur;
          Integration I; }
      Else
        Integral { [ -i[] * k[] * OSRC_C0[]{NbrPade, Pi/4} * Dof{u}, {u} ];
          In Sigma; Jacobian Sur; Integration I; }
        For h In {1:NbrPade}
          Integral { [ i[] * OSRC_Aj[]{h, NbrPade, Pi/4} / k[] *
              Dof{d phi~{h}}, {d u} ]; In Sigma; Jacobian Sur; Integration I; }
          Integral { [ -Dof{u}, {phi~{h}} ]; In Sigma; Jacobian Sur;
            Integration I; }
          Integral { [ -OSRC_Bj[]{h, NbrPade, Pi/4} / k[]^2 *
              Dof{d phi~{h}}, {d phi~{h}} ]; In Sigma; Jacobian Sur;
            Integration I; }
          Integral { [ Dof{phi~{h}}, {phi~{h}} ]; In Sigma; Jacobian Sur;
            Integration I; }
        EndFor
      EndIf
    }
  }
}

Resolution {
  { Name R;
    System { { Name A; NameOfFormulation F; Type Complex; } }
    Operation {
      For s In {1:NbrSources}
        Evaluate[ $source = s ];
        GenerateListOfRHS[A, Region[{Domain, Boundary}], NbrSources];
      EndFor
      Generate[A];
      SolveListOfRHS[A];
      // the solutions of the list, by their step (from 0)
      For s In {1:NbrSources}
        PostOperation[Norm~{s}];
      EndFor
      For s In {1:NbrSources}
        Evaluate[ $source = s ];
        GenerateRHS[A];
        If(s == 1)
          Solve[A];
        Else
          SolveAgain[A];
        EndIf
        PostOperation[Check];
        Print[{s, $list~{s}, $check}, Format "source %g: norm %.10g, alone %.10g"];
        Test[ Abs[$list~{s} - $check] > Tol * $check || $check < 1e-12 ] {
          Error["SolveListOfRHS and Solve do not agree"];
        }
      EndFor
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      // (weighted, so that it tells the sources apart)
      { Name norm; Value { Integral { [ (1 + X[] + 2 * Y[]) * SquNorm[{u}] ];
        In Domain; Jacobian Vol; Integration I; } } }
    }
  }
}

PostOperation {
  For s In {1:NbrSources}
    { Name Norm~{s}; NameOfPostProcessing P;
      Operation {
        Print[ norm[Domain], OnGlobal, Format Table, TimeStep s - 1,
          StoreInVariable $list~{s},
          File Sprintf["solve_list_of_rhs_%g.txt", s] ];
      }
    }
  EndFor
  { Name Check; NameOfPostProcessing P;
    Operation {
      Print[ norm[Domain], OnGlobal, Format Table, LastTimeStepOnly,
        StoreInVariable $check, File "" ];
    }
  }
}
