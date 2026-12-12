// The time loops on nonlinear and linear problems, with the different ways of
// generating and solving the systems, and of controlling the time steps.
//
// The problems are ordinary differential equations, of first order, or of
// second order with the Newmark scheme (the same equation at each node of a
// mesh, the solution being uniform):
//
//   Problem 0: u' + u + u^3 = f (nonlinear),
//   Problem 1: u' + u = f (linear),
//   Problem 2: d/dt(q(u)) + u = f with q(u) = u + u^3/3, written with the time
//              derivative of the whole term (Dt[q[{u}]]),
//   Problem 3: the same, written as dq/du du/dt (DtDof[dq[{u}] Dof{u}]), whose
//              coefficient is that of the current time step (of first order,
//              but with the midpoint rule),
//
// with f(t) = sin(2t) and u(0) = 0 (u'' + ... and u'(0) = 0 with Newmark), and
// a circuit (resolution "Circuit"): a nonlinear resistor R(I) = 1 + I^2 with an
// electromotive force E(t) in series with an inductor L = 1, the equation of
// Problem 0 (I' + (1 + I^2) I = E), whose equation of the resistor is
// algebraic: it holds at each time step, even if the initial solution does not
// satisfy it (E = 1, Source 1), which the Crank-Nicolson scheme would otherwise
// never damp (the error would alternate in sign at each time step). With the
// midpoint rule it holds at the middle of the time step, or at the time steps
// if its terms are not weighted by the scheme (NeverDt, Rule 1).
//
// The time loops (Scheme):
//
//   0: TimeLoopTheta with theta = 1/2 (Crank-Nicolson), of second order,
//   1: TimeLoopMidpoint with theta = 1/2 (the midpoint rule), of second order,
//   2: TimeLoopNewmark with beta = 1/4 and gamma = 1/2, of second order,
//   3: TimeLoopAdaptive (Method 0: trapezoidal, 1: Euler, 2: Gear_2), which
//      rejects the time steps whose error is too large,
//   4: TimeLoopTheta with theta = 1 (implicit Euler), of first order,
//   5: TimeLoopRungeKutta with the classical Runge-Kutta method (explicit, for
//      linear problems, with the matrices of GenerateSeparate: Problem 1 only),
//      of fourth order,
//   6: TimeLoopBDF (the backward differentiation formula, of order BDFOrder,
//      2 by default, with the times of the past solutions), of second order.
//
// TimeLoopAdaptive is also run with constant time steps (AdaptiveFixed 1: the
// minimum and maximum time steps are the same, the tolerances are large).
//
// The systems are generated and solved (Algorithm) by
//
//   0: Newton's method, IterativeLoop { GenerateJac; SolveJac } (with JacNL
//      terms, and DtDofJacNL terms for Dt),
//   1: the same loop written by hand (While, GetResidual),
//   2: Picard iterations, IterativeLoopAdvanced { Generate; Solve } (the
//      nonlinear terms written as c({u}) Dof{u}; IterativeLoop needs
//      SolveJac),
//   3: the same loop written by hand,
//   4: IterativeLoopAdvanced (Newton),
//   5: SolveJac_AdaptRelax (Newton),
//   6: SolveNL (PETSc's SNES, Newton),
//   7: GenerateOnly (Picard): the linear terms (MatrixIndex[1]) are generated
//      once (again if the time step changes), the other ones at each iteration
//      (for the circuit, whose global terms are in block 0: a local quantity
//      in block 1),
//   8: GenerateCumulative (Picard): the terms with time derivative, then the
//      other ones,
//   9: GenerateGroup and GenerateGroupCumulative (Picard): region by region,
//  10: GenerateJacGroup and GenerateJacGroupCumulative (Newton),
//  11: GenerateSeparate and Update (linear), the source being the expression
//      of Update,
//  12: Generate and Solve at the first time step, then GenerateRHS and
//      SolveAgain (linear).
//
// The time steps (Steps) are
//
//   0: constant,
//   1: constant, a first attempt at one time step out of three (a single
//      iteration) being rejected (SetTime, SetTimeStep, RemoveLastSolution)
//      and the time step computed again,
//   2: rejected at one time step out of three after the first attempt and
//      computed again with two time steps of half the size (SetDTime), as when
//      a nonlinear loop does not converge (see e.g. the Superconductors
//      model),
//   3: the same without RemoveLastSolution (the solution of the rejected time
//      step is the starting point of the next attempt),
//   4: variable (the time step is an expression of $TimeStep: 1/2 and 3/2 of
//      the constant one, alternately),
//   5: theta = 1 at the first time step,
//   6: constant, with SetExtrapolationOrder[2],
//   7: two time loops: the first one stops in the middle of the interval
//      (Break), the second one goes on from there,
//   8: a restart: Stage 1 goes to the middle of the interval and saves the
//      solutions; Stage 2 goes on from them (getdp -restart -res).
//
// The solution at t = 2 is compared with that of an accurate integration of
// the equation (by scipy's solve_ivp): its error is that of a second order
// scheme (first order for Scheme 4, and for Problem 3 with TimeLoopTheta and
// TimeLoopNewmark; fourth order for Scheme 5; larger with Steps 4 and 5). With
// the same time steps (those of Steps 0 with Steps 0, 1, 6, 7 and 8, or those
// of Steps 2 and 3), all the ways of generating and solving the systems give
// the same solution, given for 50 time steps. The time steps of
// TimeLoopAdaptive must have been rejected at least once.
//
// The resolution "RL" is a circuit with a voltage source E(t) (a constraint
// with a TimeFunction), a resistor R(t) and an inductor L, whose current is
// I = sin(3t) (L I' + R I = E): its rows are algebraic but that of the
// inductor, and its initial voltage is consistent. RLVariant 1 writes the
// resistor with a NeverDt term and a term without time derivative (the
// algebraic rows hold at each time step, whatever their terms), RLVariant 2
// uses GenerateSeparate and Update, and RLVariant 3 switches the inductor off
// at t = 1/2 (its row becomes algebraic). It is run with TimeLoopTheta (theta
// = 1/2) or TimeLoopBDF (Scheme 6, also with a restart, Stage 1 and 2: the
// constraints of the solutions read again are those of their times). The
// largest error on I is that of a second order scheme, and the variants give
// the same solution as the reference. The resolution "Dirichlet" solves u' +
// u = f on the mesh, with u imposed (a constraint with a TimeFunction) on the
// nodes of the first region: the time derivatives of the other ones use the
// values of the constraint at the past time steps, also after a restart.

