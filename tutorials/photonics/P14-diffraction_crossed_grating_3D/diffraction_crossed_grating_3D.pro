// Photonics tutorial P14: diffraction of a 3D plane wave by a crossed grating,
// a bi-periodic array of cubes on a substrate, possibly on a skewed lattice:
// diffraction efficiencies and energy balance.
//
// This is photonics tutorial P12 with a cube in the cell, and the 3D
// counterpart of the 1D grating of photonics tutorial P10: see P11 for the
// vector wave equation and the edge elements, P12 for the plane wave and its
// conventions, the PMLs and the total field formulation with a current sheet,
// which are unchanged, and P10 for the diffraction orders.
//
// Lattice and Bloch conditions. The structure is periodic along the lattice
// vectors "a1 = period_x (1, 0, 0)" and "a2 = period_y (sin(skew), cos(skew),
// 0)": the cell is a parallelepiped (see "diffraction_crossed_grating_3D.geo").
// As in photonics tutorial P12, the incident wave, of tangential wave vector
// "k1t = (k1x, k1y)", imposes the Bloch conditions "E(r + a) = exp(i k1t . a)
// E(r)" for "a = a1" and "a = a2", which link the opposite lateral faces of the
// cell.
//
// Diffraction orders. Above the cube and below the substrate interface, where
// the media are homogeneous, the field is a double Fourier series of plane
// waves, the diffraction orders (n, m) (Rayleigh expansion, see photonics
// tutorial P10), whose tangential wave vectors are
//
//   k_nm = k1t + n b1 + m b2 = (alpha_n, beta_nm),
//
// with the reciprocal lattice vectors "b1 = 2 Pi / period_x (1, -tan(skew))"
// and "b2 = 2 Pi / h_y (0, 1)" ("h_y = period_y cos(skew)"), which satisfy
// "ai . bj = 2 Pi delta_ij". The components are written with the classical
// notation of gratings, "alpha", "beta" and "gamma" being the x, y and z
// components of the wave vector of an order (as in photonics tutorial P10,
// where y is the normal): "alpha_n = k1x + 2 Pi n / period_x" and "beta_nm =
// k1y - 2 Pi n tan(skew) / period_x + 2 Pi m / h_y" ("beta_m" on a rectangular
// lattice), and
//
//   E = Ei + sum_nm e_nm^r exp(i (k_nm . r + gamma1_nm z))   (superstrate)
//   E =      sum_nm e_nm^t exp(i (k_nm . r - gamma2_nm z))   (substrate)
//
// with the normal components "gamma1_nm = Sqrt[k0^2 eps1 - |k_nm|^2]" in the
// superstrate (medium 1) and "gamma2_nm" in the substrate (medium 2),
// positive (with a positive imaginary part for the evanescent orders). The
// order (n, m) propagates in the medium j if "|k_nm| < k0 n_j" (real
// "gamma_nm"). The Rayleigh coefficients "e_nm" are the 2D Fourier
// coefficients of the field on the horizontal surfaces "Sur_Inc_Wav" (above
// the cube, where the reflected field is "E - Ei") and "Sur_Trans_Wav" (below
// the substrate):
//
//   e_nm = 1 / area Integral of E exp(-i k_nm . r) on the surface,
//
// up to the phase factor "exp(+-i gamma_nm z)" of the surface, which does not
// change their moduli for the propagating orders ("area" is the area of a
// horizontal section of the cell).
//
// Diffraction efficiencies. Each order is a plane wave, whose time-averaged
// Poynting vector has the z component "Re[gamma] |e|^2 / (2 omega mu0)" (with
// "H = k /\ e / (omega mu0)" for a plane wave of wave vector "k", and "e . k =
// 0"); that of the incident wave is "k0 n1 cos(theta0) / (2 omega mu0)" (for
// "Ae = 1"). The efficiencies, the fractions of the incident power carried by
// the orders, are therefore
//
//   R_nm = Re[gamma1_nm] |e_nm^r|^2 / (k0 n1 cos(theta0)),
//   T_nm = Re[gamma2_nm] |e_nm^t|^2 / (k0 n1 cos(theta0)).
//
// The evanescent orders (imaginary "gamma") carry no power. On the elements
// of a surface, GetDP only knows the tangential components of "E" (see
// photonics tutorial P11): "e_x" and "e_y". The normal component "e_z" can be
// obtained in two ways, which give the two formulas of the efficiencies:
//
//  1. From "div E = 0" in the homogeneous medium, i.e. "e . k = 0" for each
//     order: "e_z = -(alpha e_x + beta e_y) / gamma" for the reflected orders
//     (with "k_nm = (alpha, beta)"), and the opposite for the transmitted
//     ones. Then, for a propagating order (real "gamma"),
//
//       |e|^2 gamma^2 = (gamma^2 + alpha^2) |e_x|^2
//                       + (gamma^2 + beta^2) |e_y|^2
//                       + 2 alpha beta Re[e_x conj(e_y)];
//
//  2. From the normal component of the field computed on the surfaces, "E_z",
//     as the normal derivative of photonics tutorial P05: by an auxiliary
//     problem solved after the main one, with "Trace", which evaluates "E" in
//     the adjacent volume element (see the Formulation).
//
// The two formulas agree up to the discretization error, as do the two energy
// balances "R + T + A = 1" (with "R" and "T" the sums of the efficiencies and
// "A" the power absorbed in the cube).
//
// Starting point for other models. Crossed gratings and metasurfaces:
//  - dielectric metasurfaces (metalenses, beam deflectors): pillars instead of
//    the cube, and the phase of the transmitted order (0, 0), from its complex
//    Rayleigh coefficient (computed for the efficiencies);
//  - arrays of plasmonic nanoparticles and their surface lattice resonances:
//    metallic particles with rounded edges (a parameter), tabulated
//    permittivities (as the silver cubes of the driver), hexagonal arrays with
//    the skew angle (30 degrees, equal periods);
//  - photonic crystal slabs under illumination (guided-mode and Fano
//    resonances, bound states in the continuum): a slab with a hole in the unit
//    cell;
//  - anti-reflection and light-trapping textures for solar cells (pyramids,
//    moth-eye cones on silicon).

