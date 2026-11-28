/* Fourier transforms, on the unit square of parallel.geo:

   getdp fourier_transform.pro -msh parallel.msh -solve FT -pos FT
   getdp fourier_transform.pro -setnumber CheckPrint 1

   A field u(x,y,t) = g(x,y) Cos[w t + phi] is imposed at each time step (a
   projection, without time derivative), for N periods with P steps each, g
   being linear so that the projection is exact:

   - the FourierTransform operation accumulates Sum_n u(t_n) e^(-i w_k t_n) dt
     in the complex system F, for the frequencies f0 and 2 f0: for samples
     equally spaced over whole periods, this is exactly g N T / 2 e^(i phi) at
     f0 and 0 at 2 f0, which the resolution checks (Test[]);

   - the FourierTransform option of Print gives the Fourier series of the
     time history of the mean value of u, written in ft_mean.txt (for each
     frequency, the amplitude A and the phase p of A Cos[w t + p]): at f0,
     the amplitude gMean and the phase phi; the CosineTransform option gives
     the same series with a phase in [-Pi/2, Pi/2] (and an amplitude of the
     sign of the cosine part), in ct_mean.txt: with phi > Pi/2, the amplitude
     -gMean and the phase phi - Pi;

   - FourierSteinmetz[{u}, 0, N T, 3, 1, 2] is the sum over the first 3
     harmonics of the time history of u of frequency * amplitude^2: at a
     point, f0 g^2, written in steinmetz.txt.

   The second command reads these files back and checks their values. */

DefineConstant[
  f0 = 50, // frequency
  N = 2, // number of periods
  P = 16, // number of time steps per period
  phi = 2.5, // phase (more than Pi/2)
  CheckPrint = 0
];

T = 1 / f0;
w = 2 * Pi * f0;

Group {
  Domain = Region[1];
}

Function {
  g[] = 1 + X[] + 2 * Y[];
  gMean = 2.5; // the mean value of g on the unit square
}

// the initial value (the first sample of the time history)
Constraint {
  { Name Init; Case { { Region Domain; Type Init; Value g[] * Cos[phi]; } } }
}

Jacobian {
  { Name Vol; Case { { Region All; Jacobian Vol; } } }
}

Integration {
  { Name Int;
    Case { { Type Gauss; Case { { GeoElement Triangle; NumberOfPoints 4; } } } }
  }
}

// the spaces and the formulations of the time domain (with the initial
// value) and of the frequency domain (whose Dofs are in the same order)
FunctionSpace {
  For i In {1:2}
    { Name H~{i}; Type Form0;
      BasisFunction {
        { Name sn; NameOfCoef un; Function BF_Node; Support Domain;
          Entity NodesOf[All]; }
      }
      If(i == 1)
        Constraint {
          { NameOfCoef un; EntityType NodesOf; NameOfConstraint Init; }
        }
      EndIf
    }
  EndFor
}

Formulation {
  For i In {1:2}
    { Name Projection~{i}; Type FemEquation;
      Quantity { { Name u; Type Local; NameOfSpace H~{i}; } }
      Equation {
        Galerkin { [ Dof{u}, {u} ]; In Domain; Jacobian Vol; Integration Int; }
        Galerkin { [ -g[] * Cos[w * $Time + phi], {u} ];
          In Domain; Jacobian Vol; Integration Int; }
      }
    }
  EndFor
}

Resolution {
  { Name FT;
    System {
      { Name A; NameOfFormulation Projection_1; }
      { Name F; NameOfFormulation Projection_2; Type Complex; Frequency f0; }
    }
    Operation {
      InitSolution[A];
      TimeLoopTheta[0, N * T, T / P, 1] {
        Generate[A]; Solve[A]; SaveSolution[A];
        FourierTransform[A, F, {f0, 2 * f0}];
      }
      PostOperation[FTCheck];
      Print[{$e, $n}, Format "Fourier transform: error %g at f0, norm %g at 2 f0"];
      Test[$e > 1e-20 || $n > 1e-20] {
        Error["Wrong FourierTransform"];
      }
    }
  }
}

