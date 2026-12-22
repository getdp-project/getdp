/* The time steps and the supports of the Prints, on the mesh of
   on_positive_side.geo (a unit square, region 1, in the square [-1, 2]^2,
   region 2; their interface is region 10, with 44 nodes):

   gmsh on_positive_side.geo -2
   getdp post_steps_supports.pro -msh on_positive_side.msh -solve Run \
     -pos Intervals
   getdp post_steps_supports.pro -msh on_positive_side.msh -solve Check -restart

   v = (1 + 2 x + 3 y) g(t), with g(t) = 1 + sin(2 pi t) + 0.3 sin(4 pi t), at
   the 21 times 0, 0.05, ..., 1, which are sums of time steps: the last ones
   are not exactly 0.5, ..., 1 (0.05 is not a binary number).

   1. (Intervals, after Run in the same run, with the times as they were
      computed: in the .res file they are rounded to 16 digits.) MaxOverTime
      and FourierSteinmetz take the solutions at the bounds of their time
      interval. At (0.5, 0.5), where v = 3.5 g(t), in intervals.txt:
        MaxOverTime[{v}, 0.5, 1] = 3.5 (g = 1 at both ends, less in between)
        FourierSteinmetz[{v}, 0, 1, 2, 0, 1] = 3.5 * (1 + 0.3) = 4.55
        FourierSteinmetz[{v}, 0, 1, 2, 1, 2] = 3.5^2 * (1 + 2 * 0.09) = 14.455
      (they were 3.0356, 4.7166 and 15.953 without the solutions at 0.5 and
      1).

   The other checks are done by Check, which reads the solutions (-restart: a
   time loop only keeps the last ones in memory).

   2. AppendExpressionToFileName $Time and AppendTimeStepToFileName give the
      time and the time step of the solution that is printed, not those of the
      previous Print: time_1.00.txt and step_020.txt after a Print of the time
      step 5 (they were time_0.25.txt and step_005.txt).

   3. A support of elements (q[ElementsOf[...]]) restricts the integrals of
      the Print to these elements and leaves the quantity as it is for the
      next Prints. The integral of v at t = 1 is 3.5 on region 1 and 28 on
      region 2; over the elements of region 2 that touch the interface it is
      less than 28, the same OnGlobal and at a point (it was 28 at a point,
      and the Prints that followed gave the integral over these elements, and
      0 in region 1).

   4. A TimeValue that no solution has, or a TimeStep that is not one of the
      solutions, prints nothing, with a warning (they printed all the
      solutions and the last one): no file none_*.txt, and the variables keep
      their value. TimeStep {20, 50} prints the solution 20.

   5. OnRegion NodesOf[...] with Format NodeTable writes the table of the
      nodes (their number first) and keeps it for ValueFromTable (the table
      was empty: -100 at each node); with Format GmshParsed it writes points
      that Gmsh can read. The sum of 1 + 2 x + 3 y at the nodes of the
      interface is 154. */

Group {
  Inside = Region[1];
  Outside = Region[2];
  Interface = Region[10];
  Omega = Region[{Inside, Outside}];
  NearInterface = ElementsOf[Outside, OnOneSideOf Interface];
}

Function {
  f[] = 1 + 2 * X[] + 3 * Y[];
  g[] = 1 + Sin[2 * Pi * $Time] + 0.3 * Sin[4 * Pi * $Time];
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
    Quantity { { Name v; Type Local; NameOfSpace H; } }
    Equation {
      Integral { [ Dof{v}, {v} ]; In Omega; Jacobian Vol; Integration Int; }
      Integral { [ -f[] * g[], {v} ]; In Omega; Jacobian Vol;
        Integration Int; }
    }
  }
}

Resolution {
  { Name Run;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      // (the solution at t = 0, where g = 1)
      Generate[A]; Solve[A]; SaveSolution[A];
      TimeLoopTheta[0, 1, 0.05, 1] { Generate[A]; Solve[A]; SaveSolution[A]; }
    }
  }
  { Name Check;
    System { { Name A; NameOfFormulation F; } }
    Operation {
      PostOperation[FileNames];

      PostOperation[Supports];
      Test[$near < 0.1 || $near > 27.9] {
        Error["Support of elements: not the integral over its elements"]; }
      Test[Abs[$nearAtPoint - $near] > 1e-8] {
        Error["Support of elements: not the same at a point as OnGlobal"]; }
      Test[Abs[$outside - 28] > 1e-8 || Abs[$all - 31.5] > 1e-8] {
        Error["Support of elements: it changed the quantity"]; }

      Evaluate[ $none1 = -1, $none2 = -1 ];
      PostOperation[Steps];
      Test[$none1 != -1 || $none2 != -1] {
        Error["A time value or a time step without solution was printed"]; }
      Test[Abs[$last - 31.5] > 1e-8] {
        Error["TimeStep {20, 50}: not the solution 20"]; }

      PostOperation[Nodes];
      Test[Abs[$sumNodes - 154] > 1e-8 || Abs[$sumTable - 154] > 1e-8] {
        Error["NodeTable of OnRegion NodesOf: not the table of the nodes"]; }
    }
  }
}

