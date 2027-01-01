// GetDP - Copyright (C) 1997-2027 P. Dular and C. Geuzaine, University of Liège
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.
//
// Contributor(s):
//   Johan Gyselinck
//   Ruth Sabariego

#include "GetDPConfig.h"
#include "ProData.h"
#include "ProDefine.h"
#include "ProParser.h"
#include "GeoData.h"
#include "DofData.h"
#include "Cal_AssembleTerm.h"
#include "Treatment_Formulation.h"
#include "SolvingAnalyse.h"
#include "SolvingOperations.h"
#include "MallocUtils.h"
#include "Message.h"
#include <string.h>
#include <vector>

// The operations that generate (assemble) the systems.

void Init_SystemData(struct DofData *DofData_P, int Flag_Jac)
{
  if(DofData_P->Flag_Init[0] < 1) {
    DofData_P->Flag_Init[0] = 1;
    LinAlg_CreateSolver(&DofData_P->Solver, DofData_P->SolverDataFileName);
    LinAlg_CreateMatrix(&DofData_P->A, DofData_P, DofData_P->NbrDof,
                        DofData_P->NbrDof);
    LinAlg_CreateVector(&DofData_P->b, DofData_P, DofData_P->NbrDof);
    LinAlg_CreateVector(&DofData_P->res, DofData_P, DofData_P->NbrDof);
    LinAlg_CreateVector(&DofData_P->dx, DofData_P, DofData_P->NbrDof);
  }

  // the matrices of GenerateOnly, which hold the parts of the system that do
  // not change at every time step
  for(int k = 1; k <= 3; k++) {
    if(DofData_P->Flag_InitOnly[k - 1] != 1) continue;
    DofData_P->Flag_InitOnly[k - 1] = 2;
    Message::Info("Initializing System {A%d,b%d}", k, k);
    gMatrix *A;
    gVector *b;
    Dof_GetOnlyMatrix(DofData_P, k, &A, &b);
    LinAlg_CreateMatrix(A, DofData_P, DofData_P->NbrDof, DofData_P->NbrDof);
    LinAlg_CreateVector(b, DofData_P, DofData_P->NbrDof);
  }

  if(DofData_P->Flag_Init[0] < 2 && Flag_Jac) {
    DofData_P->Flag_Init[0] = 2;
    LinAlg_CreateMatrix(&DofData_P->Jac, DofData_P, DofData_P->NbrDof,
                        DofData_P->NbrDof);
  }
}

// GenerateOnly[A, {k, ...}] assembles the terms with MatrixIndex[k] (0 if not
// given) in block k: block 0 in (A, b), block k > 0 in (Ak, bk), which are kept
// from one generation to the next. The blocks listed are rebuilt, the others
// are kept, and the blocks k > 0 are added to (A, b) at the end of every
// generation of the system. Any other generation of such a system (Generate,
// GenerateJac..., or the residual of ReGenerate_System) rebuilds block 0 only
// (MatrixIndex_L is NULL).
static void Set_RebuiltBlocks(struct DofData *DofData_P, List_T *MatrixIndex_L)
{
  if(!DofData_P->OnlyTheseMatrices)
    DofData_P->OnlyTheseMatrices = List_Create(4, 4, sizeof(int));
  List_Reset(DofData_P->OnlyTheseMatrices);
  if(MatrixIndex_L)
    List_Copy(MatrixIndex_L, DofData_P->OnlyTheseMatrices);
  else {
    int zero = 0;
    List_Add(DofData_P->OnlyTheseMatrices, &zero);
  }
  // the blocks asked for are created (once) by Init_SystemData
  for(int i = 0; i < List_Nbr(DofData_P->OnlyTheseMatrices); i++) {
    int iMat;
    List_Read(DofData_P->OnlyTheseMatrices, i, &iMat);
    if(iMat >= 1 && iMat <= 3 && !DofData_P->Flag_InitOnly[iMat - 1])
      DofData_P->Flag_InitOnly[iMat - 1] = 1;
  }
  DofData_P->Flag_Only = 1;
}

// Adds the blocks k > 0 of GenerateOnly to (A, b), which hold block 0 (only to
// b when only the right-hand side is generated)
static void Add_OnlyMatrices(struct DofData *DofData_P)
{
  for(int k = 1; k <= 3; k++) {
    if(DofData_P->Flag_InitOnly[k - 1] != 2) continue;
    gMatrix *A;
    gVector *b;
    Dof_GetOnlyMatrix(DofData_P, k, &A, &b);
    if(!DofData_P->Flag_RHS)
      LinAlg_AddMatrixMatrix(&DofData_P->A, A, &DofData_P->A);
    LinAlg_AddVectorVector(&DofData_P->b, b, &DofData_P->b);
  }
  // (see Finalize_System)
  if(!DofData_P->Flag_RHS) LinAlg_AssembleMatrix(&DofData_P->A);
  LinAlg_AssembleVector(&DofData_P->b);
}

// Generate_System

static void ZeroMatrix(gMatrix *M, long long N)
{
  // We recreate the matrix instead of using LinAlg_ZeroMatrix: the nonzero
  // pattern changes when the topology of the mesh does (remeshing, moving
  // band, ..., e.g. in time loops) or when constraints are updated, and would
  // otherwise fill up with the entries of all the past assemblies. (The
  // pattern is kept as long as the next assemblies fit in it, see
  // LinAlg_RecreateMatrix.)
  LinAlg_RecreateMatrix(M, N, N);
}

void ExtrapolatingPolynomial(int degreewanted, struct DofData *DofData_P,
                             struct Solution *Solution_S)
{
  // Build Lagrange Interpolating Polynomial to predict current solution
  // ...
  // Polynomial degree:
  // degree 0 ==> initialization at the previous Time Solution
  // degree 1 ==> linear extrapolation from the 2 previous Time Solutions
  // degree 2 ==> quadratic extrapolation from the 3 previous Time Solutions
  // ...
  // NB: The more data points that are used in the interpolation,
  // the higher the degree of the resulting polynomial,
  // thus the greater oscillation it will exhibit between the data points,
  // and therefore the poorest the prediction may be ...

  double *xi;
  int *jvalid;
  double Pj = 1., x = Solution_S->Time;

  // Vector to save the valid previous Time Solutions that will be interpolated
  xi = new double[degreewanted + 1];
  jvalid = new int[degreewanted + 1];

  // Select the last Time Solution => degree 0 is achieved at least
  xi[0] = ((struct Solution *)List_Pointer(DofData_P->Solutions,
                                           List_Nbr(DofData_P->Solutions) - 1))
            ->Time;
  jvalid[0] = 0;
  Message::Info("ExtrapolatingPolynomial: Using previous "
                "Theta Time = %g s (TimeStep %d)",
                xi[0], Solution_S->TimeStep - 1 - jvalid[0]);
  int degree = 0, j = 1;

