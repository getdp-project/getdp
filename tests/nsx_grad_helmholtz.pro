/* NSxGradHelmholtz, the derivative of the Green function along the normal of
   the source element, at the source point, on the mesh of
   nsx_grad_helmholtz.geo:

   getdp nsx_grad_helmholtz.pro -msh nsx_grad_helmholtz.msh -solve R
   getdp nsx_grad_helmholtz.pro -msh nsx_grad_helmholtz.msh -solve R \
     -setnumber Dim 2

   Unit density on the triangle (3D) or the line (2D), k = 2; the reference
   values (real and imaginary parts at two points) are computed with 400 x 400
   Gauss points in Python (SciPy): getdp stops with an error if they differ by
   more than 1e-6. */

DefineConstant[ Dim = 3 ];

Group {
  If(Dim == 3)
    Src = Region[1]; Pa = Region[11]; Pb = Region[12];
  Else
    Src = Region[2]; Pa = Region[21]; Pb = Region[22];
  EndIf
}

Function {
  k = 2;
  If(Dim == 3)
    ref() = {0.17699629189812627, -0.03775261029785664,
             -0.007746906065410931, -0.02497733204005247};
  Else
    ref() = {-0.29228659962965153, 0.20963838805299295,
             0.10420420545838553, 0.032653051210033965};
  EndIf
}

Jacobian {
  { Name J; Case { { Region Region[1]; Jacobian Sur; }
      { Region All; Jacobian Lin; } } }
}

Integration {
  { Name I; Case { { Type Gauss; Case { { GeoElement Line; NumberOfPoints 4; }
          { GeoElement Triangle; NumberOfPoints 4; }
          { GeoElement Point; NumberOfPoints 1; } } } } }
  { Name IS; Case { { Type GaussLegendre; Case {
          { GeoElement Line; NumberOfPoints 40; }
          { GeoElement Triangle; NumberOfPoints 1600; } } } } }
}

FunctionSpace {
  { Name Q; Type Form3;
    BasisFunction {
      { Name s; NameOfCoef q; Function BF_Volume; Support Src;
        Entity VolumesOf[All]; }
    }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity {
      { Name q; Type Local; NameOfSpace Q; }
      { Name G; Type Integral; [ NSxGradHelmholtz[]{Dim, k} * Dof{q} ];
        In Src; Jacobian J; Integration IS; }
    }
    Equation {
      Integral { [ Dof{q}, {q} ]; In Src; Jacobian J; Integration I; }
      Integral { [ -1, {q} ]; In Src; Jacobian J; Integration I; }
    }
  }
}

Resolution {
  { Name R; System { { Name A; NameOfFormulation F; Type Complex; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A]; PostOperation[P];
      Print[{#1, #2, #3, #4}, Format "%.12g %.12g, %.12g %.12g"];
      Test[Fabs[#1 - ref(0)] > 1e-6 || Fabs[#2 - ref(1)] > 1e-6 ||
           Fabs[#3 - ref(2)] > 1e-6 || Fabs[#4 - ref(3)] > 1e-6] {
        Error["Wrong NSxGradHelmholtz"];
      }
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name re; Value { Local { [ Re[{G}] ]; In Region[{Pa, Pb}]; Jacobian J; } } }
      { Name im; Value { Local { [ Im[{G}] ]; In Region[{Pa, Pb}]; Jacobian J; } } }
    }
  }
}

PostOperation {
  { Name P; NameOfPostProcessing P;
    Operation {
      Print[ re, OnElementsOf Pa, Format Table, File "g.txt", StoreMinInRegister 1 ];
      Print[ im, OnElementsOf Pa, Format Table, File >> "g.txt", StoreMinInRegister 2 ];
      Print[ re, OnElementsOf Pb, Format Table, File >> "g.txt", StoreMinInRegister 3 ];
      Print[ im, OnElementsOf Pb, Format Table, File >> "g.txt", StoreMinInRegister 4 ];
    }
  }
}
