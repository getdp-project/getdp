// GetDP - Copyright (C) 1997-2027 P. Dular and C. Geuzaine, University of Liège
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#ifndef DOFDATA_H
#define DOFDATA_H

#include <vector>
#include "ListUtils.h"
#include "TreeUtils.h"
#include "LinAlg.h"
#include "ProData.h"

#define DOF_PRE 1
#define DOF_RES 2
#define DOF_TMP 3

// A solution of a system: its time step, its time, the values of the time
// functions and its vector, with what the post-processing needs to interpret
// it once the system has changed (and once it is read from a .res file): the
// pulsations of the system when it was computed (SetFrequency can change them
// between two solutions; none for a real system) and, for an eigenvector, its
// eigenvalue (the complex pulsation of the mode, see EigenSolve)
struct Solution {
  int TimeStep; // Must be first member of struct (for
                // searching purposes)
  double Time;
  int SolutionExist;
  double *TimeFunctionValues, ExplicitTimeFunctionValue;
  gVector x;
  int NbrPulsation = 0;
  double Pulsation[NBR_MAX_HARMONIC / 2];
  int HasEigenvalue = 0;
  double EigenvalueReal = 0., EigenvalueImag = 0.;
};

// Real and complex values. A Dof is identified by its basis function
// (NumType), its entity (Entity) and its harmonic (Harmonic). A system without
// frequency has one harmonic (NbrHar = 1, real values); a system with n
// frequencies (DefineSystem{... Frequency ...}) has NbrHar = 2 n harmonics,
// the real and the imaginary parts of the field at each frequency (for one
// frequency, the complex value of a time-harmonic problem). How these are
// stored depends on the arithmetic of the solver (see LinAlg.h):
//
//  - with complex arithmetic (gSCALAR_SIZE == 2), a Dof holds a complex value:
//    there is one Dof for each pair of harmonics (Harmonic = 0, 2, 4...), and
//    one row of the system for it;
//
//  - with real arithmetic (gSCALAR_SIZE == 1), a Dof holds a real value: there
//    is one Dof for each harmonic (Harmonic = 0, 1, 2, 3...), the imaginary
//    part of a Dof being the next Dof (Dof_P + 1) in the sorted DofList, and
//    a complex coefficient is assembled as a 2 x 2 real block (see
//    LinAlg_AddComplexInMatrix).
//
// Loops over the harmonics thus go by steps of gSCALAR_SIZE, and the values
// of the harmonics k and k + 1 are in the Dof of harmonic k with complex
// arithmetic.
//
// Parallel computations (MPI). The code specific to several ranks is in a few
// places:
//
//  - the mesh: GeoData.cpp partitions it, or distributes its parts to the
//    ranks (Geo_SendParts, Geo_RankOfPartition); GeoEntity.cpp gives the
//    edges and facets the same numbers on all the ranks; GeoTree.cpp builds
//    the trees of edges over the ranks (see also ExtendedGroup.cpp);
//
//  - the Dofs: SolvingAnalyse.cpp decides whether each rank only defines the
//    Dofs of its partition (Dof_UseLocalDofs) and does the SingleProcess
//    operations; this file numbers the Dofs by partition (PartitionSplit, see
//    Dof_NumberUnknownDof) and writes and reads the .pre file by sections;
//
//  - the assembly: each element is assembled by the rank of its partition
//    (Dof_IsPartitionOfThisRank, and Treatment_Formulation.cpp for the
//    elements a rank treats); LinAlg_PETSC.cpp holds the distributed matrices
//    and vectors, and the values of the other ranks that a rank reads (the
//    "ghosts");
//
//  - the post-processing: Pos_Parallel.cpp (how each Print is shared between
//    the ranks), Cal_PostQuantity.cpp (integrals summed over the ranks), and
//    a few functions that sum over the whole mesh (F_Geometry.cpp,
//    Cal_SolutionErrorRatio.cpp, Operation_Broadcast.cpp).

struct Dof {
  int NumType; // Key 1
  long long Entity; // Key 2 (the number of an entity of the mesh, in 64 bits)
  int Harmonic; // Key 3

  int Type;