  // Found other valid Time Solutions in order to reach
  // the desired polynomial degree [degreewanted] (if possible)
  while(degree < degreewanted && j <= List_Nbr(DofData_P->Solutions) - 1) {
    xi[degree + 1] =
      ((struct Solution *)List_Pointer(DofData_P->Solutions,
                                       List_Nbr(DofData_P->Solutions) - 1 - j))
        ->Time;
    if(xi[degree + 1] < xi[degree]) {
      jvalid[degree + 1] = j;
      degree++;
      Message::Info("ExtrapolatingPolynomial: Using previous "
                    "Theta Time = %g s (TimeStep %d)",
                    xi[degree], Solution_S->TimeStep - 1 - jvalid[degree]);
    }
    else {
      Message::Info("ExtrapolatingPolynomial: Skipping previous "
                    "Theta Time = %g s (TimeStep %d) [Redundant]",
                    xi[degree + 1], Solution_S->TimeStep - 1 - j);
    }
    j++;
  }

  if(degree < degreewanted) {
    Message::Info("ExtrapolatingPolynomial: "
                  "Impossible to build polynomial of degree %d "
                  "(%d usable previous solution%s found "
                  "while %d needed for degree %d)",
                  degreewanted, degree + 1, ((degree + 1) == 1) ? "" : "s",
                  degreewanted + 1, degreewanted);
  }

  Message::Info("ExtrapolatingPolynomial: "
                ">> Polynomial of degree %d "
                "based on %d previous solution%s (out of %d existing)",
                degree, degree + 1, ((degree + 1) == 1) ? "" : "s",
                List_Nbr(DofData_P->Solutions));

  // Build Lagrange Interpolating Polynomial Coefficients
  // http://mathworld.wolfram.com/LagrangeInterpolatingPolynomial.html
  LinAlg_ZeroVector(&Solution_S->x);
  for(int j = 0; j <= degree; j++) {
    Pj = 1.;
    for(int k = 0; k <= degree; k++) {
      if(j != k) { Pj = Pj * (x - xi[k]) / (xi[j] - xi[k]); }
    }
    LinAlg_AddVectorProdVectorDouble(
      &Solution_S->x,
      &((struct Solution *)List_Pointer(
          DofData_P->Solutions, List_Nbr(DofData_P->Solutions) - 1 - jvalid[j]))
         ->x,
      Pj, &Solution_S->x);
  }

  delete[] xi;
  delete[] jvalid;
}

// The generation (assembly) of a system has four steps: the solution of the
// current time step is found or created (Init_CurrentSolution), the matrices
// and the vectors to assemble are zeroed (Zero_System), the formulations of
// the system are treated, which assembles their terms (Assemble_System), and
// the matrices and the vectors are finalized (Finalize_System).

// The solution of the current time step, created if needed: from the last
// solution, or extrapolated from the previous ones (SetExtrapolationOrder)
void Init_CurrentSolution(struct DofData *DofData_P, int Flag_Separate)
{
  if(!DofData_P->Solutions)
    DofData_P->Solutions = List_Create(20, 20, sizeof(struct Solution));

  struct Solution *Solution_P =
    Dof_GetSolutionOfTimeStep(DofData_P, (int)Current.TimeStep);

  if(!Solution_P) {
    struct Solution Solution_S;
    Init_Solution(&Solution_S, DofData_P);
    if(List_Nbr(DofData_P->Solutions)) {
      if(Run.ExtrapolationOrder <= 0) {
        LinAlg_CopyVector(
          &((struct Solution *)List_Pointer(DofData_P->Solutions,
                                            List_Nbr(DofData_P->Solutions) - 1))
             ->x,
          &Solution_S.x);
      }
      else {
        ExtrapolatingPolynomial(Run.ExtrapolationOrder, DofData_P, &Solution_S);
      }
    }
    else {
      LinAlg_ZeroVector(&Solution_S.x);
    }
    List_Add(DofData_P->Solutions, &Solution_S);
    DofData_P->CurrentSolution = (struct Solution *)List_Pointer(
      DofData_P->Solutions, List_Nbr(DofData_P->Solutions) - 1);
  }
  else if(Solution_P != DofData_P->CurrentSolution && !Flag_Separate) {
    // (not checked with GenerateSeparate, which can be called outside the time
    // loop)
    Message::Error("Incompatible time");
  }
  else {
    // fix time values if we recompute the same step (with different time)
    Dof_SetSolutionAttributes(DofData_P, Solution_P);
    Free(Solution_P->TimeFunctionValues);
    Solution_P->TimeFunctionValues = Get_TimeFunctionValues(DofData_P);
  }

  // in a time loop, the solution before the current one is that of the
  // previous time step for the time scheme, and not another solution of the
  // current time step, e.g. one that CreateSolution or InitSolution added
  // (the past time steps would be shifted)
  struct Solution *First =
    (struct Solution *)List_Pointer(DofData_P->Solutions, 0);
  if(Run.TypeTime != TIME_STATIC && !Flag_Separate &&
     DofData_P->CurrentSolution > First &&
     (DofData_P->CurrentSolution - 1)->TimeStep ==
       DofData_P->CurrentSolution->TimeStep)
    Message::Error("Several solutions at time step %d in a time loop: use "
                   "RemoveLastSolution before creating a new solution of the "
                   "time step (CreateSolution, InitSolution)",
                   DofData_P->CurrentSolution->TimeStep);

  // the matrices of GenerateSeparate are multiplied by the time functions
  // when the system is updated (Update): they are assembled with time
  // functions equal to 1
  if(Flag_Separate) {
    for(int i = 0; i < List_Nbr(Problem_S.Expression); i++)
      DofData_P->CurrentSolution->TimeFunctionValues[i] = 1.;
  }
}

// The matrices and the vectors that the assembly adds to: the matrices of
// GenerateSeparate, or the system (A, b) with the matrices of GenerateOnly
// and the list of right-hand sides, and the Jacobian matrix. They are kept
// with Flag_Cumulative, the assembly adding to their current values; the
// matrix is kept as well when only the right-hand side is generated
// (GenerateRHS).
static void Zero_System(struct DofData *DofData_P, int Flag_Jac,
                        int Flag_Separate, int Flag_Cumulative)
{
  if(Flag_Cumulative) return;

  if(Flag_Separate) {
    for(int k = 1; k <= 7; k++) {
      if(!DofData_P->Flag_Init[k]) continue;
      gMatrix *M;
      gVector *m;
      List_T **ms;
      Cal_GetSeparate(DofData_P, k, &M, &m, &ms);
      ZeroMatrix(M, DofData_P->NbrDof);
      LinAlg_ZeroVector(m);
      for(int i = 0; i < List_Nbr(*ms); i++)
        LinAlg_ZeroVector((gVector *)List_Pointer(*ms, i));
    }
  }
  else {
    if(!DofData_P->Flag_RHS) {
      ZeroMatrix(&DofData_P->A, DofData_P->NbrDof);
      // (with the terms of the moving band that GenerateMHMoving added)
      DofData_P->Flag_MHMovingInSystem = 0;
    }
    LinAlg_ZeroVector(&DofData_P->b);
    if(DofData_P->Flag_Only) {
      for(int i = 0; i < List_Nbr(DofData_P->OnlyTheseMatrices); i++) {
        int iMat;
        List_Read(DofData_P->OnlyTheseMatrices, i, &iMat);
        if(iMat < 1 || iMat > 3) continue;
        gMatrix *A;
        gVector *b;
        Dof_GetOnlyMatrix(DofData_P, iMat, &A, &b);
        ZeroMatrix(A, DofData_P->NbrDof);
        LinAlg_ZeroVector(b);
      }
    }
  }

  if(Flag_Jac) ZeroMatrix(&DofData_P->Jac, DofData_P->NbrDof);
}

