// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.
//
// Contributor(s):
//   Johan Gyselinck
//   Ruth Sabariego

#include <map>
#include <vector>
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
  LinAlg_AssembleMatrix(&DofData_P->A);
  LinAlg_AssembleVector(&DofData_P->b);
}

// Generate_System

static void ZeroMatrix(gMatrix *M, int N)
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
static void Init_CurrentSolution(struct DofData *DofData_P, int Flag_Separate)
{
  if(!DofData_P->Solutions)
    DofData_P->Solutions = List_Create(20, 20, sizeof(struct Solution));

  int i_TimeStep = (int)Current.TimeStep;
  struct Solution *Solution_P = (struct Solution *)List_PQuery(
    DofData_P->Solutions, &i_TimeStep, fcmp_int);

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
    // the test on Flag_Separate is necessary for high order time schemes, where
    // InitSolution[] gets called multiple times, resulting in multiple stored
    // solutions with the same TimeStep number. Since GenerateSeparate[] is
    // called outside the time loop (i.e. before TimeStep+=1), the List_PQuery
    // may return (in an unpredictable way) any of the initial solutions.
    Message::Error("Incompatible time");
  }
  else {
    // fix time values if we recompute the same step (with different time)
    Dof_SetSolutionAttributes(DofData_P, Solution_P);
    Free(Solution_P->TimeFunctionValues);
    Solution_P->TimeFunctionValues = Get_TimeFunctionValues(DofData_P);
  }

  // the matrices of GenerateSeparate are multiplied by the time functions
  // when the system is solved: they are assembled with time functions equal
  // to 1
  if(Flag_Separate) {
    for(int i = 0; i < List_Nbr(DofData_P->TimeFunctionIndex); i++)
      if(*(int *)List_Pointer(DofData_P->TimeFunctionIndex, i) > 0)
        Message::Warning(
          "Ignored TimeFunction in Constraint for GenerateSeparate");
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
    if(!DofData_P->Flag_RHS) ZeroMatrix(&DofData_P->A, DofData_P->NbrDof);
    LinAlg_ZeroVector(&DofData_P->b);
    if(DofData_P->Flag_ListOfRHS) {
      for(int i = 0; i < DofData_P->TotalNumberOfRHS; i++) {
        gVector m;
        LinAlg_CreateVector(&m, DofData_P, DofData_P->NbrDof);
        LinAlg_ZeroVector(&m);
        DofData_P->ListOfRHS.push_back(m);
      }
    }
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
    LinAlg_AssembleMatrix(&DofData_P->A);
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
      LinAlg_CopyVector(&DofData_P->b,
                        &DofData_P->ListOfRHS[DofData_P->CounterOfRHS]);
      Message::Info("There are now %d RHS terms", DofData_P->CounterOfRHS + 1);
    }
    int n;
    LinAlg_GetVectorSize(&DofData_P->b, &n);
    if(!n) Message::Info("Generated system is of dimension zero");
  }

  // (only needed if the formulation has a JacNL term)
  if(Flag_Jac) LinAlg_AssembleMatrix(&DofData_P->Jac);
}

// RAS: records the dofs of the rank's elements, overlap included (Rᵢ), and the
// partition of unity (Dᵢ); with -ras_oras, also assembles the local Neumann
// matrix (AiNeumann) and the interface mass matrix (MInterface)
static void Generate_RAS(struct DefineSystem *DefineSystem_P,
                         struct DofData *DofData_P, struct DofData *DofData_P0)
{
  if(!Opt.RAS) return;

  int old = Run.TypeAssembly;
  if(DofData_P->RestrictionDofs->empty()) {
    Run.TypeAssembly = ASSEMBLY_RAS_RESTRICTION;
    Assemble_System(DefineSystem_P, DofData_P0);
    Run.TypeAssembly = old;
    Dof_ComputeRestrictionWeights(DofData_P);
  }

#if defined(HAVE_PETSC)
  extern Mat *ORAS_LocalMatrix;
  extern Mat *ORAS_InterfaceMatrix;
  extern std::map<int, int> *ORAS_LocalDofIndex;
  if(!Opt.ORAS) return;

