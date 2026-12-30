// GetDP tutorial 14 (bonus): magnetization of a superconducting pellet
//
// A cylindrical pellet of high-temperature superconductor (a "bulk"), cooled
// without magnetic field, is placed in a uniform field along its axis, which
// is raised to "Bmax" and brought back to zero. The variation of the field
// induces currents that shield the inside of the pellet, and that do not decay
// once the applied field is gone: the pellet is left magnetized, like a
// permanent magnet.
//
// The superconductor is modelled by a power law between the electric field
// and the current density, "e = rho(j) j" with
//
//   rho(j) = ec / jc (|j| / jc)^(n - 1),
//
// where "jc" is the critical current density, reached for the electric field
// "ec" (1e-4 V/m by convention), and where "n" is 20 to 50: the resistivity is
// negligible below "jc" and grows very fast above. This is a much stiffer
// nonlinearity than the saturation of the electromagnet of the tutorial, and
// it has to be solved at each step of a time loop. The model shows what makes
// that robust and cheap:
//
//  - the line search of "IterativeLoopAdvanced";
//  - adaptive time steps with "TimeLoopAdaptive", which solves a time step
//    again with a smaller step when the nonlinear iteration fails;
//  - the choice of the starting point of the nonlinear iteration.
//
// The numbers of time steps and of nonlinear iterations are printed at the
// end of the computation, and the magnetization of the pellet is written in
// "m.txt" as a function of time. What to expect: without line search an
// iterate with too much current makes the electric field explode, and
// Newton's method takes many iterations to recover, or overflows ("n = 50"
// with fixed time steps). With the adaptive time steps the starting point
// matters as much as the line search: the extrapolation of the previous
// solutions that "TimeLoopAdaptive" starts from (the predictor) is a worse
// starting point than the previous solution, which needs the fewest time
// steps and iterations.

Include "bulk_common.pro";

Group {
  Bulk = Region[ 1 ];
  Air = Region[ 2 ];
  SkinBulk = Region[ 11 ];
  Inf = Region[ 12 ];

  Vol_Mag = Region[ {Air, Bulk} ];
  Vol_C_Mag = Region[ Bulk ]; // conducting domain
  Sur_Skin_Mag = Region[ SkinBulk ]; // boundary of the conducting domain
  Sur_Bnd_Mag = Region[ Inf ]; // where the applied field is imposed
}

Function {
  DefineConstant[
    Bmax = {1, Min 0.1, Max 3, Step 0.1,
      Name "Parameters/0Applied flux density [T]"}
    n = {20, Min 5, Max 60, Step 1,
      Name "Parameters/1Exponent of the power law"}
    NonlinearSolver = {1,
      Choices{0="Newton", 1="Newton with line search"},
      Name "Parameters/2Nonlinear solver"}
    TimeStepping = {1, Choices{0="Fixed time steps", 1="Adaptive time steps"},
      Name "Parameters/3Time stepping"}
    NbSteps = {20, Min 5, Max 500, Step 1, Visible !TimeStepping,
      Name "Parameters/4Time steps per ramp"}
  ];

  mu0 = 4e-7 * Pi;
  mu[] = mu0;

  // Power law, with its argument "$1" the current density. The derivative of
  // "e = rho(j) j" with respect to "j" is the tensor
  //
  //   de/dj = rho(j) I + (n - 1) ec / jc^3 (|j| / jc)^(n - 3) j j^T,
  //
  // whose second term goes to the "JacNL" term of the formulation.
  jc = 3e8; // critical current density [A/m^2]
  ec = 1e-4; // electric field at jc [V/m]
  rho[] = ec / jc * (Norm[$1] / jc)^(n - 1);
  dedj_NL[] = (n - 1) * ec / jc^3 * (Norm[$1] / jc)^(n - 3)
    * SquDyadicProduct[$1];

  // Applied field: up to "Bmax" in "Tramp" seconds, then back to zero
  Tramp = 5;
  tmax = 2 * Tramp;
  hmax = Bmax / mu0;
  hs[] = hmax * (($Time < Tramp) ? $Time / Tramp : 2 - $Time / Tramp);

  NLIterMax = 30; // maximum number of nonlinear iterations per time step
}