Include "diffraction_crossed_grating_3D_common.pro";

Group {
  // Physical regions:
  PmlBelow    = Region[ 1 ];
  Substrate   = Region[ 2 ];
  Superstrate = Region[ 3 ];
  PmlAbove    = Region[ 4 ];
  Cube        = Region[ 5 ];
  BndXm       = Region[ 101 ];
  BndXp       = Region[ 102 ];
  BndYm       = Region[ 201 ];
  BndYp       = Region[ 202 ];
  BndTop      = Region[ 301 ];
  BndBottom   = Region[ 302 ];

  // Abstract regions:
  //  - "Vol_Wav": overall domain
  //  - "Vol_Phys_Wav": physical domain (without the PMLs)
  //  - "Vol_Pml_Wav": PMLs
  //  - "Sur_Bloch_*_Wav": lateral faces linked by the Bloch conditions
  //  - "Sur_Inc_Wav": current sheet through which the incident wave enters,
  //    where the reflected orders are computed
  //  - "Sur_Trans_Wav": surface where the transmitted orders are computed
  //  - "Sur_Orders_Wav": both surfaces
  //  - "Vol_Trace_Wav": elements of the superstrate and of the substrate
  //    adjacent to these surfaces (see "Trace" below)
  Vol_Phys_Wav = Region[ {Substrate, Superstrate, Cube} ];
  Vol_Pml_Wav  = Region[ {PmlBelow, PmlAbove} ];
  Vol_Wav      = Region[ {Vol_Phys_Wav, Vol_Pml_Wav} ];
  Sur_Bloch_Xm_Wav = Region[ {BndXm} ];
  Sur_Bloch_Xp_Wav = Region[ {BndXp} ];
  Sur_Bloch_Ym_Wav = Region[ {BndYm} ];
  Sur_Bloch_Yp_Wav = Region[ {BndYp} ];
  Sur_Inc_Wav    = Region[ {BndTop} ];
  Sur_Trans_Wav  = Region[ {BndBottom} ];
  Sur_Orders_Wav = Region[ {Sur_Inc_Wav, Sur_Trans_Wav} ];
  Vol_Trace_Wav  = ElementsOf[ {Superstrate, Substrate}, ConnectedTo Sur_Orders_Wav ];
}