// The treatment of the formulations of the system, which assembles their
// terms in the matrices and the vectors of the current DofData
static void Assemble_System(struct DefineSystem *DefineSystem_P,
                            struct DofData *DofData_P0)
{
  for(int i = 0; i < List_Nbr(DefineSystem_P->FormulationIndex); i++) {
    int Index_Formulation;
    List_Read(DefineSystem_P->FormulationIndex, i, &Index_Formulation);
    struct Formulation *Formulation_P = (struct Formulation *)List_Pointer(
      Problem_S.Formulation, Index_Formulation);
    Init_DofDataInDefineQuantity(DefineSystem_P, DofData_P0, Formulation_P);
    Treatment_Formulation(Formulation_P);
  }
}

// Whether the formulations of the system have terms with the time derivative
// of the whole term (Dt)
static bool Has_DtTerms(struct DefineSystem *DefineSystem_P)
{
  for(int i = 0; i < List_Nbr(DefineSystem_P->FormulationIndex); i++) {
    int Index_Formulation;
    List_Read(DefineSystem_P->FormulationIndex, i, &Index_Formulation);
    struct Formulation *Formulation_P = (struct Formulation *)List_Pointer(
      Problem_S.Formulation, Index_Formulation);
    for(int j = 0; j < List_Nbr(Formulation_P->Equation); j++) {
      struct EquationTerm *EquationTerm_P =
        (struct EquationTerm *)List_Pointer(Formulation_P->Equation, j);
      if((EquationTerm_P->Type == GALERKIN || EquationTerm_P->Type == DERHAM) &&
         EquationTerm_P->Case.LocalTerm.Term.TypeTimeDerivative == DT_)
        return true;
      if(EquationTerm_P->Type == GLOBALTERM &&
         EquationTerm_P->Case.GlobalTerm.Term.TypeTimeDerivative == DT_)
        return true;
    }
  }
  return false;
}

// Whether terms of the blocks of GenerateOnly (MatrixIndex[k], k = 1, 2, 3,
// asked for or created) have solutions of past time steps in their right-hand
// side, which is kept from one generation to the next: these are then
// assembled at each time step (see Assemble_PastSteps)
static bool Has_BlockPastSolutions(struct DefineSystem *DefineSystem_P,
                                   struct DofData *DofData_P)
{
  if(!DofData_P->Flag_Only || Current.NbrHar != 1 ||
     (Run.TypeTime != TIME_THETA && Run.TypeTime != TIME_NEWMARK &&
      Run.TypeTime != TIME_GEAR))
    return false;
  for(int i = 0; i < List_Nbr(DefineSystem_P->FormulationIndex); i++) {
    int Index_Formulation;
    List_Read(DefineSystem_P->FormulationIndex, i, &Index_Formulation);
    struct Formulation *Formulation_P = (struct Formulation *)List_Pointer(
      Problem_S.Formulation, Index_Formulation);
    for(int j = 0; j < List_Nbr(Formulation_P->Equation); j++) {
      struct EquationTerm *EquationTerm_P =
        (struct EquationTerm *)List_Pointer(Formulation_P->Equation, j);
      if(EquationTerm_P->Type != GALERKIN && EquationTerm_P->Type != DERHAM)
        continue;
      const int k = EquationTerm_P->Case.LocalTerm.MatrixIndex;
      if(k >= 1 && k <= 3 && DofData_P->Flag_InitOnly[k - 1] &&
         !Dof_GetBlockRoles(DofData_P, k) &&
         Is_BlockPastSolutionsTerm(
           EquationTerm_P->Case.LocalTerm.Term.TypeTimeDerivative))
        return true;
    }
  }
  return false;
}

// The coefficients of the backward differentiation formula of TimeLoopBDF,
// for the system DofData_P: the time derivative at the current time t_0 is
// that of the polynomial through the current solution and the k past ones
// (k = Run.BDF, or fewer if the system has fewer solutions of earlier times,
// e.g. at the first time steps), at times t_0 > t_1 > ... > t_k, i.e.
//
//   dx/dt(t_0) = sum_j l_j'(t_0) x_j
//
// with the Lagrange polynomials l_j, written as (x_0 - sum_i a_i x_i+1) / (b
// dt) with dt = $DTime (see Cal_AssembleTerm_DtDof). The time steps can thus
// change from one step to the next (BDF2 is stable for ratios of successive
// time steps smaller than 1 + sqrt(2)).
static void Cal_BDFCoefficients(struct DofData *DofData_P)
{
  if(!Run.BDF || Run.TypeTime != TIME_GEAR || !DofData_P->CurrentSolution)
    return;
  struct Solution *S0 =
    (struct Solution *)List_Pointer(DofData_P->Solutions, 0);
  // the times of the past solutions, relative to the current one (decreasing)
  double tau[7] = {0.};
  int k = 0;
  for(struct Solution *S = DofData_P->CurrentSolution - 1;
      S >= S0 && k < Run.BDF && k < 6; S--) {
    const double t = S->Time - Current.Time;
    if(t >= tau[k]) break;
    tau[++k] = t;
  }
  if(!k) {
    Message::Error("No solution before time %g for TimeLoopBDF", Current.Time);
    return;
  }
  // l_0'(t_0) and l_j'(t_0)
  double l0 = 0.;
  for(int m = 1; m <= k; m++) l0 -= 1. / tau[m];
  Run.CorrOrder = k;
  Run.bCorrCoeff = 1. / (l0 * Current.DTime);
  for(int i = 0; i < 6; i++) Run.aCorrCoeff[i] = 0.;
  for(int j = 1; j <= k; j++) {
    double lj = 1. / tau[j];
    for(int m = 1; m <= k; m++)
      if(m != j) lj *= -tau[m] / (tau[j] - tau[m]);
    Run.aCorrCoeff[j - 1] = -lj / l0;
  }
}