PostProcessing {
  { Name P; NameOfFormulation F;
    Quantity {
      { Name v; Value { Term { [ {v} ]; In Omega; Jacobian Vol; } } }
      { Name max;
        Value { Term { [ MaxOverTime[{v}, 0.5, 1] ]; In Omega;
            Jacobian Vol; } } }
      { Name fs1;
        Value { Term { [ FourierSteinmetz[{v}, 0, 1, 2, 0, 1] ]; In Omega;
            Jacobian Vol; } } }
      { Name fs2;
        Value { Term { [ FourierSteinmetz[{v}, 0, 1, 2, 1, 2] ]; In Omega;
            Jacobian Vol; } } }
      { Name integral;
        Value { Integral { [ {v} ]; In Omega; Jacobian Vol;
            Integration Int; } } }
      { Name table;
        Value { Term { [ ValueFromTable[-100]{"nodes"} ]; In Omega;
            Jacobian Vol; } } }
    }
  }
}

PostOperation {
  { Name Intervals; NameOfPostProcessing P; LastTimeStepOnly;
    Operation {
      Print[ max, OnPoint {0.5, 0.5, 0}, Format Table, File "intervals.txt" ];
      Print[ fs1, OnPoint {0.5, 0.5, 0}, Format Table,
        File > "intervals.txt" ];
      Print[ fs2, OnPoint {0.5, 0.5, 0}, Format Table,
        File > "intervals.txt" ];
    }
  }
  { Name FileNames; NameOfPostProcessing P;
    Operation {
      Print[ integral[Omega], OnGlobal, TimeStep 5, Format Table,
        File "step_5.txt" ];
      Print[ integral[Omega], OnGlobal, LastTimeStepOnly, Format Table,
        File "time_", AppendExpressionToFileName $Time,
        AppendExpressionFormat "%.2f.txt" ];
      Print[ integral[Omega], OnGlobal, TimeStep 5, Format Table,
        File "step_5.txt" ];
      Print[ integral[Omega], OnGlobal, Format Table, File "step",
        AppendTimeStepToFileName, AppendStringToFileName ".txt" ];
    }
  }
  { Name Supports; NameOfPostProcessing P; LastTimeStepOnly;
    Operation {
      Print[ integral[NearInterface], OnGlobal, Format Table,
        File "supports.txt", StoreInVariable $near ];
      Print[ integral[NearInterface], OnPoint {0.5, 0.5, 0}, Format Table,
        File > "supports.txt", StoreInVariable $nearAtPoint ];
      Print[ integral, OnRegion Outside, Format Table, File > "supports.txt",
        StoreInVariable $outside ];
      Print[ integral, OnRegion Omega, Format Table, File > "supports.txt" ];
      Print[ integral[Omega], OnGlobal, Format Table, File > "supports.txt",
        StoreInVariable $all ];
    }
  }
  { Name Steps; NameOfPostProcessing P;
    Operation {
      Print[ integral[Omega], OnGlobal, TimeValue 7, Format Table,
        File "none_value.txt", StoreInVariable $none1 ];
      Print[ integral[Omega], OnGlobal, TimeStep 50, Format Table,
        File "none_step.txt", StoreInVariable $none2 ];
      Print[ integral[Omega], OnGlobal, TimeStep {20, 50}, Format Table,
        File "steps.txt", StoreInVariable $last ];
    }
  }
  { Name Nodes; NameOfPostProcessing P; LastTimeStepOnly;
    Operation {
      Print[ v, OnRegion NodesOf[Interface], Format NodeTable, Name "nodes",
        File "nodes.txt" ];
      Print[ v, OnRegion NodesOf[Interface], Format RegionValue,
        File "nodes_sum.txt", StoreInVariable $sumNodes ];
      Print[ table, OnRegion NodesOf[Interface], Format RegionValue,
        File > "nodes_sum.txt", StoreInVariable $sumTable ];
      Print[ v, OnRegion NodesOf[Interface], Format GmshParsed,
        File "nodes.pos" ];
    }
  }
}
