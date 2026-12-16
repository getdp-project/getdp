// The integral quantities of a given source, an expression times a kernel,
// are computed from a table of the values of the expression at the points of
// the source (Cal_IntegralQuantityTable.cpp, #241): they must be those computed
// in the general way, with 0 * X[] in the expression (which the table
// does not accept), for BiotSavart[] (cross product, in both orders, and
// product) and Laplace[] (product) of a projected current density (a local
// quantity), in real or complex arithmetic (-setnumber Cplx 1), also after the conductor
// has moved. The field of an integral quantity with Dof (the current density
// as an unknown) must be the same with and without the geometry of the source
// kept from one point to the next (an integration criterion turns it off),
// and its post-processing (with the table, the Dof being its field with the
// solution) that of the general way, also as 2 * Cross[BiotSavart[]{2}, Dof]
// and c * Cross[GradLaplace[]{2}, Dof] (GradLaplace[] is -BiotSavart[]).
// With the gradient of a local quantity in the source, the general way and the
// table must both use the Jacobian of the points of the source: the gradient
// of phi = 2 x + 3 y (exact with first-order functions) gives those of 2.

DefineConstant[ Cplx = 0 ];

Group {
  Cond = Region[1]; Air = Region[2]; Domain = Region[{Cond, Air}];
}

Function {
  c[] = Cplx ? Complex[1, 0.5] : 1;
  // (the same, without the test operator, which the table does not accept)
  c2[] = Complex[1, 0.5 * Cplx];
  js[] = Vector[0, 0, (1 + X[] + 2 * Y[]) * c[]];
  // 0 if the relative (squared) difference is small, 1 if it is not or is NaN
  Bad[] = ($1 <= 1e-20) ? 0 : 1;
}

Constraint { { Name Phi; Case { { Region Cond; Value 2 * X[] + 3 * Y[]; } } } }

Jacobian { { Name Vol; Case { { Region All; Jacobian Vol; } } } }

Integration {
  { Name One; Case { { Type Gauss;
        Case { { GeoElement Triangle; NumberOfPoints 1; } } } } }
  // (for the source: its points are not those of the field)
  { Name Source; Case { { Type Gauss;
        Case { { GeoElement Triangle; NumberOfPoints 3; } } } } }
  // (the same for B_1, and with a criterion for B_2: the geometry of the
  // source is not kept)
  { Name Source_1; Case { { Type Gauss;
        Case { { GeoElement Triangle; NumberOfPoints 3; } } } } }
  { Name Source_2; Criterion 0; Case { { Type Gauss;
        Case { { GeoElement Triangle; NumberOfPoints 3; } } } } }
}

FunctionSpace {
  { Name Phi; Type Form0;
    BasisFunction { { Name sn; NameOfCoef un; Function BF_Node;
        Support Cond; Entity NodesOf[All]; } }
    Constraint { { NameOfCoef un; EntityType NodesOf; NameOfConstraint Phi; } }
  }
  { Name J; Type Vector;
    BasisFunction { { Name sz; NameOfCoef jz; Function BF_VolumeZ;
        Support Cond; Entity VolumesOf[All]; } }
  }
  { Name J2; Type Vector;
    BasisFunction { { Name sz; NameOfCoef jz; Function BF_VolumeZ;
        Support Cond; Entity VolumesOf[All]; } }
  }
  For i In {1:2}
    { Name B~{i}; Type Vector;
      BasisFunction {
        { Name sx; NameOfCoef bx; Function BF_VolumeX;
          Support Domain; Entity VolumesOf[All]; }
        { Name sy; NameOfCoef by; Function BF_VolumeY;
          Support Domain; Entity VolumesOf[All]; }
      }
    }
  EndFor
}