// The terms of the theta, Newmark and Gear schemes at the past time steps (see
// Cal_AssembleTerm.cpp): the terms without time derivative (theta and
// Newmark), and those with the time derivative of the whole term (Dt), are
// evaluated with the solutions and the time of these steps and assembled in
// the vector of the past time steps, before the terms of the current time step
// (so that the functions that keep a state when they are evaluated, e.g. with
// SetVariable, end with that of the current time step). The vector is then
// added to the right-hand side of the rows with a time derivative
// (Add_PastSteps).
//
// The past time steps do not change while a time step is solved: the vector
// is kept, and assembled again only for another time step, time step size or
// scheme, i.e. once per time step and not once per iteration of a nonlinear
// problem. (It is always assembled again with GenerateGroup and cumulative
// generations, for the part that they generate.)
//
// Returns whether the vector is to be added to the right-hand side.
static bool Assemble_PastSteps(struct DefineSystem *DefineSystem_P,
                               struct DofData *DofData_P,
                               struct DofData *DofData_P0, int Flag_Separate,
                               int Flag_Cumulative)
{
  if(Flag_Separate || Current.NbrHar != 1) return false;

  // the weights of the terms without time derivative (wF) and of the Dt terms
  // (wDt) at the past time steps (1 to 6 steps back), in the right-hand side
  const int nPast = 6;
  double wF[nPast] = {0.}, wDt[nPast] = {0.};
  const bool dt = Has_DtTerms(DefineSystem_P);
  if(Run.TypeTime == TIME_THETA) {
    // (the midpoint rule has no past terms without time derivative)
    if(!Run.Midpoint) wF[0] = Current.Theta - 1.;
    if(dt) wDt[0] = 1. / Current.DTime;
  }
  else if(Run.TypeTime == TIME_NEWMARK) {
    wF[0] = 2. * Current.Beta - Current.Gamma - 0.5;
    wF[1] = Current.Gamma - Current.Beta - 0.5;
    if(dt) {
      wDt[0] = (2. * Current.Gamma - 1.) / Current.DTime;
      wDt[1] = (1. - Current.Gamma) / Current.DTime;
    }
  }
  else if(Run.TypeTime == TIME_GEAR) {
    // (the backward differentiation formula of the DtDof terms)
    if(dt)
      for(int i = 0; i < Run.CorrOrder && i < nPast; i++)
        wDt[i] = Run.aCorrCoeff[i] / (Run.bCorrCoeff * Current.DTime);
  }
  // (the blocks of GenerateOnly are added as a whole to the system, whatever
  // the group of GenerateGroup: so are their terms at the past time steps, but
  // not again by the cumulative generations that follow)
  Run.SkipKeptBlocks = DofData_P->Flag_Only && Flag_Cumulative;
  const bool blocks =
    !Run.SkipKeptBlocks && Has_BlockPastSolutions(DefineSystem_P, DofData_P);
  bool any = blocks;
  for(int s = 0; s < nPast; s++)
    if(wF[s] || wDt[s]) any = true;
  if(!any) return false;

  if(!DofData_P->Flag_PastSteps) {
    DofData_P->Flag_PastSteps = 1;
    LinAlg_CreateVector(&DofData_P->PastSteps, DofData_P, DofData_P->NbrDof);
    LinAlg_CreateVector(&DofData_P->DtRows, DofData_P, DofData_P->NbrDof);
    LinAlg_ZeroVector(&DofData_P->DtRows);
    LinAlg_AssembleVector(&DofData_P->DtRows);
    DofData_P->DtRowsKey[0] = -1.;
  }

  // the vector that is kept
  const bool gear = (Run.TypeTime == TIME_GEAR);
  double key[8 + 2 * nPast] = {(double)Run.PastStepsEpoch,
                               Current.TimeStep,
                               Current.Time,
                               Current.DTime,
                               Current.Theta,
                               (double)blocks,
                               gear ? Run.bCorrCoeff : 0.,
                               gear ? (double)Run.CorrOrder : 0.};
  for(int s = 0; s < nPast; s++) {
    key[8 + s] = wF[s];
    key[8 + nPast + s] = wDt[s];
  }
  const bool keep = !Flag_Cumulative && !Run.GenerateGroup;
  if(keep && DofData_P->Flag_PastSteps == 2 &&
     !memcmp(key, DofData_P->PastStepsKey, sizeof(key)))
    return DofData_P->PastStepsUsed;
  // (not kept if its assembly fails)
  DofData_P->PastStepsKey[0] = -1.;

  // the rows of the equations with a time derivative, marked by their terms
  // before the terms of the time step are assembled, whose weights depend on
  // them (see Cal_CurrentStepWeight): again at each time step, as a time
  // derivative can disappear (e.g. with a coefficient that becomes zero), but
  // the marks are kept across the parts of a cumulative generation. With
  // GenerateGroup the rows are marked by the terms of the whole system, once
  // per time step: the rows on the interface between a group without time
  // derivative and a group with one have a time derivative whichever group is
  // generated first. (With the midpoint rule, all the rows are treated in the
  // same way.)
  if(!Run.Midpoint && Run.GenerateGroup) {
    const double rowsKey[5] = {(double)Run.PastStepsEpoch, Current.TimeStep,
                               Current.Time, Current.DTime, Current.Theta};
    if(memcmp(rowsKey, DofData_P->DtRowsKey, sizeof(rowsKey))) {
      struct Group *Save_GenerateGroup = Run.GenerateGroup;
      Run.GenerateGroup = NULL;
      LinAlg_ZeroVector(&DofData_P->DtRows);
      Run.MarkDtRows = 1;
      Assemble_System(DefineSystem_P, DofData_P0);
      Run.MarkDtRows = 0;
      Run.GenerateGroup = Save_GenerateGroup;
      LinAlg_AssembleVector(&DofData_P->DtRows);
      if(!Message::GetErrorCount())
        memcpy(DofData_P->DtRowsKey, rowsKey, sizeof(rowsKey));
    }
  }
  else if(!Run.Midpoint) {
    if(keep) LinAlg_ZeroVector(&DofData_P->DtRows);
    Run.MarkDtRows = 1;
    Assemble_System(DefineSystem_P, DofData_P0);
    Run.MarkDtRows = 0;
    LinAlg_AssembleVector(&DofData_P->DtRows);
  }
  DofData_P->Flag_PastSteps = 2;

  // no row with a time derivative: the system is algebraic
  bool used = true;
  if(!Run.Midpoint && !blocks) {
    double norm;
    LinAlg_VectorNorm2(&DofData_P->DtRows, &norm);
    if(!norm) used = false;
  }
  DofData_P->PastStepsUsed = used;
  if(!used) {
    if(keep && !Message::GetErrorCount())
      memcpy(DofData_P->PastStepsKey, key, sizeof(key));
    return false;
  }

  LinAlg_ZeroVector(&DofData_P->PastSteps);

  const double Save_Time = Current.Time, Save_TimeStep = Current.TimeStep;
  for(int s = 1; s <= nPast; s++) {
    if(!wF[s - 1] && !wDt[s - 1]) continue;
    struct Solution *Solution_P0 =
      (struct Solution *)List_Pointer(DofData_P->Solutions, 0);
    if(DofData_P->CurrentSolution - Solution_P0 < s) {
      Message::Error("No solution %d time step%s back for the %s scheme", s,
                     (s > 1) ? "s" : "",
                     (Run.TypeTime == TIME_THETA)   ? "theta" :
                     (Run.TypeTime == TIME_NEWMARK) ? "Newmark" :
                                                      "Gear");
      return false;
    }
    // the solutions of the past time step, of the systems that have one: a
    // system that has not been generated yet at the current time step (its
    // solution is that of a previous one) is taken back by fewer steps
    std::vector<int> shifted(Current.NbrSystem, 0);
    for(int k = 0; k < Current.NbrSystem; k++) {
      struct DofData *D = Current.DofData_P0 + k;
      if(!D->Solutions || !List_Nbr(D->Solutions) || !D->CurrentSolution)
        continue;
      int shift = s;
      if(D != DofData_P) {
        int behind = (int)Save_TimeStep - D->CurrentSolution->TimeStep;
        if(behind > 0) shift -= behind;
      }
      struct Solution *S0 = (struct Solution *)List_Pointer(D->Solutions, 0);
      if(shift > 0 && D->CurrentSolution - S0 >= shift) {
        D->CurrentSolution -= shift;
        shifted[k] = shift;
      }
    }
    Current.Time = DofData_P->CurrentSolution->Time;
    Current.TimeStep = DofData_P->CurrentSolution->TimeStep;
    Run.PastStep = s;
    Run.PastStepWeight = wF[s - 1];
    Run.PastStepDtWeight = wDt[s - 1];
    Assemble_System(DefineSystem_P, DofData_P0);
    Run.PastStep = 0;
    Run.PastStepWeight = Run.PastStepDtWeight = 0.;
    for(int k = 0; k < Current.NbrSystem; k++)
      (Current.DofData_P0 + k)->CurrentSolution += shifted[k];
    Current.Time = Save_Time;
    Current.TimeStep = Save_TimeStep;
  }
  // the solutions of the past time steps in the right-hand side of the terms
  // of the blocks of GenerateOnly, at the current time step
  if(blocks) {
    Run.BlockPastSolutions = 2;
    {
      MidpointRule midpoint(0);
      Assemble_System(DefineSystem_P, DofData_P0);
    }
    Run.BlockPastSolutions = 0;
  }
  LinAlg_AssembleVector(&DofData_P->PastSteps);
  if(keep && !Message::GetErrorCount())
    memcpy(DofData_P->PastStepsKey, key, sizeof(key));
  return true;
}

