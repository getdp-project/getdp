// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#ifndef SOLVING_OPERATIONS_H
#define SOLVING_OPERATIONS_H

#include "ProData.h"
#include "LinAlg.h"
#include "TreeUtils.h"

// The state shared by the operations of a resolution, and read by a few
// other parts of the kernel (the assembly). These are global variables: they
// are gathered in this single structure, OpState, so that each of them is
// declared and described in one place, and so that every use of shared state
// is visible in the code as "OpState.". They should eventually be replaced by
// arguments of the functions or by members of the objects they describe.
struct OperationState {
  // --- Loops

  // set by the operation Break: the innermost loop that is running
  // (TimeLoopTheta, IterativeLoop, While, ...) stops and resets it
  int Break = 0;
  // the Flag given to IterativeLoop (experimental: a non-zero value selects
  // another way of accepting the iterates in SolveJac)
  int IterativeLoopFlag = 0;
  // whether the last IterativeLoop (or IterativeLoopN) has converged; read by
  // TimeLoopAdaptive to accept or reject a time step
  int IterativeLoopConverged = 1;
  // set while the operations of an IterativeLoopN are performed: SolveJac
  // then leaves the measure of the error to the loop
  int IterativeLoopAdvanced = 0;
  // set by IterativeTimeReduction for the next step of TimeLoopTheta: 1 if
  // Theta is fixed, 2 if the time step is fixed as well
  int NextThetaFixed = 0;
  // the order of the polynomial extrapolation of the previous solutions that
  // gives the initial guess of a new time step (SetExtrapolationOrder; 0 for
  // the previous solution)
  int ExtrapolationOrder = 0;

  // --- Generation of the systems

  // the group to which the current Generate is restricted (the elements of
  // the other regions are skipped by the assembly), or NULL
  struct Group *GenerateGroup = NULL;
  // whether Update has made the copies of the matrix and of the right-hand
  // side that it updates (reset by GenerateSeparate)
  int UpdateInitialized = 0;
  // set while SolveJacAdaptRelax generates the system again for its
  // right-hand side only: the MHBilinear terms are then skipped
  int OnlyRHS = 0;

  // --- Files

  // the time step for which the header of the .res file was last written
  // (-1 if it was never written)
  int ResHeaderStep = -1;

  // --- Multi-harmonic moving band

  // how the terms of the moving band are assembled by GenerateMHMoving and
  // GenerateMHMovingSeparate (0 otherwise): 1 in the system (A, b), 2 in the
  // system of the moving band (A_MH_moving, b_MH_moving), 3 nowhere (the Dofs
  // of the moving band are collected in MHMovingDofTree instead)
  int MHMovingAssemblyType = 0;
  // the Dofs of the moving band, collected with MHMovingAssemblyType 3
  Tree_T *MHMovingDofTree = NULL;
  // the matrix that couples the harmonics for the current position of the
  // moving band
  double **MHMovingMatrix = NULL;
  // whether the matrix of the moving band (A_MH_moving) is added to the
  // system by Generate and by SolveJacAdaptRelax
  int AddMHMoving = 0;
};

extern struct OperationState OpState;

// Whether the operations must stop: the user asked for it (ONELAB) or an error
// occurred
bool Operation_MustStop();

// Whether an operation Break has been met in the body of a loop, which must
// then stop: the Break is reset
bool Operation_TakeBreak();

// Sends a value (e.g. the time or the residual) to ONELAB, as Name under the
// name of the client, for the progress shown to the user
void Operation_ReportProgress(const char *Name, double Value);

// The functions that perform the operations of a resolution are declared
// below, grouped by the file that defines them: first those with arguments of
// their own, then those that all have the same arguments.

// SolvingOperations.cpp

void Treatment_Operation(struct Resolution *Resolution_P, List_T *Operation_L,
                         struct DofData *DofData_P0, struct GeoData *GeoData_P0,
                         struct Resolution *Resolution2_P,
                         struct DofData *DofData2_P0);
void Init_OperationOnSystem(const char *Name, struct Resolution *Resolution_P,
                            struct Operation *Operation_P,
                            struct DofData *DofData_P0,
                            struct GeoData *GeoData_P0,
                            struct DefineSystem **DefineSystem_P,
                            struct DofData **DofData_P,
                            struct Resolution *Resolution2_P);

