/* The source field of strand 1 of strands.pro, with the current of its cut
   given by a pre-resolution (AssignFromResolution), or directly (Assign) with
   -setnumber fromres 0. Run without MPI and on several ranks (see
   run_test.py):

   getdp strands_from_resolution.pro -solve Cut -pos Cut

   As with Assign in strands.pro, the current of the cut is a non-local fixed
   Dof that the ranks without elements of strand 1 don't define, but need on
   the other elements of the cut. Its value is only known after the
   pre-resolution (TransferSolution): they must get the Dof, waiting for its
   value, when the Dofs are numbered (it was zero on these ranks). */

DefineConstant[ fromres = 1 ];
N = 4;
Ic0 = 1.5; // the current of the cut

Group {
  Air = Region[10];
  Strands = Region[{}];
  For i In {1:N}
    Strand~{i} = Region[i];
    StrandBnd~{i} = Region[{(10 + i)}];
    Cut~{i} = Region[{(25 - i)}];
    Strands += Region[{Strand~{i}}];
  EndFor
  Omega = Region[{Air, Strands}];
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Vol; } } }
}

Integration {
  { Name Int;
    Case { { Type Gauss; Case { { GeoElement Triangle; NumberOfPoints 3; } } } }
  }
}

Constraint {
  { Name Gauge; Case { { Region Strand_1; SubRegion StrandBnd_1; Value 0; } } }
  If(fromres)
    { Name CutCurrent; Case { { Region Cut_1; Type AssignFromResolution;
          NameOfResolution CutCurrentRes; } } }
  Else
    { Name CutCurrent; Case { { Region Cut_1; Value Ic0; } } }
  EndIf
}

FunctionSpace {
  { Name hs_space; Type Form1;
    BasisFunction {
      { Name se; NameOfCoef he; Function BF_Edge;
        Support Strand_1; Entity EdgesOf[All, Not StrandBnd_1]; }
      { Name sc; NameOfCoef Ii; Function BF_GroupOfEdges;
        Support Omega; Entity GroupsOfEdgesOf[Cut_1]; }
    }
    GlobalQuantity {
      { Name Ic; Type AliasOf; NameOfCoef Ii; }
    }
    Constraint {
      { NameOfCoef he; EntityType EdgesOfTreeIn; EntitySubType StartingOn;
        NameOfConstraint Gauge; }
      { NameOfCoef Ii; EntityType GroupsOfEdgesOf; NameOfConstraint CutCurrent; }
    }
  }
}

Formulation {
  { Name js_to_hs; Type FemEquation;
    Quantity { { Name hs; Type Local; NameOfSpace hs_space; } }
    Equation {
      Galerkin { [ Dof{d hs}, {d hs} ]; In Strand_1; Jacobian Vol; Integration Int; }
      Galerkin { [ -Vector[0, 0, Ic0 / SurfaceArea[]], {d hs} ];
        In Strand_1; Jacobian Vol; Integration Int; }
    }
  }
  // the pre-resolution: Ic = Ic0, the current of the cut as an unknown
  { Name cut_current; Type FemEquation;
    Quantity { { Name Ic; Type Global; NameOfSpace hs_space[Ic]; } }
    Equation {
      GlobalTerm { [ Dof{Ic}, {Ic} ]; In Cut_1; }
      GlobalTerm { [ -Ic0, {Ic} ]; In Cut_1; }
    }
  }
}

Resolution {
  { Name Cut;
    System { { Name A; NameOfFormulation js_to_hs; } }
    Operation { Generate[A]; Solve[A]; SaveSolution[A]; }
  }
  { Name CutCurrentRes;
    System { { Name B; NameOfFormulation cut_current; DestinationSystem A; } }
    Operation { Generate[B]; Solve[B]; TransferSolution[B]; }
  }
}

PostProcessing {
  { Name Cut; NameOfFormulation js_to_hs;
    Quantity {
      { Name hs; Value { Local { [ {hs} ]; In Omega; Jacobian Vol; } } }
      // hs outside strand 1, on the side of the cut: zero if the current of
      // the cut is missing
      { Name hs_out; Value { Integral { [ Norm[{hs}] ];
            In Region[{Air, Strand_2, Strand_3, Strand_4}];
            Jacobian Vol; Integration Int; } } }
      { Name hs_all; Value { Integral { [ SquNorm[{hs}] ];
            In Omega; Jacobian Vol; Integration Int; } } }
    }
  }
}

PostOperation {
  { Name Cut; NameOfPostProcessing Cut;
    Operation {
      Print[ hs_out[Omega], OnGlobal, Format Table, File "hs_out.txt" ];
      Print[ hs_all[Omega], OnGlobal, Format Table, File "hs_all.txt" ];
    }
  }
}