// Adds the vector of the past time steps (see Assemble_PastSteps) to the
// right-hand side, in the rows with a time derivative (those that the terms
// with a time derivative have marked at the start of the time step, see
// Cal_MarkDtRow): the others are algebraic. (With the midpoint rule, whose
// algebraic equations hold at the point of the scheme, the vector only has
// rows with a time derivative, but for the terms of the blocks of
// GenerateOnly without time derivative.)
static void Add_PastSteps(struct DofData *DofData_P, bool past)
{
  if(!past) return;

  // (the entries are added together, as those of an element)
  long long low, high;
  LinAlg_GetLocalVectorRange(&DofData_P->PastSteps, &low, &high);
  LinAlg_StartElementCache();
  for(long long i = low; i < high; i++) {
    double marked = 1., d;
    if(!Run.Midpoint) LinAlg_GetDoubleInVector(&marked, &DofData_P->DtRows, i);
    if(!marked) continue;
    LinAlg_GetDoubleInVector(&d, &DofData_P->PastSteps, i);
    if(d) LinAlg_AddDoubleInVector(d, &DofData_P->b, i);
  }
  LinAlg_FlushElementCache();
}

// Whether the formulations of the system have terms on the overlap of the
// subdomains or on its boundary (Overlap and SubdomainBoundary groups): the
// transmission conditions of an optimized Schwarz method (see
// LinAlg_StartSubdomainMatrix)
static bool Has_TransmissionTerms(struct DefineSystem *DefineSystem_P)
{
  for(int i = 0; i < List_Nbr(DefineSystem_P->FormulationIndex); i++) {
    int Index_Formulation;
    List_Read(DefineSystem_P->FormulationIndex, i, &Index_Formulation);
    struct Formulation *Formulation_P = (struct Formulation *)List_Pointer(
      Problem_S.Formulation, Index_Formulation);
    for(int j = 0; j < List_Nbr(Formulation_P->Equation); j++) {
      struct EquationTerm *EquationTerm_P =
        (struct EquationTerm *)List_Pointer(Formulation_P->Equation, j);
      if(EquationTerm_P->Type != GALERKIN) continue;
      const int type =
        ((struct Group *)List_Pointer(Problem_S.Group,
                                      EquationTerm_P->Case.LocalTerm.InIndex))
          ->FunctionType;
      if(type == OVERLAP || type == SUBDOMAINBOUNDARY) return true;
    }
  }
  return false;
}

// Starts the assembly of the local matrix of the subdomain of the rank with
// the system, if a solver needs it: for the whole matrix (whole) only. Its
// auxiliary unknowns are defined the first time (see DofData.AuxiliaryDofs).
static void Start_SubdomainMatrix(struct DefineSystem *DefineSystem_P,
                                  struct DofData *DofData_P,
                                  struct DofData *DofData_P0, int Flag_Jac,
                                  bool whole)
{
  const bool transmission = Has_TransmissionTerms(DefineSystem_P);
  if(whole && transmission && Opt.MeshSubdomains &&
     Message::GetCommSize() > 1 && Message::GetIsCommWorld() &&
     DofData_P->HasSubdomain && !DofData_P->AuxiliaryDofsDefined) {
    Dof_StartAuxiliaryDofs(DofData_P);
    const int Save_Status = Run.Status;
    Run.Status = STATUS_PRE;
    Run.DefineAuxiliaryDofs = true;
    Assemble_System(DefineSystem_P, DofData_P0);
    Run.DefineAuxiliaryDofs = false;
    Run.Status = Save_Status;
    Dof_NumberAuxiliaryDofs(DofData_P);
  }
  LinAlg_StartSubdomainMatrix(DofData_P, whole ? &DofData_P->A : NULL,
                              Flag_Jac ? &DofData_P->Jac : NULL, transmission);
}

// The matrices and the vectors are finalized after their assembly (the
// entries added by the ranks are communicated in parallel)
static void Finalize_System(struct DofData *DofData_P, int Flag_Jac,
                            int Flag_Separate, int Flag_Cumulative)
{
  if(Flag_Separate) {
    for(int k = 1; k <= 7; k++) {
      if(!DofData_P->Flag_Init[k]) continue;
      gMatrix *M;
      gVector *m;
      List_T **ms;
      Cal_GetSeparate(DofData_P, k, &M, &m, &ms);
      LinAlg_AssembleMatrix(M);
      LinAlg_AssembleVector(m);
      for(int i = 0; i < List_Nbr(*ms); i++)
        LinAlg_AssembleVector((gVector *)List_Pointer(*ms, i));
    }
  }
  else {
    // (not the matrix if only the right-hand side was generated: assembling it
    // would mark it as changed, and the preconditioners kept by SolveAgain,
    // e.g. the levels of PCHPDDM, would be set up again)
    if(!DofData_P->Flag_RHS) LinAlg_AssembleMatrix(&DofData_P->A);
    LinAlg_AssembleVector(&DofData_P->b);
    if(DofData_P->Flag_Only) {
      for(int i = 0; i < List_Nbr(DofData_P->OnlyTheseMatrices); i++) {
        int iMat;
        List_Read(DofData_P->OnlyTheseMatrices, i, &iMat);
        if(iMat < 1 || iMat > 3) continue;
        gMatrix *A;
        gVector *b;
        Dof_GetOnlyMatrix(DofData_P, iMat, &A, &b);
        LinAlg_AssembleMatrix(A);
        LinAlg_AssembleVector(b);
      }
      // (a cumulative generation adds to A and b, which hold the blocks)
      if(!Flag_Cumulative) Add_OnlyMatrices(DofData_P);
    }
    if(DofData_P->Flag_ListOfRHS) {
      gVector m;
      LinAlg_CreateVector(&m, DofData_P, DofData_P->NbrDof);
      LinAlg_CopyVector(&DofData_P->b, &m);
      DofData_P->ListOfRHS.push_back(m);
      Message::Info("There are now %d RHS terms (of %d)",
                    (int)DofData_P->ListOfRHS.size(),
                    DofData_P->TotalNumberOfRHS);
    }
    long long n;
    LinAlg_GetVectorSize(&DofData_P->b, &n);
    if(!n) Message::Info("Generated system is of dimension zero");
  }

  // (only needed if the formulation has a JacNL term)
  if(Flag_Jac) LinAlg_AssembleMatrix(&DofData_P->Jac);
}