// The model is axisymmetric, with "y" along the axis
Jacobian {
  { Name Vol; Case { { Region All; Jacobian VolAxi; } } }
}

Integration {
  { Name Int;
    Case {
      { Type Gauss;
        Case {
          { GeoElement Triangle; NumberOfPoints 3; }
        }
      }
    }
  }
}

// A uniform field "hs" along "y" derives from the scalar potential "hs y",
// which is imposed far from the pellet.
Constraint {
  { Name MagneticScalarPotential;
    Case {
      { Region Sur_Bnd_Mag; Value Y[]; TimeFunction hs[]; }
    }
  }
}

// The magnetic field is the unknown ("h-phi" formulation, as in tutorial 12):
// edge functions in the pellet, where "curl h = j", and the gradient of a
// scalar potential in the air, where "curl h = 0". In the (r, y) half-plane the
// air is simply connected, as the pellet touches the axis: no cut is needed
// (a ring would need one, to carry its net current).
FunctionSpace {
  { Name Hcurl_h_Mag; Type Form1;
    BasisFunction {
      { Name se; NameOfCoef he; Function BF_Edge;
        Support Vol_C_Mag; Entity EdgesOf[ All, Not Sur_Skin_Mag ]; }
      { Name sn; NameOfCoef phin; Function BF_GradNode;
        Support Vol_Mag; Entity NodesOf[ Air ]; }
    }
    Constraint {
      { NameOfCoef phin; EntityType NodesOf;
        NameOfConstraint MagneticScalarPotential; }
    }
  }
}

// Faraday's law, "curl (rho(curl h) curl h) + mu dh/dt = 0". With "h" as
// unknown the power law is evaluated in the direction in which it is a power
// (the other way around, "j = sigma(e) e", it is a root with an infinite slope
// at "e = 0").
Formulation {
  { Name MagDyn_h; Type FemEquation;
    Quantity {
      { Name h; Type Local; NameOfSpace Hcurl_h_Mag; }
    }
    Equation {
      Integral { DtDof[ mu[] * Dof{h}, {h} ];
        In Vol_Mag; Jacobian Vol; Integration Int; }
      Integral { [ rho[{d h}] * Dof{d h}, {d h} ];
        In Vol_C_Mag; Jacobian Vol; Integration Int; }
      Integral { JacNL[ dedj_NL[{d h}] * Dof{d h}, {d h} ];
        In Vol_C_Mag; Jacobian Vol; Integration Int; }
    }
  }
}

// The nonlinear iteration of one time step is used in the two time loops of
// the resolution below. Instead of writing it twice it is declared as a macro:
// the lines between "Macro <name>" and "Return" are not interpreted here, but
// wherever "Call <name>;" appears, as if they were written there (macros are
// declared outside of the objects, and before they are called).
//
// Where the current density of an iterate is too large the electric field is
// too large by that excess to the power "n": a Newton increment can make the
// residual larger by orders of magnitude, after which the iteration needs many
// steps to come back (each of them only divides the excess of current density
// by about n / (n - 1)), or overflows. The line search halves such an
// increment until the residual decreases, down to 1/16 of it; if that does not
// help the loop stops, as when it reaches "NLIterMax" iterations.
Macro SolveTimeStep
  If(NonlinearSolver == 0)
    IterativeLoopAdvanced[NLIterMax, 1,
      System { {A, 1e-6, 1e-8 * hmax * rBulk, Solution LinfNorm} } ] {
      GenerateJac[A]; SolveJac[A];
      Evaluate[ $iterations = $iterations + 1 ];
    }
  Else
    IterativeLoopAdvanced[NLIterMax, 1,
      System { {A, 1e-6, 1e-8 * hmax * rBulk, Solution LinfNorm} },
      LineSearch { 1/16 } ] {
      GenerateJac[A]; SolveJac[A];
      Evaluate[ $iterations = $iterations + 1 ];
    }
  EndIf
Return

