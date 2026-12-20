/* Prints whose elements are stored before they are written (Smoothing, Sort)
   with several time steps, and PrintGroup, on the mesh of
   on_positive_side.geo:

   gmsh on_positive_side.geo -2
   getdp print_stored.pro -msh on_positive_side.msh -solve Steps -pos Stored
   getdp print_stored.pro -msh on_positive_side.msh -solve Steps -pos Edges
   getdp print_stored.pro -msh on_positive_side.msh -solve Steps -pos WithoutMesh
   getdp print_stored.pro -msh on_positive_side.msh -solve Steps -pos Coordinates

   Stored: the elements that are stored have the values of the last time step,
   and the view has that step alone, in a mesh-based view as in a list-based
   one (-list-based): a mesh-based view had a section for each time step, with
   a part of the values of the last one in each.

   Edges: on several ranks the first rank writes the edges of the whole group
   (it only wrote those of its part of the mesh, when nothing else made it
   keep the whole mesh).

   WithoutMesh: a Print with an Order and without the mesh divides the elements
   instead (Depth), in a list-based view, which the first rank writes with
   the elements of all the ranks (it only had its own).

   Coordinates: NewCoordinates writes the mesh with its nodes at the positions
   given by the view, here those of the last time step (the run ended with a
   crash or did not end, and with several time steps the positions were
   wrong). */

Group {
  Omega = Region[{1, 2}];
  EdgesOfOmega = EdgesOf[Omega];
}

Function {
  f[] = X[] * (1 + $Time);
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Vol; } } }
}

Integration {
  { Name Int;
    Case { { Type Gauss; Case { { GeoElement Triangle; NumberOfPoints 3; } } } }
  }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name s; NameOfCoef u; Function BF_Node;
        Support Omega; Entity NodesOf[All]; }
    }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Omega; Jacobian Vol; Integration Int; }
      Integral { [ -f[], {u} ]; In Omega; Jacobian Vol; Integration Int; }
    }
  }
}

Resolution {
  { Name Steps;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      InitSolution[A]; SaveSolution[A];
      TimeLoopTheta[0, 3, 1, 1] {
        Generate[A]; Solve[A]; SaveSolution[A];
      }
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name u; Value { Term { [ {u} ]; In Omega; Jacobian Vol; } } }
      { Name gradu; Value { Term { [ {d u} ]; In Omega; Jacobian Vol; } } }
      { Name position; Value { Term { [ XYZ[] + Vector[0.01 * {u}, 0, 0] ];
            In Omega; Jacobian Vol; } } }
    }
  }
}

PostOperation {
  { Name Stored; NameOfPostProcessing P;
    Operation {
      Print[ gradu, OnElementsOf Omega, Smoothing, File "smoothing.pos" ];
      Print[ u, OnElementsOf Omega, Sort Position, File "sort.pos" ];
      Print[ u, OnElementsOf Omega, File "all_steps.pos" ];
    }
  }
  { Name WithoutMesh; NameOfPostProcessing P;
    Operation {
      Print[ u, OnElementsOf Omega, Order 2, NoMesh 1, LastTimeStepOnly,
        File "no_mesh.pos" ];
    }
  }
  { Name Coordinates; NameOfPostProcessing P;
    Operation {
      Print[ position, OnElementsOf Omega, LastTimeStepOnly,
        File "position.pos", NewCoordinates "new_coordinates.msh" ];
    }
  }
  { Name Edges; NameOfPostProcessing P;
    Operation {
      PrintGroup[ EdgesOfOmega, In Omega, File "edges.pos" ];
    }
  }
}