Group {
  Omega_1 = Region[1]; Omega_2 = Region[2];
  Omega = Region[{Omega_1, Omega_2}];
  R_1 = Region[1001]; L_1 = Region[1002];
  Circuit = Region[{R_1, L_1}];
  RL_S = Region[1101]; RL_R = Region[1102]; RL_L = Region[1103];
  RLCircuit = Region[{RL_S, RL_R, RL_L}];
}

Function {
  DefineConstant[ Scheme = 0, Problem = 0, Algorithm = 0, Steps = 0, Method = 0,
    Source = 0, Rule = 0, Stage = 0, NbSteps = 50, BDFOrder = 2,
    AdaptiveFixed = 0, RLVariant = 0 ];
  TMax = 2;
  // the end of the time loops (the middle of the interval at the first stage
  // of a restart)
  TEnd = (Stage == 1) ? TMax / 2 : TMax;
  TimeOrder = (Scheme == 2) ? 2 : 1;
  // Picard iterations (c({u}) Dof{u}) or Newton's method (residual and JacNL)
  UsePicard = (Algorithm == 2 || Algorithm == 3 || Algorithm == 7 ||
               Algorithm == 8 || Algorithm == 9 || Algorithm == 11 ||
               Algorithm == 12);

  f[] = Sin[2 * $Time];
  // (with Update, the source is the expression of Update)
  src[] = (Algorithm == 11) ? 1 : f[];
  E[] = (Source == 0) ? Sin[2 * $Time] : 1;
  q[] = $1 + $1^3 / 3;
  dq[] = 1 + $1^2;
  // the terms with time derivative (p1) and the other ones (p2), generated
  // one after the other with GenerateCumulative ($part 1 and 2), or together
  p1[] = ($part != 2);
  p2[] = ($part != 1);
  // the time step and theta
  dt[] = (Steps == 4) ? TMax / NbSteps * (Fmod[$TimeStep, 2] ? 1.5 : 0.5) :
         TMax / NbSteps;
  theta[] = (Scheme == 4 || (Steps == 5 && $TimeStep < 1)) ? 1 : 0.5;
  // the time steps and the tolerances of TimeLoopAdaptive
  dtInit = AdaptiveFixed ? TMax / NbSteps : TMax / 100;
  dtMin = AdaptiveFixed ? TMax / NbSteps : 1e-6;
  dtMax = AdaptiveFixed ? TMax / NbSteps : TMax / 4;
  tolLTE = AdaptiveFixed ? 1e10 : 1e-5;

  // the RL circuit, on [0, 1] (to 1/2 at the first stage of a restart)
  RLEnd = (Stage == 1) ? 0.5 : 1;
  rlI[] = Sin[3 * $Time];
  rlDI[] = 3 * Cos[3 * $Time];
  rlR[] = 2 + 1.5 * Sin[4 * $Time];
  rlL[] = (RLVariant == 3 && $Time > 0.5 + 1e-9) ? 0 : 0.5;
  rlE[] = rlL[] * rlDI[] + rlR[] * rlI[];
  // the solution of u' + u = f (resolution Dirichlet)
  uLin[] = (Sin[2 * $Time] - 2 * Cos[2 * $Time] + 2 * Exp[-$Time]) / 5;
  // the largest errors with 50 time steps, for TimeLoopTheta and TimeLoopBDF,
  // of RL (RLVariant 0, 1 and 2, then 3) and of Dirichlet, and their currents
  // (or u) at t = 1 and largest errors after t = 1/2
  rlError50() = { 2.2e-4, 1.4e-4, 8e-5, 8.5e-4, 5.7e-4, 6.2e-4 };
  rlU50() = { 0.14128222126618, 0.141120008059866, 0.495411030124077,
    0.141742546969331, 0.141120008059866, 0.495425392231279 };
  rlEmax50() = { 0.000162213206314238, 0, 5.89663284930597e-05,
    0.000622538909464593, 0, 0.000162288466971722 };

  // the solutions at TMax of the problems 0 to 3 (first and second order)
  uExact() = {
    0.11467182124013, (Sin[4] - 2 * Cos[4] + 2 * Exp[-2]) / 5,
    0.182148568864739, 0.182148568864739,
    0.785556511966488, (2 * Sin[2] - Sin[4]) / 3,
    0.476570699288093, 0.476570699288093 };
  // their errors with 50 time steps (at most), for the time loops 0 to 4 (the
  // methods 0 to 2 of TimeLoopAdaptive in the place of 3)
  error50() = {
    7e-5, 2e-5, 1.2e-5, 4e-3,
    2e-4, 2e-4, 2e-4, 2e-4,
    9e-4, 1e-3, 4.5e-4, 2.5e-3,
    0, 0, 0, 0,
    1.5e-2, 2e-2, 2e-2, 2.5e-2,
    0, 1e-8, 0, 0,
    4.5e-4, 4.5e-4, 4e-4, 1.6e-4 };
  errorAdaptive() = {
    1.5e-4, 1e-4, 2.5e-4, 5e-3,
    2.5e-3, 3e-3, 3e-3, 4e-3,
    3e-4, 1.5e-4, 2.5e-4, 2e-4 };
  // and with constant time steps (AdaptiveFixed 1)
  errorAdaptiveFixed() = {
    4.5e-4, 4.5e-4, 4.5e-4, 5e-3,
    1.6e-2, 2e-2, 2e-2, 2.5e-2,
    7.5e-4, 7.5e-4, 1e-3, 1e-3 };
  // the factors of the errors of the time steps of Steps 0 to 8
  errorSteps() = { 1, 1, 1, 1, 2.5, 3.5, 1, 1, 1 };
  // the solutions with 50 constant time steps (Steps 0, 1, 6, 7 and 8), for
  // the time loops 0 to 4 (but 3)
  u50() = {
    0.114723216615037, 0.16424475815403, 0.182139538165928, 0.179042975661791,
    0.114829512519038, 0.164376241614791, 0.182310077129287, 0.182298119459128,
    0.784838171220641, 0.857642412679531, 0.476238101179258, 0.474746594381568,
    0, 0, 0, 0,
    0.10285816296717, 0.149231589321919, 0.166339896122529, 0.163318326894427,
    0, 0, 0, 0,
    0.114998899428693, 0.164561106411452, 0.18245047654689, 0.182262858975643 };
  // and with the time steps of Steps 2 and 3 (0 if not computed)
  u50Halved() = {
    0.114706427338088, 0.164242139064256, 0.182145425733206, 0,
    0.114769170749238, 0, 0.182247775687007, 0,
    0, 0, 0, 0,
    0, 0, 0, 0,
    0.105829646554488, 0, 0, 0,
    0, 0, 0, 0,
    0.114906438749493, 0, 0.182482530979074, 0 };
}