// Operation_Generate.cpp

void Init_SystemData(struct DofData *DofData_P, int Flag_Jac);
void ExtrapolatingPolynomial(int degreewanted, struct DofData *DofData_P,
                             struct Solution *Solution_S);
void Generate_System(struct DefineSystem *DefineSystem_P,
                     struct DofData *DofData_P, struct DofData *DofData_P0,
                     int Flag_Jac, int Flag_Separate, int Flag_Cumulative = 0);
void ReGenerate_System(struct DefineSystem *DefineSystem_P,
                       struct DofData *DofData_P, struct DofData *DofData_P0,
                       int Flag_Jac = 0);
void Generate_Residual(gVector *x, gVector *f);
void Generate_FullJacobian(gVector *x, gMatrix *Jac);
void UpdateConstraint_System(struct DefineSystem *DefineSystem_P,
                             struct DofData *DofData_P,
                             struct DofData *DofData_P0, int GroupIndex,
                             int Type_Constraint, int Flag_Jac);

// Operation_Solution.cpp

void Init_Solution(struct Solution *Solution_P, struct DofData *DofData_P);
void Free_UnusedSolutions(struct DofData *DofData_P);

// Operation_Update.cpp

void Operation_Update(struct DefineSystem *DefineSystem_P,
                      struct DofData *DofData_P, struct DofData *DofData_P0,
                      int TimeFunctionIndex);

// Operation_Vector.cpp

void Operation_CopyVector(struct Operation *Operation_P,
                          struct DofData *DofData_P);
void Operation_AddVector(struct Operation *Operation_P,
                         struct DofData *DofData_P);
void Operation_ClearVectors(struct Operation *Operation_P,
                            struct DofData *DofData_P);

// Operation_Debug.cpp

void Operation_Debug(struct Operation *Operation_P, struct DofData *DofData_P);

// Operation_IterativeLinearSolver.cpp

int Operation_IterativeLinearSolver(struct Resolution *Resolution_P,
                                    struct Operation *Operation_P,
                                    struct DofData *DofData_P0,
                                    struct GeoData *GeoData_P0);
int Operation_BroadcastFields(struct Resolution *Resolution_P,
                              struct Operation *Operation_P,
                              struct DofData *DofData_P0,
                              struct GeoData *GeoData_P0);

// Operation_Broadcast.cpp

int Operation_BroadcastFieldsGeneric(struct Resolution *Resolution_P,
                                     struct Operation *Operation_P,
                                     struct DofData *DofData_P0,
                                     struct GeoData *GeoData_P0);
int Operation_BroadcastVariables(struct Resolution *Resolution_P,
                                 struct Operation *Operation_P,
                                 struct DofData *DofData_P0,
                                 struct GeoData *GeoData_P0);
int Operation_GatherVariables(struct Resolution *Resolution_P,
                              struct Operation *Operation_P,
                              struct DofData *DofData_P0,
                              struct GeoData *GeoData_P0);
int Operation_ScatterVariables(struct Resolution *Resolution_P,
                               struct Operation *Operation_P,
                               struct DofData *DofData_P0,
                               struct GeoData *GeoData_P0);
int Operation_CheckVariables(struct Resolution *Resolution_P,
                             struct Operation *Operation_P,
                             struct DofData *DofData_P0,
                             struct GeoData *GeoData_P0);

// Operation_TimeLoopAdaptive.cpp

void Operation_TimeLoopAdaptive(struct Resolution *Resolution_P,
                                struct Operation *Operation_P,
                                struct DofData *DofData_P0,
                                struct GeoData *GeoData_P0);

// Operation_IterativeLoopAdvanced.cpp

void Operation_IterativeLoopAdvanced(struct Resolution *Resolution_P,
                                     struct Operation *Operation_P,
                                     struct DofData *DofData_P0,
                                     struct GeoData *GeoData_P0,
                                     struct Resolution *Resolution2_P,
                                     struct DofData *DofData2_P0);

// Operation_IterativeTimeReduction.cpp

void Operation_IterativeTimeReduction(struct Resolution *Resolution_P,
                                      struct Operation *Operation_P,
                                      struct DofData *DofData_P0,
                                      struct GeoData *GeoData_P0);