  Message::Info("Computing local Neumann re-assembly (ORAS)");
  Run.TypeAssembly = ASSEMBLY_LOCAL_NEUMANN;
  for(int i = 0; i < List_Nbr(DefineSystem_P->FormulationIndex); i++) {
    int Index_Formulation;
    List_Read(DefineSystem_P->FormulationIndex, i, &Index_Formulation);
    struct Formulation *Formulation_P = (struct Formulation *)List_Pointer(
      Problem_S.Formulation, Index_Formulation);
    Init_DofDataInDefineQuantity(DefineSystem_P, DofData_P0, Formulation_P);

    std::vector<PetscInt> idx;
    std::map<int, int> localIndex;
    Dof_ComputeRestrictionLocalIndex(DofData_P, idx, &localIndex);
    PetscInt n = (PetscInt)idx.size();

    // no preallocation: PETSc assembles in a hash table and builds the exact
    // pattern at the final assembly (an n x n guess overflows PetscInt), so
    // there must be no intermediate assembly
    Mat *mats[2] = {&DofData_P->AiNeumann, &DofData_P->MInterface};
    for(Mat *M : mats) {
      if(*M) MatDestroy(M);
      MatCreate(PETSC_COMM_SELF, M);
      MatSetSizes(*M, n, n, n, n);
      MatSetType(*M, MATSEQAIJ);
      MatSetUp(*M);
    }

    // zero diagonal: some non-local dofs (e.g. a current coupled only to its
    // voltage) get no diagonal entry, which would stop the LU factorization
    for(PetscInt i = 0; i < n; i++) {
      PetscScalar d = 0.;
      MatSetValues(DofData_P->AiNeumann, 1, &i, 1, &i, &d, ADD_VALUES);
    }

    ORAS_LocalMatrix = &DofData_P->AiNeumann;
    ORAS_InterfaceMatrix = &DofData_P->MInterface;
    ORAS_LocalDofIndex = &localIndex;
    Treatment_Formulation(Formulation_P);
    ORAS_LocalMatrix = NULL;
    ORAS_InterfaceMatrix = NULL;
    ORAS_LocalDofIndex = NULL;

    MatAssemblyBegin(DofData_P->AiNeumann, MAT_FINAL_ASSEMBLY);
    MatAssemblyEnd(DofData_P->AiNeumann, MAT_FINAL_ASSEMBLY);
    MatAssemblyBegin(DofData_P->MInterface, MAT_FINAL_ASSEMBLY);
    MatAssemblyEnd(DofData_P->MInterface, MAT_FINAL_ASSEMBLY);

    if(0) { // DEBUG: dump AiNeumann/MInterface/isR/InterfaceDofs/dof
      // coordinates for oras_check_neumann.py, flip to if(1) to reuse
      int rank = Message::GetCommRank();
      char fname[256];
      snprintf(fname, sizeof(fname), "oras_debug_AiNeumann_rank%d.m", rank);
      PetscViewer fdN;
      PetscViewerASCIIOpen(PETSC_COMM_SELF, fname, &fdN);
      PetscViewerPushFormat(fdN, PETSC_VIEWER_ASCII_MATLAB);
      PetscObjectSetName((PetscObject)DofData_P->AiNeumann, "AiNeumann");
      MatView(DofData_P->AiNeumann, fdN);
      PetscViewerDestroy(&fdN);

      snprintf(fname, sizeof(fname), "oras_debug_MInterface_rank%d.m", rank);
      PetscViewer fdM;
      PetscViewerASCIIOpen(PETSC_COMM_SELF, fname, &fdM);
      PetscViewerPushFormat(fdM, PETSC_VIEWER_ASCII_MATLAB);
      PetscObjectSetName((PetscObject)DofData_P->MInterface, "MInterface");
      MatView(DofData_P->MInterface, fdM);
      PetscViewerDestroy(&fdM);

      snprintf(fname, sizeof(fname), "oras_debug_isR_rank%d.txt", rank);
      FILE *fIsR = fopen(fname, "w");
      for(auto d : idx) fprintf(fIsR, "%d\n", (int)d);
      fclose(fIsR);

      snprintf(fname, sizeof(fname), "oras_debug_interfacedofs_rank%d.txt",
               rank);
      FILE *fItf = fopen(fname, "w");
      for(auto d : *DofData_P->InterfaceDofs) fprintf(fItf, "%d\n", d);
      fclose(fItf);

      snprintf(fname, sizeof(fname), "oras_debug_dofinfo_rank%d.txt", rank);
      FILE *fDi = fopen(fname, "w");
      int NbrAnyDof = List_Nbr(DofData_P->DofList);
      for(int iDof = 0; iDof < NbrAnyDof; iDof++) {
        struct Dof *Dof_P =
          (struct Dof *)List_Pointer(DofData_P->DofList, iDof);
        if(Dof_P->Type != DOF_UNKNOWN) continue;
        struct Geo_Node *Node_P = Geo_GetGeoNodeOfNum(Dof_P->Entity);
        if(!Node_P) continue;
        fprintf(fDi, "%d %d %.10g %.10g %.10g\n",
                Dof_P->Case.Unknown.NumDof - 1, Dof_P->Entity, Node_P->x,
                Node_P->y, Node_P->z);
      }
      fclose(fDi);
    }
  }
  Run.TypeAssembly = old;
#endif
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