Jacobian { { Name J; Case { { Region All; Jacobian Lin; } } } }

Integration {
  { Name I; Case { { Type Gauss;
        Case { { GeoElement Line; NumberOfPoints 4; } } } } }
}

Constraint {
  // the source of the RL circuit, and the consistent initial voltage of the
  // inductor, -L I'(0)
  { Name RLSource;
    Case {
      { Region RL_S; Value 1; TimeFunction rlE[]; }
      { Region RL_L; Type Init; Value -1.5; }
    }
  }
  { Name Dirichlet;
    Case {
      { Region Omega_1; Value 1; TimeFunction uLin[]; }
    }
  }
  { Name RLNetwork; Type Network;
    Case RLCircuit { { Region RL_S; Branch {1, 2}; }
      { Region RL_R; Branch {2, 3}; } { Region RL_L; Branch {3, 1}; } }
  }
  { Name Network; Type Network;
    Case Circuit { { Region R_1; Branch {1, 2}; } { Region L_1; Branch {2, 1}; } }
  }
}

FunctionSpace {
  { Name HRL; Type Scalar;
    BasisFunction { { Name sr; NameOfCoef ir; Function BF_Region;
        Support RLCircuit; Entity RLCircuit; } }
    GlobalQuantity {
      { Name I; Type AliasOf; NameOfCoef ir; }
      { Name U; Type AssociatedWith; NameOfCoef ir; }
    }
    Constraint { { NameOfCoef U; EntityType Region;
        NameOfConstraint RLSource; } }
  }
  { Name HDirichlet; Type Form0;
    BasisFunction { { Name sn; NameOfCoef un; Function BF_Node; Support Omega;
        Entity NodesOf[All]; } }
    Constraint { { NameOfCoef un; EntityType NodesOf;
        NameOfConstraint Dirichlet; } }
  }
  { Name H; Type Form0;
    BasisFunction { { Name sn; NameOfCoef un; Function BF_Node; Support Omega;
        Entity NodesOf[All]; } }
  }
  { Name Hv; Type Form0;
    BasisFunction { { Name sn; NameOfCoef vn; Function BF_Node; Support Omega;
        Entity NodesOf[All]; } }
  }
  { Name HCircuit; Type Scalar;
    BasisFunction { { Name sr; NameOfCoef ir; Function BF_Region;
        Support Circuit; Entity Circuit; } }
    GlobalQuantity {
      { Name I; Type AliasOf; NameOfCoef ir; }
      { Name U; Type AssociatedWith; NameOfCoef ir; }
    }
  }
}