// Cal_SolutionErrorRatio.cpp

void Cal_SolutionErrorRatio(gVector *dx, gVector *x, double reltol,
                            double abstol, int NormType, double *ErrorRatio);
void Cal_SolutionError(gVector *dx, gVector *x, int diff, double *MeanError);

// Operation_ChangeOfCoordinates.cpp

void Operation_ChangeOfCoordinates(struct Resolution *Resolution_P,
                                   struct Operation *Operation_P,
                                   struct DofData *DofData_P0,
                                   struct GeoData *GeoData_P0);
void Operation_DeformMesh(struct Resolution *Resolution_P,
                          struct Operation *Operation_P,
                          struct DofData *DofData_P0,
                          struct GeoData *GeoData_P0);

// Operation_PostOperation.cpp

void Operation_PostOperation(struct Resolution *Resolution_P,
                             struct DofData *DofData_P0,
                             struct GeoData *GeoData_P0,
                             List_T *PostOperations);
void InitLEPostOperation(Resolution *Resolution_P, DofData *DofData_P0,
                         GeoData *GeoData_P0, List_T *PostOp_L,
                         List_T *LEPostOpNames_L, List_T *PostOpSolPredicted_L);
void ClearLEPostOperation(Resolution *Resolution_P, DofData *DofData_P0,
                          GeoData *GeoData_P0, List_T *LEPostOp_L,
                          List_T *LEPostOpNames_L, List_T *PostOpSolPredicted_L,
                          bool Delete_LEPostOp_L);
void Free_UnusedPOresults();
void Free_AllPOresults();

// Operation_Optimizer.cpp

void Operation_OptimizerInitialize(struct Operation *Operation_P);
void Operation_OptimizerUpdate(struct Operation *Operation_P);
void Operation_OptimizerFinalize(struct Operation *Operation_P);

// The operations of a resolution (Generate, Solve, TimeLoopTheta, Print, ...)
// that Treatment_Operation calls with the same arguments: the resolution and
// the operation to perform, the first DofData and GeoData of the resolution
// (those of a system are found from its index), and, when the resolution is a
// pre-resolution (one that computes a constraint of another), that other
// resolution and its first DofData, to which the result is transferred.

// SolvingOperations.cpp

void Operation_SetCurrentSystem(struct Resolution *Resolution_P,
                                struct Operation *Operation_P,
                                struct DofData *DofData_P0,
                                struct GeoData *GeoData_P0,
                                struct Resolution *Resolution2_P,
                                struct DofData *DofData2_P0);

// Operation_Generate.cpp

void Operation_GenerateListOfRHS(struct Resolution *Resolution_P,
                                 struct Operation *Operation_P,
                                 struct DofData *DofData_P0,
                                 struct GeoData *GeoData_P0,
                                 struct Resolution *Resolution2_P,
                                 struct DofData *DofData2_P0);
void Operation_Generate(struct Resolution *Resolution_P,
                        struct Operation *Operation_P,
                        struct DofData *DofData_P0, struct GeoData *GeoData_P0,
                        struct Resolution *Resolution2_P,
                        struct DofData *DofData2_P0);
void Operation_GenerateSeparate(struct Resolution *Resolution_P,
                                struct Operation *Operation_P,
                                struct DofData *DofData_P0,
                                struct GeoData *GeoData_P0,
                                struct Resolution *Resolution2_P,
                                struct DofData *DofData2_P0);
void Operation_GenerateOnly(struct Resolution *Resolution_P,
                            struct Operation *Operation_P,
                            struct DofData *DofData_P0,
                            struct GeoData *GeoData_P0,
                            struct Resolution *Resolution2_P,
                            struct DofData *DofData2_P0);
void Operation_UpdateConstraint(struct Resolution *Resolution_P,
                                struct Operation *Operation_P,
                                struct DofData *DofData_P0,
                                struct GeoData *GeoData_P0,
                                struct Resolution *Resolution2_P,
                                struct DofData *DofData2_P0);

// Operation_Solve.cpp