  // Val must be out of the union (a member with constructor (gScalar with
  // PETSc) is not allowed in a union); Val holds the init value for
  // Type==Unknown, and the assigned value for Type==FixedAssociate. Val is not
  // used for Type==Link. Val2 potentially holds a second init value for
  // Type==Unknown
  gScalar Val, Val2;

  union {
    struct {
      long long NumDof; // Equation number - 1st position (in 64 bits)
      int PartitionOrNonLocal; // -1 if equation is non-local, > 0 if linked to
                               // a mesh partition, 0 otherwise
    } Unknown;
    struct {
      long long NumDof; // Equation number (Associate) - 1st position
      int TimeFunctionIndex;
    } FixedAssociate;
    struct {
      long long EntityRef;
      double Coef, Coef2;
      struct Dof *Dof;
    } Link;
  } Case;
};

// Dof.Type

// definitive in preprocessing and processing
#define DOF_UNKNOWN 1
#define DOF_FIXED 2 // spatial fixed
#define DOF_FIXEDWITHASSOCIATE 3
#define DOF_LINK 7
#define DOF_LINKCPLX 8

// only in DofData.AuxiliaryDofs
#define DOF_AUXILIARY 9

// definitive in a preprocessing
#define DOF_UNKNOWN_INIT 5 // initial condition

// temporary
#define DOF_FIXED_SOLVE 4 // waiting to be fixed by a resolution
#define DOF_FIXEDWITHASSOCIATE_SOLVE 6 // waiting to be fixed by a resolution

struct CorrectionSolutions {
  List_T *Solutions;
};

// An auxiliary unknown of a subdomain, as an element defines it (see
// DofData.AuxiliaryDofs): its neighbor, its key, its constraint, and whether
// the element is an end on the boundary of the subdomain
struct DefinedAuxiliaryDof {
  int Neighbor, NumType, Constraint;
  long long Entity, EntityRef;
  double Coef, Coef2;
  bool End;
};

struct DofData {
  int Num;
  // Unique in the run, and kept by the copies of the struct: identifies the
  // system where its address cannot, as a new DofData can be allocated where
  // a freed one was (e.g. that of a pre-resolution). The ghosts of its vectors
  // are found by it (LinAlg_PETSC.cpp): by address, the new system got the
  // ghosts of the old one ("value of unknown not available").
  int Id;

  int ResolutionIndex, SystemIndex;
  int GeoDataIndex;
  List_T *FunctionSpaceIndex;
  List_T *TimeFunctionIndex;

  List_T *Pulsation;
  int NbrHar;
  double *Val_Pulsation;

  // the number of Dofs that the rank holds, and the number of unknowns of
  // the system (over all the ranks: in 64 bits)
  int NbrAnyDof;
  long long NbrDof;
  Tree_T *DofTree;
  List_T *DofList;
  struct DofIndex *DofIndex; // hash index of DofTree or DofList, see Dof_Find

  // the dummy Dofs, unknowns of the harmonics that their quantity does not
  // have (FrequencySpectrum, see Dof_GetDummies): 1 for the real part of a
  // frequency (or the complex unknown, in complex arithmetic), 2 for the
  // imaginary part, the next unknown. Their couplings with the other
  // unknowns are left out (see Dof_IsDummyCoupling) and their right-hand side
  // is zero, so that they are zero (see the LinAlg_Add... functions)
  int *DummyDof;

  char *SolverDataFileName;
  List_T *Solutions;
  struct Solution *CurrentSolution;
  struct Solution *Save_CurrentSolution;

  struct {
    int Flag;
    List_T *Save_FullSolutions;
    struct Solution *Save_CurrentFullSolution;
    List_T *AllSolutions;
  } CorrectionSolutions;

  int Flag_RHS; // only assemble RHS
  // whether Jac holds the full Jacobian A + JacNL of the current system (set
  // after a generation with the Jacobian, see Operation_Generate)
  int Flag_JacWithA;
  // the groups of the generations of the matrix of the system since it was
  // last generated from zero (GenerateGroup and the cumulative generations
  // that followed; NULL for all the elements), which ReGenerate_System
  // generates again
  List_T *GenerateGroups;
  int Flag_ListOfRHS; // add the RHS to ListOfRHS (GenerateListOfRHS)
  int Flag_Init[8];
  int Flag_Only; // generated by blocks (GenerateOnly)
  int Flag_InitOnly[3]; // block k + 1 asked for (1) or created (2)

