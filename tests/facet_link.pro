/* A Link constraint on facet functions (BF_Facet): the orientation of the
   facets. On the cube of facet_link.geo, periodic along x:

   gmsh facet_link.geo -3
   getdp facet_link.pro -solve Project -pos Check

   A field that is periodic along x is projected on the facet functions, with
   the fluxes through the facets at x = 1 linked to those through the facets
   at x = 0. The flux of a facet function is counted along the positive
   orientation of its facet, which follows from the numbers of its nodes: a
   facet and its master facet do not always have the same one, and their
   fluxes are then opposite (the orientation was ignored: the error of the
   projection depended on the numbers of the nodes, and was up to twice that
   of the projection without the link). */

DefineConstant[ Link = 1 ];

Group {
  Omega = Region[1];
  Master = Region[10];
  Slave = Region[11];
}

Function {
  f[] = Vector[1 + Sin[2 * Pi * Y[]], 0.3, 0.5];
}

Constraint {
  { Name Periodic;
    Case {
      If(Link)
        { Region Slave; Type Link; RegionRef Master; Coefficient 1;
          Function Vector[X[] - 1, Y[], Z[]]; }
      EndIf
    }
  }
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Vol; } } }
}

Integration {
  { Name Int;
    Case { { Type Gauss; Case { { GeoElement Tetrahedron; NumberOfPoints 5; } } } }
  }
}

FunctionSpace {
  { Name Hdiv; Type Form2;
    BasisFunction {
      { Name s; NameOfCoef b; Function BF_Facet;
        Support Omega; Entity FacetsOf[All]; }
    }
    Constraint {
      { NameOfCoef b; EntityType FacetsOf; NameOfConstraint Periodic; }
    }
  }
}

Formulation {
  { Name Project; Type FemEquation;
    Quantity { { Name b; Type Local; NameOfSpace Hdiv; } }
    Equation {
      Integral { [ Dof{b}, {b} ]; In Omega; Jacobian Vol; Integration Int; }
      Integral { [ -f[], {b} ]; In Omega; Jacobian Vol; Integration Int; }
    }
  }
}

Resolution {
  { Name Project;
    System { { Name A; NameOfFormulation Project; } }
    Operation { Generate[A]; Solve[A]; SaveSolution[A]; }
  }
}

PostProcessing {
  { Name Check; NameOfFormulation Project;
    Quantity {
      { Name error; Value { Integral { [ SquNorm[{b} - f[]] ]; In Omega;
            Jacobian Vol; Integration Int; } } }
      { Name flux; Value { Integral { [ CompX[{b}] ]; In Omega;
            Jacobian Vol; Integration Int; } } }
    }
  }
}

PostOperation {
  { Name Check; NameOfPostProcessing Check;
    Operation {
      Print[ error[Omega], OnGlobal, Format Table, File "error.txt" ];
      Print[ flux[Omega], OnGlobal, Format Table, File "flux.txt" ];
    }
  }
}
