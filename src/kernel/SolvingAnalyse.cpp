// GetDP - Copyright (C) 1997-2027 P. Dular and C. Geuzaine, University of Liège
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.
//
// Contributor(s):
//   Johan Gyselinck
//   Ruth Sabariego

#include <algorithm>
#include <set>
#include <vector>
#include <string>
#include <string.h>
#include "ProData.h"
#include "GeoData.h"
#include "DofData.h"
#include "F.h"
#include "ExtendedGroup.h"
#include "Treatment_Formulation.h"
#include "Cal_Quantity.h"
#include "Pos_Formulation.h"
#include "Pos_Print.h"
#include "Pos_Parallel.h"
#include "Pos_Format.h"
#include "SolvingOperations.h"
#include "MallocUtils.h"
#include "Message.h"

#define TWO_PI 6.2831853071795865

// Links the function spaces of the systems to their DofData: the Dofs of a
// function space are those of the system that uses it (the last one given, if
// several systems use it)
void Init_DofDataInFunctionSpace(int Nbr_DefineSystem,
                                 struct DofData *DofData_P0)
{
  struct DofData *DofData_P;
  struct FunctionSpace *FunctionSpace_P;
  int i, j;

  for(i = 0; i < Nbr_DefineSystem; i++) {
    DofData_P = DofData_P0 + i;
    for(j = 0; j < List_Nbr(DofData_P->FunctionSpaceIndex); j++) {
      FunctionSpace_P = (struct FunctionSpace *)List_Pointer(
        Problem_S.FunctionSpace,
        *((int *)List_Pointer(DofData_P->FunctionSpaceIndex, j)));
      FunctionSpace_P->DofData = FunctionSpace_P->MainDofData = DofData_P;
    }
  }
}

// The DofData of the quantities of a formulation that are given in another
// system (a quantity with the index of one of the systems of OriginSystem),
// NULL for the others
void Init_DofDataInDefineQuantity(struct DefineSystem *DefineSystem_P,
                                  struct DofData *DofData_P0,
                                  struct Formulation *Formulation_P)
{
  struct DefineQuantity *DefineQuantity_P;
  int i, j;

  for(i = 0; i < List_Nbr(Formulation_P->DefineQuantity); i++) {
    DefineQuantity_P =
      (struct DefineQuantity *)List_Pointer(Formulation_P->DefineQuantity, i);

    if(DefineQuantity_P->DofDataIndex >= 0) {
      if(DefineQuantity_P->DofDataIndex >=
         List_Nbr(DefineSystem_P->OriginSystemIndex)) {
        Message::Error("Invalid System index (%d) in discrete Quantity (%s)",
                       DefineQuantity_P->DofDataIndex, DefineQuantity_P->Name);
        break;
      }
      List_Read(DefineSystem_P->OriginSystemIndex,
                DefineQuantity_P->DofDataIndex, &j);
      DefineQuantity_P->DofData = DofData_P0 + j;
    }
    else
      DefineQuantity_P->DofData = NULL;
  }
}

// The pre-processing: for each system, the Dofs of its formulations are
// defined in its DofData
void Treatment_Preprocessing(int Nbr_DefineSystem, struct DofData *DofData_P0,
                             struct DefineSystem *DefineSystem_P0,
                             struct GeoData *GeoData_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;
  struct Formulation *Formulation_P;

  int i, k, Nbr_Formulation, Index_Formulation;

  for(i = 0; i < Nbr_DefineSystem; i++) {
    DefineSystem_P = DefineSystem_P0 + i;
    DofData_P = DofData_P0 + i;
    Current.DofData = DofData_P;

    Current.GeoData = GeoData_P0 + DofData_P->GeoDataIndex;

    Current.NbrHar = Current.DofData->NbrHar;

    if(Dof_UseLocalDofs()) {
      // the mesh partitions decide everything: one for each rank, and no
      // element changing partition during the computation
      int maxPartition = 0;
      for(int e = 0; e < Geo_GetNbrGeoElements(); e++)
        maxPartition = std::max(maxPartition, Geo_GetGeoElement(e)->Partition);
      if((!Current.GeoData->IsPart && maxPartition != Message::GetCommSize()) ||
         Current.GeoData->HasMovingBand) {
        Message::Error("Rank-local Dofs (use -all-dofs) need a mesh with one partition "
                       "for each of the %d ranks (it has %d) and no moving band",
                       Message::GetCommSize(), maxPartition);
        return;
      }
      // The edges and facets are numbered when they are first met, and these
      // numbers identify their Dofs: all the ranks must have the same ones,
      // before they only treat the elements of their partition.
      //
      // A group that is the Entity of basis functions, or of the constraints
      // on their coefficients, does not count if none of these functions
      // exists on a type of element of the mesh: e.g. the facets of
      // BF_H1Legendre at order 2, which only bear a function if they are
      // quadrangles, are neither created nor numbered for a mesh of
      // tetrahedra.
      const int nbrGroups = List_Nbr(Problem_S.Group);
      const int types = Geo_GetElementTypes(Current.GeoData);
      std::vector<bool> entityOfFunctions(nbrGroups, false);
      std::vector<bool> borneByElements(nbrGroups, false);
      for(int s = 0; s < List_Nbr(Problem_S.FunctionSpace); s++) {
        struct FunctionSpace *FunctionSpace_P =
          (struct FunctionSpace *)List_Pointer(Problem_S.FunctionSpace, s);
        for(int b = 0; b < List_Nbr(FunctionSpace_P->BasisFunction); b++) {
          struct BasisFunction *BasisFunction_P =
            (struct BasisFunction *)List_Pointer(FunctionSpace_P->BasisFunction,
                                                 b);
          const int g = BasisFunction_P->EntityIndex;
          if(g < 0 || g >= nbrGroups) continue;
          entityOfFunctions[g] = true;
          if(BasisFunction_P->ElementType & types) borneByElements[g] = true;
        }
        for(int c = 0; c < List_Nbr(FunctionSpace_P->Constraint); c++) {
          struct ConstraintInFS *Constraint_P =
            (struct ConstraintInFS *)List_Pointer(FunctionSpace_P->Constraint,
                                                  c);
          const int g = Constraint_P->EntityIndex;
          const int b = Constraint_P->ReferenceIndex;
          if(Constraint_P->QuantityType != LOCALQUANTITY || g < 0 ||
             g >= nbrGroups || b < 0 ||
             b >= List_Nbr(FunctionSpace_P->BasisFunction))
            continue;
          struct BasisFunction *BasisFunction_P =
            (struct BasisFunction *)List_Pointer(FunctionSpace_P->BasisFunction,
                                                 b);
          entityOfFunctions[g] = true;
          if(BasisFunction_P->ElementType & types) borneByElements[g] = true;
        }
      }
      bool edges = false, facets = false;
      for(int g = 0; g < nbrGroups; g++) {
        if(entityOfFunctions[g] && !borneByElements[g]) continue;
        switch(((struct Group *)List_Pointer(Problem_S.Group, g))->FunctionType) {
        case EDGESOF:
        case EDGESOFTREEIN:
        case GROUPSOFEDGESOF:
        case GROUPSOFEDGESONNODESOF: edges = true; break;
        case FACETSOF:
        case FACETSOFTREEIN:
        case GROUPSOFFACETSOF: edges = facets = true; break;
        default: break;
        }
      }
      if(edges) Geo_CreateEdgesAndFacets(facets);
      if(Geo_IsDistributed(Current.GeoData)) {
        Generate_TreesOverRanks();
        F_ComputeRegionMeasures();
        // the trees were the last thing that needed the whole mesh (with
        // WHOLE_MESH_UNTIL_TREES)
        Geo_KeepPartOnFirstRank(Current.GeoData);
      }
    }

    Nbr_Formulation = List_Nbr(DefineSystem_P->FormulationIndex);

    for(k = 0; k < Nbr_Formulation; k++) {
      List_Read(DefineSystem_P->FormulationIndex, k, &Index_Formulation);
      Formulation_P = (struct Formulation *)List_Pointer(Problem_S.Formulation,
                                                         Index_Formulation);
      Message::Info("Treatment Formulation '%s'", Formulation_P->Name);

      Init_DofDataInDefineQuantity(DefineSystem_P, DofData_P0, Formulation_P);
      Treatment_Formulation(Formulation_P);
    }

    Dof_NumberUnknownDof();

    if(Dof_UseLocalDofs())
      Message::Info(-3, "System %d/%d: %lld Dofs, %d defined on this rank",
                    i + 1, Nbr_DefineSystem, DofData_P->NbrDof,
                    Tree_Nbr(DofData_P->DofTree));
    else
      Message::Info(-3, "System %d/%d: %lld Dofs", i + 1, Nbr_DefineSystem,
                    DofData_P->NbrDof);
  }

  // the quantities that appear in no term of their formulation, and whose
  // function spaces belong to none of the systems: the Dofs fixed by their
  // constraints, in the system of their formulation (see
  // Pre_QuantitiesWithoutTerms)
  std::vector<int> spaces;
  for(i = 0; i < Nbr_DefineSystem; i++) {
    DofData_P = DofData_P0 + i;
    for(int j = 0; j < List_Nbr(DofData_P->FunctionSpaceIndex); j++)
      spaces.push_back(*(int *)List_Pointer(DofData_P->FunctionSpaceIndex, j));
  }
  // (nor to a system of a pre-resolution, which then gives the quantity)
  for(i = 0; i < List_Nbr(Run.PreResolutionIndex_L); i++) {
    struct PreResolutionInfo *Info_P =
      (struct PreResolutionInfo *)List_Pointer(Run.PreResolutionIndex_L, i);
    struct Resolution *Resolution2_P =
      (struct Resolution *)List_Pointer(Problem_S.Resolution, Info_P->Index);
    if(!List_Nbr(Resolution2_P->DefineSystem) ||
       (struct DefineSystem *)List_Pointer(Resolution2_P->DefineSystem, 0) ==
         DefineSystem_P0)
      continue; // the resolution being pre-processed
    for(int j = 0; j < List_Nbr(Resolution2_P->DefineSystem); j++) {
      struct DefineSystem *DefineSystem2_P =
        (struct DefineSystem *)List_Pointer(Resolution2_P->DefineSystem, j);
      for(k = 0; k < List_Nbr(DefineSystem2_P->FormulationIndex); k++) {
        List_Read(DefineSystem2_P->FormulationIndex, k, &Index_Formulation);
        Formulation_P = (struct Formulation *)List_Pointer(
          Problem_S.Formulation, Index_Formulation);
        for(int q = 0; q < List_Nbr(Formulation_P->DefineQuantity); q++) {
          struct DefineQuantity *Q = (struct DefineQuantity *)List_Pointer(
            Formulation_P->DefineQuantity, q);
          if(Q->DofDataIndex < 0) spaces.push_back(Q->FunctionSpaceIndex);
        }
      }
    }
  }
  for(i = 0; i < Nbr_DefineSystem; i++) {
    DefineSystem_P = DefineSystem_P0 + i;
    DofData_P = DofData_P0 + i;
    Current.DofData = DofData_P;
    Current.GeoData = GeoData_P0 + DofData_P->GeoDataIndex;
    Current.NbrHar = Current.DofData->NbrHar;
    for(k = 0; k < List_Nbr(DefineSystem_P->FormulationIndex); k++) {
      List_Read(DefineSystem_P->FormulationIndex, k, &Index_Formulation);
      Formulation_P = (struct Formulation *)List_Pointer(Problem_S.Formulation,
                                                         Index_Formulation);
      Pre_QuantitiesWithoutTerms(Formulation_P, spaces);
    }
    // (with rank-local Dofs, the ranks that lack a non-local fixed Dof of these
    // quantities get it, as those of the other quantities at numbering time:
    // UpdateConstraint only updates the values)
    Dof_ShareNonLocalFixedDofs();
  }
}