void Operation_GetNorm(struct Resolution *Resolution_P,
                       struct Operation *Operation_P,
                       struct DofData *DofData_P0, struct GeoData *GeoData_P0,
                       struct Resolution *Resolution2_P,
                       struct DofData *DofData2_P0);
void Operation_GetResidual(struct Resolution *Resolution_P,
                           struct Operation *Operation_P,
                           struct DofData *DofData_P0,
                           struct GeoData *GeoData_P0,
                           struct Resolution *Resolution2_P,
                           struct DofData *DofData2_P0);
void Operation_Apply(struct Resolution *Resolution_P,
                     struct Operation *Operation_P, struct DofData *DofData_P0,
                     struct GeoData *GeoData_P0,
                     struct Resolution *Resolution2_P,
                     struct DofData *DofData2_P0);
void Operation_SetGlobalSolverOptions(struct Resolution *Resolution_P,
                                      struct Operation *Operation_P,
                                      struct DofData *DofData_P0,
                                      struct GeoData *GeoData_P0,
                                      struct Resolution *Resolution2_P,
                                      struct DofData *DofData2_P0);
void Operation_Solve(struct Resolution *Resolution_P,
                     struct Operation *Operation_P, struct DofData *DofData_P0,
                     struct GeoData *GeoData_P0,
                     struct Resolution *Resolution2_P,
                     struct DofData *DofData2_P0);
void Operation_SolveNL(struct Resolution *Resolution_P,
                       struct Operation *Operation_P,
                       struct DofData *DofData_P0, struct GeoData *GeoData_P0,
                       struct Resolution *Resolution2_P,
                       struct DofData *DofData2_P0);
void Operation_SolveJac(struct Resolution *Resolution_P,
                        struct Operation *Operation_P,
                        struct DofData *DofData_P0, struct GeoData *GeoData_P0,
                        struct Resolution *Resolution2_P,
                        struct DofData *DofData2_P0);
void Operation_SolveJacAdaptRelax(struct Resolution *Resolution_P,
                                  struct Operation *Operation_P,
                                  struct DofData *DofData_P0,
                                  struct GeoData *GeoData_P0,
                                  struct Resolution *Resolution2_P,
                                  struct DofData *DofData2_P0);
void Operation_EigenSolve(struct Resolution *Resolution_P,
                          struct Operation *Operation_P,
                          struct DofData *DofData_P0,
                          struct GeoData *GeoData_P0,
                          struct Resolution *Resolution2_P,
                          struct DofData *DofData2_P0);
void Operation_EigenSolveJac(struct Resolution *Resolution_P,
                             struct Operation *Operation_P,
                             struct DofData *DofData_P0,
                             struct GeoData *GeoData_P0,
                             struct Resolution *Resolution2_P,
                             struct DofData *DofData2_P0);

// Operation_Solution.cpp

void Operation_SelectCorrection(struct Resolution *Resolution_P,
                                struct Operation *Operation_P,
                                struct DofData *DofData_P0,
                                struct GeoData *GeoData_P0,
                                struct Resolution *Resolution2_P,
                                struct DofData *DofData2_P0);
void Operation_AddCorrection(struct Resolution *Resolution_P,
                             struct Operation *Operation_P,
                             struct DofData *DofData_P0,
                             struct GeoData *GeoData_P0,
                             struct Resolution *Resolution2_P,
                             struct DofData *DofData2_P0);
void Operation_InitCorrection(struct Resolution *Resolution_P,
                              struct Operation *Operation_P,
                              struct DofData *DofData_P0,
                              struct GeoData *GeoData_P0,
                              struct Resolution *Resolution2_P,
                              struct DofData *DofData2_P0);
void Operation_MultiplySolution(struct Resolution *Resolution_P,
                                struct Operation *Operation_P,
                                struct DofData *DofData_P0,
                                struct GeoData *GeoData_P0,
                                struct Resolution *Resolution2_P,
                                struct DofData *DofData2_P0);
void Operation_AddOppositeFullSolution(struct Resolution *Resolution_P,
                                       struct Operation *Operation_P,
                                       struct DofData *DofData_P0,
                                       struct GeoData *GeoData_P0,
                                       struct Resolution *Resolution2_P,
                                       struct DofData *DofData2_P0);