Formulation {
  // the projection of js, and the integral quantities of j
  { Name J; Type FemEquation;
    Quantity {
      { Name j; Type Local; NameOfSpace J; }
      { Name phi; Type Local; NameOfSpace Phi; }
      { Name gT; Type Integral; [ CompX[{d phi}] * Laplace[]{2} ];
        In Cond; Jacobian Vol; Integration Source; }
      { Name gG; Type Integral; [ (CompX[{d phi}] + 0 * X[]) * Laplace[]{2} ];
        In Cond; Jacobian Vol; Integration Source; }
      { Name gE; Type Integral; [ 2 * Laplace[]{2} ];
        In Cond; Jacobian Vol; Integration Source; }
      { Name hT; Type Integral; [ {j} /\ BiotSavart[]{2} ];
        In Cond; Jacobian Vol; Integration Source; }
      { Name hK; Type Integral; [ BiotSavart[]{2} /\ {j} ];
        In Cond; Jacobian Vol; Integration Source; }
      { Name hG; Type Integral; [ ({j} * (1 + 0 * X[])) /\ BiotSavart[]{2} ];
        In Cond; Jacobian Vol; Integration Source; }
      { Name qT; Type Integral; [ 3 * Cross[GradLaplace[]{2}, {j}] ];
        In Cond; Jacobian Vol; Integration Source; }
      If(Cplx)
        // (in the plane: only has a component along z)
        { Name kH; Type Integral; [ GradHelmholtz[]{2, 3} /\ Vector[1, 0, 0] ];
          In Cond; Jacobian Vol; Integration Source; }
      EndIf
      { Name sT; Type Integral; [ CompZ[{j}] * BiotSavart[]{2} ];
        In Cond; Jacobian Vol; Integration Source; }
      { Name sG; Type Integral; [ (CompZ[{j}] + 0 * X[]) * BiotSavart[]{2} ];
        In Cond; Jacobian Vol; Integration Source; }
      { Name aT; Type Integral; [ CompZ[{j}] * Laplace[]{2} ];
        In Cond; Jacobian Vol; Integration Source; }
      { Name aG; Type Integral; [ (CompZ[{j}] + 0 * X[]) * Laplace[]{2} ];
        In Cond; Jacobian Vol; Integration Source; }
    }
    Equation {
      Integral { [ Dof{j}, {j} ]; In Cond; Jacobian Vol; Integration One; }
      Integral { [ -js[], {j} ]; In Cond; Jacobian Vol; Integration One; }
      Integral { [ Dof{phi}, {phi} ]; In Cond; Jacobian Vol;
        Integration One; }
    }
  }
  // the field b of the current density j, both unknowns (integral quantity
  // with Dof), with and without the geometry of the source kept
  For i In {1:2}
    { Name B~{i}; Type FemEquation;
      Quantity {
        { Name j; Type Local; NameOfSpace J2; }
        { Name b; Type Local; NameOfSpace B~{i}; }
        If(i == 1)
          { Name h; Type Integral; [ Dof{j} /\ BiotSavart[]{2} ];
            In Cond; Jacobian Vol; Integration Source_1; }
        Else
          { Name h; Type Integral; [ Dof{j} /\ BiotSavart[]{2} ];
            In Cond; Jacobian Vol; Integration Source_2; }
        EndIf
        // (for the post-processing: in the general way, and another form)
        { Name hX; Type Integral; [ (Dof{j} * (1 + 0 * X[])) /\ BiotSavart[]{2} ];
          In Cond; Jacobian Vol; Integration Source_1; }
        { Name hC; Type Integral; [ 2 * Cross[BiotSavart[]{2}, Dof{j}] ];
          In Cond; Jacobian Vol; Integration Source_1; }
        { Name hL; Type Integral; [ c2[] * Cross[GradLaplace[]{2}, Dof{j}] ];
          In Cond; Jacobian Vol; Integration Source_1; }
      }
      Equation {
        Integral { [ Dof{j}, {j} ]; In Cond; Jacobian Vol; Integration One; }
        Integral { [ -js[], {j} ]; In Cond; Jacobian Vol; Integration One; }
        Integral { [ Dof{b}, {b} ]; In Domain; Jacobian Vol; Integration One; }
        Integral { [ -Dof{h}, {b} ]; In Domain; Jacobian Vol;
          Integration One; }
      }
    }
  EndFor
}

PostProcessing {
  { Name J; NameOfFormulation J; NameOfSystem J;
    Quantity {
      { Name hT; Value { Term { [ {hT} ]; In Domain; Jacobian Vol; } } }
      { Name hG; Value { Term { [ {hG} ]; In Domain; Jacobian Vol; } } }
      // (the differences with the general way, see Bad[])
      { Name dT; Value { Term { [ Bad[SquNorm[{hT} - {hG}] / SquNorm[{hG}]] ];
            In Air; Jacobian Vol; } } }
      { Name dK; Value { Term { [ Bad[SquNorm[{hK} + {hG}] / SquNorm[{hG}]] ];
            In Air; Jacobian Vol; } } }
      { Name dA; Value { Term { [ Bad[SquNorm[{aT} - {aG}] / SquNorm[{aG}]] ];
            In Air; Jacobian Vol; } } }
      { Name dS; Value { Term { [ Bad[SquNorm[{sT} - {sG}] / SquNorm[{sG}]] ];
            In Air; Jacobian Vol; } } }
      If(Cplx)
        { Name dH; Value { Term { [ (SquNorm[CompX[{kH}]] + SquNorm[CompY[{kH}]]
                                     <= 0) ? 0 : 1 ];
              In Air; Jacobian Vol; } } }
      EndIf
      { Name dQ; Value { Term { [ Bad[SquNorm[{qT} - 3 * {hG}] / SquNorm[{hG}]] ];
            In Air; Jacobian Vol; } } }
      { Name dG; Value { Term { [ Bad[(SquNorm[{gT} - {gE}] + SquNorm[{gG} - {gE}])
                                  / SquNorm[{gE}]] ];
            In Air; Jacobian Vol; } } }
    }
  }
  For i In {1:2}
    { Name B~{i}; NameOfFormulation B~{i}; NameOfSystem B~{i};
      Quantity {
        { Name b; Value { Term { [ {b} ]; In Domain; Jacobian Vol; } } }
        { Name dD; Value { Term { [ Bad[SquNorm[{h} - {hX}] / SquNorm[{hX}]] ];
              In Air; Jacobian Vol; } } }
        { Name dC; Value { Term { [ Bad[SquNorm[{hC} + 2 * {hX}] / SquNorm[{hX}]] ];
              In Air; Jacobian Vol; } } }
        { Name dL; Value { Term { [ Bad[SquNorm[{hL} - c2[] * {hX}] /
                                    SquNorm[{hX}]] ];
              In Air; Jacobian Vol; } } }
      }
    }
  EndFor
}

