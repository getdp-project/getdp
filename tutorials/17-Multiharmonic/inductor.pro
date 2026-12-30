// This tutorial computes the periodic steady state of a nonlinear device fed by
// periodic voltages, in two ways:
//
//  - by time stepping, over enough periods for the transient to die out: the
//    reference, which can take long when the time constants of the device are
//    long compared with the period;
//
//  - by the harmonic balance (multi-harmonic) method, which computes the
//    steady state directly: each unknown is written as a truncated Fourier
//    series, a DC term and the first harmonics of the frequency of the source,
//    and the amplitudes of all the harmonics are the unknowns of a single
//    nonlinear system. The linear terms of the formulation do not couple the
//    harmonics, and a time derivative is a product by j 2 pi f, as in the
//    frequency-domain analyses of tutorial 4. The nonlinear terms couple them:
//    they are evaluated in the time domain, at a number of instants of the
//    period, and transformed back to harmonics.
//
// The device is the three-phase inductor of J. Gyselinck, P. Dular,
// C. Geuzaine and W. Legros, "Harmonic-balance finite-element modeling of
// electromagnetic devices: a novel approach", IEEE Transactions on Magnetics
// 38(2), pp. 521-524, 2002: an iron core with three limbs, with the nonlinear
// material law of tutorial 14, and one winding per limb. The windings are fed
// by three-phase voltages through the circuit of tutorial 8, plus a small DC
// voltage on phase 1: the currents then hold all the harmonics, even and odd,
// and the DC current of phase 1 builds up slowly, with the time constant of
// the inductance of the saturated core and of the resistance of the windings.
//
// The model is that of the a-v formulation of tutorial 9 with stranded coils,
// in 2D, here without massive conductors (the core is laminated): only its
// nonlinear term changes between the two analyses.
//
// The DC voltage makes the problem hard for the time stepping, which needs
// many periods (and takes a minute here): with the harmonic balance the DC
// current is just the DC term of the solution. The harmonic balance converges
// to the solution of the time stepping as harmonics are added: the largest
// difference between their currents is about half of the peak current with 1
// harmonic, a tenth with 5 and a few percent with 9, while the number of
// unknowns grows like the number of harmonics and the number of iterations
// of Newton's method hardly changes.
//
// The currents of the three phases are written in "I.txt" (time stepping), or
// in "I_<n>.txt" in time and "I_spectrum_<n>.txt" by frequency (harmonic
// balance with <n> harmonics).

Include "inductor_common.pro";

DefineConstant[
  Analysis = {1, Choices {0="Time stepping", 1="Harmonic balance"},
    Name "Parameters/0Analysis"}
  NbHarmonics = {3, Min 1, Max 9, Step 1, Visible Analysis == 1,
    Name "Parameters/1Number of harmonics"}
  NbPeriods = {20, Min 1, Max 100, Step 1, Visible Analysis == 0,
    Name "Parameters/1Number of periods"}
  NbStepsPerPeriod = {200, Min 10, Max 1000, Step 10, Visible Analysis == 0,
    Name "Parameters/2Number of time steps per period"}
  Ramp = {1, Choices {0, 1}, Visible Analysis == 0,
    Name "Parameters/3Raise the source over half of the periods"}
];

Group {
  Core = Region[ 1 ];
  Air = Region[ 2 ];
  // The coil sides: Coil_k_1 on the left of limb k (the current goes along
  // +z) and Coil_k_2 on its right (the current comes back):
  For k In {1:3}
    Coil~{k}~{1} = Region[ (10 * k + 1) ];
    Coil~{k}~{2} = Region[ (10 * k + 2) ];
    Coil~{k} = Region[ {Coil~{k}~{1}, Coil~{k}~{2}} ];
  EndFor
  Coils = Region[ {Coil_1, Coil_2, Coil_3} ];
  Boundary = Region[ 100 ];

  // The voltage sources of the circuit, which are not in the mesh (abstract
  // regions with free numbers, see tutorial 8):
  For k In {1:3}
    E~{k} = Region[ (1000 + k) ];
  EndFor
  Sources_Cir = Region[ {E_1, E_2, E_3} ];

  // Abstract regions (see tutorials 3 and 9):
  Vol_Mag = Region[ {Core, Air, Coils} ];
  Vol_NL_Mag = Region[ Core ];
  Vol_L_Mag = Region[ {Vol_Mag, -Vol_NL_Mag} ];
  Vol_S_Mag = Region[ Coils ]; // stranded coils
}