Formulation {
  { Name RL; Type FemEquation;
    Quantity {
      { Name I; Type Global; NameOfSpace HRL [I]; }
      { Name U; Type Global; NameOfSpace HRL [U]; }
    }
    Equation {
      // resistor: U + R(t) I = 0
      If(RLVariant == 1)
        GlobalTerm { NeverDt[ Dof{U}, {I} ]; In RL_R; }
      Else
        GlobalTerm { [ Dof{U}, {I} ]; In RL_R; }
      EndIf
      GlobalTerm { [ rlR[] * Dof{I}, {I} ]; In RL_R; }
      // inductor: U + L I' = 0
      GlobalTerm { [ Dof{U}, {I} ]; In RL_L; }
      GlobalTerm { DtDof[ rlL[] * Dof{I}, {I} ]; In RL_L; }
      GlobalEquation { Type Network; NameOfConstraint RLNetwork;
        { Node {I}; Loop {U}; Equation {U}; In RLCircuit; } }
    }
  }
  { Name Dirichlet; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace HDirichlet; } }
    Equation {
      Integral { DtDof[ Dof{u}, {u} ]; In Omega; Jacobian J; Integration I; }
      Integral { [ Dof{u}, {u} ]; In Omega; Jacobian J; Integration I; }
      Integral { [ -f[], {u} ]; In Omega; Jacobian J; Integration I; }
    }
  }
  { Name Ode; Type FemEquation;
    Quantity { { Name u; Type Local; NameOfSpace H; } }
    Equation {
      // the linear terms (in a block of their own for GenerateOnly)
      If(Algorithm == 7)
        If(TimeOrder == 2)
          Integral { DtDtDof[ Dof{u}, {u} ]; In Omega; Jacobian J;
            Integration I; MatrixIndex[1]; }
        ElseIf(Problem == 0 || Problem == 1)
          Integral { DtDof[ Dof{u}, {u} ]; In Omega; Jacobian J;
            Integration I; MatrixIndex[1]; }
        EndIf
        Integral { [ Dof{u}, {u} ]; In Omega; Jacobian J; Integration I;
          MatrixIndex[1]; }
      Else
        If(TimeOrder == 2)
          Integral { DtDtDof[ p1[] * Dof{u}, {u} ]; In Omega; Jacobian J;
            Integration I; }
        ElseIf(Problem == 0 || Problem == 1)
          Integral { DtDof[ p1[] * Dof{u}, {u} ]; In Omega; Jacobian J;
            Integration I; }
        EndIf
        Integral { [ p2[] * Dof{u}, {u} ]; In Omega; Jacobian J;
          Integration I; }
      EndIf
      // the nonlinear time derivatives
      If(Problem == 2)
        If(UsePicard)
          Integral { Dt[ p1[] * (1 + {u}^2 / 3) * Dof{u}, {u} ]; In Omega;
            Jacobian J; Integration I; }
        Else
          Integral { Dt[ p1[] * q[{u}], {u} ]; In Omega; Jacobian J;
            Integration I; }
          Integral { DtDofJacNL[ p1[] * dq[{u}] * Dof{u}, {u} ]; In Omega;
            Jacobian J; Integration I; }
        EndIf
      ElseIf(Problem == 3)
        Integral { DtDof[ p1[] * dq[{u}] * Dof{u}, {u} ]; In Omega;
          Jacobian J; Integration I; }
      EndIf
      // the nonlinear term and the source
      If(Problem == 0)
        If(UsePicard)
          Integral { [ p2[] * {u}^2 * Dof{u}, {u} ]; In Omega; Jacobian J;
            Integration I; }
        Else
          Integral { [ p2[] * {u}^3, {u} ]; In Omega; Jacobian J;
            Integration I; }
          Integral { JacNL[ p2[] * 3 * {u}^2 * Dof{u}, {u} ]; In Omega;
            Jacobian J; Integration I; }
        EndIf
      EndIf
      Integral { [ -p2[] * src[], {u} ]; In Omega; Jacobian J; Integration I; }
    }
  }
  { Name Circuit; Type FemEquation;
    Quantity {
      { Name I; Type Global; NameOfSpace HCircuit [I]; }
      { Name U; Type Global; NameOfSpace HCircuit [U]; }
      { Name u; Type Local; NameOfSpace H; }
    }
    Equation {
      // (with GenerateOnly, a local quantity whose linear terms are in a block
      // of their own, the system being in block 0: u' + u = f)
      If(Algorithm == 7)
        Integral { DtDof[ Dof{u}, {u} ]; In Omega; Jacobian J; Integration I;
          MatrixIndex[1]; }
        Integral { [ Dof{u}, {u} ]; In Omega; Jacobian J; Integration I;
          MatrixIndex[1]; }
        Integral { [ -f[], {u} ]; In Omega; Jacobian J; Integration I; }
      EndIf
      // resistor: U + R(I) I - E = 0
      If(Rule == 0)
        GlobalTerm { [ Dof{U}, {I} ]; In R_1; }
        GlobalTerm { [ (1 + {I}^2) * Dof{I}, {I} ]; In R_1; }
        GlobalTerm { [ -E[], {I} ]; In R_1; }
      Else
        GlobalTerm { NeverDt[ Dof{U}, {I} ]; In R_1; }
        GlobalTerm { NeverDt[ (1 + {I}^2) * Dof{I}, {I} ]; In R_1; }
        GlobalTerm { NeverDt[ -E[], {I} ]; In R_1; }
      EndIf
      // inductor: U + L dI/dt = 0
      GlobalTerm { [ Dof{U}, {I} ]; In L_1; }
      GlobalTerm { DtDof[ Dof{I}, {I} ]; In L_1; }
      GlobalEquation { Type Network; NameOfConstraint Network;
        { Node {I}; Loop {U}; Equation {U}; In Circuit; } }
    }
  }
  // two systems solved one after the other: u' + u = v and v' = 2 cos(2t)
  { Name Lagged; Type FemEquation;
    Quantity {
      { Name u; Type Local; NameOfSpace H; }
      { Name v; Type Local; NameOfSpace Hv; }
    }
    Equation {
      Integral { DtDof[ Dof{u}, {u} ]; In Omega; Jacobian J; Integration I; }
      Integral { [ Dof{u}, {u} ]; In Omega; Jacobian J; Integration I; }
      Integral { [ -{v}, {u} ]; In Omega; Jacobian J; Integration I; }
    }
  }
  { Name Driver; Type FemEquation;
    Quantity { { Name v; Type Local; NameOfSpace Hv; } }
    Equation {
      Integral { DtDof[ Dof{v}, {v} ]; In Omega; Jacobian J; Integration I; }
      Integral { [ -2 * Cos[2 * $Time], {v} ]; In Omega; Jacobian J;
        Integration I; }
    }
  }
}

