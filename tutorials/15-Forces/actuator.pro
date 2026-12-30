// This tutorial computes the magnetic forces acting on the armature of an
// electromagnetic actuator: the resultant force and torque acting on the
// armature as a rigid body, then the local (nodal) forces acting in it, and
// the deformation that they produce. The magnetic field is that of tutorial 3:
// the magnetostatic "a" formulation in 2D, with linear or saturable steel.
//
// The forces follow from the energy balance of the system (see F. Henrotte
// and C. Geuzaine, "Electromagnetic forces and their finite element
// computation", International Journal of Numerical Modelling: Electronic
// Networks, Devices and Fields, 37, e3290, 2024). When the material of a
// region moves with a (possibly virtual) velocity field "v", the magnetic
// energy changes, at constant flux, by the mechanical power
//
//   dW/dt = - Integral of ( sigma : grad v )
//
// where "sigma" is the magnetic stress tensor of the material:
//
//   sigma = b h^T - w' I
//
// with "w'" the magnetic coenergy density ("w' = h.b - w", where "w" is the
// magnetic energy density, "h = dw/db") and "I" the identity. For a linear
// material, "w' = nu |b|^2 / 2" and "sigma = nu (b b^T - |b|^2 / 2 I)"; in air
// this is the Maxwell stress tensor. All the force formulas below are this
// power, written for a particular velocity field.
//
// 1. Resultant force on a rigid body. A rigid translation "X" of the armature
//    is described by the velocity field "v = gamma X", where "gamma" is 1 on
//    the armature, 0 far from it, and decreases smoothly in the air around it.
//    As "grad v = grad gamma X^T" is only non-zero where "gamma" decreases,
//    the force is
//
//      F = - Integral over the eggshell of ( sigma grad gamma )
//
//    where the "eggshell" is the region of air where "grad gamma" is non-zero.
//    Only the Maxwell stress tensor of the air is thus needed. In a finite
//    element mesh the natural choice for "gamma" is the sum of the nodal
//    functions of the nodes of the armature: the eggshell is then the layer of
//    air elements touching the armature, which needs no region of its own in
//    the geometry. The result does not depend on the choice of "gamma": the
//    formula is the flux of the Maxwell stress tensor through the surface of
//    the armature, written as a volume integral (a "gamma" decreasing smoothly
//    across several layers of elements would give the same force, up to the
//    discretization error).
//
// 2. Resultant torque. A rigid rotation of angle "theta" about the center "c"
//    of the armature is "v = gamma theta e_z x (x - c)", and the torque is
//
//      T = - Integral over the eggshell of ( sigma grad gamma ) . (e_z x (x - c))
//
//    (the other part of "grad v", "gamma" times the gradient of a rigid
//    rotation, is skew-symmetric, and its product with the symmetric "sigma"
//    vanishes).
//
// 3. Local forces. With the nodal function "gamma_N" of a node "N" as
//    "gamma", the formula gives the magnetic force acting on the node,
//
//      F_N = - Integral of ( sigma grad gamma_N )
//
//    over the elements around the node. At a node inside the armature the
//    stress tensor is that of the steel; at a node of its surface, the elements
//    around are partly in the steel and partly in the air (the eggshell of the
//    node), and the Maxwell stress tensor of the air dominates. The sum of the
//    nodal forces of the armature is the resultant force: the contributions of
//    the steel cancel out.
//
// 4. Deformation. The magnetic stress tensor is a true stress tensor, which is
//    added to the mechanical one in the equilibrium of the armature, "div
//    (sigma_mec + sigma) = 0". Its weak form, assembled on the armature and on
//    its eggshell, is a linear elasticity problem whose right-hand side is the
//    vector of the nodal forces. Solving it gives the deformation of the
//    armature (held at a short segment in the middle of its bottom side), a
//    more intuitive picture of the local forces than the forces themselves.
//
// The forces can be checked by the virtual work principle: the force along a
// displacement is the derivative of the magnetic coenergy with respect to it,
// at constant current. The coenergy is printed, and can be computed for two
// close values of the air gap (or of the shift, or of the rotation of the
// armature) to compare its finite difference with the force. On a fine mesh
// ("-setnumber s 0.5") the two agree within a few percent for the small
// sideways force, and much better for the vertical force and the torque. The
// eggshell needs a single solution, where the virtual work needs several
// meshes, whose differences blur the differences of coenergy.
//
// The force is printed in "F.txt", the torque in "T.txt" and the coenergy in
// "Coenergy.txt". The nodal forces "f.pos" are vectors at the nodes of the
// armature, and the displacement "u.pos" is shown as the deformed armature,
// magnified 2000 times.