Function {
  mu0 = 4.e-7 * Pi;
  nu [ Region[ {Air, Coils} ] ] = 1 / mu0;

  // The material law of tutorial 14, "nu(|b|^2) = 100 + 10 exp(1.8 |b|^2)",
  // as the magnetic field "h(b) = nu(|b|^2) b" and its derivative, the
  // differential reluctivity tensor "dh/db = nu I + 2 dnu/d|b|^2 b b" (with
  // "b b" the dyadic product of "b" by itself):
  nu [ Core ] = 100 + 10 * Exp[1.8 * SquNorm[$1]];
  dnudb2 [ Core ] = 18 * Exp[1.8 * SquNorm[$1]];
  h [ Core ] = nu[$1] * $1;
  dhdb [ Core ] = TensorDiag[1, 1, 1] * nu[$1#1] +
    2 * dnudb2[#1] * SquDyadicProduct[#1];

  // Each coil side holds Ns turns, in its cross-section Sc; the depth of the
  // model is 1 m. The resistance of a coil side, "Ns^2 / (Sc sigma)" per unit
  // depth (47 Ohm), is given by the equivalent conductivity "sigma" of the
  // winding. In the half model the coils, and the circuit, are those of the
  // upper half of the windings: each winding has 2 Ns turns, and twice the
  // voltage and the resistance of the model.
  Ns [ Coils ] = 100;
  Sc [ Coils ] = wCoil * hCoil;
  sigma [ Coils ] = 1.77e5;

  // The voltages of the sources: three-phase, of amplitude EE at the
  // frequency Freq, plus a DC voltage V_DC on phase 1. They are given in the
  // time domain for the time stepping, and by their spectrum (the complex
  // amplitude of each of their frequencies) for the harmonic balance.
  Freq = 50;
  T = 1 / Freq;
  EE = 2000;
  V_DC = 20;
  For k In {1:3}
    phase~{k} = -2 * Pi / 3 * (k - 1);
  EndFor

  If(Analysis == 0)
    // The time stepping starts from zero, and the source is raised over
    // NbRamp periods: the transient is then smaller, and dies out sooner.
    // Without the ramp, the time stepping can also start from the steady state
    // computed by the harmonic balance (see the Resolution).
    If(Ramp)
      NbRamp = NbPeriods / 2;
      ramp[] = ($Time < NbRamp * T) ?
        0.5 * (1 - Cos[Pi * $Time / (NbRamp * T)]) : 1;
    Else
      ramp[] = 1;
    EndIf
    For k In {1:3}
      V~{k}[] = ramp[] * (EE * Cos[2 * Pi * Freq * $Time + phase~{k}] +
                          (k == 1 ? V_DC : 0));
    EndFor
  Else
    // The frequencies of the harmonic balance: DC and the first NbHarmonics
    // harmonics of Freq. The DC voltage would only give even harmonics
    // without the DC term, and the DC current then builds up in the DC term.
    Frequencies() = {0 : NbHarmonics * Freq : Freq};
    // "Complex_MH[re_1, im_1, re_2, im_2, ...]{f_1, f_2, ...}" is the value
    // with the complex amplitude "re_i + j im_i" at the frequency "f_i", and
    // zero at the other frequencies of the system. The time signal of a
    // complex amplitude "c" at the frequency "f" is "Re[c exp(j 2 pi f t)]".
    V_1[] = Complex_MH[V_DC, 0, EE, 0]{0, Freq};
    For k In {2:3}
      V~{k}[] = Complex_MH[EE * Cos[phase~{k}], EE * Sin[phase~{k}]]{Freq};
    EndFor
    // The number of instants per period of the highest harmonic at which the
    // nonlinear terms are evaluated, i.e. 8 NbHarmonics instants per period
    // of the source. The paper uses 32, which only changes the currents here
    // by 1e-12 of their largest amplitude, but costs more: the nonlinear terms
    // are evaluated at each instant. With too few instants (here 4), the harmonics of the material
    // law above the highest one of the system are no longer negligible, and
    // they alias onto the lower ones.
    NbSamples = 8;
  EndIf
}

Constraint {
  { Name a_Mag_2D;
    Case {
      { Region Boundary; Value 0; }
    }
  }
  { Name Voltage_Cir;
    Case {
      // (in the time domain, the value of a constraint is multiplied by its
      // "TimeFunction", evaluated at each time step; the value itself is only
      // evaluated once)
      For k In {1:3}
        If(Analysis == 0)
          { Region E~{k}; Value 1; TimeFunction V~{k}[]; }
        Else
          { Region E~{k}; Value V~{k}[]; }
        EndIf
      EndFor
    }
  }

  // The circuit (see tutorial 8): the sources are star-connected, from the
  // neutral node 1 to the nodes 2, 3 and 4; the windings too, from these
  // nodes to the neutral node 10, which is not connected to node 1: the three
  // currents add up to zero, and the DC current of phase 1 comes back through
  // phases 2 and 3. Each winding is its two coil sides in series, with
  // opposite orientations: its current goes along +z in side 1 and along -z
  // in side 2.
  { Name ElectricalCircuit; Type Network;
    Case Circuit {
      For k In {1:3}
        n = 1 + k; // the node between the source and the winding
        m = 4 + k; // the node between the two coil sides
        { Region E~{k}; Branch {1, n}; }
        { Region Coil~{k}~{1}; Branch {n, m}; }
        { Region Coil~{k}~{2}; Branch {10, m}; }
      EndFor
    }
  }
}

FunctionSpace {
  { Name Hcurl_a_Mag_2D; Type Form1P;
    BasisFunction {
      { Name se; NameOfCoef ae; Function BF_PerpendicularEdge;
        Support Vol_Mag; Entity NodesOf[ All ]; }
    }
    Constraint {
      { NameOfCoef ae; EntityType NodesOf; NameOfConstraint a_Mag_2D; }
    }
  }

  // The current of each coil side (see tutorial 9):
  { Name Hregion_i_Mag_2D; Type Vector;
    BasisFunction {
      { Name sr; NameOfCoef ir; Function BF_RegionZ;
        Support Vol_S_Mag; Entity Vol_S_Mag; }
    }
    GlobalQuantity {
      { Name Current; Type AliasOf; NameOfCoef ir; }
      { Name Voltage; Type AssociatedWith; NameOfCoef ir; }
    }
  }

  // The current of the voltage sources (see tutorial 8), whose voltage is
  // imposed:
  { Name Hregion_i_Cir; Type Scalar;
    BasisFunction {
      { Name sr; NameOfCoef ir; Function BF_Region;
        Support Sources_Cir; Entity Sources_Cir; }
    }
    GlobalQuantity {
      { Name Current; Type AliasOf; NameOfCoef ir; }
      { Name Voltage; Type AssociatedWith; NameOfCoef ir; }
    }
    Constraint {
      { NameOfCoef Voltage; EntityType Region; NameOfConstraint Voltage_Cir; }
    }
  }
}

// The terms of the formulation and of the post-processing use the default
// Jacobian and integration (see tutorial 5): no Jacobian or Integration object
// is needed.

Formulation {
  { Name Magnetodynamics_a_2D; Type FemEquation;
    Quantity {
      { Name a; Type Local; NameOfSpace Hcurl_a_Mag_2D; }
      { Name ir; Type Local; NameOfSpace Hregion_i_Mag_2D; }
      { Name Us; Type Global; NameOfSpace Hregion_i_Mag_2D [Voltage]; }
      { Name Is; Type Global; NameOfSpace Hregion_i_Mag_2D [Current]; }
      { Name Uz; Type Global; NameOfSpace Hregion_i_Cir [Voltage]; }
      { Name Iz; Type Global; NameOfSpace Hregion_i_Cir [Current]; }
    }
    Equation {
      Integral { [ nu[] * Dof{d a} , {d a} ]; In Vol_L_Mag; }

      // The nonlinear term, for Newton's method: "h(b)" in the residual, and
      // its derivative "dh/db" in the Jacobian matrix ("JacNL", see tutorial
      // 14).
      If(Analysis == 0)
        Integral { [ h[{d a}] , {d a} ]; In Vol_NL_Mag; }
        Integral { JacNL[ dhdb[{d a}] * Dof{d a} , {d a} ]; In Vol_NL_Mag; }
      Else
        // For the harmonic balance, "MHFromTime[h[{d a}]]{NbSamples}" makes
        // "b(t)" from its harmonics at the NbSamples instants of the period
        // of the highest harmonic (times NbHarmonics for the period of the
        // source), evaluates "h(b(t))" there, and gives the harmonics of the
        // result: the Fourier coefficients of "h(b(t))" for the frequencies
        // of the system. It is the reverse of "MHToTime", which gives the
        // value of a multi-harmonic quantity at a time. In the same way,
        // "MHCouplingFromTime[dhdb[{d a}]]{NbSamples}" gives the block of the
        // Jacobian matrix that couples each pair of harmonics: the Fourier
        // coefficients of "dh/db(b(t))" times the product of the two time
        // functions, cosine or sine, of the harmonics.
        Integral { [ MHFromTime[ h[{d a}] ]{NbSamples} , {d a} ];
          In Vol_NL_Mag; }
        Integral { JacNL[ MHCouplingFromTime[ dhdb[{d a}] ]{NbSamples} *
            Dof{d a} , {d a} ]; In Vol_NL_Mag; }
      EndIf

      // The stranded coils (see tutorial 9): the current density "Ns / Sc ir"
      // in Ampere's law, and the voltage of each coil side, the sum of its
      // resistive voltage and of the time derivative of its flux linkage. In
      // the harmonic balance, "DtDof" is the product by "j 2 pi f" for each
      // frequency "f" of the system.
      Integral { [ - Ns[] / Sc[] * Dof{ir} , {a} ]; In Vol_S_Mag; }
      Integral { DtDof [ Ns[] / Sc[] * Dof{a} , {ir} ]; In Vol_S_Mag; }
      Integral { [ Ns[]^2 / Sc[]^2 / sigma[] * Dof{ir} , {ir} ]; In Vol_S_Mag; }
      GlobalTerm { [ Dof{Us} , {Is} ]; In Vol_S_Mag; }

      // The sources, and Kirchhoff's laws (see tutorial 8). The sources have no
      // equation of their own, as their voltage is imposed; the term "0 *
      // Dof{Iz}" only makes their current an unknown of the formulation.
      GlobalTerm { [ 0 * Dof{Iz} , {Iz} ]; In Sources_Cir; }
      GlobalEquation {
        Type Network; NameOfConstraint ElectricalCircuit;
        { Node {Is}; Loop {Us}; Equation {Us}; In Vol_S_Mag; }
        { Node {Iz}; Loop {Uz}; Equation {Uz}; In Sources_Cir; }
      }
    }
  }
}

Resolution {
  { Name Mag;
    System {
      If(Analysis == 0)
        { Name Sys; NameOfFormulation Magnetodynamics_a_2D; }
      Else
        // A system with several frequencies is a multi-harmonic system: its
        // unknowns are the real and imaginary parts of the amplitudes of all
        // the frequencies (here DC and the harmonics).
        { Name Sys; NameOfFormulation Magnetodynamics_a_2D;
          Type Complex; Frequency Frequencies(); }
      EndIf
    }
    Operation {
      // The initial solution: zero, or that of a previous computation, read
      // with "-restart -res file.res". For the harmonic balance, the solution
      // of a computation with fewer harmonics can be read: the amplitudes of
      // the harmonics that it lacks are then zero. Newton's method starting
      // from there needs much fewer iterations (about a third to a half of
      // those needed from zero, when one harmonic is added at a time). For the
      // time stepping, the solution of a harmonic balance can be read: it is
      // then the value in time of its harmonics at the time 0, i.e. the steady
      // state at the start of a period, from which the time stepping should
      // remain periodic (run it without the ramp of the source, e.g. with
      // "-setnumber Analysis 0 -setnumber NbPeriods 1 -setnumber Ramp 0
      // -setnumber NbStepsPerPeriod 1000 -restart -res inductor.res": with 9
      // harmonics the currents at the end of the period are then within 0.1%
      // of those at its start).
      InitSolution[Sys];
      If(Analysis == 0)
        TimeLoopTheta[0, NbPeriods * T, T / NbStepsPerPeriod, 1] {
          IterativeLoopAdvanced[30, 1,
            System { {Sys, 1e-6, 1e-12, Solution LinfNorm} },
            LineSearch { 1/32 } ] {
            GenerateJac[Sys]; SolveJac[Sys];
          }
          SaveSolution[Sys];
        }
      Else
        // The same Newton iteration, on all the harmonics at once. The line
        // search of tutorial 14 halves the iterations, from zero.
        IterativeLoopAdvanced[50, 1,
          System { {Sys, 1e-6, 1e-12, Solution LinfNorm} },
          LineSearch { 1/32 } ] {
          GenerateJac[Sys]; SolveJac[Sys];
        }
        SaveSolution[Sys];
      EndIf
    }
  }
}

PostProcessing {
  { Name Mag; NameOfFormulation Magnetodynamics_a_2D;
    Quantity {
      { Name az;
        Value {
          Term { [ CompZ[{a}] ]; In Vol_Mag; }
        }
      }
      { Name b;
        Value {
          Term { [ {d a} ]; In Vol_Mag; }
        }
      }
      { Name I;
        Value {
          Term { [ {Iz} ]; In Sources_Cir; }
        }
      }
    }
  }
}

PostOperation {
  { Name Map; NameOfPostProcessing Mag;
    Operation {
      If(Analysis == 0)
        // The last period of the time stepping:
        Print[ az, OnElementsOf Vol_Mag, File "az.pos",
          TimeStep {(NbPeriods - 1) * NbStepsPerPeriod :
                    NbPeriods * NbStepsPerPeriod} ];
        // The currents of the three phases (the currents of the sources, from
        // node 1), as a function of time:
        Print[ I, OnRegion Sources_Cir, Format TimeTable, File "I.txt" ];
      Else
        // One view per frequency, labelled by its frequency:
        Print[ az, OnElementsOf Vol_Mag, File "az_harmonics.pos",
          FrequencyLegend ];
        // The fields in the time domain, at 50 instants of the period:
        Print[ az, OnElementsOf Vol_Mag, File "az.pos", HarmonicToTime 50 ];
        Print[ b, OnElementsOf Vol_Mag, File "b.pos", HarmonicToTime 50 ];
        // The spectrum of the currents, the real and imaginary parts of their
        // amplitude at each frequency...
        Print[ I, OnRegion Sources_Cir, Format Table,
          File Sprintf("I_spectrum_%g.txt", NbHarmonics) ];
        // ... and their values in time, at 200 instants of the period:
        Print[ I, OnRegion Sources_Cir, Format TimeTable,
          File Sprintf("I_%g.txt", NbHarmonics), HarmonicToTime 200 ];
      EndIf
    }
  }
}