// generates and solves the system A at a time step
Macro SolveStep
  If(Algorithm == 0)
    IterativeLoop[100, 1e-13, 1] { GenerateJac[A]; SolveJac[A]; }
  ElseIf(Algorithm == 1 || Algorithm == 3)
    Evaluate[ $residual = 1, $iteration = 0 ];
    While[ $residual > 1e-13 && $iteration < 100 ] {
      If(Algorithm == 1)
        GenerateJac[A]; SolveJac[A];
      Else
        Generate[A]; Solve[A];
      EndIf
      Generate[A]; GetResidual[A, $residual];
      Evaluate[ $iteration = $iteration + 1 ];
    }
  ElseIf(Algorithm == 2)
    IterativeLoopAdvanced[100, 1,
      System { { A, 1e-13, 1e-14, Solution MeanL2Norm } } ] {
      Generate[A]; Solve[A];
    }
  ElseIf(Algorithm == 4)
    IterativeLoopAdvanced[100, 1,
      System { { A, 1e-13, 1e-14, Residual MeanL2Norm } } ] {
      GenerateJac[A]; SolveJac[A];
    }
  ElseIf(Algorithm == 5)
    IterativeLoop[100, 1e-13, 1] {
      GenerateJac[A]; SolveJac_AdaptRelax[A, List[{1, 0.5, 0.25}], 0];
    }
  ElseIf(Algorithm == 6)
    SolveNL[A];
  ElseIf(Algorithm == 7)
    // the linear terms, again if the time step has changed (or theta, at the
    // second time step with Steps 5, or the order of the BDF, at the second
    // time step, and its coefficients, with variable time steps)
    Test[$DTime != $dtBlock || $TimeStep <= 2 || (Scheme == 6 && Steps >= 2)] {
      GenerateOnly[A, {1}];
      Evaluate[ $dtBlock = $DTime ];
    }
    IterativeLoopAdvanced[100, 1,
      System { { A, 1e-13, 1e-14, Solution MeanL2Norm } } ] {
      GenerateOnly[A, {0}]; Solve[A];
    }
  ElseIf(Algorithm == 8)
    IterativeLoopAdvanced[100, 1,
      System { { A, 1e-13, 1e-14, Solution MeanL2Norm } } ] {
      Evaluate[ $part = 1 ]; Generate[A];
      Evaluate[ $part = 2 ]; GenerateCumulative[A];
      Evaluate[ $part = 0 ]; Solve[A];
    }
  ElseIf(Algorithm == 9)
    IterativeLoopAdvanced[100, 1,
      System { { A, 1e-13, 1e-14, Solution MeanL2Norm } } ] {
      GenerateGroup[A, Omega_1]; GenerateGroupCumulative[A, Omega_2];
      Solve[A];
    }
  ElseIf(Algorithm == 10)
    IterativeLoop[100, 1e-13, 1] {
      GenerateJacGroup[A, Omega_1]; GenerateJacGroupCumulative[A, Omega_2];
      SolveJac[A];
    }
  ElseIf(Algorithm == 11)
    Update[A, f[]]; Solve[A];
  ElseIf(Algorithm == 12)
    // (the matrix of the second time step of the BDF is that of order 2)
    Test[$TimeStep <= 2] { Generate[A]; Solve[A]; }
      { GenerateRHS[A]; SolveAgain[A]; }
  EndIf
  If(IsCircuit && (Scheme != 1 || Rule == 1))
    Call CheckResistor;
  EndIf
Return