// A SingleProcess sub-operation is done by rank i_POP % size alone: what it
// stores in a variable or a register is sent from there to the other ranks
static void Broadcast_StoredValues(struct PostSubOperation *PostSubOperation_P,
                                   int i_POP)
{
#if defined(HAVE_MPI)
  if(Message::GetCommSize() < 2) return;
  int rootRank = i_POP % Message::GetCommSize();
  if(PostSubOperation_P->StoreInVariable)
    Cal_BroadcastValueInVariable(PostSubOperation_P->StoreInVariable, rootRank);
  const struct PostSubOperation *p = PostSubOperation_P;
  for(int r : {p->StoreInRegister, p->StoreMinInRegister, p->StoreMaxInRegister,
               p->StoreMinXinRegister, p->StoreMinYinRegister,
               p->StoreMinZinRegister, p->StoreMaxXinRegister,
               p->StoreMaxYinRegister, p->StoreMaxZinRegister})
    if(r >= 0) Cal_BroadcastValueInRegister(r, rootRank);
#endif
}

// A post-operation: its systems, then its sub-operations (each one done by
// all the ranks, or by one of them with SingleProcess)
void Treatment_PostOperation(struct Resolution *Resolution_P,
                             struct DofData *DofData_P0,
                             struct DefineSystem *DefineSystem_P0,
                             struct GeoData *GeoData_P0,
                             struct PostProcessing *PostProcessing_P,
                             struct PostOperation *PostOperation_P)
{
  struct PostSubOperation *PostSubOperation_P;
  struct Formulation *Formulation_P;
  struct DefineSystem *DefineSystem_P;
  List_T *SaveSolutions_L = NULL;
  struct Solution *SaveCurrentSolution_P = NULL;

  int Nbr_PostSubOperation, i_POP, i;

  if(!List_Nbr(PostProcessing_P->PostQuantity)) {
    Message::Error("No Quantity available for PostProcessing '%s'",
                   PostProcessing_P->Name);
    return;
  }

  Formulation_P = (struct Formulation *)List_Pointer(
    Problem_S.Formulation, PostProcessing_P->FormulationIndex);

  if(!List_Nbr(Formulation_P->DefineQuantity)) {
    Message::Error("No discrete Quantity in Formulation '%s'",
                   Formulation_P->Name);
    return;
  }

  // the system of the post-processing: the one given (NameOfSystem), or that
  // of the first quantity of its formulation whose function space has one
  Current.DofData = 0;
  if(PostProcessing_P->NameOfSystem) {
    if((i = List_ISearchSeq(Resolution_P->DefineSystem,
                            PostProcessing_P->NameOfSystem,
                            fcmp_DefineSystem_Name)) < 0) {
      Message::Error("Unknown System name (%s) in PostProcessing (%s)",
                     PostProcessing_P->NameOfSystem, PostProcessing_P->Name);
      return;
    }
    Current.DofData = DofData_P0 + i;
    // (re)creates the links between the function spaces and the DofData: only
    // the function spaces that are not used in the current DofData can point
    // to another one
    Init_DofDataInFunctionSpace(1, Current.DofData);
  }
  else {
    for(i = 0; i < List_Nbr(Formulation_P->DefineQuantity); i++) {
      Current.DofData =
        ((struct FunctionSpace *)List_Pointer(
           Problem_S.FunctionSpace, ((struct DefineQuantity *)List_Pointer(
                                       Formulation_P->DefineQuantity, i))
                                      ->FunctionSpaceIndex))
          ->DofData;
      if(Current.DofData) break;
    }
    if(Current.DofData)
      Message::Info("NameOfSystem not set in PostProcessing: selected '%s'",
                    (DefineSystem_P0 + Current.DofData->Num)->Name);
  }