Function {
  I[] = Complex[0, 1];
  k0  = 2 * Pi / lambda0;
  om0 = cel * k0;
  n1 = Sqrt[epsr_super];
  n2 = Sqrt[epsr_subs];

  // Materials, and PMLs of photonics tutorial P12:
  sz[] = Complex[1, pml_sigma];
  epsr[ Superstrate ] = epsr_super;
  epsr[ Substrate ]   = epsr_subs;
  epsr[ Cube ]        = Complex[epsr_cube_re, epsr_cube_im];
  epsr[ PmlAbove ]    = epsr_super * TensorDiag[sz[], sz[], 1 / sz[]];
  epsr[ PmlBelow ]    = epsr_subs * TensorDiag[sz[], sz[], 1 / sz[]];
  nu[ Vol_Phys_Wav ]  = 1;
  nu[ Vol_Pml_Wav ]   = TensorDiag[1 / sz[], 1 / sz[], sz[]];

  // Incident plane wave, with the conventions of photonics tutorial P12: wave
  // vector, unit vectors of the s and p polarizations ("ppol" is the
  // direction of "Eip" in P12, where it is obtained from Ampere's law), and
  // magnetic field from Faraday's law:
  k1x = -k0 * n1 * Sin[theta0] * Cos[phi0];
  k1y = -k0 * n1 * Sin[theta0] * Sin[phi0];
  k1z = -k0 * n1 * Cos[theta0];
  k1[] = Vector[k1x, k1y, k1z];
  spol[] = Vector[Sin[phi0], -Cos[phi0], 0];
  ppol[] = spol[] /\ k1[] / (k0 * n1);
  Eis[] = spol[] * Exp[I[] * k1[] * XYZ[]];
  Eip[] = ppol[] * Exp[I[] * k1[] * XYZ[]];
  Ae = 1;
  If(FLAG_CIRCPOL == 1)
    Ei[] = Ae / Sqrt[2] * (Sign[k1z] * Eip[] + FLAG_LRCIRC * I[] * Eis[]);
  Else
    Ei[] = Ae * (Cos[psi0] * Eip[] - Sin[psi0] * Eis[]);
  EndIf
  Hi[] = 1 / (om0 * mu0) * k1[] /\ Ei[];

  // Current sheet that creates the incident wave (see photonics tutorial P12):
  source_surf_tot[] = -2 * I[] * om0 * mu0 * Vector[0, 0, 1] /\ Hi[];

  // Bloch phase shifts over the lattice vectors a1 and a2:
  bloch_phase_x[] = Exp[I[] * k1x * period_x];
  bloch_phase_y[] = Exp[I[] * (k1x * Sin[skew] + k1y * Cos[skew]) * period_y];

  // Diffraction orders (n, m), with n = -Nx, ..., Nx and m = -Ny, ..., Ny,
  // numbered by "i = n + Nx" and "j = m + Ny" ("alpha_n" is "alpha~{i}~{j}",
  // the same for all j). "Nx" and "Ny" are large enough to include all the
  // propagating orders on both sides ("|alpha| < k0 Max[n1, n2]" and "|beta|
  // < k0 Max[n1, n2]", with "|n| <= Nx" in the second condition):
  Nx = Floor[(Max[n1, n2] + n1 * Sin[theta0]) * period_x / lambda0] + 1;
  Ny = Floor[(Max[n1, n2] + n1 * Sin[theta0]
              + Nx * lambda0 * Fabs[Tan[skew]] / period_x) * h_y / lambda0] + 1;
  For i In {0 : 2 * Nx}
    For j In {0 : 2 * Ny}
      alpha~{i}~{j} = k1x + 2 * Pi * (i - Nx) / period_x;
      beta~{i}~{j} = k1y - 2 * Pi * (i - Nx) * Tan[skew] / period_x
                     + 2 * Pi * (j - Ny) / h_y;
      gamma1~{i}~{j}[] = Sqrt[Complex[k0^2 * epsr_super - alpha~{i}~{j}^2 - beta~{i}~{j}^2, 0]];
      gamma2~{i}~{j}[] = Sqrt[Complex[k0^2 * epsr_subs - alpha~{i}~{j}^2 - beta~{i}~{j}^2, 0]];
      // Fourier factor that extracts the order (n, m) from the field on a
      // surface:
      exp_order~{i}~{j}[] = Exp[-I[] * (alpha~{i}~{j} * X[] + beta~{i}~{j} * Y[])] / area;
      // Efficiencies, from the Rayleigh coefficients stored in runtime
      // variables by the PostOperation, with formula 1 (tangential components
      // only; "Re[... / gamma]" vanishes for the evanescent orders, whose
      // "gamma" is imaginary) and formula 2 (all components):
      eff_r~{i}~{j}[] = Re[((gamma1~{i}~{j}[]^2 + alpha~{i}~{j}^2) * SquNorm[$rx~{i}~{j}]
          + (gamma1~{i}~{j}[]^2 + beta~{i}~{j}^2) * SquNorm[$ry~{i}~{j}]
          + 2 * alpha~{i}~{j} * beta~{i}~{j} * Re[$rx~{i}~{j} * Conj[$ry~{i}~{j}]])
        / gamma1~{i}~{j}[]] / (k0 * n1 * Cos[theta0]);
      eff_t~{i}~{j}[] = Re[((gamma2~{i}~{j}[]^2 + alpha~{i}~{j}^2) * SquNorm[$tx~{i}~{j}]
          + (gamma2~{i}~{j}[]^2 + beta~{i}~{j}^2) * SquNorm[$ty~{i}~{j}]
          + 2 * alpha~{i}~{j} * beta~{i}~{j} * Re[$tx~{i}~{j} * Conj[$ty~{i}~{j}]])
        / gamma2~{i}~{j}[]] / (k0 * n1 * Cos[theta0]);
      eff_r2~{i}~{j}[] = Re[gamma1~{i}~{j}[]] * (SquNorm[$rx~{i}~{j}]
          + SquNorm[$ry~{i}~{j}] + SquNorm[$rz~{i}~{j}]) / (k0 * n1 * Cos[theta0]);
      eff_t2~{i}~{j}[] = Re[gamma2~{i}~{j}[]] * (SquNorm[$tx~{i}~{j}]
          + SquNorm[$ty~{i}~{j}] + SquNorm[$tz~{i}~{j}]) / (k0 * n1 * Cos[theta0]);
    EndFor
  EndFor

  // Sums of the efficiencies over all the orders, accumulated in the functions
  // "R_sum~{k}" (and similar), where "k" counts the orders:
  k = 0;
  For i In {0 : 2 * Nx}
    For j In {0 : 2 * Ny}
      If(k == 0)
        R_sum~{k}[] = eff_r~{i}~{j}[];
        T_sum~{k}[] = eff_t~{i}~{j}[];
        R2_sum~{k}[] = eff_r2~{i}~{j}[];
        T2_sum~{k}[] = eff_t2~{i}~{j}[];
      Else
        R_sum~{k}[] = R_sum~{k - 1}[] + eff_r~{i}~{j}[];
        T_sum~{k}[] = T_sum~{k - 1}[] + eff_t~{i}~{j}[];
        R2_sum~{k}[] = R2_sum~{k - 1}[] + eff_r2~{i}~{j}[];
        T2_sum~{k}[] = T2_sum~{k - 1}[] + eff_t2~{i}~{j}[];
      EndIf
      k = k + 1;
    EndFor
  EndFor
  k_last = k - 1;
}