Resolution {
  { Name Mag;
    System {
      { Name A; NameOfFormulation MagDyn_h; }
    }
    Operation {
      InitSolution[A]; SaveSolution[A];
      Evaluate[ $steps = 0, $iterations = 0 ];

      If(TimeStepping == 0)
        // Implicit Euler scheme with fixed time steps. Each step starts from
        // the solution of the previous one. If the nonlinear iteration of a
        // step does not converge, the time loop goes on with what it has.
        TimeLoopTheta[0, tmax, Tramp / NbSteps, 1] {
          Call SolveTimeStep;
          SaveSolution[A];
          Evaluate[ $steps = $steps + 1 ];
        }

      Else
        // Implicit Euler scheme with adaptive time steps, between "Tramp /
        // 1e4" and "Tramp / 6", starting with "Tramp / 60". The operations of
        // the first block solve a time step. The step is accepted if the
        // nonlinear iteration has converged and if the estimate of the time
        // integration error of system "A" (the difference between the
        // solution and its extrapolation from the previous steps, the
        // "predictor") is below the given tolerances; the operations of the
        // second block are then performed, and the next step is larger.
        // Otherwise the step is solved again, with a smaller time step. The
        // time steps thus follow the difficulty of the nonlinear problem:
        // there is no need to guess a step that is small enough all along.
        // The loop makes steps end at the times of the list, where the
        // applied field has a kink.
        //
        // "TimeLoopAdaptive" starts the nonlinear iteration from the
        // predictor. An extrapolation puts too much current where the current
        // density is close to "jc", which is the wrong side to start from
        // (see above): the solution of the last accepted step, kept in the
        // vector "x" by "CopySolution", is a better starting point.
        CopySolution[A, 'x'];
        TimeLoopAdaptive[0, tmax, Tramp / 60, Tramp / 1e4, Tramp / 6, "Euler",
          List[{Tramp}], System { {A, 0.02, 0.02 * hmax * rBulk, LinfNorm} } ] {
          CopySolution['x', A];
          Call SolveTimeStep;
        }{
          CopySolution[A, 'x'];
          SaveSolution[A];
          Evaluate[ $steps = $steps + 1 ];
        }
      EndIf

      Print[ {$steps, $iterations},
        Format "Time steps: %g, nonlinear iterations: %g" ];
    }
  }
}

PostProcessing {
  { Name MagDyn_h; NameOfFormulation MagDyn_h;
    Quantity {
      { Name h;
        Value {
          Term { [ {h} ]; In Vol_Mag; Jacobian Vol; }
        }
      }
      { Name b;
        Value {
          Term { [ mu[] * {h} ]; In Vol_Mag; Jacobian Vol; }
        }
      }
      // Current density, which is perpendicular to the plane, over "jc"
      { Name j;
        Value {
          Term { [ CompZ[{d h}] / jc ]; In Vol_C_Mag; Jacobian Vol; }
        }
      }
      // Applied flux density [T]
      { Name ba;
        Value {
          Term { Type Global; [ mu0 * hs[] ]; In Vol_C_Mag; }
        }
      }
      // Average magnetization of the pellet along its axis, times mu0 [T]:
      // the magnetic moment of the currents over the volume of the pellet
      // (with "VolAxi" the integrals are per radian)
      { Name m;
        Value {
          Integral { [ -mu0 * X[] * CompZ[{d h}] / (rBulk^2 * hBulk) ];
            In Vol_C_Mag; Jacobian Vol; Integration Int; }
        }
      }
      // Joule losses [W]
      { Name Losses;
        Value {
          Integral { [ 2 * Pi * rho[{d h}] * SquNorm[{d h}] ];
            In Vol_C_Mag; Jacobian Vol; Integration Int; }
        }
      }
    }
  }
}

PostOperation {
  { Name Map; NameOfPostProcessing MagDyn_h;
    Operation {
      Print[ b, OnElementsOf Vol_Mag, File "b.pos" ];
      Print[ j, OnElementsOf Vol_C_Mag, File "j.pos" ];
      // Applied flux density, magnetization and losses as functions of time:
      // the magnetization that is left at the end is that of the "magnet"
      Print[ ba, OnRegion Vol_C_Mag, Format TimeTable, File "ba.txt" ];
      Print[ m[Vol_C_Mag], OnGlobal, Format TimeTable, File "m.txt" ];
      Print[ Losses[Vol_C_Mag], OnGlobal, Format TimeTable,
        File "losses.txt" ];
    }
  }
}
