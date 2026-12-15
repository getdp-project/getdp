/* SurfaceArea[] and GetVolume[] (#224, #225), on the meshes of measure.geo:

   getdp measure.pro -msh measure.msh -solve Check [-setnumber Shape 1]

   The area, length and volume that they give are compared with the integrals
   of 1 over the same elements, also on the curved elements of a second-order
   mesh (where they took the Jacobian at a vertex): the area of the wire and
   the length of the outer circle (Shape 0), the volume of the cylinder and
   the area of its boundary (Shape 1). A current density 1/SurfaceArea[] in
   the wire must give a total current of 1. With Shape 1, a power density
   1/GetVolume[] defined on both blocks must give a power of 1 in each of them
   (GetVolume[] kept the volume of the first region), GetVolume[]{11, 12} the
   volume of both blocks (only the first region of the list was taken), and
   SurfaceArea[]{23, 22} (a list in decreasing order) the area of both
   faces. */

DefineConstant[ Shape = 0 ];

Group {
  If(Shape == 0)
    Wire = Region[1]; Air = Region[2]; Outer = Region[3];
    Domain = Region[{Wire, Air}];
    Measured = Region[{Domain, Outer}];
  Else
    Block1 = Region[11]; Block2 = Region[12]; Cylinder = Region[13];
    CylinderSkin = Region[21]; Faces = Region[{22, 23}];
    Domain = Region[{Block1, Block2, Cylinder}];
    Measured = Region[{Domain, CylinderSkin, Faces}];
  EndIf
}

Function {
  If(Shape == 0)
    js[Wire] = 1 / SurfaceArea[];
  Else
    q[Region[{Block1, Block2}]] = 1 / GetVolume[];
  EndIf
}

// (a trivial system, u = 1, for the post-processing)
FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node; Support Domain;
        Entity NodesOf[All]; }
    }
  }
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Vol; } } }
  { Name Sur; Case { { Region All; Jacobian Sur; } } }
}

// (many points: the reference integrals)
Integration {
  { Name Int; Case { { Type Gauss; Case {
    { GeoElement Line; NumberOfPoints 10; }
    { GeoElement Line2; NumberOfPoints 10; }
    { GeoElement Triangle; NumberOfPoints 13; }
    { GeoElement Triangle2; NumberOfPoints 13; }
    { GeoElement Tetrahedron; NumberOfPoints 15; }
    { GeoElement Tetrahedron2; NumberOfPoints 15; } } } } }
}

Formulation {
  { Name One; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Domain; Jacobian Vol; Integration Int; }
      Integral { [ -1, {u} ]; In Domain; Jacobian Vol; Integration Int; }
    }
  }
}

PostProcessing {
  { Name Measures; NameOfFormulation One;
    Quantity {
      { Name Measure; Value {
          Integral { [ 1 ]; In Measured; Jacobian Vol; Integration Int; } } }
      { Name Length; Value {
          Integral { [ 1 ]; In Measured; Jacobian Sur; Integration Int; } } }
      If(Shape == 0)
        { Name SurfaceArea; Value { Term { [ SurfaceArea[] ]; In Measured; } } }
        { Name Current; Value {
            Integral { [ js[] ]; In Wire; Jacobian Vol; Integration Int; } } }
      Else
        { Name SurfaceArea; Value { Term { [ SurfaceArea[] ]; In CylinderSkin; } } }
        { Name SurfaceAreaFaces; Value {
            Term { Type Global; [ SurfaceArea[]{23, 22} ]; In Faces; } } }
        { Name GetVolume; Value { Term { [ GetVolume[] ]; In Cylinder; } } }
        { Name VolumeBlocks; Value {
            Term { Type Global; [ GetVolume[]{11, 12} ]; In Block1; } } }
        { Name Power; Value {
            Integral { [ q[] ]; In Region[{Block1, Block2}]; Jacobian Vol;
              Integration Int; } } }
      EndIf
    }
  }
}

PostOperation {
  { Name Values; NameOfPostProcessing Measures;
    Operation {
      If(Shape == 0)
        Print[ SurfaceArea, OnRegion Wire, Format Table, File "measure.txt",
          StoreInVariable $Awire ];
        Print[ Measure[Wire], OnGlobal, Format Table, File > "measure.txt",
          StoreInVariable $Aref ];
        Print[ SurfaceArea, OnRegion Outer, Format Table, File > "measure.txt",
          StoreInVariable $Lcircle ];
        Print[ Length[Outer], OnGlobal, Format Table, File > "measure.txt",
          StoreInVariable $Lref ];
        Print[ Current[Wire], OnGlobal, Format Table, File > "measure.txt",
          StoreInVariable $Itot ];
      Else
        Print[ GetVolume, OnRegion Cylinder, Format Table, File "measure.txt",
          StoreInVariable $Vcyl ];
        Print[ Measure[Cylinder], OnGlobal, Format Table, File > "measure.txt",
          StoreInVariable $Vref ];
        Print[ SurfaceArea, OnRegion CylinderSkin, Format Table, File > "measure.txt",
          StoreInVariable $Scyl ];
        Print[ Length[CylinderSkin], OnGlobal, Format Table, File > "measure.txt",
          StoreInVariable $Sref ];
        Print[ Power[Block1], OnGlobal, Format Table, File > "measure.txt",
          StoreInVariable $P1 ];
        Print[ Power[Block2], OnGlobal, Format Table, File > "measure.txt",
          StoreInVariable $P2 ];
        Print[ VolumeBlocks, OnRegion Block1, Format Table,
          File > "measure.txt", StoreInVariable $V12 ];
        Print[ SurfaceAreaFaces, OnRegion Region[22], Format Table,
          File > "measure.txt", StoreInVariable $Faces ];
      EndIf
    }
  }
}

Resolution {
  { Name Check;
    System { { Name A; NameOfFormulation One; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      PostOperation[Values];
      If(Shape == 0)
        Test[Fabs[$Awire - $Aref] > 1e-10 * $Aref] {
          Error["SurfaceArea[] of the wire is not its area (see measure.txt)"]; }
        Test[Fabs[$Lcircle - $Lref] > 1e-8 * $Lref] {
          Error["SurfaceArea[] of the outer circle is not its length (see measure.txt)"]; }
        Test[Fabs[$Itot - 1] > 1e-10] {
          Error["The total current is not 1 (see measure.txt)"]; }
      Else
        Test[Fabs[$Vcyl - $Vref] > 1e-10 * $Vref] {
          Error["GetVolume[] of the cylinder is not its volume (see measure.txt)"]; }
        Test[Fabs[$Scyl - $Sref] > 1e-8 * $Sref] {
          Error["SurfaceArea[] of the cylinder is not its area (see measure.txt)"]; }
        Test[Fabs[$P1 - 1] > 1e-10 || Fabs[$P2 - 1] > 1e-10] {
          Error["The power in a block is not 1 (see measure.txt)"]; }
        Test[Fabs[$V12 - 3] > 1e-10] {
          Error["GetVolume[]{11, 12} is not 3 (see measure.txt)"]; }
        Test[Fabs[$Faces - 2] > 1e-10] {
          Error["SurfaceArea[]{23, 22} is not 2 (see measure.txt)"]; }
      EndIf
    }
  }
}
