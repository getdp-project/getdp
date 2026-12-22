/* Magnetostatics without gauge in the unit cube, with a current that crosses
   the boundaries where n x a = 0, solved with -getdp_solver auto (hypre's AMS)
   and compared with the exact solution: the right-hand side, which is not
   orthogonal to the kernel of the matrix (the source is integrated with a
   single point, on purpose), must only lose its part on
   this kernel, and not its part on the gradients of the nodes of these
   boundaries (see _getKernelGradients in LinAlg_PETSC_AMS.cpp).

   Separate = 0: n x a = 0 on the whole boundary,
     a = [ sin(pi y) sin(pi z), sin(pi z) sin(pi x), sin(pi x) sin(pi y) ];
   Separate = 1: n x a = 0 on the two planes z = 0 and z = 1 only (the gradient
   of a potential equal to 1 on one of them is also in the kernel), and
   n x h = 0 on the sides,
     a = [ 0, 0, cos(pi x) cos(pi y) ].
   In both cases j = curl curl a = 2 pi^2 a. The relative error of b = curl a is
   written in error.txt: it is halved when N is doubled.

   getdp ams_boundary.pro -msh ams_boundary.msh -solve MagSta
     -getdp_solver auto */

DefineConstant[ Separate = 0 ];

Group {
  Domain = Region[1];
  If(Separate)
    Boundary = Region[2];
  Else
    Boundary = Region[{2, 3}];
  EndIf
}

Function {
  sx[] = Sin[Pi * X[]]; sy[] = Sin[Pi * Y[]]; sz[] = Sin[Pi * Z[]];
  cx[] = Cos[Pi * X[]]; cy[] = Cos[Pi * Y[]]; cz[] = Cos[Pi * Z[]];
  If(Separate)
    j[] = 2 * Pi^2 * Vector[ 0, 0, cx[] * cy[] ];
    bex[] = Pi * Vector[ -cx[] * sy[], sx[] * cy[], 0 ];
  Else
    j[] = 2 * Pi^2 * Vector[ sy[] * sz[], sz[] * sx[], sx[] * sy[] ];
    bex[] = Pi * Vector[ sx[] * (cy[] - cz[]), sy[] * (cz[] - cx[]),
                         sz[] * (cx[] - cy[]) ];
  EndIf
}

Constraint {
  { Name A; Case { { Region Boundary; Value 0; } } }
}

FunctionSpace {
  { Name Hcurl; Type Form1;
    BasisFunction {
      { Name se; NameOfCoef ae; Function BF_Edge;
        Support Region[{Domain, Boundary}]; Entity EdgesOf[All]; }
    }
    Constraint {
      { NameOfCoef ae; EntityType EdgesOf; NameOfConstraint A; }
    }
  }
}

Integration {
  { Name OnePoint;
    Case { { Type Gauss; Case {
      { GeoElement Tetrahedron; NumberOfPoints 1; } } } } }
}

Formulation {
  { Name MagSta; Type FemEquation;
    Quantity {
      { Name a; Type Local; NameOfSpace Hcurl; }
    }
    Equation {
      Integral { [ Dof{d a}, {d a} ]; In Domain; }
      Integral { [ -j[], {a} ]; In Domain; Integration OnePoint; }
    }
  }
}

Resolution {
  { Name MagSta;
    System { { Name A; NameOfFormulation MagSta; } }
    Operation { Generate[A]; Solve[A]; PostOperation[Exact]; }
  }
}

PostProcessing {
  { Name MagSta; NameOfFormulation MagSta;
    Quantity {
      { Name e2; Value { Integral { [ SquNorm[{d a} - bex[]] ]; In Domain;
        Integration Auto{2}; } } }
      { Name b2; Value { Integral { [ SquNorm[bex[]] ]; In Domain;
        Integration Auto{2}; } } }
    }
  }
}

PostOperation {
  { Name Exact; NameOfPostProcessing MagSta;
    Operation {
      Print[ e2[Domain], OnGlobal, Format Table, StoreInVariable $e2 ];
      Print[ b2[Domain], OnGlobal, Format Table, StoreInVariable $b2 ];
      Print[ {Sqrt[$e2 / $b2]}, Format "%.8g", File "error.txt" ];
    }
  }
}
