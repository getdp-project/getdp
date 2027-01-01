/* Quadratures given by their degree instead of their number of points, on the
   tetrahedra, hexahedra, triangles and quadrangles of integration_degree.geo:

   getdp integration_degree.pro -msh integration_degree.msh -solve R

   - "Integration Degree{n}" in a term, without Integration object;
   - "Degree n" in a case of an Integration object, for the elements of all
     types: the rule with the fewest points (Type Gauss) or the product of
     Gauss-Legendre rules (Type GaussLegendre);
   - "Degree n" instead of "NumberOfPoints" for a GeoElement.

   Each one must integrate exactly x^n + x^i y^j z^k with i + j + k = n, for
   n = 1 to 10 (the degree is the total degree on the tetrahedra and the
   triangles, and the degree in each variable on the hexahedra and the
   quadrangles; with -v 6 the quadratures are reported). A projection of x + 2 y + 3 z on the nodal functions
   checks the terms of a formulation: getdp stops with an error if a result
   is off by more than 1e-10 (relative). */

Group {
  Tet = Region[1];
  Hex = Region[2];
  Tri = Region[3];
  Qua = Region[4];
  Vol = Region[{Tet, Hex}];
  Sur = Region[{Tri, Qua}];
}

N = 10;

Function {
  f[] = X[] + 2 * Y[] + 3 * Z[];
  For n In {1:N}
    k~{n} = Floor[n / 3];
    j~{n} = Floor[(n - k~{n}) / 2];
    i~{n} = n - j~{n} - k~{n};
    m~{n}[] = X[]^n + X[]^i~{n} * Y[]^j~{n} * Z[]^k~{n};
    // its integrals on the unit cubes 0 < x < 1 and 2 < x < 3, and on their
    // faces z = 1
    mTet~{n} = 1 / (n + 1) + 1 / ((i~{n} + 1) * (j~{n} + 1) * (k~{n} + 1));
    mHex~{n} = (3^(n + 1) - 2^(n + 1)) / (n + 1) +
      (3^(i~{n} + 1) - 2^(i~{n} + 1)) / ((i~{n} + 1) * (j~{n} + 1) * (k~{n} + 1));
    mTri~{n} = 1 / (n + 1) + 1 / ((i~{n} + 1) * (j~{n} + 1));
    mQua~{n} = (3^(n + 1) - 2^(n + 1)) / (n + 1) +
      (3^(i~{n} + 1) - 2^(i~{n} + 1)) / ((i~{n} + 1) * (j~{n} + 1));
  EndFor
}

Integration {
  For n In {1:N}
    { Name G~{n}; Case { { Type Gauss; Degree n; } } }
    { Name L~{n}; Case { { Type GaussLegendre; Degree n; } } }
    { Name E~{n}; Case { { Type Gauss; Case {
            { GeoElement Tetrahedron; Degree n; }
            { GeoElement Hexahedron; Degree n; }
            { GeoElement Triangle; Degree n; }
            { GeoElement Quadrangle; Degree n; } } } } }
  EndFor
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node; Support Vol;
        Entity NodesOf[All]; }
    }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      // (the degree 2 on the tetrahedra is the degree 2 in each variable on
      // the hexahedra, which is the one of their nodal functions squared)
      Integral { [ Dof{u}, {u} ]; In Vol; Integration Degree{2}; }
      Integral { [ -f[], {u} ]; In Vol; Integration Degree{2}; }
    }
  }
}