void Operation_SetRHSAsSolution(struct Resolution *Resolution_P,
                                struct Operation *Operation_P,
                                struct DofData *DofData_P0,
                                struct GeoData *GeoData_P0,
                                struct Resolution *Resolution2_P,
                                struct DofData *DofData2_P0);
void Operation_SetSolutionAsRHS(struct Resolution *Resolution_P,
                                struct Operation *Operation_P,
                                struct DofData *DofData_P0,
                                struct GeoData *GeoData_P0,
                                struct Resolution *Resolution2_P,
                                struct DofData *DofData2_P0);
void Operation_SetIncrementAsSolution(struct Resolution *Resolution_P,
                                      struct Operation *Operation_P,
                                      struct DofData *DofData_P0,
                                      struct GeoData *GeoData_P0,
                                      struct Resolution *Resolution2_P,
                                      struct DofData *DofData2_P0);
void Operation_SwapSolutionAndRHS(struct Resolution *Resolution_P,
                                  struct Operation *Operation_P,
                                  struct DofData *DofData_P0,
                                  struct GeoData *GeoData_P0,
                                  struct Resolution *Resolution2_P,
                                  struct DofData *DofData2_P0);
void Operation_SwapSolutionAndResidual(struct Resolution *Resolution_P,
                                       struct Operation *Operation_P,
                                       struct DofData *DofData_P0,
                                       struct GeoData *GeoData_P0,
                                       struct Resolution *Resolution2_P,
                                       struct DofData *DofData2_P0);
void Operation_CopyDofs(struct Resolution *Resolution_P,
                        struct Operation *Operation_P,
                        struct DofData *DofData_P0, struct GeoData *GeoData_P0,
                        struct Resolution *Resolution2_P,
                        struct DofData *DofData2_P0);
void Operation_CreateSolution(struct Resolution *Resolution_P,
                              struct Operation *Operation_P,
                              struct DofData *DofData_P0,
                              struct GeoData *GeoData_P0,
                              struct Resolution *Resolution2_P,
                              struct DofData *DofData2_P0);
void Operation_InitSolution(struct Resolution *Resolution_P,
                            struct Operation *Operation_P,
                            struct DofData *DofData_P0,
                            struct GeoData *GeoData_P0,
                            struct Resolution *Resolution2_P,
                            struct DofData *DofData2_P0);
void Operation_SaveSolution(struct Resolution *Resolution_P,
                            struct Operation *Operation_P,
                            struct DofData *DofData_P0,
                            struct GeoData *GeoData_P0,
                            struct Resolution *Resolution2_P,
                            struct DofData *DofData2_P0);
void Operation_SaveSolutionWithEntityNum(struct Resolution *Resolution_P,
                                         struct Operation *Operation_P,
                                         struct DofData *DofData_P0,
                                         struct GeoData *GeoData_P0,
                                         struct Resolution *Resolution2_P,
                                         struct DofData *DofData2_P0);
void Operation_SaveSolutions(struct Resolution *Resolution_P,
                             struct Operation *Operation_P,
                             struct DofData *DofData_P0,
                             struct GeoData *GeoData_P0,
                             struct Resolution *Resolution2_P,
                             struct DofData *DofData2_P0);
void Operation_ReadSolution(struct Resolution *Resolution_P,
                            struct Operation *Operation_P,
                            struct DofData *DofData_P0,
                            struct GeoData *GeoData_P0,
                            struct Resolution *Resolution2_P,
                            struct DofData *DofData2_P0);
void Operation_TransferSolution(struct Resolution *Resolution_P,
                                struct Operation *Operation_P,
                                struct DofData *DofData_P0,
                                struct GeoData *GeoData_P0,
                                struct Resolution *Resolution2_P,
                                struct DofData *DofData2_P0);
void Operation_RemoveLastSolution(struct Resolution *Resolution_P,
                                  struct Operation *Operation_P,
                                  struct DofData *DofData_P0,
                                  struct GeoData *GeoData_P0,
                                  struct Resolution *Resolution2_P,
                                  struct DofData *DofData2_P0);

// Operation_Loop.cpp

void Operation_Evaluate(struct Resolution *Resolution_P,
                        struct Operation *Operation_P,
                        struct DofData *DofData_P0, struct GeoData *GeoData_P0,
                        struct Resolution *Resolution2_P,
                        struct DofData *DofData2_P0);