  if(!Current.DofData) {
    Message::Error("PostProcessing not compatible with Resolution");
    return;
  }

  DefineSystem_P = DefineSystem_P0 + Current.DofData->Num;
  Current.NbrHar = Current.DofData->NbrHar;

  Current.GeoData = GeoData_P0 + Current.DofData->GeoDataIndex;

  Message::Info("Selected PostProcessing '%s'", PostProcessing_P->Name);
  Message::Info("Selected Mesh '%s'", Current.GeoData->Name);

  Init_DofDataInDefineQuantity(DefineSystem_P, DofData_P0, Formulation_P);

  if(PostOperation_P->ResampleTime) {
    SaveSolutions_L = Current.DofData->Solutions;
    SaveCurrentSolution_P = Current.DofData->CurrentSolution;
    Pos_ResampleTime(PostOperation_P);
  }

  Nbr_PostSubOperation = List_Nbr(PostOperation_P->PostSubOperation);

  // A SingleProcess sub-operation is done by a single rank, on the whole mesh,
  // which needs all the Dofs on all the ranks (see WhatNeedsAllDofs): with
  // rank-local Dofs, it is done as without SingleProcess
  const bool singleProcess = !Dof_UseLocalDofs() && Message::GetCommSize() > 1;

  // The Prints gathered on the first rank that write to their own file are
  // evaluated by all the ranks one after the other, without waiting for each
  // other, and written together later: when the post-operation ends, or before
  // an operation that could use their files or change their formatting (see
  // Pos_MustWriteBefore)
  std::vector<struct PostSubOperation *> later;
  auto writeLater = [&]() {
    View.GatherPhase = POS_WRITE;
    for(auto p : later) Pos_Formulation(Formulation_P, PostProcessing_P, p);
    View.GatherPhase = POS_EVALUATE_AND_WRITE;
    later.clear();
  };

  bool anySingleProcess = false;
  for(i_POP = 0; i_POP < Nbr_PostSubOperation; i_POP++) {
    PostSubOperation_P = (struct PostSubOperation *)List_Pointer(
      PostOperation_P->PostSubOperation, i_POP);
    // the operations on files are done by all the ranks, which wait for each
    // other (see Pos_FileOperation)
    const bool fileOperation = PostSubOperation_P->Type == POP_MERGE ||
                               PostSubOperation_P->Type == POP_DELETEFILE ||
                               PostSubOperation_P->Type == POP_CREATEDIR;
    if(singleProcess && PostSubOperation_P->SingleProcess && !fileOperation) {
      // the SingleProcess sub-operations are shared among the ranks in turn
      anySingleProcess = true;
      Message::Info("PostSubOperation '%s' %d/%d (rank %d)",
                    PostOperation_P->Name, i_POP + 1, Nbr_PostSubOperation,
                    i_POP % Message::GetCommSize());
      if(i_POP % Message::GetCommSize() == Message::GetCommRank())
        Pos_Formulation(Formulation_P, PostProcessing_P, PostSubOperation_P);
      // a later sub-operation, done by another rank, may read what this one
      // stored: it goes to all the ranks now, not after the PostOperation
      Broadcast_StoredValues(PostSubOperation_P, i_POP);
      continue;
    }
    // the other sub-operations are done by all the ranks
    Message::Info("PostSubOperation '%s' %d/%d", PostOperation_P->Name,
                  i_POP + 1, Nbr_PostSubOperation);
    if(Pos_MustWriteBefore(PostSubOperation_P, later)) writeLater();
    if(Pos_IsWrittenLater(Formulation_P, PostSubOperation_P)) {
      View.GatherPhase = POS_EVALUATE;
      Pos_Formulation(Formulation_P, PostProcessing_P, PostSubOperation_P);
      View.GatherPhase = POS_EVALUATE_AND_WRITE;
      later.push_back(PostSubOperation_P);
    }
    else
      Pos_Formulation(Formulation_P, PostProcessing_P, PostSubOperation_P);
  }

  writeLater();

  // Synchronizing all ranks after SingleProcess sub-operations (what they
  // stored is already on all the ranks, see Broadcast_StoredValues)
  if(anySingleProcess) Message::Barrier();

  if(PostOperation_P->ResampleTime) {
    for(int i = 0; i < List_Nbr(Current.DofData->Solutions); i++) {
      Solution *Solution_P =
        (struct Solution *)List_Pointer(Current.DofData->Solutions, i);
      LinAlg_DestroyVector(&Solution_P->x);
      Free(Solution_P->TimeFunctionValues);
    }
    List_Delete(Current.DofData->Solutions);
    Current.DofData->Solutions = SaveSolutions_L;
    Current.DofData->CurrentSolution = SaveCurrentSolution_P;
  }
}

// The harmonics of a system: its pulsations (2 Pi times its frequencies) and
// its number of harmonics (1 for a real system, 2 per frequency for a complex
// one: see DofData.h)
void Init_HarInDofData(struct DefineSystem *DefineSystem_P,
                       struct DofData *DofData_P)
{
  int j;

  if(DefineSystem_P->Type == VAL_COMPLEX) {
    if(!DefineSystem_P->FrequencyValue)
      Dof_AddPulsation(DofData_P, 0.0);
    else
      for(j = 0; j < List_Nbr(DefineSystem_P->FrequencyValue); j++)
        Dof_AddPulsation(DofData_P, *((double *)List_Pointer(
                                      DefineSystem_P->FrequencyValue, j)) *
                                      TWO_PI);
  }

  if(!List_Nbr(DofData_P->Pulsation)) { DofData_P->NbrHar = 1; }
  else {
    DofData_P->NbrHar = 2 * List_Nbr(DofData_P->Pulsation);
    DofData_P->Val_Pulsation = (double *)List_Pointer(DofData_P->Pulsation, 0);
  }

  if(DofData_P->NbrHar > NBR_MAX_HARMONIC) {
    Message::Error("Too many harmonics to generate system (%d > %d)",
                   DofData_P->NbrHar / 2, NBR_MAX_HARMONIC / 2);
    return;
  }

  if(DofData_P->NbrHar > 1) {
    for(j = 0; j < DofData_P->NbrHar / 2; j++)
      Message::Info("System '%s' : Complex, Frequency = %.8g Hz",
                    DefineSystem_P->Name, DofData_P->Val_Pulsation[j] / TWO_PI);
  }
  else {
    Message::Info("System '%s' : Real", DefineSystem_P->Name);
  }
}

// The resolution of index ResolutionIndex: a DofData for each of its systems
// (with the mesh and the harmonics of the system), and for each of the
// Nbr_OtherSystem other systems
void Treatment_Resolution(int ResolutionIndex, int *Nbr_DefineSystem,
                          int *Nbr_OtherSystem,
                          struct Resolution **Resolution_P,
                          struct DefineSystem **DefineSystem_P0,
                          struct DofData **DofData_P0, List_T **DofData_L,
                          List_T *GeoData_L, struct GeoData **GeoData_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData DofData_S;
  int i;

  *Resolution_P =
    (struct Resolution *)List_Pointer(Problem_S.Resolution, ResolutionIndex);

  Message::Info("Selected Resolution '%s'", (*Resolution_P)->Name);

  *Nbr_DefineSystem = List_Nbr((*Resolution_P)->DefineSystem);
  if(!*Nbr_DefineSystem) {
    Message::Error("No System exists for Resolution '%s'",
                   (*Resolution_P)->Name);
    return;
  }

  if(*Nbr_OtherSystem) *Nbr_OtherSystem -= *Nbr_DefineSystem;

  *DofData_L = List_Create(*Nbr_DefineSystem + *Nbr_OtherSystem, 6,
                           sizeof(struct DofData));

  *DefineSystem_P0 =
    (struct DefineSystem *)List_Pointer((*Resolution_P)->DefineSystem, 0);

  for(i = 0; i < *Nbr_DefineSystem; i++) {
    DefineSystem_P = *DefineSystem_P0 + i;
    Dof_InitDofData(&DofData_S, i, ResolutionIndex, i,
                    DefineSystem_P->SolverDataFileName);
    DofData_S.GeoDataIndex =
      Geo_AddGeoData(GeoData_L, DefineSystem_P->MeshName, Opt.MshFile.c_str(),
                     DefineSystem_P->AdaptName,
                     Opt.AdaptFile.empty() ? NULL : Opt.AdaptFile.c_str());
    Init_HarInDofData(DefineSystem_P, &DofData_S);
    List_Add(*DofData_L, &DofData_S);
  }

  for(i = 0; i < *Nbr_OtherSystem; i++) {
    Dof_InitDofData(&DofData_S, i + *Nbr_DefineSystem, -1, -1, NULL);
    List_Add(*DofData_L, &DofData_S);
  }

  *DofData_P0 = (struct DofData *)List_Pointer(*DofData_L, 0);
  *GeoData_P0 = (struct GeoData *)List_Pointer(GeoData_L, 0);
}