  // The blocks (MatrixIndex) rebuilt by the current generation (see
  // Set_RebuiltBlocks)
  List_T *OnlyTheseMatrices;

  // The matrix, the right-hand side, the solver, the residual and the
  // increment of the system (created when Flag_Init[0] >= 1, see
  // Init_SystemData)
  gMatrix A;
  gVector b;
  gSolver Solver;
  gVector res, dx;

  // The Jacobian matrix (Flag_Init[0] == 2)
  gMatrix Jac;

  // The terms of the theta and Newmark schemes at the past time steps (see
  // Assemble_PastSteps): the vector in which they are assembled, and the
  // time step, time, time step size and weights for which it is (it is kept
  // as long as they do not change); and the vector of the marks of the rows of
  // the equations with a time derivative (nonzero entries). Flag_PastSteps is 1
  // once the vectors are created, and 2 once the rows have been marked (see
  // Cal_CurrentStepWeight). With GenerateGroup the rows are marked for the
  // whole system, once per time step (DtRowsKey).
  int Flag_PastSteps;
  // whether Update has prepared the system since its last GenerateSeparate
  // (its matrix, and the value of its time function at the time step before)
  int UpdateInitialized;
  gVector PastSteps, DtRows;
  double PastStepsKey[20], DtRowsKey[5];
  // whether the vector of the past time steps is added to the right-hand side
  // (not for an algebraic system)
  int PastStepsUsed;

  // Flag_Init[1,2,3,4,5,6,7] == 1
  gMatrix M1, M2, M3, M4, M5, M6, M7;
  gVector m1, m2, m3, m4, m5, m6, m7;
  List_T *m1s, *m2s, *m3s, *m4s, *m5s, *m6s, *m7s;

  // The matrices of GenerateOnly: with Flag_Only, the system (A, b) is the
  // sum of the parts that change (A, b) and of those that are assembled
  // only when asked (Ak, bk, k = 1, 2, 3, created when Flag_InitOnly[k-1]
  // is 2, see Dof_GetOnlyMatrix)
  gMatrix A1, A2, A3;
  gVector b1, b2, b3;

  // the right-hand sides of GenerateListOfRHS: their number, and the number
  // announced by the operation
  std::vector<gVector> ListOfRHS;
  int TotalNumberOfRHS;

  // the matrix and the right-hand side (the terms of the Dirichlet values) of
  // the moving band of GenerateMHMovingSeparate, created when Flag_MHMoving is
  // 1, and added to the system by each generation (see Add_MHMoving)
  gMatrix A_MH_moving;
  gVector b_MH_moving;
  int Flag_MHMoving;
  // whether the terms of the moving band were assembled in the system by
  // GenerateMHMoving since its last generation (ReGenerate_System cannot
  // generate them again)
  int Flag_MHMovingInSystem;
  // the group of the moving band of GenerateMHMovingSeparate, whose elements
  // are not assembled as the others when the system is generated again (see
  // ReGenerate_System)
  struct Group *MHMovingGroup;

  std::vector<long long> NonLocalEquations; // equ nums of non-local equations
  std::vector<long long> PartitionSplit; // equ num starting each partition

  // with rank-local Dofs, the fixed Dofs (Assign, AssignFromResolution) of
  // the non-local basis functions that this rank has defined (their keys), see
  // Dof_ShareNonLocalFixedDofs
  std::vector<struct Dof> NonLocalFixedDofs;

  // the Dofs with an initial value (their positions in DofList), filled when
  // InitSolution makes plain unknowns of them, see Dof_FixInitialDofs
  std::vector<int> InitialDofs;

  // in parallel with the subdomains of the mesh partitions
  // (Opt.MeshSubdomains), the Dofs (basis function, entity) of the elements of
  // the partition of this rank and of its overlap, its subdomain (see
  // Dof_GetSubdomainEquations)
  std::vector<std::pair<int, long long> > SubdomainDofs;
  // whether they were recorded (a subdomain can have no Dofs of the system,
  // e.g. a mesh partition outside of the regions of its formulation)
  bool HasSubdomain;