// a time step
Macro Step
  If(Steps == 1)
    Test[Fmod[$TimeStep, 3] == 0 && $retried == 0] {
      // a failed attempt (a single iteration), then back to the previous time
      // step
      GenerateJac[A]; SolveJac[A];
      SetTime[$Time - $DTime]; SetTimeStep[$TimeStep - 1];
      RemoveLastSolution[A];
      Evaluate[ $retried = 1, $rejected = $rejected + 1 ];
    }{
      Call SolveStep; SaveSolution[A];
      Evaluate[ $retried = 0 ];
    }
  ElseIf(Steps == 2 || Steps == 3)
    Call SolveStep;
    Test[$half == 0 && Fmod[$TimeStep, 3] == 0] {
      // back to the previous time step, then two time steps of half the size
      SetTime[$Time - $DTime]; SetTimeStep[$TimeStep - 1];
      If(Steps == 2)
        RemoveLastSolution[A];
      EndIf
      SetDTime[$DTime / 2];
      Evaluate[ $half = 2, $rejected = $rejected + 1 ];
    }{
      SaveSolution[A];
      Test[$half > 0] {
        Evaluate[ $half = $half - 1 ];
        Test[$half == 0] { SetDTime[TMax / NbSteps]; }
      }
    }
  Else
    Call SolveStep; SaveSolution[A];
    If(Steps == 7)
      Test[T0 == 0 && $Time > TMax / 2 - 1e-9] { Break; }
    EndIf
  EndIf
Return

// the time loop of Scheme, from T0 to TEnd
Macro Loop
  If(Scheme == 0 || Scheme == 4)
    If(Steps == 4)
      TimeLoopTheta[T0, TEnd, dt[], theta[]] { Call Step; }
    Else
      TimeLoopTheta[T0, TEnd, TMax / NbSteps, theta[]] { Call Step; }
    EndIf
  ElseIf(Scheme == 1)
    If(Steps == 4)
      TimeLoopMidpoint[T0, TEnd, dt[], theta[]] { Call Step; }
    Else
      TimeLoopMidpoint[T0, TEnd, TMax / NbSteps, theta[]] { Call Step; }
    EndIf
  ElseIf(Scheme == 2)
    TimeLoopNewmark[T0, TEnd, TMax / NbSteps, 0.25, 0.5] { Call Step; }
  ElseIf(Scheme == 6)
    If(Steps == 4)
      TimeLoopBDF[T0, TEnd, dt[], BDFOrder] { Call Step; }
    Else
      TimeLoopBDF[T0, TEnd, TMax / NbSteps, BDFOrder] { Call Step; }
    EndIf
  ElseIf(Scheme == 5)
    TimeLoopRungeKutta[A, T0, TEnd, TMax / NbSteps,
      {0, 0, 0, 0,  0.5, 0, 0, 0,  0, 0.5, 0, 0,  0, 0, 1, 0},
      {1 / 6, 1 / 3, 1 / 3, 1 / 6}, {0, 0.5, 0.5, 1}];
  Else
    If(Method == 0)
      TimeLoopAdaptive[T0, TEnd, dtInit, dtMin, dtMax, "Trapezoidal",
        List[{TMax}], System { { A, tolLTE, tolLTE, LinfNorm } } ] {
        Call SolveStep; Evaluate[ $tries = $tries + 1 ];
      }{
        SaveSolution[A]; Evaluate[ $steps = $steps + 1 ];
      }
    ElseIf(Method == 1)
      TimeLoopAdaptive[T0, TEnd, dtInit, dtMin, dtMax, "Euler",
        List[{TMax}], System { { A, tolLTE, tolLTE, LinfNorm } } ] {
        Call SolveStep; Evaluate[ $tries = $tries + 1 ];
      }{
        SaveSolution[A]; Evaluate[ $steps = $steps + 1 ];
      }
    Else
      TimeLoopAdaptive[T0, TEnd, dtInit, dtMin, dtMax, "Gear_2",
        List[{TMax}], System { { A, tolLTE, tolLTE, LinfNorm } } ] {
        Call SolveStep; Evaluate[ $tries = $tries + 1 ];
      }{
        SaveSolution[A]; Evaluate[ $steps = $steps + 1 ];
      }
    EndIf
  EndIf
Return

// the resolution of Problem (or of the circuit)
Macro Run
  If(Algorithm == 6)
    SetGlobalSolverOptions["-snes_rtol 1e-14 -snes_atol 1e-14 -snes_stol 0"];
  EndIf
  If(Steps == 6)
    SetExtrapolationOrder[2];
  EndIf
  Evaluate[ $part = 0, $retried = 0, $half = 0, $rejected = 0, $tries = 0,
    $steps = 0, $dtBlock = 0 ];
  InitSolution[A];
  If(Scheme == 2)
    InitSolution[A];
  EndIf
  If(Algorithm == 11)
    GenerateSeparate[A];
  EndIf
  T0 = 0;
  Call Loop;
  If(Steps == 7)
    T0 = TMax / 2;
    Call Loop;
  EndIf
  If(Stage != 1)
    If(IsCircuit)
      PostOperation[Circuit];
    Else
      PostOperation[U];
    EndIf
    If(!IsCircuit || Source == 0)
      Call Check;
    EndIf
  EndIf
Return