Constraint {
  // Bloch conditions along a1 and a2: each point of a "+" face is linked to its
  // image on the "-" face, translated by "-a1" or "-a2" (see photonics tutorial
  // P12):
  { Name Bloch;
    Case {
      { Region Sur_Bloch_Xp_Wav; Type LinkCplx; RegionRef Sur_Bloch_Xm_Wav;
        Coefficient bloch_phase_x[]; Function Vector[X[] - period_x, Y[], Z[]]; }
      { Region Sur_Bloch_Yp_Wav; Type LinkCplx; RegionRef Sur_Bloch_Ym_Wav;
        Coefficient bloch_phase_y[];
        Function Vector[X[] - period_y * Sin[skew], Y[] - h_y, Z[]]; }
    }
  }
}

Group {
  // The surfaces of the orders are included in the support of "E", so that its
  // tangential components can be evaluated on their elements (see photonics
  // tutorial P05):
  Dom_Hcurl_E_Wav = Region[ {Vol_Wav, Sur_Orders_Wav} ];
}

FunctionSpace {
  // Hierarchical edge elements with Bloch conditions, as in photonics tutorial
  // P12:
  { Name Hcurl_Bloch_E_Wav; Type Form1;
    BasisFunction {
      { Name se; NameOfCoef ue; Function BF_HcurlLegendre; Order FE_order;
        Support Dom_Hcurl_E_Wav; Entity Auto; }
    }
    Constraint {
      { NameOfCoef ue; EntityType Auto; NameOfConstraint Bloch; }
    }
  }

  // Normal component "E_z" on the surfaces of the orders: hierarchical
  // functions of the surfaces (photonics tutorial P01), of the degree of "E_z"
  // in each element: linear for the orders 0 and 1, of degree "p" for the
  // order "p" of the edge elements otherwise. As the edge elements, they are
  // defined on the reference element and mapped by the curved geometry, if any
  // (see photonics tutorial P03):
  { Name H1_Ez_Wav; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_H1Legendre;
        Order (FE_order > 1 ? FE_order : 1);
        Support Sur_Orders_Wav; Entity Auto; }
    }
  }
}