  // The auxiliary unknowns of the subdomain of this rank: the Dofs of the terms
  // on Overlap and SubdomainBoundary groups that are not in SubdomainDofs, e.g.
  // the auxiliary functions of a transmission condition. They are only in the
  // local matrix of the subdomain, not in the system (which can have a Dof with
  // the same key: an unknown of the elements around the subdomain). Their Type
  // is DOF_AUXILIARY, or a link: their NumDof follows the numbers of the
  // unknowns of the system (NbrDof + 1, ..., NbrDof + NbrAuxiliaryDofs), or is
  // 0 if a constraint fixes them. They are sorted by neighbor and by key,
  // AuxiliaryNeighbors giving the first one of each neighbor: the substructured
  // solver has unknowns for the interface with each neighbor (its rank), and
  // there is one set (-1) otherwise. The elements of the boundary of the
  // subdomain define those of their neighbor. An end on this boundary (of a
  // surface, or of a part of the boundary on another part) only defines the
  // Dofs that no such element defines, and it then looks for a Dof in all the
  // sets: the end of a part on another part, whose neighbor is that of the
  // other part, has terms with the unknowns of the part, i.e. of another
  // interface (the substructured solver then exchanges data for their
  // equations too, see LinAlg_PETSC_OSM.cpp); the Dofs that only ends define,
  // e.g. the unknowns of a corner, are in a set of their own (-2) for the
  // substructured solver. They are defined by the first generation
  // that needs them (AuxiliaryDofsDefined): DefinedAuxiliaryDofs are the
  // definitions that the elements give meanwhile, with repetitions (see
  // Dof_StartAuxiliaryDofs).
  int NbrAuxiliaryDofs;
  bool AuxiliaryDofsDefined;
  std::vector<struct Dof> AuxiliaryDofs;
  std::vector<std::pair<int, int> > AuxiliaryNeighbors;
  std::vector<struct DefinedAuxiliaryDof> DefinedAuxiliaryDofs;
};

int fcmp_Dof(const void *a, const void *b);

// Whether the entry (r, c) of a matrix is a coupling of a dummy Dof that is
// left out: all its couplings except those of the unknown with itself, i.e.
// the diagonal and, in real arithmetic, the couplings between its real and
// imaginary parts (with only the diagonal, an unknown whose diagonal block is
// imaginary, e.g. from a time derivative, would have an empty row)
inline bool Dof_IsDummyCoupling(const int *DummyDof, long long r, long long c)
{
  if(!DummyDof[r] && !DummyDof[c]) return false;
  if(r == c) return false;
  if(DummyDof[r] == 1 && c == r + 1 && DummyDof[c] == 2) return false;
  if(DummyDof[r] == 2 && c == r - 1 && DummyDof[c] == 1) return false;
  return true;
}

void Dof_InitDofData(struct DofData *DofData_P, int Num, int ResolutionIndex,
                     int SystemIndex, char *Name_SolverDataFile);
void Dof_FreeDofData(struct DofData *DofData_P);

// The .pre file that is being read or written (the mesh entities are saved in
// it by GeoEntity.cpp)
extern FILE *File_PRE;

void Dof_OpenFile(int Type, const char *Name, const char *Mode);
void Dof_CloseFile(int Type);

void Dof_WriteFilePRE0(int Num_Resolution, char *Name_Resolution,
                       int Nbr_DofData);
void Dof_ReadFilePRE0(int *Num_Resolution, int *Nbr_DofData);
void Dof_WriteFilePRE(struct DofData *DofData_P);
void Dof_PrintfPRE(const char *fmt, ...);
void Dof_WriteSectionPRE(bool byRank);
void Dof_WriteIndexPRE();
bool Dof_ReadsOwnSectionsPRE();
void Dof_SkipOtherSectionsPRE();
void Dof_ReadFilePRE(struct DofData *DofData_P);