PostOperation {
  { Name J; NameOfPostProcessing J;
    Operation {
      Print[ hT, OnPoint {0.5, 0.3, 0}, Format Table, File >> "h.txt",
        StoreInVariable $hT ];
      // (with the table at all the points but the first one of each Print)
      Print[ dT, OnElementsOf Air, Format Table, File "dT.txt",
        StoreMaxInRegister 1 ];
      Print[ dK, OnElementsOf Air, Format Table, File "dK.txt",
        StoreMaxInRegister 2 ];
      Print[ dA, OnElementsOf Air, Format Table, File "dA.txt",
        StoreMaxInRegister 3 ];
      Print[ dS, OnElementsOf Air, Format Table, File "dS.txt",
        StoreMaxInRegister 6 ];
      Print[ dG, OnElementsOf Air, Format Table, File "dG.txt",
        StoreMaxInRegister 7 ];
      Print[ dQ, OnElementsOf Air, Format Table, File "dQ.txt",
        StoreMaxInRegister 8 ];
      If(Cplx)
        Print[ dH, OnElementsOf Air, Format Table, File "dH.txt",
          StoreMaxInRegister 10 ];
      EndIf
    }
  }
  For i In {1:2}
    { Name B~{i}; NameOfPostProcessing B~{i};
      Operation {
        Print[ b, OnElementsOf Air, Format Table, File Sprintf["b%g.txt", i] ];
        Print[ b, OnPoint {0.5, 0.3, 0}, Format Table, File >> "h.txt",
          StoreInVariable $b~{i} ];
        Print[ dD, OnElementsOf Air, Format Table, File Sprintf["dD%g.txt", i],
          StoreMaxInRegister 4 ];
        Print[ dC, OnElementsOf Air, Format Table, File Sprintf["dC%g.txt", i],
          StoreMaxInRegister 5 ];
        Print[ dL, OnElementsOf Air, Format Table, File Sprintf["dL%g.txt", i],
          StoreMaxInRegister 9 ];
      }
    }
  EndFor
}

Macro Check
  PostOperation[J];
  If(Cplx)
    Test[#10 <= 0.5]{}{
      Error["GradHelmholtz[]{2, k} is not in the plane"]; }
  EndIf
  Test[#1 > 0.5 || #2 > 0.5 || #3 > 0.5 || #6 > 0.5 || #7 > 0.5 ||
       #8 > 0.5]{
    Error["The integral quantities from the table are not those computed in
           the general way"]; }
Return

Resolution {
  { Name Run;
    System {
      If(Cplx)
        { Name J; NameOfFormulation J; Type Complex; }
        { Name B_1; NameOfFormulation B_1; Type Complex; }
        { Name B_2; NameOfFormulation B_2; Type Complex; }
      Else
        { Name J; NameOfFormulation J; }
        { Name B_1; NameOfFormulation B_1; }
        { Name B_2; NameOfFormulation B_2; }
      EndIf
    }
    Operation {
      Generate[J]; Solve[J];
      Call Check;
      Evaluate[$h0 = $hT];
      // (the conductor moves: the sources are those of its new position)
      ChangeOfCoordinates[ NodesOf[Cond], XYZ[] + Vector[0.1, 0.05, 0] ];
      Generate[J]; Solve[J];
      Call Check;
      Test[Norm[$hT - $h0] < 1e-3 * Norm[$h0]]{
        Error["The field did not change when the conductor moved"]; }
      For i In {1:2}
        Generate[B~{i}]; Solve[B~{i}];
        PostOperation[B~{i}];
        Test[#4 > 0.5 || #5 > 0.5 || #9 > 0.5]{
          Error["The post-processing of the integral quantity with Dof is not
                 that of the general way"]; }
      EndFor
      // (b is constant in each element: close to h at the point)
      Test[Norm[$b_1 - $b_2] > 1e-12 * Norm[$b_2] ||
           Norm[$b_1 - $hT] > 0.2 * Norm[$hT]]{
        Error["The field of the integral quantity with Dof is not the same
               with the geometry of the source kept"]; }
    }
  }
}