// checks the solution $u at t = TMax
Macro Check
  // (the circuit is Problem 0; with the terms of the resistor at the time steps
  // the midpoint rule is the trapezoidal rule, and so it is with
  // GenerateSeparate)
  P = IsCircuit ? 0 : Problem;
  // (and the BDF of order 1 is implicit Euler)
  S = ((Scheme == 1 && (Algorithm == 11 || (IsCircuit && Rule == 1))) ? 0 :
       (Scheme == 6 && BDFOrder == 1) ? 4 : Scheme);
  uRef = uExact((TimeOrder - 1) * 4 + P);
  If(Scheme == 3 && AdaptiveFixed)
    errMax = errorAdaptiveFixed(Method * 4 + P) *
             (50 / NbSteps)^((Method == 1) ? 1 : 2);
  ElseIf(Scheme == 3)
    errMax = errorAdaptive(Method * 4 + P);
  Else
    errMax = error50(S * 4 + P) * errorSteps(Steps) *
             (50 / NbSteps)^((Scheme == 5) ? 4 :
                             (S == 4 || (P == 3 && (S == 0 || S == 2))) ? 1 :
                             2);
  EndIf
  Print[{TMax, $u, Abs[$u - uRef], errMax},
    Format "u(%g) = %.15g, error %.3e (at most %.3e)"];
  Test[Abs[$u - uRef] < errMax] { }{
    Error["Error larger than expected"]; }
  If(Steps == 1 || Steps == 2 || Steps == 3)
    Print[{$rejected}, Format "%g time steps rejected"];
    Test[$rejected > 0] { }{ Error["No time step rejected"]; }
  EndIf
  If(Scheme == 3 && !AdaptiveFixed)
    // (the time steps whose error is too large are solved again)
    Print[{$steps, $tries}, Format "%g time steps, %g solutions"];
    Test[$tries > $steps] { }{ Error["No time step rejected"]; }
    // (84 time steps and an error of 9e-3 with a first order corrector)
    If(Method == 0 && P == 0 && !IsCircuit)
      Test[$steps < 70] { }{ Error["Too many time steps"]; }
    EndIf
  EndIf
  If(NbSteps == 50 && Scheme != 3 && !(Scheme == 6 && BDFOrder > 2))
    uRef50 = 0;
    If(Steps == 0 || Steps == 1 || Steps == 6 || Steps == 7 || Steps == 8)
      uRef50 = u50(S * 4 + P);
    ElseIf(Steps == 2 || Steps == 3)
      uRef50 = u50Halved(S * 4 + P);
    EndIf
    If(uRef50)
      Print[{$u - uRef50}, Format "difference with the reference: %.3e"];
      Test[Abs[$u - uRef50] < 1e-10] { }{
        Error["Not the solution of the same time steps"]; }
    EndIf
  EndIf
Return

// checks the equation of the resistor at the current time step
Macro CheckResistor
  PostOperation[Circuit];
  Test[Abs[$residual] < 1e-10] { }{
    Print[{$Time, $residual}, Format "Resistor equation at t = %g: %g"];
    Error["Resistor equation not satisfied"];
  }
Return

// a time step of the RL circuit
Macro RLStep
  If(RLVariant == 2)
    GenerateSeparate[A]; Update[A];
  Else
    Generate[A];
  EndIf
  Solve[A]; SaveSolution[A];
  If(IsDirichlet)
    PostOperation[DirichletError];
  Else
    PostOperation[RLError];
  EndIf
  Evaluate[ $emax = Max[$emax, Abs[$e]],
    $emax2 = ($Time > 0.5 + 1e-9) ? Max[$emax2, Abs[$e]] : $emax2 ];
Return

// the time loop of the RL circuit, and its checks
Macro RLRun
  InitSolution[A];
  If(Stage != 2)
    SaveSolution[A];
  EndIf
  Evaluate[ $emax = 0, $emax2 = 0 ];
  If(Scheme == 6)
    TimeLoopBDF[0, RLEnd, 1 / NbSteps, 2] { Call RLStep; }
  Else
    TimeLoopTheta[0, RLEnd, 1 / NbSteps, 0.5] { Call RLStep; }
  EndIf
  If(Stage != 1)
    If(IsDirichlet)
      PostOperation[DirichletU];
    Else
      PostOperation[RLCurrent];
    EndIf
    S = (Scheme == 6) ? 1 : 0;
    V = IsDirichlet ? 2 : (RLVariant == 3) ? 1 : 0;
    errMax = rlError50(3 * S + V) * (50 / NbSteps)^2;
    Print[{$emax, errMax, $emax2, $u},
      Format "largest error %.3e (at most %.3e), %.15g after t = 1/2, %.15g at t = 1"];
    Test[$emax < errMax] { }{ Error["Error larger than expected"]; }
    If(NbSteps == 50)
      // (the same solution, at t = 1 and after t = 1/2, also after a restart)
      uRef50 = rlU50(3 * S + V);
      Print[{$u - uRef50}, Format "difference with the reference: %.3e"];
      Test[Abs[$u - uRef50] < 1e-10] { }{
        Error["Not the solution of the reference"]; }
      emaxRef = rlEmax50(3 * S + V);
      Test[Abs[$emax2 - emaxRef] < 1e-10] { }{
        Error["Not the error of the reference after t = 1/2"]; }
    EndIf
  EndIf