// Generates the system of DofData_P, which must be the current one: in the
// matrices of GenerateSeparate (Flag_Separate) or in the system, and in the
// Jacobian matrix (Flag_Jac); with Flag_Cumulative the terms are added to the
// current matrices and vectors
void Generate_System(struct DefineSystem *DefineSystem_P,
                     struct DofData *DofData_P, struct DofData *DofData_P0,
                     int Flag_Jac, int Flag_Separate, int Flag_Cumulative)
{
  // (Re)creates the links between the function spaces and the DofData: only
  // the function spaces that are not used in the current DofData can point
  // to another one
  Init_DofDataInFunctionSpace(1, DofData_P);

  Init_CurrentSolution(DofData_P, Flag_Separate);

  // (Jac no longer holds A + JacNL once A changes, see Operation_Generate)
  if(!Flag_Separate && !DofData_P->Flag_RHS) DofData_P->Flag_JacWithA = 0;

  // the solution may have been changed by arithmetic vector operations since
  // the start of the current operation (e.g. the trial solutions of a line
  // search, the stages of a Runge-Kutta scheme, or the solution of a new time
  // step just extrapolated from the previous ones by Init_CurrentSolution):
  // update the entries that the ranks read from each other before the
  // assembly reads them (all ranks are here)
  LinAlg_UpdateGhosts();

  Zero_System(DofData_P, Flag_Jac, Flag_Separate, Flag_Cumulative);
  Cal_BDFCoefficients(DofData_P);
  const bool past = Assemble_PastSteps(DefineSystem_P, DofData_P, DofData_P0,
                                       Flag_Separate, Flag_Cumulative);
  // the local matrix of the subdomain of the rank, for PCHPDDM, if the whole
  // matrix is generated (with GenerateOnly, from the local matrices of the
  // blocks, see LinAlg_StartSubdomainMatrix). A generation of the right-hand
  // side only keeps the matrix, and the local matrix assembled with it.
  const bool whole = !Flag_Separate && !Flag_Cumulative &&
                     !DofData_P->Flag_MHMoving &&
                     !Run.GenerateGroup && !DofData_P->Flag_ListOfRHS;
  if(!DofData_P->Flag_RHS)
    Start_SubdomainMatrix(DefineSystem_P, DofData_P, DofData_P0, Flag_Jac,
                          whole);
  {
    MidpointRule midpoint(Flag_Separate);
    Assemble_System(DefineSystem_P, DofData_P0);
  }
  LinAlg_EndSubdomainMatrix();
  if(!Flag_Separate) Add_PastSteps(DofData_P, past);
  if(Flag_Separate) {
    Free(DofData_P->CurrentSolution->TimeFunctionValues);
    DofData_P->CurrentSolution->TimeFunctionValues =
      Get_TimeFunctionValues(DofData_P);
  }
  Finalize_System(DofData_P, Flag_Jac, Flag_Separate, Flag_Cumulative);

  Free_UnusedSolutions(DofData_P);
}

// The moving band of GenerateMHMovingSeparate of a multi-harmonic system,
// added to the system (A, b) that was just generated (to b only if A was kept)
static void Add_MHMoving(struct DofData *DofData_P, bool matrix)
{
  if(!DofData_P->Flag_MHMoving) return;
  if(matrix)
    LinAlg_AddMatrixMatrix(&DofData_P->A, &DofData_P->A_MH_moving,
                           &DofData_P->A);
  LinAlg_AddVectorVector(&DofData_P->b, &DofData_P->b_MH_moving,
                         &DofData_P->b);
}

// Generates the system (A, b) of DofData_P again, for the current solution,
// and the Jacobian matrix with Flag_Jac (e.g. for the residual of a nonlinear
// iteration), as its matrix was last generated: on all the elements, or on the
// groups of a GenerateGroup and of the cumulative generations that followed
// it, in the same order. In a multi-harmonic system with a moving band, the
// elements of the band are left out: their terms are those of
// GenerateMHMovingSeparate, which are added (those that GenerateMHMoving added
// to the system cannot be generated again).
void ReGenerate_System(struct DefineSystem *DefineSystem_P,
                       struct DofData *DofData_P, struct DofData *DofData_P0,
                       int Flag_Jac)
{
  // (see Generate_System) the function spaces are linked to this system again:
  // another system with the same function spaces may have been generated since
  Init_DofDataInFunctionSpace(1, DofData_P);
  LinAlg_UpdateGhosts();
  DofData_P->Flag_JacWithA = 0;

  if(DofData_P->Flag_MHMovingInSystem) {
    Message::Error("The moving band of GenerateMHMoving cannot be generated "
                   "again with the system (e.g. for its residual): use "
                   "GenerateMHMovingSeparate");
    return;
  }
  struct Group *Save_ExcludeGroup = Run.ExcludeGroup;
  if(DofData_P->Flag_MHMoving && !DofData_P->Flag_Only)
    Run.ExcludeGroup = DofData_P->MHMovingGroup;

  // the groups (all the elements if one of them is NULL)
  std::vector<struct Group *> groups;
  for(int i = 0; i < List_Nbr(DofData_P->GenerateGroups); i++) {
    struct Group *g;
    List_Read(DofData_P->GenerateGroups, i, &g);
    if(!g) {
      groups.clear();
      break;
    }
    groups.push_back(g);
  }
  if(groups.empty()) groups.push_back(NULL);
  struct Group *Save_GenerateGroup = Run.GenerateGroup;

  // with GenerateOnly, block 0 is rebuilt and the other blocks are kept
  if(DofData_P->Flag_Only) Set_RebuiltBlocks(DofData_P, NULL);

  ZeroMatrix(&DofData_P->A, DofData_P->NbrDof);
  LinAlg_ZeroVector(&DofData_P->b);
  if(Flag_Jac) ZeroMatrix(&DofData_P->Jac, DofData_P->NbrDof);
  Cal_BDFCoefficients(DofData_P);

  for(std::size_t i = 0; i < groups.size(); i++) {
    // (see Generate_System)
    Run.GenerateGroup = groups[i];
    const bool past = Assemble_PastSteps(DefineSystem_P, DofData_P,
                                         DofData_P0, 0, i > 0);
    const bool whole = !Run.ExcludeGroup && !Run.GenerateGroup;
    Start_SubdomainMatrix(DefineSystem_P, DofData_P, DofData_P0, Flag_Jac,
                          whole);
    {
      MidpointRule midpoint(0);
      Assemble_System(DefineSystem_P, DofData_P0);
    }
    LinAlg_EndSubdomainMatrix();
    Add_PastSteps(DofData_P, past);
  }
  Run.GenerateGroup = Save_GenerateGroup;
  Run.ExcludeGroup = Save_ExcludeGroup;

  LinAlg_AssembleMatrix(&DofData_P->A);
  LinAlg_AssembleVector(&DofData_P->b);
  // (as GenerateOnly, which does not add the moving band)
  if(DofData_P->Flag_Only)
    Add_OnlyMatrices(DofData_P);
  else
    Add_MHMoving(DofData_P, true);
  long long n;
  LinAlg_GetVectorSize(&DofData_P->b, &n);
  if(!n) Message::Info("ReGenerated system is of dimension zero");
  if(Flag_Jac) LinAlg_AssembleMatrix(&DofData_P->Jac);
}