Include "actuator_common.pro";

DefineConstant[
  NI = {8000, Min 0, Max 20000, Step 1000,
    Name "Parameters/4Ampere-turns of the coil [A]"},
  NonlinearSteel = {0, Choices{0="Linear", 1="Saturable"},
    Name "Parameters/5Steel"}
];

Group {
  // Physical regions:
  Yoke = Region[ 1 ];
  Armature = Region[ 2 ];
  CoilIn = Region[ 3 ];
  CoilOut = Region[ 4 ];
  Air = Region[ 5 ];
  AirInf = Region[ 6 ];
  ArmatureSkin = Region[ 10 ];
  Holder = Region[ 11 ];
  Inf = Region[ 12 ];

  // The eggshell: the elements of air touching the armature (by a node or an
  // edge)
  Eggshell = ElementsOf[ Air, OnOneSideOf ArmatureSkin ];

  Steel = Region[ {Yoke, Armature} ];
  Coils = Region[ {CoilIn, CoilOut} ];
  Vol_Mag = Region[ {Steel, Coils, Air, AirInf} ];
  If(NonlinearSteel)
    Vol_NL_Mag = Region[ Steel ];
  Else
    Vol_NL_Mag = Region[ {} ];
  EndIf
  // The armature and its eggshell, where the local forces are computed
  Vol_Force = Region[ {Armature, Eggshell} ];
}

Function {
  mu0 = 4 * Pi * 1e-7;
  nu [ Region[ {Coils, Air, AirInf} ] ] = 1 / mu0;

  // The magnetic energy density "w(b)" of the materials. For the linear ones,
  // "w = nu |b|^2 / 2". For the saturable steel the reluctivity of tutorial
  // 14, "nu(b) = 100 + 10 exp(1.8 |b|^2)", gives "h = nu(b) b" and
  // "w(b) = Integral from 0 to |b| of nu(s) s ds = 50 |b|^2 + 10 / 3.6
  // (exp(1.8 |b|^2) - 1)". The derivative of "h" for the Newton iteration is as
  // in tutorial 14.
  If(NonlinearSteel)
    nu [ Steel ] = 100 + 10 * Exp[1.8 * SquNorm[$1]];
    dhdb_NL [ Steel ] = 2 * 18 * Exp[1.8 * SquNorm[$1]] * SquDyadicProduct[$1];
    w [ Steel ] = 50 * SquNorm[$1] + 10 / 3.6 * (Exp[1.8 * SquNorm[$1]] - 1);
  Else
    nu [ Steel ] = 1 / (1000 * mu0);
  EndIf
  w [ Region[ {Coils, Air, AirInf} ] ] = 0.5 * nu[$1] * SquNorm[$1];
  If(!NonlinearSteel)
    w [ Steel ] = 0.5 * nu[$1] * SquNorm[$1];
  EndIf

  // The coenergy density "w' = h.b - w" and the magnetic stress tensor
  // "sigma = b h^T - w' I", as functions of "b" ("h = nu(b) b"):
  wc[] = nu[$1] * SquNorm[$1] - w[$1];
  sigma[] = nu[$1] * SquDyadicProduct[$1] - wc[$1] * TensorDiag[1, 1, 1];

  // The current density in the coil sides (out of the plane in the window, into
  // it above the yoke):
  js[ CoilIn ] = Vector[0, 0, NI / (2 * xCoil * dyCoil)];
  js[ CoilOut ] = Vector[0, 0, -NI / (2 * xCoil * dyCoil)];

  // The center of the armature, for the torque:
  c[] = Vector[xCenter, yCenter, 0];

  // The elasticity of the steel, in plane strain (the 2D model is a cut of a
  // long actuator), with the four 2x2 blocks of the tensor of the elastic
  // constants:
  E = 200e9; // Young's modulus [Pa]
  nuP = 0.3; // Poisson's ratio
  aE = E * (1 - nuP) / (1 + nuP) / (1 - 2 * nuP);
  bE = E / 2 / (1 + nuP);
  cE = E * nuP / (1 + nuP) / (1 - 2 * nuP);
  C_xx[] = Tensor[ aE, 0, 0,  0, bE, 0,  0, 0, bE ];
  C_xy[] = Tensor[ 0, cE, 0,  bE, 0, 0,  0, 0, 0 ];
  C_yx[] = Tensor[ 0, bE, 0,  cE, 0, 0,  0, 0, 0 ];
  C_yy[] = Tensor[ bE, 0, 0,  0, aE, 0,  0, 0, bE ];
}