// The values of the time functions of the constraints of a system, at the
// current time, indexed by the index of their expression + 1: 1 for the index
// 0 (no time function), and for all of them in a harmonic system
double *Get_TimeFunctionValues(struct DofData *DofData_P)
{
  int Nbr_Expression, Nbr_TimeFunction, i, Index;
  double *Values;
  struct Value Val_Expression;

  Nbr_Expression = List_Nbr(Problem_S.Expression);
  Values = (double *)Malloc((Nbr_Expression + 1) * sizeof(double));

  Nbr_TimeFunction = List_Nbr(DofData_P->TimeFunctionIndex);

  for(i = 0; i < Nbr_TimeFunction; i++) {
    List_Read(DofData_P->TimeFunctionIndex, i, &Index);
    if((DofData_P->NbrHar == 1) && (Index > 0)) {
      Get_ValueOfExpressionByIndex(Index - 1, NULL, 0., 0., 0.,
                                   &Val_Expression);
      Values[Index] = Val_Expression.Val[0];
    }
    else
      Values[Index] = 1.;
  }

  return (Values);
}

// SolvingAnalyse

// The analysis of a problem: see the overview below

// Whether an operation of a list, or of the lists inside it, passes the test
static bool AnyOperation(List_T *Operations, bool (*test)(struct Operation *))
{
  for(int i = 0; i < List_Nbr(Operations); i++) {
    struct Operation *o = (struct Operation *)List_Pointer(Operations, i);
    if(test(o)) return true;
    List_T *inner[2] = {NULL, NULL}; // the operations inside this one
    switch(o->Type) {
    case OPERATION_TEST:
      inner[0] = o->Case.Test.Operation_True;
      inner[1] = o->Case.Test.Operation_False;
      break;
    case OPERATION_WHILE: inner[0] = o->Case.While.Operation; break;
    case OPERATION_TIMELOOPTHETA:
      inner[0] = o->Case.TimeLoopTheta.Operation;
      break;
    case OPERATION_TIMELOOPBDF: inner[0] = o->Case.TimeLoopBDF.Operation; break;
    case OPERATION_TIMELOOPNEWMARK:
      inner[0] = o->Case.TimeLoopNewmark.Operation;
      break;
    case OPERATION_TIMELOOPADAPTIVE:
      inner[0] = o->Case.TimeLoopAdaptive.Operation;
      inner[1] = o->Case.TimeLoopAdaptive.OperationEnd;
      break;
    case OPERATION_ITERATIVELOOP:
    case OPERATION_ITERATIVELOOPADVANCED:
      inner[0] = o->Case.IterativeLoop.Operation;
      break;
    case OPERATION_ITERATIVETIMEREDUCTION:
      inner[0] = o->Case.IterativeTimeReduction.Operation;
      inner[1] = o->Case.IterativeTimeReduction.OperationEnd;
      break;
    case OPERATION_ITERATIVELINEARSOLVER:
      inner[0] = o->Case.IterativeLinearSolver.Operations_Ax;
      inner[1] = o->Case.IterativeLinearSolver.Operations_Mx;
      break;
    case OPERATION_GENERATE_MH_MOVING:
      inner[0] = o->Case.Generate_MH_Moving.Operation;
      break;
    case OPERATION_GENERATE_MH_MOVING_S:
      inner[0] = o->Case.Generate_MH_Moving_S.Operation;
      break;
    default: break;
    }
    for(int k = 0; k < 2; k++)
      if(inner[k] && AnyOperation(inner[k], test)) return true;
  }
  return false;
}

// The post-operations that can be run: those of the command line and those of
// the resolutions.
static std::set<std::string> PostOperationNames;

static void Get_PostOperationNames()
{
  PostOperationNames.clear();
  if(Opt.Pos)
    PostOperationNames.insert(Opt.PostOperations.begin(),
                              Opt.PostOperations.end());

  for(int i = 0; i < List_Nbr(Problem_S.Resolution); i++) {
    struct Resolution *r =
      (struct Resolution *)List_Pointer(Problem_S.Resolution, i);
    AnyOperation(r->Operation, [](struct Operation *o) {
      List_T *names = NULL, *errors = NULL;
      if(o->Type == OPERATION_POSTOPERATION)
        names = o->Case.PostOperation.PostOperations;
      else if(o->Type == OPERATION_TIMELOOPADAPTIVE)
        errors = o->Case.TimeLoopAdaptive.TimeLoopAdaptivePOs_L;
      else if(o->Type == OPERATION_ITERATIVELOOPADVANCED)
        errors = o->Case.IterativeLoop.IterativeLoopPOs_L;
      for(int j = 0; j < List_Nbr(names); j++)
        PostOperationNames.insert(*(char **)List_Pointer(names, j));
      for(int j = 0; j < List_Nbr(errors); j++)
        PostOperationNames.insert(
          ((struct LoopErrorPostOperation *)List_Pointer(errors, j))
            ->PostOperationName);
      return false;
    });
  }
}