void Dof_WriteFileRES0(char *Name_File, int Format);
void Dof_ReadFileRES0(void);
void Dof_WriteFileRES(char *Name_File, struct DofData *DofData_P, int Format,
                      double Val_Time, int Val_TimeStep);
void Dof_ReadFileRES(List_T *DofData_L, struct DofData *Read_DofData_P,
                     int Read_DofData, double *Time, double *TimeStep);
void Dof_WriteFileRES_ExtendMH(char *Name_File, struct DofData *DofData_P,
                               int Format, int NbrH);
void Dof_WriteFileRES_MHtoTime(char *Name_File, struct DofData *DofData_P,
                               int Format, List_T *Time_L);
void Dof_WriteFileRES_WithEntityNum(char *Name_File, struct DofData *DofData_P,
                                    struct GeoData *GeoData_P0,
                                    struct Group *Group_P, bool saveFixed);

void Dof_TransferDofTreeToList(struct DofData *DofData_P);
void Dof_InitDofType(struct DofData *DofData_P);
void Dof_FixInitialDofs(struct DofData *DofData_P);
void Dof_DeleteDofTree(struct DofData *DofData_P);

void Dof_AddFunctionSpaceIndex(int Index_FunctionSpace);
void Dof_AddTimeFunctionIndex(int Index_TimeFunction);
void Dof_AddPulsation(struct DofData *DofData_P, double Val_Pulsation);
void Dof_SetSolutionAttributes(struct DofData *DofData_P,
                               struct Solution *Solution_P);
void Dof_SetPulsationsOfCurrentSolution(struct DofData *DofData_P);
struct Solution *Dof_GetSolutionOfTimeStep(struct DofData *DofData_P,
                                           int TimeStep);

void Dof_DefineAssignFixedDof(int D1, long long D2, int NbrHar, double *Val,
                              int Index_TimeFunction,
                              int PartitionOrNonLocal = 0);
void Dof_DefineInitFixedDof(int D1, long long D2, int NbrHar, double *Val,
                            double *Val2, int PartitionOrNonLocal = 0);
void Dof_DefineAssignSolveDof(int D1, long long D2, int NbrHar,
                              int Index_TimeFunction,
                              int PartitionOrNonLocal = 0);
void Dof_DefineInitSolveDof(int D1, long long D2, int NbrHar,
                            int PartitionOrNonLocal = 0);
void Dof_DefineLinkDof(int D1, long long D2, int NbrHar, double Value[],
                       long long D2_Link);
void Dof_DefineLinkCplxDof(int D1, long long D2, int NbrHar, double Value[],
                           long long D2_Link);
void Dof_DefineUnknownDof(int D1, long long D2, int NbrHar,
                          int PartitionOrNonLocal = 0);
bool Dof_IsNonLocalEquation(const struct DofData *DofData_P, long long n);
bool Dof_UseLocalDofs();
void Dof_SyncPreResolutions(List_T *PreResolutionInfo_L);
bool Dof_IsPartitionOfThisRank(int partition);
bool Dof_HasRankPartitions();
bool Dof_HasOnlyOwnDofs();
void Dof_TransferSolution(struct DofData *DofData1_P, gVector *x1,
                          struct DofData *DofData2_P, gVector *x2);
void Dof_DefineAssociateDof(int E1, long long E2, int D1, long long D2,
                            int NbrHar, bool Init, double *Val, double *Val2);
void Dof_DefineUnknownDofFromSolveOrInitDof(struct DofData **DofData_P);

void Dof_NumberUnknownDof(void);

void Dof_ShareNonLocalFixedDofs();

// The subdomain of a rank, for the domain decomposition preconditioners: the
// pre-processing records the Dofs of the elements of its subdomain (between
// Dof_SetSubdomainElement(true) and (false)), and the equations of their
// unknowns are given by Dof_GetSubdomainEquations
void Dof_SetSubdomainElement(bool in);
void Dof_AddSubdomainDof(int D1, long long D2);
void Dof_GetSubdomainEquations(struct DofData *DofData_P,
                               std::vector<long long> &equ);