Formulation {
  // Weak formulation of photonics tutorial P12, with the cube in "epsr":
  { Name Maxwell_E; Type FemEquation;
    Quantity {
      { Name E; Type Local; NameOfSpace Hcurl_Bloch_E_Wav; }
    }
    Equation {
      Integral { [ -nu[] * Dof{d E} , {d E} ];
        In Vol_Wav; }
      Integral { [ k0^2 * epsr[] * Dof{E} , {E} ];
        In Vol_Wav; }
      Integral { [ source_surf_tot[] , {E} ];
        In Sur_Inc_Wav; }
    }
  }

  // Auxiliary problem, solved after the main one, as in photonics tutorial
  // P05: projection of the normal component "E_z" of the field, evaluated with
  // "Trace" in the adjacent element of the superstrate or of the substrate (and
  // not of the PMLs), on the nodal functions of the surfaces of the orders:
  //
  //   (Ez, u')_Sur_Orders_Wav = (z . E, u')_Sur_Orders_Wav
  //
  // for all test functions "u'". ("E" is the solution of the main system;
  // "Vol_Trace_Wav" is defined with "ConnectedTo", see P05.)
  { Name Projection_Ez; Type FemEquation;
    Quantity {
      { Name E; Type Local; NameOfSpace Hcurl_Bloch_E_Wav; }
      { Name Ez; Type Local; NameOfSpace H1_Ez_Wav; }
    }
    Equation {
      Integral { [ Dof{Ez} , {Ez} ];
        In Sur_Orders_Wav; }
      Integral { [ -CompZ[Trace[{E}, Vol_Trace_Wav]] , {Ez} ];
        In Sur_Orders_Wav; }
    }
  }
}