// In parallel each rank only defines the Dofs of its mesh partition (see
// Dof_UseLocalDofs), unless the problem uses something that needs all the Dofs
// on all the ranks: this returns what, or NULL. The whole problem is examined,
// since a resolution can pre-resolve any other one.
static const char *WhatNeedsAllDofs()
{
  // the point can be anywhere in the mesh, in an element of another rank
  if(Problem_S.HasQuantityAtCoordinates)
    return "a quantity evaluated at given coordinates";

  for(int i = 0; i < List_Nbr(Problem_S.Group); i++)
    if(((struct Group *)List_Pointer(Problem_S.Group, i))->Type == MOVINGBAND2D)
      return "a moving band";

  for(int i = 0; i < List_Nbr(Problem_S.Formulation); i++) {
    struct Formulation *f =
      (struct Formulation *)List_Pointer(Problem_S.Formulation, i);
    for(int j = 0; j < List_Nbr(f->DefineQuantity); j++)
      if(((struct DefineQuantity *)List_Pointer(f->DefineQuantity, j))->Type ==
         INTEGRALQUANTITY)
        return "an integral quantity";
    // the elements of a Trace are searched in its group, where the element is
    // (Get_InitElementTrace), on non-matching meshes anywhere in the mesh,
    // unless the group only has elements on one side of a surface of the mesh,
    // which contain the elements where the Trace is evaluated (see
    // Geo_ForEachElementContaining)
    for(int j = 0; j < List_Nbr(f->Equation); j++) {
      struct EquationTerm *t =
        (struct EquationTerm *)List_Pointer(f->Equation, j);
      if(t->Type != GALERKIN && t->Type != DERHAM) continue;
      for(int k = 0; k < t->Case.LocalTerm.Term.NbrQuantityIndex; k++) {
        int g = t->Case.LocalTerm.Term.QuantityTraceGroupIndexTable[k];
        if(g < 0) continue;
        struct Group *G = (struct Group *)List_Pointer(Problem_S.Group, g);
        int s = G->SuppListType;
        if(G->Type != ELEMENTLIST ||
           (s != SUPPLIST_CONNECTEDTO && s != SUPPLIST_ONONESIDEOF &&
            s != SUPPLIST_ONPOSITIVESIDEOF && s != SUPPLIST_ONNEGATIVESIDEOF))
          return "a Trace on a group that is not on one side of a surface";
      }
    }
  }

  for(int i = 0; i < List_Nbr(Problem_S.Resolution); i++) {
    struct Resolution *r =
      (struct Resolution *)List_Pointer(Problem_S.Resolution, i);
    // a quantity of a system on another mesh is evaluated at coordinates
    for(int j = 1; j < List_Nbr(r->DefineSystem); j++) {
      const char *m0 =
        ((struct DefineSystem *)List_Pointer(r->DefineSystem, 0))->MeshName;
      const char *m =
        ((struct DefineSystem *)List_Pointer(r->DefineSystem, j))->MeshName;
      if((m0 != NULL) != (m != NULL) || (m && strcmp(m0, m)))
        return "systems on different meshes";
    }
    if(AnyOperation(r->Operation, [](struct Operation *o) {
         return o->Type == OPERATION_COPYDOFS ||
                o->Type == OPERATION_FOURIERTRANSFORM ||
                o->Type == OPERATION_GENERATE_MH_MOVING ||
                o->Type == OPERATION_GENERATE_MH_MOVING_S ||
                o->Type == OPERATION_INIT_MOVINGBAND2D ||
                o->Type == OPERATION_DEFORMMESH ||
                o->Type == OPERATION_SETCOMMSELF;
       }))
      return "CopyDegreesOfFreedom, FourierTransform, DeformMesh, SetCommSelf "
             "or a moving band operation";
    // operations that read all the entries of a vector, on a rank that only
    // has those of its Dofs
    if(AnyOperation(r->Operation, [](struct Operation *o) {
         return o->Type == OPERATION_SAVESOLUTIONEXTENDEDMH ||
                o->Type == OPERATION_SAVESOLUTIONMHTOTIME ||
                o->Type == OPERATION_SAVESOLUTION_WITH_ENTITY_NUM ||
                (o->Type == OPERATION_PRINT &&
                 o->Case.Print.DofNumber) ||
                ((o->Type == OPERATION_COPYSOLUTION ||
                  o->Type == OPERATION_COPYRHS ||
                  o->Type == OPERATION_COPYRESIDUAL ||
                  o->Type == OPERATION_COPYINCREMENT) &&
                 o->Case.Copy.useList);
       }))
      return "an operation on all the entries of a vector";
  }

  for(int i = 0; i < List_Nbr(Problem_S.PostOperation); i++)
    if(((struct PostOperation *)List_Pointer(Problem_S.PostOperation, i))
         ->ResampleTime)
      return "a post-operation with ResampleTime";

  // a SingleProcess sub-operation is done by a single rank, on the whole mesh
  // (in the post-operations that can be run)
  for(int i = 0; i < List_Nbr(Problem_S.PostOperation); i++) {
    struct PostOperation *po =
      (struct PostOperation *)List_Pointer(Problem_S.PostOperation, i);
    if(!PostOperationNames.count(po->Name)) continue;
    for(int j = 0; j < List_Nbr(po->PostSubOperation); j++)
      if(((struct PostSubOperation *)List_Pointer(po->PostSubOperation, j))
           ->SingleProcess)
        return "a SingleProcess operation";
  }

  // what a Print on the mesh stores would be missing on the ranks that did not
  // evaluate it (in the post-operations that can be run)
  for(int i = 0; i < List_Nbr(Problem_S.PostOperation); i++) {
    struct PostOperation *po =
      (struct PostOperation *)List_Pointer(Problem_S.PostOperation, i);
    if(!PostOperationNames.count(po->Name)) continue;
    struct Formulation *f = (struct Formulation *)List_Pointer(
      Problem_S.Formulation,
      ((struct PostProcessing *)List_Pointer(Problem_S.PostProcessing,
                                             po->PostProcessingIndex))
        ->FormulationIndex);
    for(int j = 0; j < List_Nbr(po->PostSubOperation); j++) {
      struct PostSubOperation *p =
        (struct PostSubOperation *)List_Pointer(po->PostSubOperation, j);
      // evaluated by all the ranks, at nodes that are not all in their part
      if(p->Type == POP_PRINT && p->SubType == PRINT_ONREGION &&
         p->Case.OnRegion.RegionIndex >= 0 &&
         ((struct Group *)List_Pointer(Problem_S.Group,
                                       p->Case.OnRegion.RegionIndex))
             ->FunctionType != REGION)
        return "a Print on the nodes of a region";
      // (the value at a point is found by a rank, stored by the first one and
      // sent to all, see Pos_PrintOnGrid; the minimum and maximum of a Print
      // gathered on the first rank are found there and sent to all, see
      // Pos_PrintOnElementsOf)
      const bool point = (p->SubType == PRINT_ONGRID_0D);
      // (see Pos_Parallel.cpp)
      const int mode = Pos_GetPrintMode(f, p);
      const bool gathered = (mode == POS_MODE_GATHERED);
      const bool byPartition = (mode == POS_MODE_BY_PARTITION);
      if(p->Type == POP_PRINT && p->SubType != PRINT_ONREGION &&
         (((p->StoreInField >= 0 || p->StoreInMeshBasedField >= 0) &&
           !byPartition) ||
          (!point && (p->StoreInRegister >= 0 || p->StoreInVariable)) ||
          (!gathered && Pos_StoresMinMax(p))))
        return "a Print that stores its result";
    }
  }
  return NULL;
}

// With rank-local Dofs, what the first rank does alone on the whole mesh, for
// which it keeps the Dofs of all the ranks (see Run.AllDofsOnFirstRank): a
// Print that is not evaluated by all the ranks, in the post-operations that can
// be run.
static const char *WhatNeedsAllDofsOnFirstRank()
{
  for(int i = 0; i < List_Nbr(Problem_S.PostOperation); i++) {
    struct PostOperation *po =
      (struct PostOperation *)List_Pointer(Problem_S.PostOperation, i);
    if(!PostOperationNames.count(po->Name)) continue;
    struct Formulation *f = (struct Formulation *)List_Pointer(
      Problem_S.Formulation,
      ((struct PostProcessing *)List_Pointer(Problem_S.PostProcessing,
                                             po->PostProcessingIndex))
        ->FormulationIndex);
    for(int j = 0; j < List_Nbr(po->PostSubOperation); j++)
      if(Pos_GetPrintMode(f, (struct PostSubOperation *)List_Pointer(
                               po->PostSubOperation, j)) == POS_MODE_FIRST_RANK)
        return "a Print that is not evaluated by all the ranks";
  }
  return NULL;
}

