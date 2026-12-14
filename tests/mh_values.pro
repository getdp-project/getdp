/* Values and functions at several frequencies (multi-harmonic), on the mesh
   of line_search.geo:

   getdp mh_values.pro -msh line_search.msh -solve R

   With 3 frequencies, each quantity printed in mh_values.txt must have, for
   each frequency, the value given in its comment (real part, imaginary part):

   - comparison and logical operators: a real 0 or 1 at every frequency, like
     a real constant (the other harmonics of the left operand did remain, and
     equal vectors were not equal);
   - real functions (Fabs, Min, Atan2, InterpolationLinear, UnitVectorX,
     ...): their value at every frequency, like a real constant (they were zero
     or wrong from the second frequency on);
   - the inverse of a tensor at each frequency (from the second frequency on,
     it was not computed);
   - Complex[] with fewer values than harmonics: the others are zero (it read
     past its values);
   - AssDiag[]: a unit diagonal at every frequency, so that u is the
     right-hand side (singular matrix from the second frequency on). */

Group {
  Loop = Region[{100}]; // (not in the mesh)
  L = Region[{1}];
}

Function {
  Frequencies() = {50, 100, 150};
  T[] = Complex[Tensor[2, 1, 0, 0, 3, 1, 1, 0, 2], Tensor[0, 1, 0, 0, 0, 0, 0, 0, 1],
                Tensor[1, 2, 0, 0, 1, 3, 1, 0, 4], Tensor[1, 0, 0, 0, 2, 0, 0, 0, 0],
                Tensor[5, 0, 1, 2, 3, 0, 0, 1, 2], Tensor[0, 0, 0, 1, 0, 0, 0, 0, 3]];
}

Jacobian {
  { Name J; Case { { Region All; Jacobian Lin; } } }
}

Integration {
  { Name I; Case { { Type Gauss; Case { { GeoElement Line; NumberOfPoints 2; } } } } }
}

FunctionSpace {
  { Name Hi; Type Scalar;
    BasisFunction {
      { Name s; NameOfCoef ii; Function BF_Region; Support Loop; Entity Loop; }
    }
    GlobalQuantity { { Name I; Type AliasOf; NameOfCoef ii; } }
  }
  { Name H; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node; Support L; Entity NodesOf[All]; }
    }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name I; Type Global; NameOfSpace Hi [I]; } }
    Equation {
      GlobalTerm { [ Dof{I}, {I} ]; In Loop; }
      GlobalTerm { [ -1, {I} ]; In Loop; }
    }
  }
  { Name FD; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Galerkin { [ AssDiag[] * Dof{u}, {u} ]; In L; Jacobian J; Integration I; }
      // (the right-hand side of a node inside L is the mesh size, 0.1)
      Galerkin { [ -Complex[1, 0, 2, 0, 3, 0], {u} ];
        In L; Jacobian J; Integration I; }
    }
  }
}

Resolution {
  { Name R;
    System {
      { Name A; NameOfFormulation F; Type Complex; Frequency Frequencies(); }
      { Name B; NameOfFormulation FD; Type Complex; Frequency Frequencies(); }
    }
    Operation {
      Generate[A]; Solve[A];
      Generate[B]; Solve[B];
      PostOperation[P]; PostOperation[PD];
    }
  }
}