Return

Resolution {
  { Name RL;
    System { { Name A; NameOfFormulation RL; } }
    Operation { IsDirichlet = 0; Call RLRun; }
  }
  { Name Dirichlet;
    System { { Name A; NameOfFormulation Dirichlet; } }
    Operation { IsDirichlet = 1; Call RLRun; }
  }
  { Name Ode;
    System { { Name A; NameOfFormulation Ode; } }
    Operation { IsCircuit = 0; Call Run; }
  }
  { Name Circuit;
    System { { Name A; NameOfFormulation Circuit; } }
    Operation { IsCircuit = 1; Call Run; }
  }
  // u is solved with the v of the previous time step, at the current time
  // step as at the past one (first order)
  { Name Staggered;
    System {
      { Name A; NameOfFormulation Lagged; }
      { Name B; NameOfFormulation Driver; }
    }
    Operation {
      InitSolution[A]; InitSolution[B];
      If(Scheme == 0)
        TimeLoopTheta[0, TMax, TMax / NbSteps, 0.5] {
          Generate[A]; Solve[A]; SaveSolution[A];
          Generate[B]; Solve[B]; SaveSolution[B];
        }
      Else
        TimeLoopMidpoint[0, TMax, TMax / NbSteps, 0.5] {
          Generate[A]; Solve[A]; SaveSolution[A];
          Generate[B]; Solve[B]; SaveSolution[B];
        }
      EndIf
      PostOperation[ULagged];
      // (3.6e-2 with the v of two time steps before at the past time step)
      uRef = uExact(1);
      errMax = 2.5e-2 * (50 / NbSteps);
      Print[{TMax, $u, Abs[$u - uRef], errMax},
        Format "u(%g) = %.15g, error %.3e (at most %.3e)"];
      Test[Abs[$u - uRef] < errMax] { }{
        Error["Error larger than expected"]; }
    }
  }
}

PostProcessing {
  { Name RL; NameOfFormulation RL;
    Quantity {
      { Name I; Value { Term { [ {I} ]; In RL_L; } } }
      { Name e; Value { Term { [ {I} - rlI[] ]; In RL_L; } } }
    }
  }
  { Name Dirichlet; NameOfFormulation Dirichlet;
    Quantity {
      { Name u; Value { Term { [ {u} ]; In Omega; Jacobian J; } } }
      { Name e; Value { Term { [ {u} - uLin[] ]; In Omega; Jacobian J; } } }
    }
  }
  { Name U; NameOfFormulation Ode;
    Quantity { { Name u; Value { Term { [ {u} ]; In Omega; Jacobian J; } } } }
  }
  { Name ULagged; NameOfFormulation Lagged; NameOfSystem A;
    Quantity { { Name u; Value { Term { [ {u} ]; In Omega; Jacobian J; } } } }
  }
  { Name Circuit; NameOfFormulation Circuit;
    Quantity {
      { Name I; Value { Term { [ {I} ]; In Circuit; } } }
      { Name U; Value { Term { [ {U} ]; In Circuit; } } }
      // the residual of the equation of the resistor
      { Name ResistorResidual;
        Value { Term { [ {U} + (1 + {I}^2) * {I} - E[] ]; In R_1; } } }
    }
  }
}

PostOperation {
  { Name RLError; NameOfPostProcessing RL;
    Operation {
      Print[ e, OnRegion RL_L, Format Table, File "e.txt", LastTimeStepOnly,
        StoreInVariable $e ];
    }
  }
  { Name DirichletError; NameOfPostProcessing Dirichlet;
    Operation {
      Print[ e, OnPoint{1, 0, 0}, Format Table, File "e.txt", LastTimeStepOnly,
        StoreInVariable $e ];
    }
  }
  { Name DirichletU; NameOfPostProcessing Dirichlet;
    Operation {
      Print[ u, OnPoint{1, 0, 0}, Format Table, File > "u.txt",
        LastTimeStepOnly, StoreInVariable $u ];
    }
  }
  { Name RLCurrent; NameOfPostProcessing RL;
    Operation {
      Print[ I, OnRegion RL_L, Format Table, File > "u.txt", LastTimeStepOnly,
        StoreInVariable $u ];
    }
  }
  { Name U; NameOfPostProcessing U;
    Operation {
      Print[ u, OnPoint{0.5, 0, 0}, Format Table, File > "u.txt",
        LastTimeStepOnly, StoreInVariable $u ];
    }
  }
  { Name ULagged; NameOfPostProcessing ULagged;
    Operation {
      Print[ u, OnPoint{0.5, 0, 0}, Format Table, File > "u.txt",
        LastTimeStepOnly, StoreInVariable $u ];
    }
  }
  { Name Circuit; NameOfPostProcessing Circuit;
    Operation {
      Print[ I, OnRegion R_1, Format Table, File > "I.txt", LastTimeStepOnly,
        StoreInVariable $u ];
      Print[ U, OnRegion R_1, Format Table, File > "U.txt", LastTimeStepOnly ];
      Print[ ResistorResidual, OnRegion R_1, Format Table, LastTimeStepOnly,
        File > "residual.txt", StoreInVariable $residual ];
    }
  }
}