// With rank-local Dofs, what the first rank does alone on the whole mesh, which
// it then keeps instead of its own part only (see Geo_SendParts): the Prints
// for which it also keeps all the Dofs, SaveMesh and PrintGroup. It only needs
// it in the pre-processing (*untilTrees) to build the trees that are not built
// over the ranks (Group_IsTreeOverRanks), which it sends to the other ranks.
static const char *WhatNeedsWholeMeshOnFirstRank(bool *untilTrees)
{
  *untilTrees = false;
  if(Run.AllDofsOnFirstRank)
    return "a Print that is not evaluated by all the ranks";
  for(int i = 0; i < List_Nbr(Problem_S.Resolution); i++) {
    List_T *operations =
      ((struct Resolution *)List_Pointer(Problem_S.Resolution, i))->Operation;
    if(AnyOperation(operations, [](struct Operation *o) {
         return o->Type == OPERATION_SAVEMESH;
       }))
      return "SaveMesh";
  }
  // (the first rank writes the entities of the whole group)
  for(int i = 0; i < List_Nbr(Problem_S.PostOperation); i++) {
    struct PostOperation *po =
      (struct PostOperation *)List_Pointer(Problem_S.PostOperation, i);
    if(!PostOperationNames.count(po->Name)) continue;
    for(int j = 0; j < List_Nbr(po->PostSubOperation); j++)
      if(((struct PostSubOperation *)List_Pointer(po->PostSubOperation, j))
           ->Type == POP_GROUP)
        return "PrintGroup";
  }
  for(int i = 0; i < List_Nbr(Problem_S.Group); i++) {
    struct Group *Group_P = (struct Group *)List_Pointer(Problem_S.Group, i);
    int type = Group_P->FunctionType;
    if((type == EDGESOFTREEIN || type == FACETSOFTREEIN) &&
       !Group_IsTreeOverRanks(Group_P)) {
      *untilTrees = true;
      return "a tree";
    }
  }
  return NULL;
}

// The analysis of a problem (SolvingAnalyse, at the end of this file) has
// three phases, each one done if asked for on the command line: the
// pre-processing (-pre: the Dofs of the systems are defined, which may need
// other resolutions to be run first, the pre-resolutions, and they are written
// in the .pre file; otherwise they are read from it), the processing (-cal: the
// operations of the resolution) and the post-processing (-pos: the
// post-operations).

// The systems of the resolution that is analysed, with their DofData and the
// meshes
struct Analysis {
  int Num_Resolution = 0;
  struct Resolution *Resolution_P = NULL;
  struct DefineSystem *DefineSystem_P0 = NULL;
  // the systems of the resolution, then (after the pre-processing) those of
  // the pre-resolutions that compute global basis functions
  int Nbr_DefineSystem = 0, Nbr_OtherSystem = 0;
  List_T *DofData_L = NULL;
  struct DofData *DofData_P0 = NULL;
  struct GeoData *GeoData_P0 = NULL;
};

// The values of Current at the start of a resolution: static, at time 0, before
// any iteration
static void Init_Current(int Nbr_DefineSystem, struct DofData *DofData_P0)
{
  Run.TypeTime = TIME_STATIC;
  Current.Time = Current.TimeStep = 0.;
  Current.Iteration = 0;
  Current.Residual = 0;
  Current.RelativeDifference = 0.;
  Current.RelaxationFactor = 1.;
  Current.Breakpoint = -1;
  // (the number of harmonics is that of the system of an operation; before
  // any of them, e.g. for a Print of an expression, that of the first system)
  Current.NbrHar =
    (Nbr_DefineSystem > 0 && DofData_P0->NbrHar > 0) ? DofData_P0->NbrHar : 1;
  Current.NbrSystem = Nbr_DefineSystem; // (needed by Dt[])
  Current.DofData_P0 = DofData_P0;
}

// Whether the problem uses the mesh in the Gmsh model once it is read (see
// Geo_SetMeshInGmsh): to store a field in a mesh-based view, or for the data
// that Gmsh reads (GmshRead, GmshMerge, the view of a Print with
// NewCoordinates), which can be given on the elements of the mesh
static bool NeedsMeshInGmsh()
{
  for(int i = 0; i < List_Nbr(Problem_S.PostOperation); i++) {
    struct PostOperation *po =
      (struct PostOperation *)List_Pointer(Problem_S.PostOperation, i);
    for(int j = 0; j < List_Nbr(po->PostSubOperation); j++) {
      struct PostSubOperation *p =
        (struct PostSubOperation *)List_Pointer(po->PostSubOperation, j);
      if(p->StoreInMeshBasedField >= 0 || p->NewCoordinates) return true;
    }
  }
  for(int i = 0; i < List_Nbr(Problem_S.Resolution); i++) {
    List_T *operations =
      ((struct Resolution *)List_Pointer(Problem_S.Resolution, i))->Operation;
    if(AnyOperation(operations, [](struct Operation *o) {
         return o->Type == OPERATION_GMSHREAD || o->Type == OPERATION_GMSHMERGE;
       }))
      return true;
  }
  return false;
}

// How the ranks share the Dofs and the mesh, according to what the problem
// needs
static void Init_DofsAndMeshOfRanks()
{
  Geo_SetMeshInGmsh(NeedsMeshInGmsh());
  if(Run.LocalDofs && Message::GetCommSize() > 1) {
    const char *what = WhatNeedsAllDofs();
    if(what) {
      Message::Info("All the ranks define all the Dofs (the problem has %s)",
                    what);
      Run.LocalDofs = false;
    }
  }
  if(Dof_UseLocalDofs()) {
    const char *what = WhatNeedsAllDofsOnFirstRank();
    if(what)
      Message::Info("The first rank gets all the Dofs (the problem has %s)",
                    what);
    Run.AllDofsOnFirstRank = what != NULL;
    bool untilTrees;
    what = WhatNeedsWholeMeshOnFirstRank(&untilTrees);
    if(what && !untilTrees)
      Message::Info("The first rank keeps the whole mesh (the problem has %s)",
                    what);
    Geo_SetWholeMeshOnFirstRank(!what       ? WHOLE_MESH_NEVER :
                                untilTrees ? WHOLE_MESH_UNTIL_TREES :
                                             WHOLE_MESH_ALWAYS);
  }
}

// The resolution: the one given on the command line with -pre, the one of the
// .pre file otherwise
static bool Init_Resolution(struct Analysis &A)
{
  if(Opt.Pre) {
    if(Opt.Resolution.empty()) {
      Message::Error("Missing Resolution");
      return false;
    }
    A.Num_Resolution =
      List_ISearchSeq(Problem_S.Resolution, (void *)Opt.Resolution.c_str(),
                      fcmp_Resolution_Name);
    A.Nbr_OtherSystem = 0;
  }
  else if(Opt.Cal || Opt.Pos) {
    Dof_OpenFile(DOF_PRE, Opt.Name.c_str(), "rb");
    Dof_ReadFilePRE0(&A.Num_Resolution, &A.Nbr_DefineSystem);
    A.Nbr_OtherSystem = A.Nbr_DefineSystem;
  }

  if(A.Num_Resolution < 0 ||
     A.Num_Resolution + 1 > List_Nbr(Problem_S.Resolution)) {
    Message::Error("Unknown Resolution (%s)", Opt.Resolution.c_str());
    return false;
  }

  Treatment_Resolution(A.Num_Resolution, &A.Nbr_DefineSystem,
                       &A.Nbr_OtherSystem, &A.Resolution_P, &A.DefineSystem_P0,
                       &A.DofData_P0, &A.DofData_L, Run.GeoData_L,
                       &A.GeoData_P0);
  return !Operation_MustStop();
}

