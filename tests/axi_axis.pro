/* Axisymmetric Jacobians evaluated on or near the axis (axi_axis.geo):

   getdp axi_axis.pro -solve R
   getdp axi_axis.pro -setnumber Shape 1 -solve R

   Shape 0: a Form1P field (a_phi, with BF_PerpendicularEdge) on a line of
   the boundary that touches the axis, with SurAxi. The transformation of the
   field divides by the radius, which SurAxi gave as 0 at the node on the
   axis, hence NaN; it is now the mean radius of the element there, as with
   VolAxi. The projection of a_phi = 1 has the coefficients r at the nodes:
   on the side y = 0 it is 1 at all the nodes of the lines, but 0 at the node
   on the axis (where its coefficient is 0), in axi_axis_0.txt.

   Shape 1: VolAxiSqu on an 8-node quadrangle that is not a rectangle. Its
   functions do not interpolate r^2 exactly, and the interpolation is negative
   at the integration points near the axis: its square root was NaN. The
   integral of 1 over the trapezoid (0,0), (1,0), (3,1), (0,1) is that of
   (1 + 2 y)^2 / 2 for y in [0, 1], i.e. 13/6; getdp stops with an error if it
   is wrong. */

DefineConstant[ Shape = 0 ];

Group {
  Domain = Region[1];
  Bottom = Region[10];
}

Jacobian {
  If(Shape == 0)
    { Name J; Case { { Region Domain; Jacobian VolAxi; }
        { Region Bottom; Jacobian SurAxi; } } }
  Else
    { Name J; Case { { Region All; Jacobian VolAxiSqu; } } }
  EndIf
}

Integration {
  { Name I; Case { { Type Gauss; Case {
          { GeoElement Triangle; NumberOfPoints 4; }
          { GeoElement Quadrangle2_8N; NumberOfPoints 4; } } } } }
}

FunctionSpace {
  { Name H; Type Form1P;
    BasisFunction {
      { Name se; NameOfCoef ae; Function BF_PerpendicularEdge;
        Support Region[{Domain, Bottom}]; Entity NodesOf[All]; }
    }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name a; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{a}, {a} ]; In Domain; Jacobian J; Integration I; }
      Integral { [ -Vector[0, 0, 1], {a} ]; In Domain; Jacobian J;
        Integration I; }
    }
  }
}

Resolution {
  { Name R; System { { Name A; NameOfFormulation F; } }
    Operation {
      If(Shape == 0)
        Generate[A]; Solve[A]; SaveSolution[A];
        PostOperation[Field];
      Else
        InitSolution[A]; SaveSolution[A];
        PostOperation[Measure];
        // (written so that NaN is an error too)
        Test[!(Fabs[#1 - 13/6] < 1e-10)] {
          Error["Wrong integral with VolAxiSqu"];
        }
      EndIf
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name a; Value { Term { [ CompZ[{a}] ]; In Bottom; Jacobian J; } } }
      { Name measure; Value { Integral { [ 1 ]; In Domain; Jacobian J;
            Integration I; } } }
    }
  }
}

PostOperation {
  { Name Field; NameOfPostProcessing P;
    Operation {
      Print[ a, OnElementsOf Bottom, Format Table, File "axi_axis_0.txt" ];
    }
  }
  { Name Measure; NameOfPostProcessing P;
    Operation {
      Print[ measure[Domain], OnGlobal, Format Table, File "axi_axis_1.txt",
        StoreInRegister 1 ];
    }
  }
}