void Operation_SetTime(struct Resolution *Resolution_P,
                       struct Operation *Operation_P,
                       struct DofData *DofData_P0, struct GeoData *GeoData_P0,
                       struct Resolution *Resolution2_P,
                       struct DofData *DofData2_P0);
void Operation_SetDTime(struct Resolution *Resolution_P,
                        struct Operation *Operation_P,
                        struct DofData *DofData_P0, struct GeoData *GeoData_P0,
                        struct Resolution *Resolution2_P,
                        struct DofData *DofData2_P0);
void Operation_SetTimeStep(struct Resolution *Resolution_P,
                           struct Operation *Operation_P,
                           struct DofData *DofData_P0,
                           struct GeoData *GeoData_P0,
                           struct Resolution *Resolution2_P,
                           struct DofData *DofData2_P0);
void Operation_SetFrequency(struct Resolution *Resolution_P,
                            struct Operation *Operation_P,
                            struct DofData *DofData_P0,
                            struct GeoData *GeoData_P0,
                            struct Resolution *Resolution2_P,
                            struct DofData *DofData2_P0);
void Operation_TimeLoopTheta(struct Resolution *Resolution_P,
                             struct Operation *Operation_P,
                             struct DofData *DofData_P0,
                             struct GeoData *GeoData_P0,
                             struct Resolution *Resolution2_P,
                             struct DofData *DofData2_P0);
void Operation_TimeLoopNewmark(struct Resolution *Resolution_P,
                               struct Operation *Operation_P,
                               struct DofData *DofData_P0,
                               struct GeoData *GeoData_P0,
                               struct Resolution *Resolution2_P,
                               struct DofData *DofData2_P0);
void Operation_IterativeLoop(struct Resolution *Resolution_P,
                             struct Operation *Operation_P,
                             struct DofData *DofData_P0,
                             struct GeoData *GeoData_P0,
                             struct Resolution *Resolution2_P,
                             struct DofData *DofData2_P0);
void Operation_Test(struct Resolution *Resolution_P,
                    struct Operation *Operation_P, struct DofData *DofData_P0,
                    struct GeoData *GeoData_P0,
                    struct Resolution *Resolution2_P,
                    struct DofData *DofData2_P0);
void Operation_While(struct Resolution *Resolution_P,
                     struct Operation *Operation_P, struct DofData *DofData_P0,
                     struct GeoData *GeoData_P0,
                     struct Resolution *Resolution2_P,
                     struct DofData *DofData2_P0);
void Operation_SetExtrapolationOrder(struct Resolution *Resolution_P,
                                     struct Operation *Operation_P,
                                     struct DofData *DofData_P0,
                                     struct GeoData *GeoData_P0,
                                     struct Resolution *Resolution2_P,
                                     struct DofData *DofData2_P0);
void Operation_TimeLoopRungeKutta(struct Resolution *Resolution_P,
                                  struct Operation *Operation_P,
                                  struct DofData *DofData_P0,
                                  struct GeoData *GeoData_P0,
                                  struct Resolution *Resolution2_P,
                                  struct DofData *DofData2_P0);
void Operation_Sleep(struct Resolution *Resolution_P,
                     struct Operation *Operation_P, struct DofData *DofData_P0,
                     struct GeoData *GeoData_P0,
                     struct Resolution *Resolution2_P,
                     struct DofData *DofData2_P0);

// Operation_MultiHarmonic.cpp

void Operation_GenerateMHMoving(struct Resolution *Resolution_P,
                                struct Operation *Operation_P,
                                struct DofData *DofData_P0,
                                struct GeoData *GeoData_P0,
                                struct Resolution *Resolution2_P,
                                struct DofData *DofData2_P0);
void Operation_GenerateMHMovingSeparate(struct Resolution *Resolution_P,
                                        struct Operation *Operation_P,
                                        struct DofData *DofData_P0,
                                        struct GeoData *GeoData_P0,
                                        struct Resolution *Resolution2_P,
                                        struct DofData *DofData2_P0);
