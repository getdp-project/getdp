/* A binary file in the MSH 3 format with the parametric coordinates of the
   nodes: the file was read up to the first node inside a volume, without a
   message. On the unit cube of legendre.geo:

   gmsh legendre.geo -3 -setnumber dim 3 -format msh3 -bin
     -setnumber Mesh.SaveParametric 1 -o msh3_parametric.msh
   getdp msh3_parametric.pro -msh msh3_parametric.msh -solve R

   the solution must be 1 and its integral 1: getdp stops with an error if it is
   not. */

Group {
  Omega = Region[1];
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
      Integral { [ Dof{u}, {u} ]; In Omega; }
      Integral { [ -1, {u} ]; In Omega; }
    }
  }
}

Resolution {
  { Name R;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      PostOperation[P];
      Test[ !(Fabs[$i - 1] < 1e-8) ] {
        Error["The mesh is not the unit cube"];
      }
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity { { Name i; Value { Integral { [ {u} ]; In Omega; } } } }
  }
}

PostOperation {
  { Name P; NameOfPostProcessing P;
    Operation {
      Print[ i[Omega], OnGlobal, Format Table, File "msh3_parametric.txt",
        StoreInVariable $i ];
    }
  }
}