Jacobian {
  { Name Vol;
    Case {
      { Region AirInf; Jacobian VolSphShell{rInt, rExt}; }
      { Region All; Jacobian Vol; }
    }
  }
}

Integration {
  { Name I;
    Case {
      { Type Gauss;
        Case {
          { GeoElement Triangle; NumberOfPoints 4; }
          { GeoElement Quadrangle; NumberOfPoints 4; }
        }
      }
    }
  }
}

Constraint {
  { Name a;
    Case {
      { Region Inf; Value 0; }
    }
  }
  // "gamma" for the eggshell: 1 on all the nodes of the armature (one degree
  // of freedom for the group of the nodes of its surface, see below)
  { Name GammaLayer;
    Case {
      { Region ArmatureSkin; Value 1; }
    }
  }
  // the armature is held at the support segment
  { Name Displacement;
    Case {
      { Region Holder; Value 0; }
    }
  }
}

FunctionSpace {
  { Name Hcurl_a; Type Form1P;
    BasisFunction {
      { Name se; NameOfCoef ae; Function BF_PerpendicularEdge;
        Support Vol_Mag; Entity NodesOf[ All ]; }
    }
    Constraint {
      { NameOfCoef ae; EntityType NodesOf; NameOfConstraint a; }
    }
  }
  // The function "gamma" of the eggshell: the sum of the nodal functions of the
  // nodes of the surface of the armature ("BF_GroupOfNodes"), in the air. The
  // value of its single degree of freedom is fixed to 1, so that "gamma" is 1
  // on the surface of the armature and 0 at all the other nodes of the air.
  { Name H_gamma; Type Form0;
    BasisFunction {
      { Name sg; NameOfCoef gg; Function BF_GroupOfNodes;
        Support Eggshell; Entity GroupsOfNodesOf[ ArmatureSkin ]; }
    }
    Constraint {
      { NameOfCoef gg; EntityType GroupsOfNodesOf; NameOfConstraint GammaLayer; }
    }
  }
  // The displacement of the armature, "u = (ux, uy)", and the nodal forces,
  // "f = (fx, fy)". The nodal functions of the nodes of the armature extend in
  // the eggshell, where the Maxwell stress tensor of the air acts on them.
  { Name H_ux; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node;
        Support Vol_Force; Entity NodesOf[ Armature ]; }
    }
    Constraint {
      { NameOfCoef un; EntityType NodesOf; NameOfConstraint Displacement; }
    }
  }
  { Name H_uy; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef un; Function BF_Node;
        Support Vol_Force; Entity NodesOf[ Armature ]; }
    }
    Constraint {
      { NameOfCoef un; EntityType NodesOf; NameOfConstraint Displacement; }
    }
  }
  { Name H_fx; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef fn; Function BF_Node;
        Support Vol_Force; Entity NodesOf[ Armature ]; }
    }
  }
  { Name H_fy; Type Form0;
    BasisFunction {
      { Name sn; NameOfCoef fn; Function BF_Node;
        Support Vol_Force; Entity NodesOf[ Armature ]; }
    }
  }
}