PostProcessing {
  { Name InTime; NameOfFormulation Projection_1; NameOfSystem A;
    Quantity {
      { Name uMean; Value { Integral { [ {u} ];
            In Domain; Jacobian Vol; Integration Int; } } }
      { Name steinmetz; Value { Local {
            [ FourierSteinmetz[{u}, 0, N * T * (1 + 1e-9), 3, 1, 2] ];
            In Domain; Jacobian Vol; } } }
    }
  }
  { Name InFrequency; NameOfFormulation Projection_2; NameOfSystem F;
    Quantity {
      // the error at f0, and the norm at 2 f0
      { Name e; Value { Integral {
            [ SquNorm[{u} - g[] * N * T / 2 * Complex[Cos[phi], Sin[phi]]] ];
            In Domain; Jacobian Vol; Integration Int; } } }
      { Name n; Value { Integral { [ SquNorm[{u}] ];
            In Domain; Jacobian Vol; Integration Int; } } }
      { Name u; Value { Local { [ {u} ]; In Domain; Jacobian Vol; } } }
    }
  }
}

PostOperation {
  { Name FT; NameOfPostProcessing InTime;
    Operation {
      // the time history, from t = 0 to t = N T (the initial solution is 0)
      Print[ uMean[Domain], OnGlobal, Format Table, File "u_mean.txt" ];
      Print[ uMean[Domain], OnGlobal, Format Table, FourierTransform,
             File "ft_mean.txt" ];
      Print[ uMean[Domain], OnGlobal, Format Table, CosineTransform,
             File "ct_mean.txt" ];
      Print[ steinmetz, OnPoint {0.3, 0.6, 0}, Format Table, LastTimeStepOnly,
             File "steinmetz.txt" ];
    }
  }
  { Name FTCheck; NameOfPostProcessing InFrequency;
    Operation {
      Print[ u, OnPoint {0.3, 0.6, 0}, Format Table, File "u_f.txt" ];
      Print[ e[Domain], OnGlobal, Format Table, TimeStep 0,
             StoreInVariable $e, File "e.txt" ];
      Print[ n[Domain], OnGlobal, Format Table, TimeStep 1,
             StoreInVariable $n, File "n.txt" ];
    }
  }
}

If(CheckPrint)
  // the frequency, the amplitude and the phase of the Fourier series of the
  // mean value, at f0 (on line N)
  ft() = ListFromFile["ft_mean.txt"];
  ct() = ListFromFile["ct_mean.txt"];
  If(Fabs[ft(3 * N) - f0] > 1e-6 * f0 ||
     Fabs[ft(3 * N + 1) - gMean] > 1e-6 || Fabs[ft(3 * N + 2) - phi] > 1e-6)
    Error(Sprintf("Wrong FourierTransform: %g Cos[w t + %g] at %g Hz",
                  ft(3 * N + 1), ft(3 * N + 2), ft(3 * N)));
  EndIf
  If(Fabs[ct(3 * N + 1) + gMean] > 1e-6 || Fabs[ct(3 * N + 2) - (phi - Pi)] > 1e-6)
    Error(Sprintf("Wrong CosineTransform: %g Cos[w t + %g] at %g Hz",
                  ct(3 * N + 1), ct(3 * N + 2), ct(3 * N)));
  EndIf
  // (the time, the point and the value: g = 2.5 at the point)
  st() = ListFromFile["steinmetz.txt"];
  If(Fabs[st(#st() - 1) - f0 * 2.5^2] > 1e-6 * f0 * 2.5^2)
    Error(Sprintf("Wrong FourierSteinmetz: %g instead of %g", st(#st() - 1),
                  f0 * 2.5^2));
  EndIf
EndIf