Resolution {
  { Name Wav;
    System {
      { Name Sys_Wav; NameOfFormulation Maxwell_E; Type Complex; }
      { Name Projection_Ez; NameOfFormulation Projection_Ez; Type Complex; }
    }
    Operation {
      Generate[Sys_Wav]; Solve[Sys_Wav]; // SaveSolution[Sys_Wav];
      Generate[Projection_Ez]; Solve[Projection_Ez];
      // SaveSolution[Projection_Ez];
    }
  }
}

// Absorption in the cube: the power absorbed in the cube (see photonics
// tutorial P12), normalized by the incident power through the section of the
// cell, "k0 n1 cos(theta0) area / (2 omega mu0)":
//
//   A = k0 / (n1 cos(theta0) area) (Im[epsr] |E|^2, 1)_Cube.
PostProcessing {
  // Post-processing of the formulation "Projection_Ez", which involves both
  // "E" and "Ez" (see photonics tutorial P05):
  { Name Wav; NameOfFormulation Projection_Ez;
    Quantity {
      { Name E; Value { Term { [ {E} ]; In Vol_Wav; } } }
      { Name norm_E; Value { Term { [ Norm[{E}] ]; In Vol_Wav; } } }
      // Rayleigh coefficients: Fourier coefficients of the reflected field "E -
      // Ei" on "Sur_Inc_Wav", and of the transmitted field on "Sur_Trans_Wav":
      For i In {0 : 2 * Nx}
        For j In {0 : 2 * Ny}
          { Name rx~{i}~{j}; Value { Integral {
                [ CompX[{E} - Ei[]] * exp_order~{i}~{j}[] ];
                In Sur_Inc_Wav; } } }
          { Name ry~{i}~{j}; Value { Integral {
                [ CompY[{E} - Ei[]] * exp_order~{i}~{j}[] ];
                In Sur_Inc_Wav; } } }
          { Name rz~{i}~{j}; Value { Integral {
                [ ({Ez} - CompZ[Ei[]]) * exp_order~{i}~{j}[] ];
                In Sur_Inc_Wav; } } }
          { Name tx~{i}~{j}; Value { Integral {
                [ CompX[{E}] * exp_order~{i}~{j}[] ];
                In Sur_Trans_Wav; } } }
          { Name ty~{i}~{j}; Value { Integral {
                [ CompY[{E}] * exp_order~{i}~{j}[] ];
                In Sur_Trans_Wav; } } }
          { Name tz~{i}~{j}; Value { Integral {
                [ {Ez} * exp_order~{i}~{j}[] ];
                In Sur_Trans_Wav; } } }
          // Efficiencies, as integrals of a constant over a surface of area
          // "area", divided by "area" (see photonics tutorial P10):
          { Name eff_r~{i}~{j}; Value { Integral { [ eff_r~{i}~{j}[] / area ];
                In Sur_Inc_Wav; } } }
          { Name eff_t~{i}~{j}; Value { Integral { [ eff_t~{i}~{j}[] / area ];
                In Sur_Trans_Wav; } } }
          { Name eff_r2~{i}~{j}; Value { Integral { [ eff_r2~{i}~{j}[] / area ];
                In Sur_Inc_Wav; } } }
          { Name eff_t2~{i}~{j}; Value { Integral { [ eff_t2~{i}~{j}[] / area ];
                In Sur_Trans_Wav; } } }
        EndFor
      EndFor
      { Name R; Value { Integral { [ R_sum~{k_last}[] / area ];
            In Sur_Inc_Wav; } } }
      { Name T; Value { Integral { [ T_sum~{k_last}[] / area ];
            In Sur_Trans_Wav; } } }
      { Name R2; Value { Integral { [ R2_sum~{k_last}[] / area ];
            In Sur_Inc_Wav; } } }
      { Name T2; Value { Integral { [ T2_sum~{k_last}[] / area ];
            In Sur_Trans_Wav; } } }
      { Name A; Value { Integral {
            [ k0 / (n1 * Cos[theta0] * area) * Im[epsr[]] * SquNorm[{E}] ];
            In Cube; } } }
      { Name sum_RTA; Value { Term { [ $R + $T + $Abs ];
            In Vol_Phys_Wav; } } }
      { Name sum_RTA2; Value { Term { [ $R2 + $T2 + $Abs ];
            In Vol_Phys_Wav; } } }
    }
  }
}

