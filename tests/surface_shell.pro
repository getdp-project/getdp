/* Lines in SurSphShell{1, 2} and SurRectShell{1, 2, 1}, on the mesh of
   surface_shell.geo:

   getdp surface_shell.pro -msh surface_shell.msh -solve R

   The shell maps the distance d in [1, 2) to 1 / (2 - d). So the circle of
   radius 1.5 becomes a circle of radius 2: length 4 Pi, and the integral of
   |grad u|^2 for u = cos(theta) is Pi / 2. The radial segment 1.2 < y < 1.8
   becomes 1.25 < y < 5: length 3.75, and for u = y the integral of |grad u|^2
   is that of (2 - y)^2, 0.168. The rectangular shell scales all the
   coordinates by the same factor, a function of the distance along its axis
   (here x): the same for the segment 1.2 < x < 1.8 on the axis, with u = x;
   the segment across it (x = 1.5, -1 < y < 1) is scaled by 4/3: length 8/3,
   and 1.5 for u = y. getdp stops with an error if one of them is off by more
   than 1e-3. */

Group {
  Circle = Region[1];
  Radial = Region[2];
  Along = Region[3];
  Across = Region[4];
  Lines = Region[{Circle, Radial, Along, Across}];
}

Function {
  u0[Circle] = X[] / Norm[XYZ[]];
  u0[Region[{Radial, Across}]] = Y[];
  u0[Along] = X[];
}

Jacobian {
  { Name JS; Case { { Region Region[{Circle, Radial}]; Jacobian SurSphShell{1, 2}; }
      { Region Region[{Along, Across}]; Jacobian SurRectShell{1, 2, 1}; } } }
  { Name J; Case { { Region All; Jacobian Sur; } } }
}

Integration {
  { Name I; Case { { Type Gauss; Case { { GeoElement Line; NumberOfPoints 4; } } } } }
}

FunctionSpace {
  { Name H; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node; Support Lines;
        Entity NodesOf[All]; }
    }
  }
}

Formulation {
  { Name F; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{u}, {u} ]; In Lines; Jacobian J; Integration I; }
      Integral { [ -u0[], {u} ]; In Lines; Jacobian J; Integration I; }
    }
  }
}

Macro Check
  Test[Fabs[#1 / l - 1] > 1e-3 || Fabs[#2 / e - 1] > 1e-3] {
    Error["Wrong length or integral with the shell Jacobian"];
  }
Return

Resolution {
  { Name R; System { { Name A; NameOfFormulation F; } }
    Operation {
      Generate[A]; Solve[A]; SaveSolution[A];
      PostOperation[Circle]; l = 4 * Pi; e = Pi / 2; Call Check;
      PostOperation[Radial]; l = 3.75; e = 0.168; Call Check;
      PostOperation[Along]; l = 3.75; e = 0.168; Call Check;
      PostOperation[Across]; l = 8 / 3; e = 1.5; Call Check;
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name length; Value { Integral { [ 1 ]; In Lines; Jacobian JS;
            Integration I; } } }
      { Name energy; Value { Integral { [ SquNorm[{d u}] ]; In Lines;
            Jacobian JS; Integration I; } } }
    }
  }
}

PostOperation {
  { Name Circle; NameOfPostProcessing P;
    Operation {
      Print[ length[Circle], OnGlobal, Format Table, File "shell.txt",
        StoreInRegister 1 ];
      Print[ energy[Circle], OnGlobal, Format Table, File "shell.txt",
        AppendToExistingFile 1, StoreInRegister 2 ];
      Print[ {#1, #2}, Format "Circle: length %.6f, integral %.6f" ];
    }
  }
  { Name Radial; NameOfPostProcessing P;
    Operation {
      Print[ length[Radial], OnGlobal, Format Table, File "shell.txt", AppendToExistingFile 1,
        StoreInRegister 1 ];
      Print[ energy[Radial], OnGlobal, Format Table, File "shell.txt",
        AppendToExistingFile 1, StoreInRegister 2 ];
      Print[ {#1, #2}, Format "Radial: length %.6f, integral %.6f" ];
    }
  }
  { Name Along; NameOfPostProcessing P;
    Operation {
      Print[ length[Along], OnGlobal, Format Table, File "shell.txt", AppendToExistingFile 1,
        StoreInRegister 1 ];
      Print[ energy[Along], OnGlobal, Format Table, File "shell.txt",
        AppendToExistingFile 1, StoreInRegister 2 ];
      Print[ {#1, #2}, Format "Along: length %.6f, integral %.6f" ];
    }
  }
  { Name Across; NameOfPostProcessing P;
    Operation {
      Print[ length[Across], OnGlobal, Format Table, File "shell.txt", AppendToExistingFile 1,
        StoreInRegister 1 ];
      Print[ energy[Across], OnGlobal, Format Table, File "shell.txt",
        AppendToExistingFile 1, StoreInRegister 2 ];
      Print[ {#1, #2}, Format "Across: length %.6f, integral %.6f" ];
    }
  }
}