  // the solution may have been changed by arithmetic vector operations since
  // the start of the current operation (e.g. the trial solutions of a line
  // search, the stages of a Runge-Kutta scheme, or the solution of a new time
  // step just extrapolated from the previous ones by Init_CurrentSolution):
  // update the entries that the ranks read from each other before the
  // assembly reads them (all ranks are here)
  LinAlg_UpdateGhosts();

  Generate_RAS(DefineSystem_P, DofData_P, DofData_P0);

  Zero_System(DofData_P, Flag_Jac, Flag_Separate, Flag_Cumulative);
  Assemble_System(DefineSystem_P, DofData_P0);
  if(Flag_Separate) {
    Free(DofData_P->CurrentSolution->TimeFunctionValues);
    DofData_P->CurrentSolution->TimeFunctionValues =
      Get_TimeFunctionValues(DofData_P);
  }
  Finalize_System(DofData_P, Flag_Jac, Flag_Separate, Flag_Cumulative);

  Free_UnusedSolutions(DofData_P);
}

// Generates the system (A, b) of DofData_P again, for the current solution,
// and the Jacobian matrix with Flag_Jac (e.g. for the residual of a nonlinear
// iteration)
void ReGenerate_System(struct DefineSystem *DefineSystem_P,
                       struct DofData *DofData_P, struct DofData *DofData_P0,
                       int Flag_Jac)
{
  // (see Generate_System)
  LinAlg_UpdateGhosts();

  // with GenerateOnly, block 0 is rebuilt and the other blocks are kept
  if(DofData_P->Flag_Only) Set_RebuiltBlocks(DofData_P, NULL);

  ZeroMatrix(&DofData_P->A, DofData_P->NbrDof);
  LinAlg_ZeroVector(&DofData_P->b);
  if(Flag_Jac) ZeroMatrix(&DofData_P->Jac, DofData_P->NbrDof);

  Assemble_System(DefineSystem_P, DofData_P0);

  LinAlg_AssembleMatrix(&DofData_P->A);
  LinAlg_AssembleVector(&DofData_P->b);
  if(DofData_P->Flag_Only) Add_OnlyMatrices(DofData_P);
  int n;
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

  Dof_InitDofType(DofData_P); // (for this DofData only)

  Run.Status = Save_TreatmentStatus;
}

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
  DofData_P->Flag_ListOfRHS = 1;
  Generate_System(DefineSystem_P, DofData_P, DofData_P0, Flag_Jac, 0, 0);
  DofData_P->CounterOfRHS += 1;
}

// The full Jacobian J = A + JacNL, stored in Jac, and the residual
// res = b(xn) - A(xn) xn, after a generation with the Jacobian
static void Generate_FullJacobianAndResidual(struct DofData *DofData_P)
{
  LinAlg_AddMatrixMatrix(&DofData_P->A, &DofData_P->Jac, &DofData_P->Jac);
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

  Generate_System(DefineSystem_P, DofData_P, DofData_P0, Flag_Jac, 0,
                  cumulative);

  if(Run.AddMHMoving) {
    LinAlg_AddMatrixMatrix(&DofData_P->A, &DofData_P->A_MH_moving,
                           &DofData_P->A);
  }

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
  Run.UpdateInitialized = 0; // modif... !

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

  Run.TypeAssembly = ASSEMBLY_AGGREGATE;

  Init_SystemData(DofData_P, Flag_Jac);
  Generate_System(DefineSystem_P, DofData_P, DofData_P0, Flag_Jac, 0);

  if(Flag_Jac) Generate_FullJacobianAndResidual(DofData_P);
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