Resolution {
  { Name R; System { { Name A; NameOfFormulation F; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      DeleteFile["integration_degree.txt"];
      PostOperation[Check];
      Test[$e > 1e-20] {
        Error["Wrong projection with Integration Degree{2}"];
      }
      For n In {1:N}
        Test[Fabs[$dTet~{n} / mTet~{n} - 1] > 1e-10 ||
             Fabs[$dHex~{n} / mHex~{n} - 1] > 1e-10 ||
             Fabs[$dTri~{n} / mTri~{n} - 1] > 1e-10 ||
             Fabs[$dQua~{n} / mQua~{n} - 1] > 1e-10] {
          Error[Sprintf["Wrong integral with Integration Degree{%g}", n]];
        }
        Test[Fabs[$gTet~{n} / mTet~{n} - 1] > 1e-10 ||
             Fabs[$gHex~{n} / mHex~{n} - 1] > 1e-10 ||
             Fabs[$gTri~{n} / mTri~{n} - 1] > 1e-10 ||
             Fabs[$gQua~{n} / mQua~{n} - 1] > 1e-10] {
          Error[Sprintf["Wrong integral with Type Gauss; Degree %g", n]];
        }
        Test[Fabs[$lTet~{n} / mTet~{n} - 1] > 1e-10 ||
             Fabs[$lHex~{n} / mHex~{n} - 1] > 1e-10 ||
             Fabs[$lTri~{n} / mTri~{n} - 1] > 1e-10 ||
             Fabs[$lQua~{n} / mQua~{n} - 1] > 1e-10] {
          Error[Sprintf["Wrong integral with Type GaussLegendre; Degree %g", n]];
        }
        Test[Fabs[$eTet~{n} / mTet~{n} - 1] > 1e-10 ||
             Fabs[$eHex~{n} / mHex~{n} - 1] > 1e-10 ||
             Fabs[$eTri~{n} / mTri~{n} - 1] > 1e-10 ||
             Fabs[$eQua~{n} / mQua~{n} - 1] > 1e-10] {
          Error[Sprintf["Wrong integral with GeoElement and Degree %g", n]];
        }
      EndFor
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name e; Value { Integral { [ ({u} - f[])^2 ]; In Vol; } } }
      For n In {1:N}
        { Name d~{n}; Value {
            Integral { [ m~{n}[] ]; In Vol; Integration Degree{n}; }
            Integral { [ m~{n}[] ]; In Sur; Integration Degree{n}; } } }
        { Name g~{n}; Value {
            Integral { [ m~{n}[] ]; In Vol; Integration G~{n}; }
            Integral { [ m~{n}[] ]; In Sur; Integration G~{n}; } } }
        { Name l~{n}; Value {
            Integral { [ m~{n}[] ]; In Vol; Integration L~{n}; }
            Integral { [ m~{n}[] ]; In Sur; Integration L~{n}; } } }
        { Name e~{n}; Value {
            Integral { [ m~{n}[] ]; In Vol; Integration E~{n}; }
            Integral { [ m~{n}[] ]; In Sur; Integration E~{n}; } } }
      EndFor
    }
  }
}

PostOperation {
  { Name Check; NameOfPostProcessing P; Format Table;
    Operation {
      // (not in the file: it is zero to round-off)
      Print[ e[Vol], OnGlobal, StoreInVariable $e ];
      For n In {1:N}
        Print[ d~{n}[Tet], OnGlobal, StoreInVariable $dTet~{n}, File > "integration_degree.txt" ];
        Print[ d~{n}[Hex], OnGlobal, StoreInVariable $dHex~{n}, File > "integration_degree.txt" ];
        Print[ d~{n}[Tri], OnGlobal, StoreInVariable $dTri~{n}, File > "integration_degree.txt" ];
        Print[ d~{n}[Qua], OnGlobal, StoreInVariable $dQua~{n}, File > "integration_degree.txt" ];
        Print[ g~{n}[Tet], OnGlobal, StoreInVariable $gTet~{n}, File > "integration_degree.txt" ];
        Print[ g~{n}[Hex], OnGlobal, StoreInVariable $gHex~{n}, File > "integration_degree.txt" ];
        Print[ g~{n}[Tri], OnGlobal, StoreInVariable $gTri~{n}, File > "integration_degree.txt" ];
        Print[ g~{n}[Qua], OnGlobal, StoreInVariable $gQua~{n}, File > "integration_degree.txt" ];
        Print[ l~{n}[Tet], OnGlobal, StoreInVariable $lTet~{n}, File > "integration_degree.txt" ];
        Print[ l~{n}[Hex], OnGlobal, StoreInVariable $lHex~{n}, File > "integration_degree.txt" ];
        Print[ l~{n}[Tri], OnGlobal, StoreInVariable $lTri~{n}, File > "integration_degree.txt" ];
        Print[ l~{n}[Qua], OnGlobal, StoreInVariable $lQua~{n}, File > "integration_degree.txt" ];
        Print[ e~{n}[Tet], OnGlobal, StoreInVariable $eTet~{n}, File > "integration_degree.txt" ];
        Print[ e~{n}[Hex], OnGlobal, StoreInVariable $eHex~{n}, File > "integration_degree.txt" ];
        Print[ e~{n}[Tri], OnGlobal, StoreInVariable $eTri~{n}, File > "integration_degree.txt" ];
        Print[ e~{n}[Qua], OnGlobal, StoreInVariable $eQua~{n}, File > "integration_degree.txt" ];
      EndFor
    }
  }
}