// The pre-resolutions that the pre-processing has found: the resolutions that
// compute the values of the constraints (AssignFromResolution,
// InitFromResolution) or the global basis functions of the resolution. Each
// one is pre-processed and processed; the systems of the global basis
// functions are added to those of the resolution.
static void Run_PreResolutions(struct Analysis &A)
{
  int Nbr_PreResolution = List_Nbr(Run.PreResolutionIndex_L);

  for(int i = 0; i < Nbr_PreResolution; i++) {
    Message::Direct("P r e - R e s o l u t i o n  (%d/%d) . . .", i + 1,
                    Nbr_PreResolution);

    struct PreResolutionInfo PreResolutionInfo_S;
    List_Read(Run.PreResolutionIndex_L, i, &PreResolutionInfo_S);

    struct Resolution *Resolution2_P;
    struct DefineSystem *DefineSystem2_P0;
    struct DofData *DofData2_P0;
    List_T *DofData2_L;
    int Nbr_DefineSystem2, Nbr_OtherSystem2 = 0;
    Treatment_Resolution(PreResolutionInfo_S.Index, &Nbr_DefineSystem2,
                         &Nbr_OtherSystem2, &Resolution2_P, &DefineSystem2_P0,
                         &DofData2_P0, &DofData2_L, Run.GeoData_L,
                         &A.GeoData_P0);

    Run.Status = STATUS_PRE;
    Run.SolveDofsAreUnknowns = true;
    Treatment_Preprocessing(Nbr_DefineSystem2, DofData2_P0, DefineSystem2_P0,
                            A.GeoData_P0);
    Run.SolveDofsAreUnknowns = false;

    for(int j = 0; j < Nbr_DefineSystem2; j++)
      Dof_TransferDofTreeToList(DofData2_P0 + j);

    Init_DofDataInFunctionSpace(Nbr_DefineSystem2, DofData2_P0);

    Run.Status = STATUS_CAL;
    Init_Current(Nbr_DefineSystem2, DofData2_P0);

    Treatment_Operation(Resolution2_P, Resolution2_P->Operation, DofData2_P0,
                        A.GeoData_P0, A.Resolution_P, A.DofData_P0);

    // FIXME: this is normally not necessary - to investigate (hmm with MPI)
    LinAlg_SetCommWorld();

    bool keptSystems = false;
    if(PreResolutionInfo_S.Type == PR_GLOBALBASISFUNCTION) {
      for(int j = 0; j < Nbr_DefineSystem2; j++) {
        struct DofData *DofData_P = DofData2_P0 + j;
        Dof_TransferSolutionToConstraint(DofData_P);
        DofData_P->Num += A.Nbr_DefineSystem;
        List_Add(A.DofData_L, DofData_P);
      }
      A.Nbr_DefineSystem = List_Nbr(A.DofData_L);
      A.DofData_P0 = (struct DofData *)List_Pointer(A.DofData_L, 0);
    }
    else {
      // the values needed by the main resolution have been copied into its
      // Dofs (TransferSolution, InitFromResolution constraints): free the
      // systems of the pre-resolution, including their matrices and solvers
      // (e.g. LU factors), so that they don't stay in memory during the
      // whole main resolution
      // (a system with a function space that no system of the main
      // resolution has is kept: the quantities of that space are evaluated
      // with it)
      for(int j = 0; j < Nbr_DefineSystem2; j++) {
        struct DofData *DofData_P = DofData2_P0 + j;
        bool keep = false;
        for(int k = 0; k < List_Nbr(DofData_P->FunctionSpaceIndex); k++) {
          bool found = false;
          for(int l = 0; l < A.Nbr_DefineSystem && !found; l++)
            found = List_Search((A.DofData_P0 + l)->FunctionSpaceIndex,
                                List_Pointer(DofData_P->FunctionSpaceIndex, k),
                                fcmp_int);
          if(!found) keep = true;
        }
        if(keep)
          keptSystems = true;
        else
          Dof_FreeDofData(DofData_P);
      }
    }
    // the DofData structs have been copied or freed, unless one is kept
    if(!keptSystems) List_Delete(DofData2_L);

    Current.NbrSystem = A.Nbr_DefineSystem;
    Current.DofData_P0 = A.DofData_P0;
    Current.DofData = A.DofData_P0;

    Message::Direct("E n d   P r e - R e s o l u t i o n  (%d/%d)", i + 1,
                    Nbr_PreResolution);
  }
}

static void Write_PreFile(struct Analysis &A)
{
  Message::Info("Writing Pre-Processing data '%s.pre'", Opt.Name.c_str());
  Dof_OpenFile(DOF_PRE, Opt.Name.c_str(), "wb+");
  Dof_WriteFilePRE0(A.Num_Resolution, A.Resolution_P->Name, A.Nbr_DefineSystem);
  for(int i = 0; i < A.Nbr_DefineSystem; i++)
    Dof_WriteFilePRE(A.DofData_P0 + i);
  for(int i = 0; i < List_Nbr(Run.GeoData_L); i++)
    Geo_WriteFilePRE(A.GeoData_P0 + i, Problem_S.Group);
  Dof_WriteIndexPRE();
  Dof_CloseFile(DOF_PRE);
}

// The .pre file: the Dofs of the systems of the resolution, then those of the
// other systems (of the global basis functions), and the data of the meshes
static void Read_PreFile(struct Analysis &A)
{
  Message::Info("Loading Pre-Processing data '%s.pre'", Opt.Name.c_str());

  for(int i = 0; i < A.Nbr_DefineSystem; i++)
    Dof_ReadFilePRE(A.DofData_P0 + i);
  for(int i = 0; i < A.Nbr_OtherSystem; i++) {
    struct DofData *DofData_P = A.DofData_P0 + A.Nbr_DefineSystem + i;
    Dof_ReadFilePRE(DofData_P);
    struct DefineSystem *DefineSystem_P = (struct DefineSystem *)List_Pointer(
      (((struct Resolution *)List_Pointer(Problem_S.Resolution,
                                          DofData_P->ResolutionIndex))
         ->DefineSystem),
      DofData_P->SystemIndex);
    DofData_P->GeoDataIndex =
      Geo_AddGeoData(Run.GeoData_L, DefineSystem_P->MeshName,
                     Opt.MshFile.c_str(), DefineSystem_P->AdaptName,
                     Opt.AdaptFile.empty() ? NULL : Opt.AdaptFile.c_str());
    Init_HarInDofData(DefineSystem_P, DofData_P);
  }
  A.Nbr_DefineSystem = List_Nbr(A.DofData_L);

  Geo_ReadFilePRE(A.GeoData_P0, List_Nbr(Run.GeoData_L), Problem_S.Group);

  Dof_CloseFile(DOF_PRE);

  // as in the pre-processing, when the ranks only have a part of the mesh
  if(Dof_UseLocalDofs() && A.Nbr_DefineSystem) {
    Current.GeoData = A.GeoData_P0 + A.DofData_P0->GeoDataIndex;
    if(Geo_IsDistributed(Current.GeoData)) F_ComputeRegionMeasures();
  }
}

static bool PreProcessing(struct Analysis &A)
{
  Run.Status = STATUS_PRE;

  Message::Direct("P r e - P r o c e s s i n g . . .");
  Message::ProgressMeter(0, 0, "Pre-processing");

  if(Opt.Pre) {
    Run.PreResolutionIndex_L =
      List_Create(10, 10, sizeof(struct PreResolutionInfo));

    if(Message::GetInfoCpu()) Message::MarkOperationCpu("Pre-Processing");
    Treatment_Preprocessing(A.Nbr_DefineSystem, A.DofData_P0,
                            A.DefineSystem_P0, A.GeoData_P0);
    if(Message::GetInfoCpu()) Message::MarkOperationCpu("");

    if(Dof_UseLocalDofs()) Dof_SyncPreResolutions(Run.PreResolutionIndex_L);

    Run_PreResolutions(A);

    // with rank-local Dofs the first rank only has the Dofs of the other
    // ranks (if it needs them, see Run.AllDofsOnFirstRank) after this
    if(Dof_UseLocalDofs())
      for(int i = 0; i < A.Nbr_DefineSystem; i++)
        Dof_TransferDofTreeToList(A.DofData_P0 + i);

    // (not with -no-pre-res: the run goes on with what it has in memory)
    if(!Opt.NoPreRes) Write_PreFile(A);

    if(Opt.Cal || Opt.Pos)
      for(int i = 0; i < A.Nbr_DefineSystem; i++)
        Dof_TransferDofTreeToList(A.DofData_P0 + i);
  }
  else if(Opt.Cal || Opt.Pos) {
    Read_PreFile(A);
  }

  Message::Cpu("");
  Message::Direct("E n d   P r e - P r o c e s s i n g");
  return !Operation_MustStop();
}