PostProcessing {
  { Name F; NameOfFormulation F;
    Quantity {
      // (1, 0) at every frequency
      { Name greater; Value { Term { [ Complex[2, 5, 3, 7, 0, 1] > 1 ]; In Loop; } } }
      { Name not; Value { Term { [ !Complex[0, 0, 3, 0, 1, 0] ]; In Loop; } } }
      { Name and; Value { Term { [ Complex[1, 2, 0, 0, 0, 0] && 1 ]; In Loop; } } }
      { Name equal; Value { Term { [ Complex[2, 0, 3, 0, 1, 0] ==
                                     Complex[2, 0, 3, 0, 1, 0] ]; In Loop; } } }
      { Name equalVec; Value { Term { [ Vector[2, 2, 3] == Vector[2, 2, 3] ];
                                      In Loop; } } }
      { Name unit; Value { Term { [ CompX[UnitVectorX[]] ]; In Loop; } } }
      // (0, 0) at every frequency
      { Name differentVec; Value { Term { [ Vector[2, 2, 3] != Vector[2, 2, 3] ];
                                          In Loop; } } }
      // (2, 0) at every frequency
      { Name fabs; Value { Term { [ Fabs[-2] ]; In Loop; } } }
      { Name min; Value { Term { [ Min[2, 3] ]; In Loop; } } }
      { Name interp; Value { Term { [ InterpolationLinear[1.5]{1, 1, 2, 3} ];
                                    In Loop; } } }
      { Name atan2; Value { Term { [ 8 / Pi * Atan2[1, 1] ]; In Loop; } } }
      // (0.5, 0), (0.25, 0), (0.5, -0.5)
      { Name inv; Value { Term { [ CompXX[Inv[Complex[
        Tensor[2, 0, 0, 0, 2, 0, 0, 0, 2], Tensor[0, 0, 0, 0, 0, 0, 0, 0, 0],
        Tensor[4, 0, 0, 0, 4, 0, 0, 0, 4], Tensor[0, 0, 0, 0, 0, 0, 0, 0, 0],
        Tensor[1, 0, 0, 0, 1, 0, 0, 0, 1], Tensor[1, 0, 0, 0, 1, 0, 0, 0, 1]]]] ];
        In Loop; } } }
      { Name invSym; Value { Term { [ CompXX[Inv[Complex[
        TensorSym[2, 0, 0, 2, 0, 2], TensorSym[0, 0, 0, 0, 0, 0],
        TensorSym[4, 0, 0, 4, 0, 4], TensorSym[0, 0, 0, 0, 0, 0],
        TensorSym[1, 0, 0, 1, 0, 1], TensorSym[1, 0, 0, 1, 0, 1]]]] ];
        In Loop; } } }
      // a tensor that is not diagonal, times its inverse: (1, 0) at every
      // frequency
      { Name invFull; Value { Term { [ CompXX[Inv[T[]] * T[]] ]; In Loop; } } }
      // the inverse of j times the unit tensor (a determinant without real
      // part): (0, -1), (0, -0.5), (0, -0.25)
      { Name invImag; Value { Term { [ CompXX[Inv[Complex[
        Tensor[0, 0, 0, 0, 0, 0, 0, 0, 0], Tensor[1, 0, 0, 0, 1, 0, 0, 0, 1],
        Tensor[0, 0, 0, 0, 0, 0, 0, 0, 0], Tensor[2, 0, 0, 0, 2, 0, 0, 0, 2],
        Tensor[0, 0, 0, 0, 0, 0, 0, 0, 0], Tensor[4, 0, 0, 0, 4, 0, 0, 0, 4]]]] ];
        In Loop; } } }
      // (1, 2), (0, 0), (0, 0)
      { Name complexPara; Value { Term { [ Complex[]{1, 2} ]; In Loop; } } }
      { Name complexArg; Value { Term { [ Complex[1, 2] ]; In Loop; } } }
    }
  }
  { Name FD; NameOfFormulation FD;
    Quantity {
      // (0.1, 0), (0.2, 0), (0.3, 0)
      { Name u; Value { Term { [ {u} ]; In L; Jacobian J; } } }
    }
  }
}

PostOperation {
  { Name P; NameOfPostProcessing F;
    Operation {
      Print[ greater, OnRegion Loop, Format Table, File "mh_values.txt" ];
      Print[ not, OnRegion Loop, Format Table, File >> "mh_values.txt" ];
      Print[ and, OnRegion Loop, Format Table, File >> "mh_values.txt" ];
      Print[ equal, OnRegion Loop, Format Table, File >> "mh_values.txt" ];
      Print[ equalVec, OnRegion Loop, Format Table, File >> "mh_values.txt" ];
      Print[ unit, OnRegion Loop, Format Table, File >> "mh_values.txt" ];
      Print[ differentVec, OnRegion Loop, Format Table, File >> "mh_values.txt" ];
      Print[ atan2, OnRegion Loop, Format Table, File >> "mh_values.txt" ];
      Print[ invFull, OnRegion Loop, Format Table, File >> "mh_values.txt" ];
      Print[ invImag, OnRegion Loop, Format Table, File >> "mh_values.txt" ];
      Print[ fabs, OnRegion Loop, Format Table, File >> "mh_values.txt" ];
      Print[ min, OnRegion Loop, Format Table, File >> "mh_values.txt" ];
      Print[ interp, OnRegion Loop, Format Table, File >> "mh_values.txt" ];
      Print[ inv, OnRegion Loop, Format Table, File >> "mh_values.txt" ];
      Print[ invSym, OnRegion Loop, Format Table, File >> "mh_values.txt" ];
      Print[ complexPara, OnRegion Loop, Format Table, File >> "mh_values.txt" ];
      Print[ complexArg, OnRegion Loop, Format Table, File >> "mh_values.txt" ];
    }
  }
  { Name PD; NameOfPostProcessing FD;
    Operation {
      Print[ u, OnPoint {0.5, 0, 0}, Format Table, File >> "mh_values.txt" ];
    }
  }
}
