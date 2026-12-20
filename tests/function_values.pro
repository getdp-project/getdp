/* Values of functions in a complex system, on the mesh of time_schemes.geo:

   gmsh time_schemes.geo -1
   getdp function_values.pro -msh time_schemes.msh -solve Check

   - the product of a symmetric tensor by a tensor is that of the same tensors
     both given in full (two rows of the product were wrong in complex
     arithmetic);
   - a function that returns a real value has no imaginary part left from the
     previous evaluation (FoilWindingPolynomialBF kept that of the value
     printed before it);
   - dInterpolationTrilinear is the derivative of InterpolationTrilinear (its
     interval along z was searched with the index of the one along y). */

Group {
  Domain = Region[{1, 2}];
}

Function {
  S[] = TensorSym[1, 2, 3, 4, 5, 6];
  Sfull[] = Tensor[1, 2, 3, 2, 4, 5, 3, 5, 6];
  T[] = Tensor[1, 2, 3, 4, 5, 6, 7, 8, 10] * Complex[1, 0.5];
  // v = 2 x + 3 y + 0.1 z + x y on the grid x = {0, 1}, y = {0, 1, 2},
  // z = {0, 10, 20}
  dv[] = dInterpolationTrilinear[0.5, 1.5, 5]{2, 3, 3, 0, 1, 0, 1, 2, 0, 10, 20,
    0, 2, 3, 6, 6, 10, 1, 3, 4, 7, 7, 11, 2, 4, 5, 8, 8, 12};
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Lin; } } }
}

Integration {
  { Name Int;
    Case { { Type Gauss; Case { { GeoElement Line; NumberOfPoints 2; } } } }
  }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name s; NameOfCoef u; Function BF_Node;
        Support Domain; Entity NodesOf[All]; }
    }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Domain; Jacobian Vol; Integration Int; }
      Integral { [ -Complex[2, 3], {u} ]; In Domain; Jacobian Vol;
        Integration Int; }
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name complex; Value { Term { [ Complex[7, 8] ]; In Domain;
            Jacobian Vol; } } }
      { Name product; Value { Term { [ S[] * T[] ]; In Domain;
            Jacobian Vol; } } }
      { Name productError; Value { Term { [
              Norm[(S[] * T[] - Sfull[] * T[]) * Vector[1, 0.3, 0.7]] ];
            In Domain; Jacobian Vol; } } }
      { Name foil; Value { Term { [ FoilWindingPolynomialBF[]{2, 0, 1, 0} ];
            In Domain; Jacobian Vol; } } }
      { Name foilImaginary; Value { Term { [
              Im[FoilWindingPolynomialBF[]{2, 0, 1, 0}] ];
            In Domain; Jacobian Vol; } } }
      { Name derivativeError; Value { Term { [
              Norm[dv[] - Vector[3.5, 3.5, 0.1]] ];
            In Domain; Jacobian Vol; } } }
    }
  }
}

PostOperation {
  { Name Values; NameOfPostProcessing P;
    Operation {
      Print[ product, OnPoint {0.5, 0, 0}, Format Table, File "product.txt" ];
      Print[ productError, OnPoint {0.5, 0, 0}, Format Table,
        StoreInVariable $productError, File "product_error.txt" ];
      Print[ complex, OnPoint {0.5, 0, 0}, Format Table, File "complex.txt" ];
      Print[ foil, OnPoint {0.5, 0, 0}, Format Table, File "foil.txt" ];
      Print[ complex, OnPoint {0.5, 0, 0}, Format Table, File "complex.txt" ];
      Print[ foilImaginary, OnPoint {0.5, 0, 0}, Format Table,
        StoreInVariable $foilImaginary, File "foil_imaginary.txt" ];
      Print[ derivativeError, OnPoint {0.5, 0, 0}, Format Table,
        StoreInVariable $derivativeError, File "derivative_error.txt" ];
    }
  }
}

Resolution {
  { Name Check;
    System { { Name A; NameOfFormulation F; Type Complex; Frequency 1; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      PostOperation[Values];
      Test[$productError > 1e-12] {
        Error["Wrong product of a symmetric tensor by a tensor"];
      }
      Test[Fabs[$foilImaginary] > 1e-12] {
        Error["Imaginary part left in the value of a real function"];
      }
      Test[$derivativeError > 1e-12] {
        Error["Wrong derivative of the trilinear interpolation"];
      }
    }
  }
}