// The residual and the Jacobian of SolveNL (PETSc SNES), at a point x of SNES:
// the current solution is set to x and the system is generated with it. SNES
// iterates on its own vector (dx, see OPERATION_SOLVENL), which the current
// solution must not be: SNES evaluates the residual at trial points (e.g. in a
// line search) without moving its iterate there.
void Generate_Residual(gVector *x, gVector *f)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;
  struct DofData *DofData_P0;

  if(Message::GetVerbosity() == 10)
    Message::Info("Generating Residual = A(x)*x-b(x)");

  DofData_P = Current.DofData;
  DofData_P0 = Current.DofData_P0;
  DefineSystem_P = Current.DefineSystem_P;

  if(!DofData_P->CurrentSolution) {
    Message::Error("No current solution available");
    return;
  }

  LinAlg_CopyVector(x, &DofData_P->CurrentSolution->x);
  ReGenerate_System(DefineSystem_P, DofData_P, DofData_P0, 1);

  // f = A(x)*x-b(x), whose derivative is the Jacobian A(x)+JacNL(x)
  LinAlg_ProdMatrixVector(&DofData_P->A, &DofData_P->CurrentSolution->x, f);
  LinAlg_SubVectorVector(f, &DofData_P->b, f);

  if(Message::GetVerbosity() == 10) {
    Message::Info("x");
    LinAlg_PrintVector(stdout, &DofData_P->CurrentSolution->x);
    Message::Info("A");
    LinAlg_PrintMatrix(stdout, &DofData_P->A);
  }

  LinAlg_AssembleVector(f);
}

void Generate_FullJacobian(gVector *x, gMatrix *Jac)
{
  struct DofData *DofData_P;

  Message::Debug("Generating Full Jacobian = A(x) + DofData_P->Jac");

  DofData_P = Current.DofData;

  if(!DofData_P->CurrentSolution) {
    Message::Error("No current solution available");
    return;
  }

  // SNES computes the Jacobian at the point of its last evaluation of the
  // residual, where the system was generated
  LinAlg_AddMatrixMatrix(&DofData_P->A, &DofData_P->Jac, &DofData_P->Jac);
  DofData_P->Flag_JacWithA = 1;

  *Jac = DofData_P->Jac;
  LinAlg_AssembleMatrix(Jac);
}

void UpdateConstraint_System(struct DefineSystem *DefineSystem_P,
                             struct DofData *DofData_P,
                             struct DofData *DofData_P0, int GroupIndex,
                             int Type_Constraint, int Flag_Jac)
{
  // Update constraints, i.e. new preprocessing of STATUS_CST type
  int Nbr_Formulation, Index_Formulation, Save_TreatmentStatus;
  struct Formulation *Formulation_P;

  // Incrementing Run.SubTimeStep, so that Generate_Link is re-triggered
  Run.SubTimeStep++;

  Save_TreatmentStatus = Run.Status;
  Run.Status = STATUS_CST;

  Nbr_Formulation = List_Nbr(DefineSystem_P->FormulationIndex);

  for(int k = 0; k < Nbr_Formulation; k++) {
    List_Read(DefineSystem_P->FormulationIndex, k, &Index_Formulation);
    Formulation_P = (struct Formulation *)List_Pointer(Problem_S.Formulation,
                                                       Index_Formulation);
    Message::Info("UpdateConstraint: Treatment Formulation '%s'",
                  Formulation_P->Name);

    Init_DofDataInDefineQuantity(DefineSystem_P, DofData_P0, Formulation_P);
    Treatment_Formulation(Formulation_P);
  }

  // only the ranks that define a non-local fixed Dof have updated its value
  // above: the others get it from them (else they keep the old one)
  Dof_ShareNonLocalFixedDofs();
  Dof_InitDofType(DofData_P); // (for this DofData only)

  Run.Status = Save_TreatmentStatus;
}

// Generates the system and adds a copy of its right-hand side to the list used
// by EigenSolveAndExpand
void Operation_GenerateListOfRHS(struct Resolution *Resolution_P,
                                 struct Operation *Operation_P,
                                 struct DofData *DofData_P0,
                                 struct GeoData *GeoData_P0,
                                 struct Resolution *Resolution2_P,
                                 struct DofData *DofData2_P0)
{
  int Flag_Jac = 0;
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;

  Init_OperationOnSystem(
    Get_StringForDefine(Operation_Type, Operation_P->Type), Resolution_P,
    Operation_P, DofData_P0, GeoData_P0, &DefineSystem_P, &DofData_P,
    Resolution2_P);
  Run.TypeAssembly = ASSEMBLY_AGGREGATE;
  DofData_P->TotalNumberOfRHS = Operation_P->Case.Generate.NumListOfRHS;
  Init_SystemData(DofData_P, 0);
  Run.GenerateGroup = (struct Group *)List_Pointer(
    Problem_S.Group, Operation_P->Case.Generate.GroupIndex);

  // (see ReGenerate_System)
  if(!DofData_P->GenerateGroups)
    DofData_P->GenerateGroups = List_Create(4, 4, sizeof(struct Group *));
  List_Reset(DofData_P->GenerateGroups);
  List_Add(DofData_P->GenerateGroups, &Run.GenerateGroup);

  DofData_P->Flag_ListOfRHS = 1;
  Generate_System(DefineSystem_P, DofData_P, DofData_P0, Flag_Jac, 0, 0);
  DofData_P->Flag_ListOfRHS = 0;
  Run.GenerateGroup = NULL;
}

// The full Jacobian J = A + JacNL, stored in Jac, and the residual
// res = b(xn) - A(xn) xn, after a generation with the Jacobian
static void Generate_FullJacobianAndResidual(struct DofData *DofData_P)
{
  LinAlg_AddMatrixMatrix(&DofData_P->A, &DofData_P->Jac, &DofData_P->Jac);
  DofData_P->Flag_JacWithA = 1;
  LinAlg_ProdMatrixVector(&DofData_P->A, &DofData_P->CurrentSolution->x,
                          &DofData_P->res);
  LinAlg_SubVectorVector(&DofData_P->b, &DofData_P->res, &DofData_P->res);
  LinAlg_DummyVector(&DofData_P->res);
}