void Operation_SaveSolutionExtendedMH(struct Resolution *Resolution_P,
                                      struct Operation *Operation_P,
                                      struct DofData *DofData_P0,
                                      struct GeoData *GeoData_P0,
                                      struct Resolution *Resolution2_P,
                                      struct DofData *DofData2_P0);
void Operation_SaveSolutionMHToTime(struct Resolution *Resolution_P,
                                    struct Operation *Operation_P,
                                    struct DofData *DofData_P0,
                                    struct GeoData *GeoData_P0,
                                    struct Resolution *Resolution2_P,
                                    struct DofData *DofData2_P0);
void Operation_FourierTransform2(struct Resolution *Resolution_P,
                                 struct Operation *Operation_P,
                                 struct DofData *DofData_P0,
                                 struct GeoData *GeoData_P0,
                                 struct Resolution *Resolution2_P,
                                 struct DofData *DofData2_P0);
void Operation_FourierTransform(struct Resolution *Resolution_P,
                                struct Operation *Operation_P,
                                struct DofData *DofData_P0,
                                struct GeoData *GeoData_P0,
                                struct Resolution *Resolution2_P,
                                struct DofData *DofData2_P0);

// Operation_Print.cpp

void Operation_ReadTable(struct Resolution *Resolution_P,
                         struct Operation *Operation_P,
                         struct DofData *DofData_P0, struct GeoData *GeoData_P0,
                         struct Resolution *Resolution2_P,
                         struct DofData *DofData2_P0);
void Operation_ClearVariables(struct Resolution *Resolution_P,
                              struct Operation *Operation_P,
                              struct DofData *DofData_P0,
                              struct GeoData *GeoData_P0,
                              struct Resolution *Resolution2_P,
                              struct DofData *DofData2_P0);
void Operation_Print(struct Resolution *Resolution_P,
                     struct Operation *Operation_P, struct DofData *DofData_P0,
                     struct GeoData *GeoData_P0,
                     struct Resolution *Resolution2_P,
                     struct DofData *DofData2_P0);

// Operation_Mesh.cpp

void Operation_InitMovingBand2D(struct Resolution *Resolution_P,
                                struct Operation *Operation_P,
                                struct DofData *DofData_P0,
                                struct GeoData *GeoData_P0,
                                struct Resolution *Resolution2_P,
                                struct DofData *DofData2_P0);
void Operation_MeshMovingBand2D(struct Resolution *Resolution_P,
                                struct Operation *Operation_P,
                                struct DofData *DofData_P0,
                                struct GeoData *GeoData_P0,
                                struct Resolution *Resolution2_P,
                                struct DofData *DofData2_P0);
void Operation_GmshRead(struct Resolution *Resolution_P,
                        struct Operation *Operation_P,
                        struct DofData *DofData_P0, struct GeoData *GeoData_P0,
                        struct Resolution *Resolution2_P,
                        struct DofData *DofData2_P0);
void Operation_GmshMerge(struct Resolution *Resolution_P,
                         struct Operation *Operation_P,
                         struct DofData *DofData_P0, struct GeoData *GeoData_P0,
                         struct Resolution *Resolution2_P,
                         struct DofData *DofData2_P0);
void Operation_GmshOpen(struct Resolution *Resolution_P,
                        struct Operation *Operation_P,
                        struct DofData *DofData_P0, struct GeoData *GeoData_P0,
                        struct Resolution *Resolution2_P,
                        struct DofData *DofData2_P0);
void Operation_GmshClearAll(struct Resolution *Resolution_P,
                            struct Operation *Operation_P,
                            struct DofData *DofData_P0,
                            struct GeoData *GeoData_P0,
                            struct Resolution *Resolution2_P,
                            struct DofData *DofData2_P0);
void Operation_GmshWrite(struct Resolution *Resolution_P,
                         struct Operation *Operation_P,
                         struct DofData *DofData_P0, struct GeoData *GeoData_P0,
                         struct Resolution *Resolution2_P,
                         struct DofData *DofData2_P0);
void Operation_SaveMesh(struct Resolution *Resolution_P,
                        struct Operation *Operation_P,
                        struct DofData *DofData_P0, struct GeoData *GeoData_P0,
                        struct Resolution *Resolution2_P,
                        struct DofData *DofData2_P0);

#endif
