// StoreInMeshBasedField: a field stored in a mesh-based Gmsh view, on the mesh
// that Gmsh has, and read back with a field function. In parallel each rank
// has the elements of its mesh partition in Gmsh, stores the field on them and
// reads it back at the points of its elements. The field that is read back
// must be the one that was stored; it is also written in a file.
Group { Omega = Region[1]; }
Function {
  f[] = Sin[2*X[] + Y[] + Z[]];
}
FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name s; NameOfCoef u; Function BF_Node; Support Omega;
        Entity NodesOf[All]; }
    }
  }
}
Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Galerkin { [ Dof{u}, {u} ]; In Omega; }
      Galerkin { [ -f[], {u} ]; In Omega; }
    }
  }
}
Resolution {
  { Name Check;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      PostOperation[StoreField];
      PostOperation[Errors];
      Print[{$e, $n}, Format "Error of the stored field: %g (norm of the field: %g)"];
      Test[$e > 1e-20 || $n < 0.1] {
        Error["Wrong field stored in a mesh-based view"];
      }
    }
  }
}
PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name u; Value { Term { [ {u} ]; In Omega; } } }
      { Name e; Value { Integral { [ SquNorm[ScalarField[XYZ[]]{7} - {u}] ];
            In Omega; Integration Auto{4}; } } }
      { Name n; Value { Integral { [ SquNorm[ScalarField[XYZ[]]{7}] ];
            In Omega; Integration Auto{4}; } } }
    }
  }
}
PostOperation {
  { Name StoreField; NameOfPostProcessing P;
    Operation {
      Print[ u, OnElementsOf Omega, StoreInMeshBasedField 7,
        File "mesh_based_field.pos" ];
    }
  }
  { Name Errors; NameOfPostProcessing P;
    Operation {
      Print[ e[Omega], OnGlobal, Format Table, StoreInVariable $e ];
      Print[ n[Omega], OnGlobal, Format Table, StoreInVariable $n ];
    }
  }
}