void Operation_Generate(struct Resolution *Resolution_P,
                        struct Operation *Operation_P,
                        struct DofData *DofData_P0,
                        struct GeoData *GeoData_P0,
                        struct Resolution *Resolution2_P,
                        struct DofData *DofData2_P0)
{
  int Flag_Jac = (Operation_P->Type == OPERATION_GENERATEJAC ||
                  Operation_P->Type == OPERATION_GENERATEJAC_CUMULATIVE);
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;

  int cumulative = (Operation_P->Type == OPERATION_GENERATEJAC_CUMULATIVE ||
                    Operation_P->Type == OPERATION_GENERATERHS_CUMULATIVE ||
                    Operation_P->Type == OPERATION_GENERATE_CUMULATIVE);

  Init_OperationOnSystem(
    Get_StringForDefine(Operation_Type, Operation_P->Type), Resolution_P,
    Operation_P, DofData_P0, GeoData_P0, &DefineSystem_P, &DofData_P,
    Resolution2_P);

  // a system generated by GenerateOnly: block 0 is rebuilt
  if(DofData_P->Flag_Only) Set_RebuiltBlocks(DofData_P, NULL);

  // only the right-hand side is generated: the matrix is kept (a cumulative
  // generation would otherwise add the matrix again)
  if(Operation_P->Type == OPERATION_GENERATERHS ||
     Operation_P->Type == OPERATION_GENERATERHS_CUMULATIVE)
    DofData_P->Flag_RHS = 1;

  Run.TypeAssembly = ASSEMBLY_AGGREGATE;

  Init_SystemData(DofData_P, Flag_Jac);
  if(Operation_P->Case.Generate.GroupIndex >= 0) {
    Run.GenerateGroup = (struct Group *)List_Pointer(
      Problem_S.Group, Operation_P->Case.Generate.GroupIndex);
  }

  // (see ReGenerate_System)
  if(!DofData_P->Flag_RHS) {
    if(!DofData_P->GenerateGroups)
      DofData_P->GenerateGroups = List_Create(4, 4, sizeof(struct Group *));
    if(!cumulative) List_Reset(DofData_P->GenerateGroups);
    List_Add(DofData_P->GenerateGroups, &Run.GenerateGroup);
  }

  // a cumulative generation adds its JacNL terms to the Jacobian, and its
  // matrix to A, which is added to the Jacobian afterwards: the A that the
  // last generation with the Jacobian added to it is taken out first (else
  // it would count twice); a Jacobian that does not hold the current A (the
  // system was generated without it since) is started again
  if(cumulative && Flag_Jac) {
    if(DofData_P->Flag_JacWithA)
      LinAlg_AddMatrixProdMatrixDouble(&DofData_P->Jac, &DofData_P->A, -1.,
                                       &DofData_P->Jac);
    else
      ZeroMatrix(&DofData_P->Jac, DofData_P->NbrDof);
  }

  Generate_System(DefineSystem_P, DofData_P, DofData_P0, Flag_Jac, 0,
                  cumulative);

  // (once: not by the cumulative generations, which add to the system)
  if(!cumulative) Add_MHMoving(DofData_P, !DofData_P->Flag_RHS);

  if(Flag_Jac) Generate_FullJacobianAndResidual(DofData_P);

  if(Operation_P->Case.Generate.GroupIndex >= 0) Run.GenerateGroup = NULL;

  DofData_P->Flag_RHS = 0;
}

void Operation_GenerateSeparate(struct Resolution *Resolution_P,
                                struct Operation *Operation_P,
                                struct DofData *DofData_P0,
                                struct GeoData *GeoData_P0,
                                struct Resolution *Resolution2_P,
                                struct DofData *DofData2_P0)
{
  int Flag_Jac = 0;
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;

  Init_OperationOnSystem("GenerateSeparate", Resolution_P, Operation_P,
                         DofData_P0, GeoData_P0, &DefineSystem_P,
                         &DofData_P, Resolution2_P);

  if(Operation_P->Case.Generate.GroupIndex >= 0)
    Run.GenerateGroup = (struct Group *)List_Pointer(
      Problem_S.Group, Operation_P->Case.Generate.GroupIndex);
  Run.TypeAssembly = ASSEMBLY_SEPARATE;
  DofData_P->UpdateInitialized = 0;

  Init_SystemData(DofData_P, Flag_Jac);
  Generate_System(DefineSystem_P, DofData_P, DofData_P0, Flag_Jac, 1);

  if(Operation_P->Case.Generate.GroupIndex >= 0) Run.GenerateGroup = NULL;
}

void Operation_GenerateOnly(struct Resolution *Resolution_P,
                            struct Operation *Operation_P,
                            struct DofData *DofData_P0,
                            struct GeoData *GeoData_P0,
                            struct Resolution *Resolution2_P,
                            struct DofData *DofData2_P0)
{
  int Flag_Jac = (Operation_P->Type == OPERATION_GENERATEONLYJAC);
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;

  Init_OperationOnSystem(
    Get_StringForDefine(Operation_Type, Operation_P->Type), Resolution_P,
    Operation_P, DofData_P0, GeoData_P0, &DefineSystem_P, &DofData_P,
    Resolution2_P);

  Set_RebuiltBlocks(DofData_P, Operation_P->Case.GenerateOnly.MatrixIndex_L);
  // (on all the elements, see ReGenerate_System)
  List_Reset(DofData_P->GenerateGroups);

  Run.TypeAssembly = ASSEMBLY_AGGREGATE;

  Init_SystemData(DofData_P, Flag_Jac);
  Generate_System(DefineSystem_P, DofData_P, DofData_P0, Flag_Jac, 0);

  if(Flag_Jac) Generate_FullJacobianAndResidual(DofData_P);
}

// SetSolverMatrix[A, k, role] gives a role to the block k of the system (the
// terms with MatrixIndex[k]), which is then kept apart from the system: its
// terms are not assembled in it, and are only assembled for their role (see
// Cal_LocalTerm)
void Operation_SetSolverMatrix(struct Resolution *Resolution_P,
                               struct Operation *Operation_P,
                               struct DofData *DofData_P0,
                               struct GeoData *GeoData_P0,
                               struct Resolution *Resolution2_P,
                               struct DofData *DofData2_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;
  Init_OperationOnSystem("SetSolverMatrix", Resolution_P, Operation_P,
                         DofData_P0, GeoData_P0, &DefineSystem_P, &DofData_P,
                         Resolution2_P);
  Dof_SetBlockRole(DofData_P, Operation_P->Case.SetSolverMatrix.MatrixIndex,
                   Operation_P->Case.SetSolverMatrix.Role);
}

void Operation_UpdateConstraint(struct Resolution *Resolution_P,
                                struct Operation *Operation_P,
                                struct DofData *DofData_P0,
                                struct GeoData *GeoData_P0,
                                struct Resolution *Resolution2_P,
                                struct DofData *DofData2_P0)
{
  int Flag_Jac = 0;
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;

  Init_OperationOnSystem("UpdateConstraint", Resolution_P, Operation_P,
                         DofData_P0, GeoData_P0, &DefineSystem_P,
                         &DofData_P, Resolution2_P);
  UpdateConstraint_System(DefineSystem_P, DofData_P, DofData_P0,
                          Operation_P->Case.UpdateConstraint.GroupIndex,
                          Operation_P->Case.UpdateConstraint.Type,
                          Flag_Jac);
}