Formulation {
  // The magnetic field, as in tutorial 3 (with the Jacobian of the bonus of
  // tutorial 3 for the saturable steel), and the function "gamma" of the
  // eggshell, used by the post-processing of the forces. "gamma" appears in no
  // term: its single degree of freedom, fixed by its constraint, is defined
  // anyway (it adds no unknown).
  { Name Magnetostatics; Type FemEquation;
    Quantity {
      { Name a; Type Local; NameOfSpace Hcurl_a; }
      { Name g; Type Local; NameOfSpace H_gamma; }
    }
    Equation {
      Integral { [ nu[{d a}] * Dof{d a}, {d a} ];
        In Vol_Mag; Jacobian Vol; Integration I; }
      If(NonlinearSteel)
        Integral { JacNL [ dhdb_NL[{d a}] * Dof{d a}, {d a} ];
          In Vol_NL_Mag; Jacobian Vol; Integration I; }
      EndIf
      Integral { [ -js[], {a} ];
        In Coils; Jacobian Vol; Integration I; }
    }
  }
  // The nodal forces: the term "sigma grad gamma_N" for each component, with
  // the stress tensor of each material. As it has no degree of freedom, the
  // terms go to the right-hand side of the system, which is the vector of the
  // nodal forces "-Integral of ( sigma grad gamma_N )".
  { Name NodalForces; Type FemEquation;
    Quantity {
      { Name a; Type Local; NameOfSpace Hcurl_a; }
      { Name fx; Type Local; NameOfSpace H_fx; }
      { Name fy; Type Local; NameOfSpace H_fy; }
    }
    Equation {
      Integral { [ sigma[{d a}] * Vector[1, 0, 0], {d fx} ];
        In Vol_Force; Jacobian Vol; Integration I; }
      Integral { [ sigma[{d a}] * Vector[0, 1, 0], {d fy} ];
        In Vol_Force; Jacobian Vol; Integration I; }
    }
  }
  // The elasticity of the armature, with the same terms as source: "Integral
  // of ( sigma_mec(u) : grad u' + sigma : grad u' ) = 0" for all the
  // displacements "u'" of the armature
  { Name Elasticity; Type FemEquation;
    Quantity {
      { Name a; Type Local; NameOfSpace Hcurl_a; }
      { Name ux; Type Local; NameOfSpace H_ux; }
      { Name uy; Type Local; NameOfSpace H_uy; }
    }
    Equation {
      Integral { [ C_xx[] * Dof{d ux}, {d ux} ];
        In Armature; Jacobian Vol; Integration I; }
      Integral { [ C_xy[] * Dof{d uy}, {d ux} ];
        In Armature; Jacobian Vol; Integration I; }
      Integral { [ C_yx[] * Dof{d ux}, {d uy} ];
        In Armature; Jacobian Vol; Integration I; }
      Integral { [ C_yy[] * Dof{d uy}, {d uy} ];
        In Armature; Jacobian Vol; Integration I; }
      Integral { [ sigma[{d a}] * Vector[1, 0, 0], {d ux} ];
        In Vol_Force; Jacobian Vol; Integration I; }
      Integral { [ sigma[{d a}] * Vector[0, 1, 0], {d uy} ];
        In Vol_Force; Jacobian Vol; Integration I; }
    }
  }
}