// Cuts of the field (see the PostOperation): "npts_cut" intervals per period,
// and about the same spacing along z, from just above the lower PML to just
// below the upper PML (a point on one of these interfaces may be located in an
// element of the PML, where the normal component of the field is not that of
// the physical domain):
npts_cut = 20;
e_cut = 1e-3 * Min[period_x, period_y];
z_cut_min = -h_subs + e_cut;
z_cut_max = h_super - e_cut;

PostOperation {
  { Name Map_and_Efficiencies; NameOfPostProcessing Wav;
    Operation {
      // Field in the physical domain (two steps in the view, real and
      // imaginary parts):
      Print[ E, OnElementsOf Vol_Phys_Wav, File "E.pos" ];
      // Cuts of the field are often more readable than the whole 3D field. Two
      // examples: cuts through the center of the cell (the axis of the cube),
      // in the vertical planes that contain the lattice vectors a1 and a2, over
      // one period and the physical domain (see "npts_cut" above):
      Print[ E, OnPlane { {-period_x / 2, 0, z_cut_min}
          {period_x / 2, 0, z_cut_min} {-period_x / 2, 0, z_cut_max} }
        {npts_cut, Ceil[npts_cut * (z_cut_max - z_cut_min) / period_x]},
        File "E_cut_a1.pos", Name "E_cut_a1" ];
      Print[ E, OnPlane {
          {-period_y / 2 * Sin[skew], -period_y / 2 * Cos[skew], z_cut_min}
          {period_y / 2 * Sin[skew], period_y / 2 * Cos[skew], z_cut_min}
          {-period_y / 2 * Sin[skew], -period_y / 2 * Cos[skew], z_cut_max} }
        {npts_cut, Ceil[npts_cut * (z_cut_max - z_cut_min) / period_y]},
        File "E_cut_a2.pos", Name "E_cut_a2" ];

      // Rayleigh coefficients, stored in runtime variables, and efficiencies of
      // the orders, one line per order (n, m) in the files "eff_*.txt", in the
      // order of the loops (n, then m; the first Print of each file creates it,
      // the next ones append to it with "File >", see photonics tutorial P10):
      For i In {0 : 2 * Nx}
        For j In {0 : 2 * Ny}
          Print[ rx~{i}~{j}[Sur_Inc_Wav], OnGlobal, Format Table, File "",
            StoreInVariable $rx~{i}~{j} ];
          Print[ ry~{i}~{j}[Sur_Inc_Wav], OnGlobal, Format Table, File "",
            StoreInVariable $ry~{i}~{j} ];
          Print[ rz~{i}~{j}[Sur_Inc_Wav], OnGlobal, Format Table, File "",
            StoreInVariable $rz~{i}~{j} ];
          Print[ tx~{i}~{j}[Sur_Trans_Wav], OnGlobal, Format Table, File "",
            StoreInVariable $tx~{i}~{j} ];
          Print[ ty~{i}~{j}[Sur_Trans_Wav], OnGlobal, Format Table, File "",
            StoreInVariable $ty~{i}~{j} ];
          Print[ tz~{i}~{j}[Sur_Trans_Wav], OnGlobal, Format Table, File "",
            StoreInVariable $tz~{i}~{j} ];
          If(i == 0 && j == 0)
            Print[ eff_r~{i}~{j}[Sur_Inc_Wav], OnGlobal, Format Table, File "eff_r.txt" ];
            Print[ eff_t~{i}~{j}[Sur_Trans_Wav], OnGlobal, Format Table, File "eff_t.txt" ];
            Print[ eff_r2~{i}~{j}[Sur_Inc_Wav], OnGlobal, Format Table, File "eff_r2.txt" ];
            Print[ eff_t2~{i}~{j}[Sur_Trans_Wav], OnGlobal, Format Table, File "eff_t2.txt" ];
          Else
            Print[ eff_r~{i}~{j}[Sur_Inc_Wav], OnGlobal, Format Table, File > "eff_r.txt" ];
            Print[ eff_t~{i}~{j}[Sur_Trans_Wav], OnGlobal, Format Table, File > "eff_t.txt" ];
            Print[ eff_r2~{i}~{j}[Sur_Inc_Wav], OnGlobal, Format Table, File > "eff_r2.txt" ];
            Print[ eff_t2~{i}~{j}[Sur_Trans_Wav], OnGlobal, Format Table, File > "eff_t2.txt" ];
          EndIf
        EndFor
      EndFor
      Print[ eff_r~{Nx}~{Ny}[Sur_Inc_Wav], OnGlobal, Format Table, File "",
        SendToServer "7Efficiencies/0Specular reflection R00 (FEM)"{0},
        Color "LightGreen" ];
      Print[ eff_t~{Nx}~{Ny}[Sur_Trans_Wav], OnGlobal, Format Table, File "",
        SendToServer "7Efficiencies/1Specular transmission T00 (FEM)"{0},
        Color "LightGreen" ];

      // Energy balances with the two formulas (see photonics tutorial P10):
      Print[ R[Sur_Inc_Wav], OnGlobal, Format Table, File "R.txt",
        StoreInVariable $R,
        SendToServer "7Efficiencies/2R, all orders (FEM)"{0}, Color "LightGreen" ];
      Print[ T[Sur_Trans_Wav], OnGlobal, Format Table, File "T.txt",
        StoreInVariable $T,
        SendToServer "7Efficiencies/3T, all orders (FEM)"{0}, Color "LightGreen" ];
      // ("$A", "$B" and "$C" are reserved: they are the parameters of "OnGrid",
      // see photonics tutorial P03)
      Print[ A[Cube], OnGlobal, Format Table, File "A.txt",
        StoreInVariable $Abs,
        SendToServer "7Efficiencies/4A (FEM)"{0}, Color "LightGreen" ];
      Print[ sum_RTA, OnPoint {0, 0, 0}, Format ValueOnly, File "sum_RTA.txt",
        SendToServer "7Efficiencies/5R + T + A (FEM)"{0}, Color "MistyRose" ];
      Print[ R2[Sur_Inc_Wav], OnGlobal, Format Table, File "R2.txt",
        StoreInVariable $R2,
        SendToServer "8Efficiencies, formula 2/0R, all orders (FEM)"{0},
        Color "LightGreen" ];
      Print[ T2[Sur_Trans_Wav], OnGlobal, Format Table, File "T2.txt",
        StoreInVariable $T2,
        SendToServer "8Efficiencies, formula 2/1T, all orders (FEM)"{0},
        Color "LightGreen" ];
      Print[ sum_RTA2, OnPoint {0, 0, 0}, Format ValueOnly, File "sum_RTA2.txt",
        SendToServer "8Efficiencies, formula 2/2R + T + A (FEM)"{0},
        Color "MistyRose" ];

      // Parameters of the run, for the driver (see photonics tutorial P02):
      Echo[ Sprintf(StrCat["%.16g %.16g %.16g %.16g %.16g %.16g %.16g %.16g",
          " %.16g %.16g %.16g %.16g %.16g %.16g %.16g %.16g %.16g"],
          period_x, period_y, skew_deg, a_cube, lambda0, theta0_deg,
          phi0_deg, psi0_deg, FLAG_CIRCPOL, epsr_super, epsr_subs,
          epsr_cube_re, epsr_cube_im, Nx, Ny, h_super, h_subs),
        Format Table, File "params.txt" ];
    }
  }
}