// The auxiliary unknowns of the subdomain (see DofData.AuxiliaryDofs). After
// Dof_StartAuxiliaryDofs, Dof_DefineAuxiliaryDof defines a Dof that is not in
// the subdomain, with its constraint (NONE, CST_LINK or CST_LINKCPLX, any other
// one fixing it), and Dof_NumberAuxiliaryDofs numbers those that were defined.
// Dof_SearchAuxiliaryDofs(true, neighbor) gives the neighbor of the terms that
// are treated next (-1 without interfaces): Dof_DefineAuxiliaryDof defines the
// Dofs of this neighbor, and Dof_GetDofStruct looks for a Dof among them first,
// then for an end (end) among those of the other neighbors.
// Dof_GetAuxiliaryEquations gives the neighbor and the key (NumType, Entity,
// Harmonic) of each auxiliary equation, in the order of their numbers.
void Dof_StartAuxiliaryDofs(struct DofData *DofData_P);
void Dof_DefineAuxiliaryDof(int D1, long long D2, int Constraint,
                            const double Value[], long long D2_Link);
void Dof_NumberAuxiliaryDofs(struct DofData *DofData_P);
void Dof_SearchAuxiliaryDofs(bool search, int neighbor, bool end);
void Dof_GetAuxiliaryEquations(struct DofData *DofData_P,
                               std::vector<int> &neighbors,
                               std::vector<long long> &keys);
void Dof_UpdateAssignFixedDof(int D1, long long D2, int NbrHar, double *Val,
                              double *Val2);
void Dof_UpdateLinkDof(int D1, long long D2, int NbrHar, double Value[],
                       long long D2_Link);

// (the elementary matrix is assembled by Dof_FlushElementaryMatrix, which
// must be called when the element is done)
void Dof_AssembleElementaryMatrix(int NbrEqu, struct Dof **Equ, int NbrDof,
                                  struct Dof **Dof, int NbrHar,
                                  const double *Val, int NbrCol,
                                  const double Factor[2], gMatrix *Mat,
                                  gVector *Vec, List_T *Vecs,
                                  const double *RowFactor = nullptr);
void Dof_FlushElementaryMatrix();
void Dof_AssembleInMat(struct Dof *Equ_P, struct Dof *Dof_P, int NbrHar,
                       double *Val, gMatrix *Mat, gVector *Vec,
                       List_T *Vecs = 0);
void Dof_AssembleInVec(struct Dof *Equ_P, struct Dof *Dof_P, int NbrHar,
                       double *Val, struct Solution *OtherSolution,
                       gVector *Vec0, gVector *Vec);

void Dof_TransferSolutionToConstraint(struct DofData *DofData_P);
void Dof_TransferDof(struct DofData *DofData1_P, struct DofData **DofData2_P);

struct Dof *Dof_GetDofStruct(struct DofData *DofData_P, int D1, long long D2,
                             int D3);
bool Dof_IsDefined(int D1, long long D2);
gScalar Dof_GetDofValue(struct DofData *DofData_P, struct Dof *Dof_P);
void Dof_GetRealDofValue(struct DofData *DofData_P, struct Dof *Dof_P,
                         double *d);
void Dof_GetComplexDofValue(struct DofData *DofData_P, struct Dof *Dof_P,
                            double *d1, double *d2);

void Dof_GetDummies(struct DefineSystem *DefineSystem_P,
                    struct DofData *DofData_P);
void Dof_InitDofForNoDof(struct Dof *DofForNoDof, int NbrHar);

void Print_DofNumber(struct Dof *Dof_P);

// The matrix and the right-hand side of GenerateOnly number k (1, 2 or 3)
void Dof_GetOnlyMatrix(struct DofData *DofData_P, int k, gMatrix **A,
                       gVector **b);

// The roles of the blocks (MatrixIndex) of a system given by SetSolverMatrix
// (SOLVERMATRIX_*): a block with a role is kept apart from the system. The
// role moves from the block that had it, if any.
void Dof_SetBlockRole(struct DofData *DofData_P, int k, int role);
int Dof_GetBlockRoles(struct DofData *DofData_P, int k); // (0 if none)
int Dof_GetBlockWithRole(struct DofData *DofData_P, int role); // (0 if none)

#endif