Resolution {
  { Name Analysis;
    System {
      { Name Sys_Mag; NameOfFormulation Magnetostatics; }
      { Name Sys_F; NameOfFormulation NodalForces; }
      { Name Sys_Mec; NameOfFormulation Elasticity; }
    }
    Operation {
      // the magnetic field (with the Newton iteration and the line search of
      // tutorial 14 for the saturable steel: the forces need an accurate
      // field)
      If(NonlinearSteel)
        InitSolution[Sys_Mag];
        IterativeLoopAdvanced[50, 1,
          System { {Sys_Mag, 1e-10, 1e-12, Solution LinfNorm} },
          LineSearch { 1/32 } ] {
          GenerateJac[Sys_Mag]; SolveJac[Sys_Mag];
        }
      Else
        Generate[Sys_Mag]; Solve[Sys_Mag];
      EndIf
      SaveSolution[Sys_Mag];
      // the nodal forces: the right-hand side of their system, taken as its
      // solution
      Generate[Sys_F]; SetRightHandSideAsSolution[Sys_F]; SaveSolution[Sys_F];
      // the deformation
      Generate[Sys_Mec]; Solve[Sys_Mec]; SaveSolution[Sys_Mec];
    }
  }
}

PostProcessing {
  { Name Forces; NameOfFormulation Magnetostatics;
    Quantity {
      { Name b; Value {
          Term { [ {d a} ]; In Vol_Mag; Jacobian Vol; } } }
      { Name gamma; Value {
          Term { [ {g} ]; In Eggshell; Jacobian Vol; } } }
      // the resultant force
      { Name F; Value {
          Integral { [ -sigma[{d a}] * {d g} ];
            In Eggshell; Jacobian Vol; Integration I; } } }
      // the resultant torque about the center of the armature
      { Name T; Value {
          Integral {
            [ -(sigma[{d a}] * {d g}) * (Vector[0, 0, 1] /\ (XYZ[] - c[])) ];
            In Eggshell; Jacobian Vol; Integration I; } } }
      // the magnetic coenergy, for the virtual work principle
      { Name Coenergy; Value {
          Integral { [ wc[{d a}] ];
            In Vol_Mag; Jacobian Vol; Integration I; } } }
    }
  }
  { Name NodalForces; NameOfFormulation NodalForces;
    Quantity {
      { Name f; Value {
          Term { [ Vector[{fx}, {fy}, 0] ]; In Armature; Jacobian Vol; } } }
    }
  }
  { Name Elasticity; NameOfFormulation Elasticity;
    Quantity {
      { Name u; Value {
          Term { [ Vector[{ux}, {uy}, 0] ]; In Armature; Jacobian Vol; } } }
    }
  }
}

PostOperation {
  { Name Forces; NameOfPostProcessing Forces;
    Operation {
      Print[ b, OnElementsOf Vol_Mag, File "b.pos" ];
      Print[ gamma, OnElementsOf Eggshell, File "gamma.pos" ];
      Print[ F[Eggshell], OnGlobal, Format Table, File "F.txt",
        SendToServer "Output/0Force [N m^-1]", Color "Ivory" ];
      Print[ T[Eggshell], OnGlobal, Format Table, File "T.txt",
        SendToServer "Output/1Torque [N m m^-1]", Color "Ivory" ];
      Print[ Coenergy[Vol_Mag], OnGlobal, Format Table, File "Coenergy.txt",
        SendToServer "Output/2Coenergy [J m^-1]", Color "Ivory" ];
    }
  }
  { Name NodalForces; NameOfPostProcessing NodalForces;
    Operation {
      Print[ f, OnElementsOf Armature, File "f.pos" ];
    }
  }
  { Name Deformation; NameOfPostProcessing Elasticity;
    Operation {
      Print[ u, OnElementsOf Armature, File "u.pos" ];
      // Gmsh options to display the displacement (a few micrometers) as the
      // deformed shape of the armature, magnified 2000 times, for the last view
      // (View[-1], the one just merged, see tutorial 6)
      Echo[ StrCat[
          "View[-1].VectorType = 'displacement';",
          "View[-1].DisplacementFactor = 2000;"
        ], File "u.opt" ];
    }
  }
}

// The post-operations run by default by Gmsh when the model is run
// interactively (see tutorial 7):
DefineConstant[
  PostOp = {"Forces, NodalForces, Deformation",
    Name "GetDP/2PostOperationChoices"}
];
