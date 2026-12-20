/* Stranded conductors whose currents are imposed with global basis functions
   (BF_Global), as in the CATI models of FiQuS: the basis function of strand i
   is the source field hs of a unit current in the strand, computed by a
   pre-resolution, with the edges of the strand and the cut of the strand
   (strands.geo), whose coefficient, the current, is fixed. Run without MPI
   and on several ranks (see run_test.py):

   getdp strands.pro -solve Strands -pos Strands
     h = grad phi + sum_i Is_i hs_i in the air and the strands (magnetostatics),
     with the currents Is_i imposed, and the voltages Vs_i

   getdp strands.pro -solve Cut
     the source field of the first strand alone, for a current 1 + t, the
     constraint of the cut being updated at each time step

   The equations of hs_i are in strand i only, but the cut of strand i goes
   through the air and the other strands, where hs_i is also used. With
   rank-local Dofs, a rank with elements of a cut but none of its strand (the
   strands are small, in the middle of a large box) thus needs the fixed Dof
   of the cut from the other ranks, and its value after each update.

   getdp strands.pro -solve Strands -pos Strands -setnumber GlobalFirst 1
     the same with the global functions before the nodal ones in the function
     space, and source fields with second order functions (fixed to zero):
     h does not depend on the order of the functions (while h is interpolated
     in an element, the source fields of the four strands are: the values
     kept for h must not be replaced by theirs) */

DefineConstant[ GlobalFirst = 0 ];

N = 4;

Group {
  Air = Region[10];
  Outer = Region[20];
  Strands = Region[{}];
  Cuts = Region[{}];
  For i In {1:N}
    Strand~{i} = Region[i];
    StrandBnd~{i} = Region[{(10 + i)}];
    Cut~{i} = Region[{(25 - i)}];
    Strands += Region[{Strand~{i}}];
    Cuts += Region[{Cut~{i}}];
  EndFor
  Omega = Region[{Air, Strands}];
}

Function {
  mu0 = 4e-7 * Pi;
  I[] = 1 + $Time; // the current of the cuts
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
  For i In {1:N}
    { Name Gauge~{i}; Case { { Region Strand~{i}; SubRegion StrandBnd~{i}; Value 0; } } }
  EndFor
  For i In {1:N}
    { Name Zero~{i}; Case { { Region Strand~{i}; Value 0; } } }
  EndFor
  { Name CutCurrent; Case { { Region Cuts; Value I[]; } } }
  { Name StrandCurrent; Case { For i In {1:N} { Region Strand~{i}; Value i; } EndFor } }
  { Name Potential; Case { { Region Outer; Value 0; } } }
}

For i In {1:N}
  FunctionSpace {
    { Name hs_space~{i}; Type Form1;
      BasisFunction {
        { Name se; NameOfCoef he; Function BF_Edge;
          Support Strand~{i}; Entity EdgesOf[All, Not StrandBnd~{i}]; }
        If(GlobalFirst)
          { Name s2; NameOfCoef h2; Function BF_Edge_2E;
            Support Strand~{i}; Entity EdgesOf[All, Not StrandBnd~{i}]; }
        EndIf
        { Name sc; NameOfCoef Ii; Function BF_GroupOfEdges;
          Support Omega; Entity GroupsOfEdgesOf[Cut~{i}]; }
      }
      Constraint {
        { NameOfCoef he; EntityType EdgesOfTreeIn; EntitySubType StartingOn;
          NameOfConstraint Gauge~{i}; }
        If(GlobalFirst)
          { NameOfCoef h2; EntityType EdgesOf; NameOfConstraint Zero~{i}; }
        EndIf
        { NameOfCoef Ii; EntityType GroupsOfEdgesOf; NameOfConstraint CutCurrent; }
      }
    }
  }
  Formulation {
    { Name js_to_hs~{i}; Type FemEquation;
      Quantity { { Name hs; Type Local; NameOfSpace hs_space~{i}; } }
      Equation {
        Integral { [ Dof{d hs}, {d hs} ]; In Strand~{i}; Jacobian Vol; Integration Int; }
        Integral { [ -Vector[0, 0, I[] / SurfaceArea[]], {d hs} ];
          In Strand~{i}; Jacobian Vol; Integration Int; }
      }
    }
  }
  Resolution {
    { Name js_to_hs~{i};
      System { { Name A; NameOfFormulation js_to_hs~{i}; } }
      Operation { Generate[A]; Solve[A]; }
    }
  }