// The solutions of the .res files given on the command line (-res); with
// Restart, the current time is that of the last one, the current solution of
// each system is its last one, and each solution has the values of the time
// functions at its time (for the constraints, e.g. in a PostOperation, and for
// the past time steps of a time scheme)
static void Read_ResFiles(struct Analysis &A, bool Restart)
{
  for(const std::string &name : Opt.ResFiles) {
    Message::Info("Loading Processing data '%s'", name.c_str());
    Dof_OpenFile(DOF_RES, name.c_str(), "rb");
    double d;
    if(Restart)
      Dof_ReadFileRES(A.DofData_L, NULL, -1, &Current.Time, &Current.TimeStep);
    else
      Dof_ReadFileRES(A.DofData_L, NULL, -1, &d, &d);
    Dof_CloseFile(DOF_RES);
  }
  if(!Restart) return;

  const double Save_Time = Current.Time, Save_TimeStep = Current.TimeStep;
  struct DofData *Save_DofData = Current.DofData;
  for(int i = 0; i < List_Nbr(A.DofData_L); i++) {
    struct DofData *DofData_P = (struct DofData *)List_Pointer(A.DofData_L, i);
    int n = List_Nbr(DofData_P->Solutions);
    if(!n) continue;
    Current.DofData = DofData_P;
    for(int j = 0; j < n; j++) {
      struct Solution *Solution_P =
        (struct Solution *)List_Pointer(DofData_P->Solutions, j);
      Current.Time = Solution_P->Time;
      Current.TimeStep = Solution_P->TimeStep;
      Free(Solution_P->TimeFunctionValues);
      Solution_P->TimeFunctionValues = Get_TimeFunctionValues(DofData_P);
    }
    DofData_P->CurrentSolution =
      (struct Solution *)List_Pointer(DofData_P->Solutions, n - 1);
  }
  Current.Time = Save_Time;
  Current.TimeStep = Save_TimeStep;
  Current.DofData = Save_DofData;
}

static bool Processing(struct Analysis &A)
{
  Run.Status = STATUS_CAL;
  Message::Direct("P r o c e s s i n g . . .");
  Message::ProgressMeter(0, 0, "Processing");

  Init_DofDataInFunctionSpace(A.Nbr_DefineSystem, A.DofData_P0);

  Init_Current(A.Nbr_DefineSystem, A.DofData_P0);
  if(Run.Restart) {
    Read_ResFiles(A, true);
    Message::Info("Restarting computation (time = %g) s (TimeStep %g)",
                  Current.Time, Current.TimeStep);
  }

  Treatment_Operation(A.Resolution_P, A.Resolution_P->Operation, A.DofData_P0,
                      A.GeoData_P0, NULL, NULL);

  Message::PrintOperationCpuSummary();
  Message::Cpu("");
  Message::Direct("E n d   P r o c e s s i n g");
  return !Operation_MustStop();
}

// Prepares the systems for the post-processing: the unknowns with an initial
// value become plain unknowns, each system gets a solution if it has none
// (post-processing of a global basis function without processing), and the
// current solution is the first one
static void Init_SystemsForPostProcessing(struct Analysis &A)
{
  for(int i = 0; i < A.Nbr_DefineSystem; i++) {
    struct DofData *DofData_P = Current.DofData = A.DofData_P0 + i;

    for(int j = 0; j < DofData_P->NbrAnyDof; j++) {
      struct Dof *Dof_P = (struct Dof *)List_Pointer(DofData_P->DofList, j);
      if(Dof_P->Type == DOF_UNKNOWN_INIT) {
        Dof_P->Type = DOF_UNKNOWN;
        LinAlg_ZeroScalar(&Dof_P->Val);
      }
    }

    Current.NbrHar = Current.DofData->NbrHar;
    int Nbr_Solution = List_Nbr(DofData_P->Solutions);
    if(Nbr_Solution == 0) {
      if(DofData_P->Solutions == NULL)
        DofData_P->Solutions = List_Create(1, 1, sizeof(struct Solution));
      struct Solution Solution_S;
      Solution_S.TimeStep = 0;
      Solution_S.Time = 0.;
      Solution_S.SolutionExist = 0;
      Solution_S.TimeFunctionValues = NULL;
      List_Add(DofData_P->Solutions, &Solution_S);
      Nbr_Solution = 1;
    }
    // the values of the time functions at the time of each solution read from
    // a .res file (the processing has computed them otherwise)
    if(!Opt.Cal) {
      for(int j = 0; j < Nbr_Solution; j++) {
        struct Solution *Solution_P =
          (struct Solution *)List_Pointer(DofData_P->Solutions, j);
        Current.Time = Solution_P->Time;
        Current.TimeStep = Solution_P->TimeStep;
        Current.Breakpoint = -1;
        Free(Solution_P->TimeFunctionValues);
        Solution_P->TimeFunctionValues = Get_TimeFunctionValues(DofData_P);
      }
    }
    DofData_P->CurrentSolution =
      (struct Solution *)List_Pointer(DofData_P->Solutions, 0);
  }
  Init_DofDataInFunctionSpace(A.Nbr_DefineSystem, A.DofData_P0);

  Current.NbrSystem = A.Nbr_DefineSystem; // (needed by Dt[])
  Current.DofData_P0 = A.DofData_P0;
}

static bool PostProcessing(struct Analysis &A)
{
  Run.Status = STATUS_POS;

  Message::Direct("P o s t - P r o c e s s i n g . . .");
  Message::ProgressMeter(0, 0, "Post-processing");

  // the post-operations given on the command line
  std::vector<struct PostOperation *> PostOperations;
  for(const std::string &name : Opt.PostOperations) {
    if(name.empty()) break;
    int Num = List_ISearchSeq(Problem_S.PostOperation, (void *)name.c_str(),
                              fcmp_PostOperation_Name);
    if(Num < 0) {
      Message::Error("Unknown PostOperation (%s)", name.c_str());
      return false;
    }
    PostOperations.push_back(
      (struct PostOperation *)List_Pointer(Problem_S.PostOperation, Num));
  }

  if(!Opt.Cal) Read_ResFiles(A, false);

  Init_SystemsForPostProcessing(A);

  for(auto PostOperation_P : PostOperations)
    Treatment_PostOperation(
      A.Resolution_P, A.DofData_P0, A.DefineSystem_P0, A.GeoData_P0,
      (struct PostProcessing *)List_Pointer(
        Problem_S.PostProcessing, PostOperation_P->PostProcessingIndex),
      PostOperation_P);

  Message::Cpu("");
  Message::Direct("E n d   P o s t - P r o c e s s i n g");
  return true;
}

void SolvingAnalyse()
{
  struct Analysis A;
  Run.GeoData_L = List_Create(1, 5, sizeof(struct GeoData));
  // what the run derives from the options, and can change
  Run.Restart = Opt.Restart;
  Run.LocalDofs = Opt.LocalDofs;
  Run.MaxOrder = Opt.Order;

  Get_PostOperationNames();
  Init_DofsAndMeshOfRanks();

  if(Init_Resolution(A) && PreProcessing(A) && (!Opt.Cal || Processing(A)) &&
     Opt.Pos)
    PostProcessing(A);

  for(int i = 0; i < List_Nbr(A.DofData_L); i++)
    Dof_FreeDofData((DofData *)List_Pointer(A.DofData_L, i));
  List_Delete(A.DofData_L);

  for(int i = 0; i < List_Nbr(Run.GeoData_L); i++)
    Geo_FreeGeoData((GeoData *)List_Pointer(Run.GeoData_L, i));
  List_Delete(Run.GeoData_L);
}