EndFor

FunctionSpace {
  { Name h_space; Type Form1;
    BasisFunction {
      If(!GlobalFirst)
        { Name sn; NameOfCoef phi; Function BF_GradNode;
          Support Omega; Entity NodesOf[All]; }
      EndIf
      { Name sb; NameOfCoef Is;
        Function BF_Global { Quantity hs; Formulation js_to_hs {N};
          Group Strands; Resolution js_to_hs {N}; };
        Support Omega; Entity Global[Strands]; }
      If(GlobalFirst)
        { Name sn; NameOfCoef phi; Function BF_GradNode;
          Support Omega; Entity NodesOf[All]; }
      EndIf
    }
    GlobalQuantity {
      { Name Is; Type AliasOf; NameOfCoef Is; }
      { Name Vs; Type AssociatedWith; NameOfCoef Is; }
    }
    Constraint {
      { NameOfCoef phi; EntityType NodesOf; NameOfConstraint Potential; }
      { NameOfCoef Is; EntityType Region; NameOfConstraint StrandCurrent; }
    }
  }
}

Formulation {
  { Name Strands; Type FemEquation;
    Quantity {
      { Name h; Type Local; NameOfSpace h_space; }
      { Name Is; Type Global; NameOfSpace h_space[Is]; }
      { Name Vs; Type Global; NameOfSpace h_space[Vs]; }
    }
    Equation {
      Integral { [ mu0 * Dof{h}, {h} ]; In Omega; Jacobian Vol; Integration Int; }
      GlobalTerm { [ Dof{Vs}, {Is} ]; In Strands; }
    }
  }
}

Resolution {
  { Name Strands;
    System { { Name A; NameOfFormulation Strands; } }
    Operation { Generate[A]; Solve[A]; SaveSolution[A]; }
  }
  { Name Cut;
    System { { Name A; NameOfFormulation js_to_hs_1; } }
    Operation {
      InitSolution[A];
      TimeLoopTheta[0, 2, 1, 1] {
        UpdateConstraint[A]; Generate[A]; Solve[A]; SaveSolution[A];
        PostOperation[Cut];
      }
    }
  }
}

PostProcessing {
  { Name Strands; NameOfFormulation Strands;
    Quantity {
      { Name h; Value { Term { [ {h} ]; In Omega; Jacobian Vol; } } }
      { Name energy; Value { Integral { [ mu0 / 2 * SquNorm[{h}] ];
            In Omega; Jacobian Vol; Integration Int; } } }
      { Name Vs; Value { Term { [ {Vs} ]; In Strands; } } }
    }
  }
  { Name Cut; NameOfFormulation js_to_hs_1;
    Quantity {
      { Name hs; Value { Term { [ {hs} ]; In Omega; Jacobian Vol; } } }
      // the circulation of hs around strand 1 is the current: hs is not zero
      // in the air and the other strands, on the side of the cut
      { Name hs_out; Value { Integral { [ Norm[{hs}] ];
            In Region[{Air, Strand_2, Strand_3, Strand_4}];
            Jacobian Vol; Integration Int; } } }
    }
  }
}

PostOperation {
  { Name Strands; NameOfPostProcessing Strands;
    Operation {
      Print[ h, OnElementsOf Omega, File "h.pos" ];
      Print[ energy[Omega], OnGlobal, Format Table, File "energy.txt" ];
      Print[ Vs, OnRegion Strands, Format Table, File "Vs.txt" ];
    }
  }
  { Name Cut; NameOfPostProcessing Cut;
    Operation {
      Print[ hs, OnElementsOf Omega, LastTimeStepOnly, File > "hs.pos" ];
      Print[ hs_out[Omega], OnGlobal, Format Table, LastTimeStepOnly,
        File > "hs_out.txt" ];
    }
  }
}
