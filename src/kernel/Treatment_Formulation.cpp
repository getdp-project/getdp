// GetDP - Copyright (C) 1997-2027 P. Dular and C. Geuzaine, University of Liège
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.
//
// Contributor(s):
//   Louis Denis
//

#include <algorithm>
#include <unordered_set>
#include "SolvingOperations.h"
#include "ProData.h"
#include "GeoData.h"
#include "DofData.h"
#include "Get_DofOfElement.h"
#include "Get_ElementSource.h"
#include "Pre_TermOfFemEquation.h"
#include "Cal_GalerkinTermOfFemEquation.h"
#include "Cal_GlobalTermOfFemEquation.h"
#include "Cal_AssembleTerm.h"
#include "Cal_IntegralQuantity.h"
#include "Generate_Network.h"
#include "ExtendedGroup.h"
#include "Message.h"

static void Cst_QuantitiesWithoutTerms(struct Formulation *Formulation_P);

// Cal_FemGlobalEquation

struct Dof *Cal_FemGlobalEquation2(int Index_DefineQuantity, int Num_Region,
                                   struct DefineQuantity *DefineQuantity_P0,
                                   struct QuantityStorage *QuantityStorage_P0)
{
  struct DefineQuantity *DefineQuantity_P =
    DefineQuantity_P0 + Index_DefineQuantity;
  struct QuantityStorage *QuantityStorage_P =
    QuantityStorage_P0 + Index_DefineQuantity;
  struct GlobalQuantity *GlobalQuantity_P =
    (struct GlobalQuantity *)List_Pointer(
      QuantityStorage_P->FunctionSpace->GlobalQuantity,
      *(int *)List_Pointer(DefineQuantity_P->IndexInFunctionSpace, 0));

  struct QuantityStorage QuaSto_S;
  Get_DofOfRegion(Num_Region, GlobalQuantity_P,
                  QuantityStorage_P->FunctionSpace, &QuaSto_S);

  if(QuaSto_S.NbrElementaryBasisFunction == 1) {
    return QuaSto_S.BasisFunction[0].Dof;
  }
  else {
    Message::Error("Not 1 Dof associated with GlobalQuantity (Region #%d)",
                   Num_Region);
    return NULL;
  }
}

void Cal_FemGlobalEquation(struct EquationTerm *EquationTerm_P,
                           struct DefineQuantity *DefineQuantity_P0,
                           struct QuantityStorage *QuantityStorage_P0)
{
  double Val[NBR_MAX_HARMONIC];

  struct DofGlobal {
    int NumRegion;
    struct Dof *Dof;
  };

  // List of Regions to which we associate Equations of Type 'Network'
  List_T *RegionIndex_L = List_Create(50, 50, sizeof(int));

  struct Constraint *Constraint_P = (struct Constraint *)List_Pointer(
    Problem_S.Constraint, EquationTerm_P->Case.GlobalEquation.ConstraintIndex);
  int Nbr_MCPR = List_Nbr(Constraint_P->MultiConstraintPerRegion);
  for(int i_MCPR = 0; i_MCPR < Nbr_MCPR; i_MCPR++) {
    struct MultiConstraintPerRegion *MCPR_P =
      (struct MultiConstraintPerRegion *)List_Pointer(
        Constraint_P->MultiConstraintPerRegion, i_MCPR);
    int Nbr_CPR = List_Nbr(MCPR_P->ConstraintPerRegion);
    for(int i_CPR = 0; i_CPR < Nbr_CPR; i_CPR++) {
      struct ConstraintPerRegion *CPR_P =
        (struct ConstraintPerRegion *)List_Pointer(MCPR_P->ConstraintPerRegion,
                                                   i_CPR);
      struct Group *Group_P =
        (struct Group *)List_Pointer(Problem_S.Group, CPR_P->RegionIndex);
      int Num_Region;
      List_Read(Group_P->InitialList, 0, &Num_Region);
      if(!List_Search(RegionIndex_L, &Num_Region, fcmp_int))
        List_Add(RegionIndex_L, &Num_Region);
      else {
        Message::Error(
          "2 occurences of Elementary Region #%d in Contraint '%s'", Num_Region,
          Constraint_P->Name);
        return;
      }
    }
  }
  int Nbr_EquAndDof = List_Nbr(RegionIndex_L);
  if(!Nbr_EquAndDof) { return; }

  List_T *DofGlobal_Equ_L =
    List_Create(Nbr_EquAndDof, 1, sizeof(struct DofGlobal));
  List_T *DofGlobal_DofNode_L =
    List_Create(Nbr_EquAndDof, 1, sizeof(struct DofGlobal));
  List_T *DofGlobal_DofLoop_L =
    List_Create(Nbr_EquAndDof, 1, sizeof(struct DofGlobal));

  // Construction of global Dof lists for Equ, DofNode, DofLoop

  int Nbr_GlobalEquationTerm =
    List_Nbr(EquationTerm_P->Case.GlobalEquation.GlobalEquationTerm);
  for(int i_GlobalEquationTerm = 0;
      i_GlobalEquationTerm < Nbr_GlobalEquationTerm; i_GlobalEquationTerm++) {
    struct GlobalEquationTerm *GlobalEquationTerm_P =
      (struct GlobalEquationTerm *)List_Pointer(
        EquationTerm_P->Case.GlobalEquation.GlobalEquationTerm,
        i_GlobalEquationTerm);
    List_T *InitialListInIndex_L =
      ((struct Group *)List_Pointer(Problem_S.Group,
                                    GlobalEquationTerm_P->InIndex))
        ->InitialList;
    int Nbr_Region = List_Nbr(InitialListInIndex_L);
    List_Sort(InitialListInIndex_L, fcmp_int);

    for(int i_Region = 0; i_Region < Nbr_Region; i_Region++) {
      int Num_Region;
      List_Read(InitialListInIndex_L, i_Region, &Num_Region);
      if(List_Search(RegionIndex_L, &Num_Region, fcmp_int)) {
        struct DofGlobal DofGlobal_S;
        DofGlobal_S.NumRegion = Num_Region;
        DofGlobal_S.Dof = Cal_FemGlobalEquation2(
          GlobalEquationTerm_P->DefineQuantityIndexEqu, Num_Region,
          DefineQuantity_P0, QuantityStorage_P0);
        List_Add(DofGlobal_Equ_L, &DofGlobal_S);
        DofGlobal_S.Dof = Cal_FemGlobalEquation2(
          GlobalEquationTerm_P->DefineQuantityIndexNode, Num_Region,
          DefineQuantity_P0, QuantityStorage_P0);
        List_Add(DofGlobal_DofNode_L, &DofGlobal_S);
        DofGlobal_S.Dof = Cal_FemGlobalEquation2(
          GlobalEquationTerm_P->DefineQuantityIndexLoop, Num_Region,
          DefineQuantity_P0, QuantityStorage_P0);
        List_Add(DofGlobal_DofLoop_L, &DofGlobal_S);
      }
    }
  }
  if(List_Nbr(DofGlobal_Equ_L) != Nbr_EquAndDof) {
    Message::Error("Incompatible number of equations with Contraint '%s' "
                   "(%d equations obtained while %d branches are defined)",
                   Constraint_P->Name, List_Nbr(DofGlobal_Equ_L),
                   Nbr_EquAndDof);
    return;
  }

  struct DofGlobal *DofGlobal_Equ =
    (struct DofGlobal *)List_Pointer(DofGlobal_Equ_L, 0);
  struct DofGlobal *DofGlobal_DofNode =
    (struct DofGlobal *)List_Pointer(DofGlobal_DofNode_L, 0);
  struct DofGlobal *DofGlobal_DofLoop =
    (struct DofGlobal *)List_Pointer(DofGlobal_DofLoop_L, 0);
  for(int k = 0; k < List_Nbr(DofGlobal_Equ_L); k++) {
    if(DofGlobal_Equ[k].Dof->Type == DOF_FIXED ||
       DofGlobal_Equ[k].Dof->Type == DOF_LINK) {
      if(DofGlobal_Equ[k].Dof == DofGlobal_DofNode[k].Dof)
        DofGlobal_Equ[k].Dof = DofGlobal_DofLoop[k].Dof;
      else
        DofGlobal_Equ[k].Dof = DofGlobal_DofNode[k].Dof;
    }
  }

  // Construction of the equations (assembly)

  int Num_Equ = 0;

  Nbr_MCPR = List_Nbr(Constraint_P->MultiConstraintPerRegion);
  for(int i_MCPR = 0; i_MCPR < Nbr_MCPR; i_MCPR++) {
    struct MultiConstraintPerRegion *MCPR_P =
      (struct MultiConstraintPerRegion *)List_Pointer(
        Constraint_P->MultiConstraintPerRegion, i_MCPR);

    if(!MCPR_P->Active)
      MCPR_P->Active =
        Generate_Network(MCPR_P->Name, MCPR_P->ConstraintPerRegion);

    for(int i_Node = 0; i_Node < MCPR_P->Active->Case.Network.NbrNode;
        i_Node++) {
      for(int j_Branch = 0; j_Branch < MCPR_P->Active->Case.Network.NbrBranch;
          j_Branch++) {
        if(MCPR_P->Active->Case.Network.MatNode[i_Node][j_Branch]) {
          struct Group *Group_P = (struct Group *)List_Pointer(
            Problem_S.Group, ((struct ConstraintPerRegion *)List_Pointer(
                                MCPR_P->ConstraintPerRegion, j_Branch))
                               ->RegionIndex);
          int Num_Region;
          List_Read(Group_P->InitialList, 0, &Num_Region);

          struct DofGlobal *DofGlobal_P = (struct DofGlobal *)List_PQuery(
            DofGlobal_DofNode_L, &Num_Region, fcmp_int);

          Val[0] =
            (double)(MCPR_P->Active->Case.Network.MatNode[i_Node][j_Branch]);
          if(Current.NbrHar > 1) {
            Val[1] = 0.;
            for(int k = 2; k < std::min(NBR_MAX_HARMONIC, Current.NbrHar);
                k += 2) {
              Val[k] = Val[0];
              Val[k + 1] = 0.;
            }
          }
          Cal_AssembleTerm_NeverDt(DofGlobal_Equ[Num_Equ].Dof, DofGlobal_P->Dof,
                                   Val);
        }
      }

      Num_Equ++;
    } // for i_Node ...

    for(int i_Loop = 0; i_Loop < MCPR_P->Active->Case.Network.NbrLoop;
        i_Loop++) {
      for(int j_Branch = 0; j_Branch < MCPR_P->Active->Case.Network.NbrBranch;
          j_Branch++) {
        if(MCPR_P->Active->Case.Network.MatLoop[i_Loop][j_Branch]) {
          struct Group *Group_P = (struct Group *)List_Pointer(
            Problem_S.Group, ((struct ConstraintPerRegion *)List_Pointer(
                                MCPR_P->ConstraintPerRegion, j_Branch))
                               ->RegionIndex);
          int Num_Region;
          List_Read(Group_P->InitialList, 0, &Num_Region);

          struct DofGlobal *DofGlobal_P = (struct DofGlobal *)List_PQuery(
            DofGlobal_DofLoop_L, &Num_Region, fcmp_int);

          Val[0] =
            (double)(MCPR_P->Active->Case.Network.MatLoop[i_Loop][j_Branch]);
          if(Current.NbrHar > 1) {
            Val[1] = 0.;
            for(int k = 2; k < std::min(NBR_MAX_HARMONIC, Current.NbrHar);
                k += 2) {
              Val[k] = Val[0];
              Val[k + 1] = 0.;
            }
          }
          Cal_AssembleTerm_NeverDt(DofGlobal_Equ[Num_Equ].Dof, DofGlobal_P->Dof,
                                   Val);
        }
      }

      Num_Equ++;
    } // for i_Loop ...
  } // for i_MCPR ...

  List_Delete(DofGlobal_Equ_L);
  List_Delete(DofGlobal_DofNode_L);
  List_Delete(DofGlobal_DofLoop_L);
  List_Delete(RegionIndex_L);
}

// Treatment_FemFormulation

// A formulation is treated in the same way in the three passes of GetDP
// (Run.Status): the pre-processing (STATUS_PRE), which defines the Dofs,
// the update of the constraints (STATUS_CST), and the processing
// (STATUS_CAL), which assembles the terms in the system. Treatment_
// FemFormulation, at the end of this section, performs the phases one after
// the other:
//
//  0. a QuantityStorage is created for each quantity of the formulation: it
//     holds the basis functions of the quantity in the current element;
//  1. the equation terms are initialized;
//  2. the local (Galerkin) terms are treated, in a loop on the elements;
//  3. the global terms are treated, in a loop on their regions;
//  4. the global equations (circuit networks) are treated.

// 0. Storage of the quantities

// Returns the list of the QuantityStorage of the quantities of a formulation.
// The structure that is given is used to fill the list; it is then the
// QuantityStorage of the terms without Dof (which is left with the function
// space and the type of the last quantity).
static List_T *Init_QuantityStorage(struct Formulation *Formulation_P,
                                    struct QuantityStorage *QuantityStorage_P)
{
  int Nbr_DefineQuantity = List_Nbr(Formulation_P->DefineQuantity);
  struct DefineQuantity *DefineQuantity_P0 =
    (struct DefineQuantity *)List_Pointer(Formulation_P->DefineQuantity, 0);

  List_T *QuantityStorage_L =
    List_Create(Nbr_DefineQuantity, 1, sizeof(struct QuantityStorage));

  QuantityStorage_P->BasisFunctionsFor = QuantityStorage_P->DofsDefinedFor =
    QuantityStorage_P->EquationsDefinedFor = 0;

  for(int i = 0; i < Nbr_DefineQuantity; i++) {
    QuantityStorage_P->DefineQuantity = DefineQuantity_P0 + i;

    if(QuantityStorage_P->DefineQuantity->Type == INTEGRALQUANTITY &&
       QuantityStorage_P->DefineQuantity->IntegralQuantity
           .DefineQuantityIndexDof < 0) {
      QuantityStorage_P->FunctionSpace = NULL;
      QuantityStorage_P->TypeQuantity = VECTOR; // to change
    }
    else {
      QuantityStorage_P->FunctionSpace = (struct FunctionSpace *)List_Pointer(
        Problem_S.FunctionSpace,
        QuantityStorage_P->DefineQuantity->FunctionSpaceIndex);
      QuantityStorage_P->TypeQuantity = QuantityStorage_P->FunctionSpace->Type;
    }

    List_Add(QuantityStorage_L, QuantityStorage_P);
  }
  return QuantityStorage_L;
}

static void Free_QuantityStorage(List_T *QuantityStorage_L)
{
  Current.QuantityStorageDof = NULL; // (one of these)
  for(int i = 0; i < List_Nbr(QuantityStorage_L); i++)
    QuantityStorage_Free(
      (struct QuantityStorage *)List_Pointer(QuantityStorage_L, i));
  List_Delete(QuantityStorage_L);
}

// 1. Initialization of the equation terms

// Each local term gets its working data (an item of FemLocalTermActive_L)
static void Init_EquationTerms(struct Formulation *Formulation_P,
                               struct QuantityStorage *QuantityStorage_P0,
                               struct QuantityStorage *QuantityStorageNoDof_P,
                               struct Dof *DofForNoDof_P,
                               List_T *FemLocalTermActive_L)
{
  int Nbr_EquationTerm = List_Nbr(Formulation_P->Equation);
  struct EquationTerm *EquationTerm_P0 =
    (struct EquationTerm *)List_Pointer(Formulation_P->Equation, 0);
  struct FemLocalTermActive FemLocalTermActive_S;

  for(int i_EquTerm = 0; i_EquTerm < Nbr_EquationTerm; i_EquTerm++) {
    List_Add(FemLocalTermActive_L, &FemLocalTermActive_S);
    struct EquationTerm *EquationTerm_P = EquationTerm_P0 + i_EquTerm;

    switch(EquationTerm_P->Type) {
    case GALERKIN:
      EquationTerm_P->Case.LocalTerm.Active =
        (struct FemLocalTermActive *)List_Pointer(FemLocalTermActive_L,
                                                  i_EquTerm);
      switch(Run.Status) {
      case STATUS_PRE:
        Pre_InitTermOfFemEquation(EquationTerm_P, QuantityStorage_P0);
        break;
      case STATUS_CAL:
        Cal_InitGalerkinTermOfFemEquation(EquationTerm_P, QuantityStorage_P0,
                                          QuantityStorageNoDof_P,
                                          DofForNoDof_P);
        break;
      }
      break;

    case GLOBALTERM:
      switch(Run.Status) {
      case STATUS_PRE:
        Pre_InitGlobalTermOfFemEquation(EquationTerm_P, QuantityStorage_P0);
        break;
      }
      break;

    case GLOBALEQUATION: break;

    default: Message::Error("Unknown type of equation term"); break;
    }
  }
}

// 2. Local terms

// Gets the basis functions, in the element, of the quantities of a local
// term. The quantities that are evaluated in another element (with Trace) are
// added to QuantityStorageTrace.
static void Get_DofOfElementForLocalTerm(
  struct Element *Element, struct EquationTerm *EquationTerm_P,
  struct QuantityStorage *QuantityStorage_P0,
  struct DefineQuantity *DefineQuantity_P0, struct Formulation *Formulation_P,
  std::vector<struct QuantityStorage *> &QuantityStorageTrace)
{
  for(int i = 0; i < EquationTerm_P->Case.LocalTerm.Term.NbrQuantityIndex;
      i++) {
    int Index_DefineQuantity =
      EquationTerm_P->Case.LocalTerm.Term.QuantityIndexTable[i];
    struct DefineQuantity *DefineQuantity_P =
      DefineQuantity_P0 + Index_DefineQuantity;
    struct QuantityStorage *QuantityStorage_P =
      QuantityStorage_P0 + Index_DefineQuantity;

    int TraceGroupIndex_DefineQuantity =
      EquationTerm_P->Case.LocalTerm.Term.QuantityTraceGroupIndexTable[i];

    // Only one analysis for each function space, unless we have a Trace (note
    // that a quantity involved in a Trace cannot appear in the same term
    // outside of a Trace)

    if(QuantityStorage_P->BasisFunctionsFor != Element->Num ||
       TraceGroupIndex_DefineQuantity >= 0) {
      switch(DefineQuantity_P->Type) {
      case LOCALQUANTITY:
        if(TraceGroupIndex_DefineQuantity >= 0 &&
           Get_InitElementTrace(Element, TraceGroupIndex_DefineQuantity)) {
          // Fill QuantityStorage for the first trace element; others (e.g. for
          // mortaring on nonconformal meshes) will be handled in a loop over
          // the Cal_GalerkinTermOfFemEquation
          // (the basis functions are those of the trace element, got for this
          // term: they are not kept for the trace element itself, which may be
          // the next element of the assembly and must get its own)
          QuantityStorage_P->BasisFunctionsFor = 0;
          Get_DofOfElement(Element->ElementTrace,
                           QuantityStorage_P->FunctionSpace, QuantityStorage_P,
                           DefineQuantity_P->IndexInFunctionSpace);
          QuantityStorageTrace.push_back(QuantityStorage_P);
        }
        else {
          QuantityStorage_P->BasisFunctionsFor = Element->Num;
          Get_DofOfElement(Element, QuantityStorage_P->FunctionSpace,
                           QuantityStorage_P,
                           DefineQuantity_P->IndexInFunctionSpace);
        }
        break;
      case INTEGRALQUANTITY:
        QuantityStorage_P->NbrElementaryBasisFunction = 0;
        break;
      default:
        Message::Error("Bad kind of Quantity in Formulation '%s'",
                       Formulation_P->Name);
        break;
      }
    }
  }
}

// The block of a local term (MatrixIndex): 0 (the system) if not given, or if
// it is neither a block of GenerateOnly (1, 2 or 3) nor a block with a role
// (SetSolverMatrix)
static int Get_MatrixIndex(struct EquationTerm *EquationTerm_P)
{
  const int k = EquationTerm_P->Case.LocalTerm.MatrixIndex;
  if(k <= 0) return 0;
  return (k <= 3 || Dof_GetBlockRoles(Current.DofData, k)) ? k : 0;
}

// Assembles a local term for an element
static void
Cal_LocalTerm(struct Element *Element, struct EquationTerm *EquationTerm_P,
              struct QuantityStorage *QuantityStorage_P0,
              std::vector<struct QuantityStorage *> &QuantityStorageTrace)
{
  gMatrix A = Current.DofData->A;
  gVector b = Current.DofData->b;

  // the terms of a block with a role (SetSolverMatrix) are kept apart: they
  // only go to the local matrix of the block (see LinAlg_SubdomainBlock). With
  // GenerateOnly, the terms of the other blocks k > 0 are assembled in {Ak,
  // bk}, which take the place of A and b meanwhile, and in the local matrix of
  // the block. (The elementary matrices of the terms of different blocks must
  // not be summed: the pending one is assembled first.)
  const int k = Get_MatrixIndex(EquationTerm_P);
  const bool apart = k && Dof_GetBlockRoles(Current.DofData, k);
  const bool only = !apart && k && Current.DofData->Flag_Only;
  if(apart || only) {
    Dof_FlushElementaryMatrix();
    LinAlg_SubdomainBlock(k, apart);
  }
  // (the solutions of the past time steps are left out of the right-hand side
  // of the blocks of GenerateOnly)
  const int Save_BlockPastSolutions = Run.BlockPastSolutions;
  if(only && !Run.BlockPastSolutions) Run.BlockPastSolutions = 1;
  if(only) {
    gMatrix *Ak;
    gVector *bk;
    Dof_GetOnlyMatrix(Current.DofData, k, &Ak, &bk);
    Current.DofData->A = *Ak;
    Current.DofData->b = *bk;
  }

  if(EquationTerm_P->Type == GALERKIN) {
    Cal_GalerkinTermOfFemEquation(Element, EquationTerm_P, QuantityStorage_P0);

    // if multiple candidate Trace elements, assemble the additional
    // contributions
    while(Get_NextElementTrace(Element)) {
      for(std::size_t k = 0; k < QuantityStorageTrace.size(); k++) {
        struct QuantityStorage *QuantityStorage_P = QuantityStorageTrace[k];
        QuantityStorage_P->BasisFunctionsFor = 0; // (as above)
        Get_DofOfElement(
          Element->ElementTrace, QuantityStorage_P->FunctionSpace,
          QuantityStorage_P,
          QuantityStorage_P->DefineQuantity->IndexInFunctionSpace);
      }
      Cal_GalerkinTermOfFemEquation(Element, EquationTerm_P,
                                    QuantityStorage_P0);
    }
  }

  if(apart || only) {
    // (the elementary matrix of the term is assembled before A and b are
    // put back)
    Dof_FlushElementaryMatrix();
    LinAlg_SubdomainBlock(0, false);
    Current.DofData->A = A;
    Current.DofData->b = b;
  }
  Run.BlockPastSolutions = Save_BlockPastSolutions;
}

// Treats a local term for an element
// Whether a term is assembled at the past time steps of the theta and Newmark
// schemes (see Assemble_PastSteps): the terms without time derivative and the
// Dt terms, if they have a weight at the time step
static bool Is_PastStepTerm(int TypeTimeDerivative)
{
  return (TypeTimeDerivative == NODT_ && Run.PastStepWeight) ||
         (TypeTimeDerivative == DT_ && Run.PastStepDtWeight);
}

// Whether a term has a time derivative, which marks the row of its equation
// (see Run.MarkDtRows)
static bool Is_DtTerm(int TypeTimeDerivative)
{
  switch(TypeTimeDerivative) {
  case DT_:
  case DTDOF_:
  case DTDT_:
  case DTDTDOF_:
  case DTDOFJACNL_: return true;
  default: return false;
  }
}

// Whether a term of a block of GenerateOnly has solutions of past time steps
// in its right-hand side, which are assembled alone at each time step (see
// Run.BlockPastSolutions): the terms with a time derivative of their Dof, and
// the terms without time derivative with the midpoint rule
bool Is_BlockPastSolutionsTerm(int TypeTimeDerivative)
{
  switch(TypeTimeDerivative) {
  case DT_:
  case DTDOF_:
  case DTDT_:
  case DTDTDOF_: return true;
  case NODT_: return Run.Midpoint;
  default: return false;
  }
}

// Whether a term is evaluated at the time step itself with the generalised
// midpoint rule (see MidpointRule): the terms that the scheme does not weight
// and the Dt terms
static bool Is_AtTimeStepTerm(int TypeTimeDerivative)
{ return TypeTimeDerivative == NEVERDT_ || TypeTimeDerivative == DT_; }

static void Treatment_LocalTerm(struct Element *Element,
                                struct EquationTerm *EquationTerm_P,
                                struct QuantityStorage *QuantityStorage_P0,
                                struct DefineQuantity *DefineQuantity_P0,
                                struct Formulation *Formulation_P)
{
  // the terms of a block with a role are only assembled with the local
  // matrices of the subdomains, and with GenerateOnly, the terms of the blocks
  // that are kept are skipped, before their Dofs are searched. At the past
  // time steps of the theta and Newmark schemes, only the terms without time
  // derivative and the Dt terms are assembled, those of all the blocks; and the
  // solutions of the past time steps of the terms of the blocks of
  // GenerateOnly, alone; and before a time step, the terms with a time
  // derivative of all the blocks only mark the rows of their equations (see
  // Assemble_PastSteps)
  if(Run.Status == STATUS_CAL) {
    int k = Get_MatrixIndex(EquationTerm_P);
    if(k && Dof_GetBlockRoles(Current.DofData, k) &&
       !LinAlg_AssemblesSubdomainMatrix())
      return;
    if(Run.PastStep || Run.BlockPastSolutions == 2) {
      const bool kept = k >= 1 && k <= 3 && Current.DofData->Flag_Only &&
                        Current.DofData->Flag_InitOnly[k - 1];
      if(kept ? Run.SkipKeptBlocks : Run.KeptBlocksOnly) return;
    }
    if(Run.MarkDtRows) {
      // (the terms of all the blocks)
      if(!Is_DtTerm(EquationTerm_P->Case.LocalTerm.Term.TypeTimeDerivative))
        return;
    }
    else if(Run.BlockPastSolutions == 2) {
      if(!k || Dof_GetBlockRoles(Current.DofData, k) ||
         !Current.DofData->Flag_InitOnly[k - 1] ||
         !Is_BlockPastSolutionsTerm(
           EquationTerm_P->Case.LocalTerm.Term.TypeTimeDerivative))
        return;
    }
    else if(Run.PastStep) {
      if(!Is_PastStepTerm(
           EquationTerm_P->Case.LocalTerm.Term.TypeTimeDerivative))
        return;
    }
    else if(Current.DofData->Flag_Only) {
      if(List_ISearchSeq(Current.DofData->OnlyTheseMatrices, &k, fcmp_int) < 0)
        return;
    }
  }

  AtTimeStep atStep(
    Is_AtTimeStepTerm(EquationTerm_P->Case.LocalTerm.Term.TypeTimeDerivative));

  Current.IntegrationSupportIndex = EquationTerm_P->Case.LocalTerm.InIndex;

  if(EquationTerm_P->Case.LocalTerm.SubRegion >= 0) {
    struct Group *GroupSubRegion_P = (struct Group *)List_Pointer(
      Problem_S.Group, EquationTerm_P->Case.LocalTerm.SubRegion);
    if(List_Nbr(GroupSubRegion_P->InitialList) == 1) {
      List_Read(GroupSubRegion_P->InitialList, 0, &Current.SubRegion);
    }
    else {
      Message::Error("One region allowed in SubRegion");
      Current.SubRegion = -1;
    }
  }
  else
    Current.SubRegion = -1;

  std::vector<struct QuantityStorage *> QuantityStorageTrace;
  Get_DofOfElementForLocalTerm(Element, EquationTerm_P, QuantityStorage_P0,
                               DefineQuantity_P0, Formulation_P,
                               QuantityStorageTrace);

  switch(Run.Status) {
  case STATUS_PRE:
    if(Run.DefineAuxiliaryDofs)
      Pre_AuxiliaryDofsOfTerm(EquationTerm_P, QuantityStorage_P0);
    else
      Pre_TermOfFemEquation(Element, EquationTerm_P, QuantityStorage_P0);
    break;
  case STATUS_CAL:
    Cal_LocalTerm(Element, EquationTerm_P, QuantityStorage_P0,
                  QuantityStorageTrace);
    break;
  case STATUS_CST:
    Cst_TermOfFemEquation(Element, EquationTerm_P, QuantityStorage_P0);
    break;
  }
}

// Whether an element of the current mesh has a node on a region of a Link
// constraint (slave or reference), for any Link constraint of the problem
static bool IsElementOnLinkRegion(int i_Element)
{
  static struct GeoData *geo = NULL;
  static std::vector<char> onLink;
  int n = Geo_GetNbrGeoElements();
  if(geo != Current.GeoData || (int)onLink.size() != n) {
    geo = Current.GeoData;
    onLink.assign(n, 0);
    std::unordered_set<int> regions;
    std::unordered_set<long long> nodes;
    Geo_GetLinkRegions(regions);
    if(!regions.empty()) {
      for(int e = 0; e < n; e++) {
        struct Geo_Element *ge = Geo_GetGeoElement(e);
        if(regions.count(ge->Region))
          for(int k = 0; k < ge->NbrNodes; k++)
            nodes.insert(llabs(ge->NumNodes[k]));
      }
      for(int e = 0; e < n; e++) {
        struct Geo_Element *ge = Geo_GetGeoElement(e);
        for(int k = 0; k < ge->NbrNodes && !onLink[e]; k++)
          if(nodes.count(llabs(ge->NumNodes[k]))) onLink[e] = 1;
      }
    }
  }
  return onLink[i_Element];
}

// Whether the element contains an element of lower dimension (a surface, a
// line, a point) of the partition of the rank (see
// Geo_SendParts). The rank evaluates quantities on such an element, e.g. with
// Trace in the element on one side of a surface, and thus needs the Dofs of
// the elements that contain it, whoever has their partition.
static bool IsElementOfAnElementOfThisRank(int i_Element)
{
  static struct GeoData *geo = NULL;
  static std::vector<char> contains;
  int n = Geo_GetNbrGeoElements();
  if(geo != Current.GeoData || (int)contains.size() != n) {
    geo = Current.GeoData;
    contains.assign(n, 0);
    Geo_ForEachElementContaining(Current.GeoData, [&](int lower, int top) {
      if(Dof_IsPartitionOfThisRank(Geo_GetGeoElement(lower)->Partition))
        contains[top] = 1;
      return true;
    });
  }
  return contains[i_Element];
}

// Whether the element is in the subdomain of the rank, with the overlap of the
// mesh partitions, without being in its partition: an element of the overlap
// of its partition, or an element of lower dimension in an element of the
// subdomain (e.g. on a boundary in the overlap, or in the partition but in
// another one).
static bool IsElementInSubdomainOnly(int i_Element)
{
  static struct GeoData *geo = NULL;
  static std::vector<char> in;
  if(!Current.GeoData->Overlap) return false;
  int n = Geo_GetNbrGeoElements();
  if(geo != Current.GeoData || (int)in.size() != n) {
    geo = Current.GeoData;
    in.assign(n, 0);
    auto own = [](int e) {
      return Dof_IsPartitionOfThisRank(Geo_GetGeoElement(e)->Partition);
    };
    for(int e = 0; e < n; e++)
      if(Geo_IsElementInOverlapOfThisRank(e)) in[e] = 1;
    Geo_ForEachElementContaining(Current.GeoData, [&](int lower, int top) {
      if(!own(lower) && (own(top) || Geo_IsElementInOverlapOfThisRank(top)))
        in[lower] = 1;
      return true;
    });
  }
  return in[i_Element];
}

// Whether this rank treats an element. In parallel each element is assembled
// by one rank, the one of its partition, which adds all its contributions
// (see Dof_IsPartitionOfThisRank). With rank-local Dofs this applies to all
// the passes: the rank of the partition of an element is the only one to have
// all its Dofs (rank 0 has them all and updates the constraints of all the
// Dofs).
//
// The elements that touch the regions of the Link constraints are the
// exception: all the ranks define their Dofs and update their constraints (not
// their matrices), since a Dof of one rank can be linked to a Dof anywhere on
// these regions. So do the elements that contain an element of lower dimension
// of the partition of the rank, and the other elements of its subdomain, with
// the overlap of the mesh partitions (see Dof_SetSubdomainElement).
static bool IsElementOfThisRank(int i_Element)
{
  const bool localDofs = Dof_UseLocalDofs();
  if(localDofs && Run.Status == STATUS_CST && !Dof_HasOnlyOwnDofs())
    return true;
  if(Dof_IsPartitionOfThisRank(Geo_GetGeoElement(i_Element)->Partition))
    return true;
  return localDofs && Run.Status != STATUS_CAL &&
         (IsElementOnLinkRegion(i_Element) ||
          IsElementOfAnElementOfThisRank(i_Element) ||
          IsElementInSubdomainOnly(i_Element));
}

// The matrices of GenerateSeparate are created when a first term is assembled
// in them (see Cal_InitSeparate). In parallel all the ranks must create the
// same ones, in the same order, but each one only assembles its own elements:
// the matrices of the terms that have an element in their support are thus
// created here, which only depends on the mesh.
static void Init_SeparateMatricesOfAllRanks(struct Formulation *Formulation_P)
{
  int Nbr_Element = Geo_GetNbrGeoElements();
  std::unordered_set<int> regions;
  for(int i_Element = 0; i_Element < Nbr_Element; i_Element++) {
    int region = Geo_GetGeoElement(i_Element)->Region;
    if(!Run.GenerateGroup ||
       List_Search(Run.GenerateGroup->InitialList, &region, fcmp_int))
      regions.insert(region);
  }
  if(Geo_IsDistributed(Current.GeoData)) {
    // each rank only has a part of the mesh: take the regions of all of them
    std::vector<int> all(regions.begin(), regions.end());
    Message::Gather(all, true);
    regions.insert(all.begin(), all.end());
  }
  for(int i_EquTerm = 0; i_EquTerm < List_Nbr(Formulation_P->Equation);
      i_EquTerm++) {
    struct EquationTerm *EquationTerm_P =
      (struct EquationTerm *)List_Pointer(Formulation_P->Equation, i_EquTerm);
    if(EquationTerm_P->Type != GALERKIN) continue;
    struct Group *GroupIn_P = (struct Group *)List_Pointer(
      Problem_S.Group, EquationTerm_P->Case.LocalTerm.InIndex);
    bool used = (GroupIn_P->Type == ELEMENTLIST);
    for(int i = 0; !used && i < List_Nbr(GroupIn_P->InitialList); i++)
      used = regions.count(*(int *)List_Pointer(GroupIn_P->InitialList, i));
    int k = Cal_GetSeparateIndex(
      EquationTerm_P->Case.LocalTerm.Term.TypeTimeDerivative);
    if(used && k) Cal_InitSeparate(k);
  }
}

// Instead of looping over all the equation terms for all the elements, the
// terms that are relevant for an element (those that have the element in their
// support) are determined once, and kept in the formulation for the next
// assemblies. Two sets of terms are considered:
//
// 1. those whose support is a list of regions: the indices of the terms of
//    each region are kept in RegionToEquationTermIDs;
// 2. those whose support is a list of elements (ELEMENTLIST): their indices
//    are kept in ElementListEquationTermIDs, and the support is tested for
//    each element.
//
// This is particularly efficient for degenerate cases, such as when there are
// more equation terms than elements (which happens e.g. with thin shell
// formulations).
static void Init_TermsOfElements(struct Formulation *Formulation_P)
{
  // the topology of the mesh of a moving band changes: start again at each
  // generation of the system
  if(Current.GeoData->HasMovingBand &&
     Formulation_P->RegionToEquationTermIDsIsInit) {
    delete Formulation_P->RegionToEquationTermIDs;
    Formulation_P->RegionToEquationTermIDsIsInit = 0;
    Formulation_P->ElementListEquationTermIDs.clear();
    Formulation_P->ElementListEquationTermIDsIsInit = 0;
  }

  if(Formulation_P->RegionToEquationTermIDsIsInit == 0) {
    Formulation_P->RegionToEquationTermIDs =
      new std::unordered_map<int, std::vector<int> >();
    Formulation_P->RegionToEquationTermIDsIsInit = 1;
  }

  // the terms on a list of elements do not depend on the region
  if(Formulation_P->ElementListEquationTermIDsIsInit == 0) {
    Formulation_P->ElementListEquationTermIDsIsInit = 1;
    for(int i_EquTerm = 0; i_EquTerm < List_Nbr(Formulation_P->Equation);
        i_EquTerm++) {
      struct EquationTerm *EquationTerm_P =
        (struct EquationTerm *)List_Pointer(Formulation_P->Equation, i_EquTerm);
      if(EquationTerm_P->Type != GALERKIN) continue;
      struct Group *GroupIn_P = (struct Group *)List_Pointer(
        Problem_S.Group, EquationTerm_P->Case.LocalTerm.InIndex);
      if(GroupIn_P->Type == ELEMENTLIST)
        Formulation_P->ElementListEquationTermIDs.push_back(i_EquTerm);
    }
  }
}

// The terms of a region are searched when its first element is met (and not
// once for all the regions: an assembly can be limited to a group)
static const std::vector<int> &
Get_TermsOfRegion(struct Formulation *Formulation_P, int Region)
{
  auto it = Formulation_P->RegionToEquationTermIDs->find(Region);
  if(it == Formulation_P->RegionToEquationTermIDs->end()) {
    it = Formulation_P->RegionToEquationTermIDs
           ->insert({Region, std::vector<int>()})
           .first;
    for(int i_EquTerm = 0; i_EquTerm < List_Nbr(Formulation_P->Equation);
        i_EquTerm++) {
      struct EquationTerm *EquationTerm_P =
        (struct EquationTerm *)List_Pointer(Formulation_P->Equation, i_EquTerm);
      if(EquationTerm_P->Type != GALERKIN) continue;
      struct Group *GroupIn_P = (struct Group *)List_Pointer(
        Problem_S.Group, EquationTerm_P->Case.LocalTerm.InIndex);
      // (the terms on the overlap of the subdomains and on its boundary are
      // not on all the elements of their regions, see Treatment_SubdomainTerms)
      if(GroupIn_P->Type != ELEMENTLIST && GroupIn_P->FunctionType != OVERLAP &&
         GroupIn_P->FunctionType != SUBDOMAINBOUNDARY &&
         List_Nbr(GroupIn_P->InitialList) &&
         List_Search(GroupIn_P->InitialList, &Region, fcmp_int))
        it->second.push_back(i_EquTerm);
    }
  }
  return it->second;
}

// The local terms on Overlap or SubdomainBoundary groups (FunctionType) that
// have the region in their support. For an element of the boundary of the
// subdomain, Parts is the part of the boundary that it is on, with the other
// part for an end of a part (see Geo_GetPartsOfSubdomainBoundaryOfThisRank):
// the group is on the same ones, or on the whole boundary, which does not have
// the ends of its parts.
static void Get_SubdomainTermsOfRegion(struct Formulation *Formulation_P,
                                       int FunctionType, int Region, int Parts,
                                       std::vector<int> &terms)
{
  terms.clear();
  for(int i = 0; i < List_Nbr(Formulation_P->Equation); i++) {
    struct EquationTerm *EquationTerm_P =
      (struct EquationTerm *)List_Pointer(Formulation_P->Equation, i);
    if(EquationTerm_P->Type != GALERKIN) continue;
    struct Group *GroupIn_P = (struct Group *)List_Pointer(
      Problem_S.Group, EquationTerm_P->Case.LocalTerm.InIndex);
    if(GroupIn_P->FunctionType != FunctionType ||
       !List_Search(GroupIn_P->InitialList, &Region, fcmp_int))
      continue;
    if(FunctionType == SUBDOMAINBOUNDARY) {
      const bool endOfPart = (Parts >= 8);
      if(GroupIn_P->BoundaryParts ? (GroupIn_P->BoundaryParts != Parts) :
                                    endOfPart)
        continue;
    }
    terms.push_back(i);
  }
}

static void Set_Element(struct Element *Element, struct Geo_Element *GeoElement)
{
  Element->GeoElement = GeoElement;
  Element->Num = GeoElement->Num;
  Element->Type = GeoElement->Type;
  Element->Region = Current.Region = GeoElement->Region;
}

// The terms that are only in the local matrix of the subdomain of the rank
// (see LinAlg_StartSubdomainMatrix), not in the system:
//
//  - the terms of the system on the elements of its subdomain that it does not
//    assemble, i.e. of the overlap of its partition;
//  - the terms on the Overlap groups, on the same elements: they change the
//    operator in the overlap (e.g. into that of a perfectly matched layer);
//  - the terms on the SubdomainBoundary groups, on the boundary of the
//    subdomain (see Geo_GetSubdomainBoundaryOfThisRank): its transmission
//    conditions.
//
// The terms on the groups are kept apart (LinAlg_SubdomainTransmissionTerms):
// without them the matrix is the Neumann matrix of the subdomain. For the
// substructured solver, the unknowns of the subdomain are those of its
// partition: all these terms make the transmission condition of its interface
// with the rank that has the element (or the one next to the boundary).
//
// The first generation that needs the local matrix treats them twice, first to
// define the unknowns of these terms that are not in the subdomain
// (Run.DefineAuxiliaryDofs, see DofData.AuxiliaryDofs).
static void Treatment_SubdomainTerms(struct Formulation *Formulation_P,
                                     struct QuantityStorage *QuantityStorage_P0)
{
  struct EquationTerm *EquationTerm_P0 =
    (struct EquationTerm *)List_Pointer(Formulation_P->Equation, 0);
  struct DefineQuantity *DefineQuantity_P0 =
    (struct DefineQuantity *)List_Pointer(Formulation_P->DefineQuantity, 0);
  struct Element Element;
  Get_InitDofOfElement(&Element);
  std::vector<int> terms;

  Run.AddAllRows = true;
  LinAlg_SubdomainMatrixOnly(true);

  for(int i_Element : Geo_GetElementOrder()) {
    struct Geo_Element *ge = Geo_GetGeoElement(i_Element);
    if(!IsElementInSubdomainOnly(i_Element) ||
       Dof_IsPartitionOfThisRank(ge->Partition))
      continue;
    const int neighbor =
      Opt.Substructured ? Geo_RankOfPartition(ge->Partition) : -1;
    Set_Element(&Element, ge);
    Dof_SearchAuxiliaryDofs(true, neighbor, false);
    LinAlg_StartElementCache();

    // the terms of the system (whose Dofs are those of the subdomain, except
    // for the substructured solver)
    if(!Run.DefineAuxiliaryDofs || Opt.Substructured) {
      LinAlg_SubdomainTransmissionTerms(Opt.Substructured, neighbor);
      for(int i : Get_TermsOfRegion(Formulation_P, Element.Region))
        Treatment_LocalTerm(&Element, EquationTerm_P0 + i, QuantityStorage_P0,
                            DefineQuantity_P0, Formulation_P);
      for(int i : Formulation_P->ElementListEquationTermIDs) {
        struct Group *GroupIn_P = (struct Group *)List_Pointer(
          Problem_S.Group, (EquationTerm_P0 + i)->Case.LocalTerm.InIndex);
        if(Check_IsEntityInExtendedGroup(GroupIn_P, Element.Num, 0))
          Treatment_LocalTerm(&Element, EquationTerm_P0 + i, QuantityStorage_P0,
                              DefineQuantity_P0, Formulation_P);
      }
      Dof_FlushElementaryMatrix();
    }

    LinAlg_SubdomainTransmissionTerms(true, neighbor);
    Get_SubdomainTermsOfRegion(Formulation_P, OVERLAP, Element.Region, 0,
                               terms);
    for(int i : terms)
      Treatment_LocalTerm(&Element, EquationTerm_P0 + i, QuantityStorage_P0,
                          DefineQuantity_P0, Formulation_P);
    Dof_FlushElementaryMatrix();
    LinAlg_FlushElementCache();
    if(Message::GetErrorCount()) break;
  }

  const std::vector<struct Geo_Element *> &boundary =
    Geo_GetSubdomainBoundaryOfThisRank();
  const std::vector<int> &neighbors =
    Geo_GetNeighborsOfSubdomainBoundaryOfThisRank();
  const std::vector<int> &parts = Geo_GetPartsOfSubdomainBoundaryOfThisRank();
  for(std::size_t b = 0; b < boundary.size(); b++) {
    const int neighbor =
      Opt.Substructured ? Geo_RankOfPartition(neighbors[b]) : -1;
    Set_Element(&Element, boundary[b]);
    // (the ends follow the elements of the boundary, which have one more
    // dimension)
    const bool end = Geo_GetDimOfElement(boundary[b]->Type) <
                     Geo_GetDimOfElement(boundary[0]->Type);
    Dof_SearchAuxiliaryDofs(true, neighbor, end);
    LinAlg_SubdomainTransmissionTerms(true, neighbor);
    LinAlg_StartElementCache();
    Get_SubdomainTermsOfRegion(Formulation_P, SUBDOMAINBOUNDARY, Element.Region,
                               parts[b], terms);
    for(int i : terms)
      Treatment_LocalTerm(&Element, EquationTerm_P0 + i, QuantityStorage_P0,
                          DefineQuantity_P0, Formulation_P);
    Dof_FlushElementaryMatrix();
    LinAlg_FlushElementCache();
    if(Message::GetErrorCount()) break;
  }

  Dof_SearchAuxiliaryDofs(false, -1, false);
  LinAlg_SubdomainTransmissionTerms(false, -1);
  LinAlg_SubdomainMatrixOnly(false);
  Run.AddAllRows = false;
}

// The loop on the elements: the local terms that have the element in their
// support are treated
static void Treatment_LocalTerms(struct Formulation *Formulation_P,
                                 struct QuantityStorage *QuantityStorage_P0)
{
  int Nbr_Element = Geo_GetNbrGeoElements();
  int Nbr_EquationTerm = List_Nbr(Formulation_P->Equation);
  struct EquationTerm *EquationTerm_P0 =
    (struct EquationTerm *)List_Pointer(Formulation_P->Equation, 0);
  struct DefineQuantity *DefineQuantity_P0 =
    (struct DefineQuantity *)List_Pointer(Formulation_P->DefineQuantity, 0);

  const bool parallelAssembly = Run.Status == STATUS_CAL &&
                                Message::GetCommSize() > 1 &&
                                Message::GetIsCommWorld();
  const bool oneRankPerElement = Dof_UseLocalDofs() || parallelAssembly;

  if(parallelAssembly && Run.TypeAssembly == ASSEMBLY_SEPARATE)
    Init_SeparateMatricesOfAllRanks(Formulation_P);

  const bool subdomains = Run.Status == STATUS_PRE && Opt.MeshSubdomains &&
                          Message::GetCommSize() > 1 &&
                          Message::GetIsCommWorld();
  if(subdomains) Current.DofData->HasSubdomain = true;
  Init_TermsOfElements(Formulation_P);

  struct Element Element;
  Get_InitDofOfElement(&Element);

  auto treatTerm = [&](int i_EquTerm) {
    if(Message::GetVerbosity() == 10)
      printf("==> Element #%lld, EquationTerm #%d/%d\n", Element.Num,
             i_EquTerm + 1, Nbr_EquationTerm);
    Treatment_LocalTerm(&Element, EquationTerm_P0 + i_EquTerm,
                        QuantityStorage_P0, DefineQuantity_P0, Formulation_P);
  };

  Message::ResetProgressMeter();

  // The assembly visits the elements by increasing node numbers, so that
  // successive elements add to the same rows of the matrix (see
  // Geo_GetElementOrder). The other passes keep the order of the mesh, in
  // which the pre-processing mostly creates the Dofs in the order of their
  // numbers.
  const std::vector<int> *order =
    (Run.Status == STATUS_CAL) ? &Geo_GetElementOrder() : nullptr;

  for(int i_Order = 0; i_Order < Nbr_Element; i_Order++) {
    const int i_Element = order ? (*order)[i_Order] : i_Order;
    Element.GeoElement = Geo_GetGeoElement(i_Element);
    Element.Num = Element.GeoElement->Num;
    Element.Type = Element.GeoElement->Type;
    Element.Region = Element.GeoElement->Region;

    // an assembly limited to a group of regions (but for the terms of the
    // blocks of GenerateOnly at the past time steps, see Assemble_PastSteps)
    Run.KeptBlocksOnly = 0;
    if(Run.GenerateGroup &&
       !List_Search(Run.GenerateGroup->InitialList, &Element.Region,
                    fcmp_int)) {
      if(!Current.DofData->Flag_Only || Run.SkipKeptBlocks ||
         !(Run.PastStep || Run.BlockPastSolutions == 2))
        continue;
      Run.KeptBlocksOnly = 1;
    }
    if(Run.ExcludeGroup &&
       List_Search(Run.ExcludeGroup->InitialList, &Element.Region, fcmp_int))
      continue;

    Current.Region = Element.Region;

    // (before the test of the rank: all the ranks keep the terms of all the
    // regions)
    const std::vector<int> &termsOfRegion =
      Get_TermsOfRegion(Formulation_P, Element.Region);

    if(oneRankPerElement) {
      if(!IsElementOfThisRank(i_Element)) continue;
      Run.AddAllRows = true;
    }

    // the Dofs of the subdomain of the rank (see Dof_GetSubdomainEquations),
    // those of its partition for the substructured solver
    if(subdomains)
      Dof_SetSubdomainElement(
        Dof_IsPartitionOfThisRank(Element.GeoElement->Partition) ||
        (!Opt.Substructured && IsElementInSubdomainOnly(i_Element)));

    // the entries added to the vectors by the terms of this element are
    // accumulated, and inserted together after the last term; so are the
    // elementary matrices with the same equations and Dofs
    LinAlg_StartElementCache();

    // the terms on the region of the element
    for(int i_EquTerm : termsOfRegion) treatTerm(i_EquTerm);

    // the terms on a list of elements that contains the element
    for(int i_EquTerm : Formulation_P->ElementListEquationTermIDs) {
      struct Group *GroupIn_P = (struct Group *)List_Pointer(
        Problem_S.Group, (EquationTerm_P0 + i_EquTerm)->Case.LocalTerm.InIndex);
      if(Check_IsEntityInExtendedGroup(GroupIn_P, Element.Num, 0))
        treatTerm(i_EquTerm);
    }

    Dof_FlushElementaryMatrix();
    LinAlg_FlushElementCache();

    Message::ProgressMeter(
      i_Order + 1, Nbr_Element,
      (Run.Status == STATUS_PRE) ? "Pre-processing" : "Processing (Generate)");
    if(Message::GetErrorCount()) break;
  }

  Run.KeptBlocksOnly = 0;
  Run.AddAllRows = false;
  Dof_SetSubdomainElement(false);

  if(Run.Status == STATUS_CAL && LinAlg_AssemblesSubdomainMatrix())
    Treatment_SubdomainTerms(Formulation_P, QuantityStorage_P0);
}

// 3. Global terms

// Treats a global term for a region (Num_Region, of the equation) and the
// region of its Dof (Num_Region_Dof: the same one, or another one for a
// mutual term)
static void Treatment_GlobalTerm(struct Formulation *Formulation_P,
                                 struct EquationTerm *EquationTerm_P,
                                 int Num_Region, int Num_Region_Dof,
                                 struct QuantityStorage *QuantityStorage_P0,
                                 struct QuantityStorage *QuantityStorageNoDof_P,
                                 struct Dof *DofForNoDof_P)
{
  struct DefineQuantity *DefineQuantity_P0 =
    (struct DefineQuantity *)List_Pointer(Formulation_P->DefineQuantity, 0);
  // the QuantityStorage of the equation when its region is not that of the Dof
  struct QuantityStorage QuantityStorage_GlobalEqu_S;

  Current.SubRegion = Num_Region_Dof; // used in double-piece-wise Function

  // the basis functions of the quantities of the term (test and shape
  // functions)
  for(int i = 0; i < EquationTerm_P->Case.GlobalTerm.Term.NbrQuantityIndex;
      i++) {
    int Index_DefineQuantity =
      EquationTerm_P->Case.GlobalTerm.Term.QuantityIndexTable[i];
    struct DefineQuantity *DefineQuantity_P =
      DefineQuantity_P0 + Index_DefineQuantity;
    struct QuantityStorage *QuantityStorage_P =
      QuantityStorage_P0 + Index_DefineQuantity;

    if(DefineQuantity_P->Type != GLOBALQUANTITY) {
      Message::Error("Bad kind of Quantity in Formulation '%s'",
                     Formulation_P->Name);
      continue;
    }

    struct GlobalQuantity *GlobalQuantity_P =
      (struct GlobalQuantity *)List_Pointer(
        QuantityStorage_P->FunctionSpace->GlobalQuantity,
        *(int *)List_Pointer(DefineQuantity_P->IndexInFunctionSpace, 0));

    // Only one Function space analysis
    if(QuantityStorage_P->BasisFunctionsFor != Num_Region_Dof) {
      QuantityStorage_P->BasisFunctionsFor = Num_Region_Dof;
      Get_DofOfRegion(Num_Region_Dof, GlobalQuantity_P,
                      QuantityStorage_P->FunctionSpace, QuantityStorage_P);
    }

    // Particular QuantityStorage for Equ
    if(Num_Region != Num_Region_Dof &&
       Index_DefineQuantity ==
         EquationTerm_P->Case.GlobalTerm.Term.DefineQuantityIndexEqu)
      Get_DofOfRegion(Num_Region, GlobalQuantity_P,
                      QuantityStorage_P->FunctionSpace,
                      &QuantityStorage_GlobalEqu_S);
  }

  // QuantityStorage for Equ and Dof (can differ for SubType Mutual)
  struct FemGlobalTermActive *Active_P = EquationTerm_P->Case.GlobalTerm.Active;
  Active_P->QuantityStorageEqu_P =
    (Num_Region == Num_Region_Dof) ?
      QuantityStorage_P0 +
        EquationTerm_P->Case.GlobalTerm.Term.DefineQuantityIndexEqu :
      &QuantityStorage_GlobalEqu_S;
  Active_P->flag_Dof =
    (EquationTerm_P->Case.GlobalTerm.Term.DefineQuantityIndexDof >= 0);
  Active_P->QuantityStorageDof_P =
    (Active_P->flag_Dof) ?
      QuantityStorage_P0 +
        EquationTerm_P->Case.GlobalTerm.Term.DefineQuantityIndexDof :
      NULL;

  switch(Run.Status) {
  case STATUS_PRE: Pre_GlobalTermOfFemEquation(EquationTerm_P); break;
  case STATUS_CAL:
    Cal_GlobalTermOfFemEquation(EquationTerm_P, QuantityStorage_P0,
                                QuantityStorageNoDof_P, DofForNoDof_P);
    break;
  case STATUS_CST: Cst_GlobalTermOfFemEquation(EquationTerm_P); break;
  }
}

// The loop on the global terms, and on the regions of their support
static void Treatment_GlobalTerms(
  struct Formulation *Formulation_P, struct QuantityStorage *QuantityStorage_P0,
  struct QuantityStorage *QuantityStorageNoDof_P, struct Dof *DofForNoDof_P)
{
  struct FemGlobalTermActive FemGlobalTermActive_S;

  for(int i_EquTerm = 0; i_EquTerm < List_Nbr(Formulation_P->Equation);
      i_EquTerm++) {
    struct EquationTerm *EquationTerm_P =
      (struct EquationTerm *)List_Pointer(Formulation_P->Equation, i_EquTerm);
    if(EquationTerm_P->Type != GLOBALTERM) continue;
    // (see Treatment_LocalTerm; the global terms are not in the blocks of
    // GenerateOnly)
    if(Run.BlockPastSolutions == 2) continue;
    if(Run.MarkDtRows &&
       !Is_DtTerm(EquationTerm_P->Case.GlobalTerm.Term.TypeTimeDerivative))
      continue;
    if(Run.PastStep &&
       !Is_PastStepTerm(
         EquationTerm_P->Case.GlobalTerm.Term.TypeTimeDerivative))
      continue;
    AtTimeStep atStep(Is_AtTimeStepTerm(
      EquationTerm_P->Case.GlobalTerm.Term.TypeTimeDerivative));

    EquationTerm_P->Case.GlobalTerm.Active = &FemGlobalTermActive_S;

    List_T *InitialListInIndex_L =
      ((struct Group *)List_Pointer(Problem_S.Group,
                                    EquationTerm_P->Case.GlobalTerm.InIndex))
        ->InitialList;
    List_Sort(InitialListInIndex_L, fcmp_int);
    int Nbr_Region = List_Nbr(InitialListInIndex_L);

    for(int i_Region = 0; i_Region < Nbr_Region; i_Region++) {
      int Num_Region;
      List_Read(InitialListInIndex_L, i_Region, &Num_Region);
      Current.Region = Num_Region;

      // the regions of the Dof: the region itself (Self), the other regions
      // (Mutual, which needs a double-piece-wise Function fct[r1,r2]), or all
      // the regions (SelfAndMutual)
      int SubType = EquationTerm_P->Case.GlobalTerm.SubType;
      if(SubType != EQ_ST_SELF && SubType != EQ_ST_MUTUAL &&
         SubType != EQ_ST_SELFANDMUTUAL)
        continue;
      for(int i_Region_Dof = 0; i_Region_Dof < Nbr_Region; i_Region_Dof++) {
        if(SubType == EQ_ST_SELF && i_Region_Dof != i_Region) continue;
        if(SubType == EQ_ST_MUTUAL && i_Region_Dof == i_Region) continue;
        int Num_Region_Dof;
        List_Read(InitialListInIndex_L, i_Region_Dof, &Num_Region_Dof);
        Treatment_GlobalTerm(Formulation_P, EquationTerm_P, Num_Region,
                             Num_Region_Dof, QuantityStorage_P0,
                             QuantityStorageNoDof_P, DofForNoDof_P);
      }
    }
  }
}

// 4. Global equations

static void
Treatment_GlobalEquations(struct Formulation *Formulation_P,
                          struct QuantityStorage *QuantityStorage_P0)
{
  struct DefineQuantity *DefineQuantity_P0 =
    (struct DefineQuantity *)List_Pointer(Formulation_P->DefineQuantity, 0);

  for(int i_EquTerm = 0; i_EquTerm < List_Nbr(Formulation_P->Equation);
      i_EquTerm++) {
    struct EquationTerm *EquationTerm_P =
      (struct EquationTerm *)List_Pointer(Formulation_P->Equation, i_EquTerm);
    // (the equations of a circuit are algebraic: they have no past time
    // steps, see Assemble_PastSteps)
    if(EquationTerm_P->Type != GLOBALEQUATION ||
       EquationTerm_P->Case.GlobalEquation.ConstraintIndex < 0 ||
       Run.PastStep || Run.BlockPastSolutions == 2 || Run.MarkDtRows)
      continue;
    switch(Run.Status) {
    case STATUS_PRE:
      Pre_FemGlobalEquation(EquationTerm_P, DefineQuantity_P0,
                            QuantityStorage_P0);
      break;
    case STATUS_CAL:
      Cal_FemGlobalEquation(EquationTerm_P, DefineQuantity_P0,
                            QuantityStorage_P0);
      break;
    }
  }
}

// The phases, one after the other

void Treatment_FemFormulation(struct Formulation *Formulation_P)
{
  int Nbr_EquationTerm = List_Nbr(Formulation_P->Equation);
  if(!Nbr_EquationTerm) {
    Message::Error("No equation in Formulation '%s'", Formulation_P->Name);
    return;
  }
  if(!List_Nbr(Formulation_P->DefineQuantity)) {
    Message::Error("No Quantity in Formulation '%s'", Formulation_P->Name);
    return;
  }

  // with rank-local Dofs the messages of the element loop (e.g. the addition
  // of a pre-resolution) are only printed by the ranks having the relevant
  // elements
  MessageLocalCpu localCpu(Dof_UseLocalDofs());

  // (what is kept for the integral quantities: in this operation only)
  IntegralQuantitiesScope integralQuantities;

  // the QuantityStorage and the Dof of the terms without Dof (the terms of
  // the right-hand side), which the terms point to during the treatment
  struct QuantityStorage QuantityStorageNoDof_S;
  struct Dof DofForNoDof_P[NBR_MAX_HARMONIC];

  List_T *QuantityStorage_L =
    Init_QuantityStorage(Formulation_P, &QuantityStorageNoDof_S);
  struct QuantityStorage *QuantityStorage_P0 =
    (struct QuantityStorage *)List_Pointer(QuantityStorage_L, 0);

  List_T *FemLocalTermActive_L =
    List_Create(Nbr_EquationTerm, 1, sizeof(struct FemLocalTermActive));
  Init_EquationTerms(Formulation_P, QuantityStorage_P0, &QuantityStorageNoDof_S,
                     DofForNoDof_P, FemLocalTermActive_L);

  if(Run.DefineAuxiliaryDofs) {
    Init_TermsOfElements(Formulation_P);
    Treatment_SubdomainTerms(Formulation_P, QuantityStorage_P0);
    List_Delete(FemLocalTermActive_L);
    Free_QuantityStorage(QuantityStorage_L);
    return;
  }

  Treatment_LocalTerms(Formulation_P, QuantityStorage_P0);

  // (the assembly of the moving band of a multi-harmonic system only has
  // local terms)
  if(!Run.MHMovingMatrix) {
    Treatment_GlobalTerms(Formulation_P, QuantityStorage_P0,
                          &QuantityStorageNoDof_S, DofForNoDof_P);
    Treatment_GlobalEquations(Formulation_P, QuantityStorage_P0);
  }

  List_Delete(FemLocalTermActive_L);
  Free_QuantityStorage(QuantityStorage_L);
  if(!Run.MHMovingMatrix) Cal_EndGalerkinTermOfFemEquation();

  if(Run.Status == STATUS_CST) Cst_QuantitiesWithoutTerms(Formulation_P);
}

void Treatment_GlobalFormulation(struct Formulation *Formulation_P)
{ Message::Error("You should not be here!"); }

// Quantities whose function space belongs to no system
//
// A function space belongs to the systems in which it is the space of a Dof{}
// of a term (or of a NoDof{}). Two kinds of quantities of a formulation can
// have a function space that belongs to no system, once all the systems are
// pre-processed:
//
//  - a quantity that is the test function of terms without Dof{} only (e.g.
//    the right-hand side of a system that is not solved, like nodal forces):
//    its Dofs are defined by its terms, and its function space is given to the
//    system of the formulation;
//
//  - a quantity that appears in no term (e.g. a function fixed by its
//    constraints and only used in the post-processing, like the function
//    "gamma" of the eggshell method): the Dofs that its constraints fix are
//    defined in the system of the formulation (its other Dofs, which have no
//    equation, are not unknowns), and they are updated with the constraints.
//
// A quantity whose function space belongs to a system, e.g. a quantity of
// another system used in a coupled formulation, keeps the Dofs of that system.

// Whether the quantity of index iq is the test function of a local term
static bool Is_TestQuantity(struct Formulation *Formulation_P, int iq)
{
  for(int i = 0; i < List_Nbr(Formulation_P->Equation); i++) {
    struct EquationTerm *E =
      (struct EquationTerm *)List_Pointer(Formulation_P->Equation, i);
    if(E->Type == GALERKIN && E->Case.LocalTerm.Term.DefineQuantityIndexEqu == iq)
      return true;
  }
  return false;
}

// Whether the quantity of index iq appears in a term of the formulation
static bool Is_QuantityInTerms(struct Formulation *Formulation_P, int iq)
{
  for(int i = 0; i < List_Nbr(Formulation_P->Equation); i++) {
    struct EquationTerm *E =
      (struct EquationTerm *)List_Pointer(Formulation_P->Equation, i);
    int n = 0, *table = nullptr;
    switch(E->Type) {
    case GALERKIN:
      if(E->Case.LocalTerm.Term.DefineQuantityIndexEqu == iq ||
         E->Case.LocalTerm.Term.DefineQuantityIndexDof == iq ||
         E->Case.LocalTerm.Term.DefineQuantityIndexNoDof == iq)
        return true;
      n = E->Case.LocalTerm.Term.NbrQuantityIndex;
      table = E->Case.LocalTerm.Term.QuantityIndexTable;
      break;
    case GLOBALTERM:
      if(E->Case.GlobalTerm.Term.DefineQuantityIndexEqu == iq ||
         E->Case.GlobalTerm.Term.DefineQuantityIndexDof == iq ||
         E->Case.GlobalTerm.Term.DefineQuantityIndexNoDof == iq)
        return true;
      n = E->Case.GlobalTerm.Term.NbrQuantityIndex;
      table = E->Case.GlobalTerm.Term.QuantityIndexTable;
      break;
    case GLOBALEQUATION:
      for(int j = 0; j < List_Nbr(E->Case.GlobalEquation.GlobalEquationTerm);
          j++) {
        struct GlobalEquationTerm *G = (struct GlobalEquationTerm *)List_Pointer(
          E->Case.GlobalEquation.GlobalEquationTerm, j);
        if(G->DefineQuantityIndexNode == iq ||
           G->DefineQuantityIndexLoop == iq || G->DefineQuantityIndexEqu == iq)
          return true;
      }
      break;
    }
    for(int j = 0; j < n; j++)
      if(table[j] == iq) return true;
  }
  return false;
}

// The local quantities of the formulation without terms, given in the system
// of the formulation (not in another system)
static std::vector<struct DefineQuantity *>
Get_QuantitiesWithoutTerms(struct Formulation *Formulation_P)
{
  std::vector<struct DefineQuantity *> quantities;
  if(Formulation_P->Type != FEMEQUATION) return quantities;
  for(int iq = 0; iq < List_Nbr(Formulation_P->DefineQuantity); iq++) {
    struct DefineQuantity *Q =
      (struct DefineQuantity *)List_Pointer(Formulation_P->DefineQuantity, iq);
    if(Q->Type != LOCALQUANTITY || Q->DofDataIndex >= 0 ||
       Is_QuantityInTerms(Formulation_P, iq))
      continue;
    quantities.push_back(Q);
  }
  return quantities;
}

// Defines (pre-processing) or updates (UpdateConstraint) the Dofs fixed by
// the constraints of a quantity, on the elements of the current mesh: those
// given by Assign or AssignFromResolution (pass 0), then the links whose
// reference is defined (pass 1, until no new one is). A quantity without terms
// has no unknowns: Init gives none, nor a link to an unconstrained Dof. Returns
// the number of Dofs defined.
static int Treatment_ConstrainedDofsOfQuantity(struct DefineQuantity *Q,
                                               int pass = 0)
{
  int defined = 0;
  struct FunctionSpace *FS = (struct FunctionSpace *)List_Pointer(
    Problem_S.FunctionSpace, Q->FunctionSpaceIndex);
  struct QuantityStorage QS;
  QS.DefineQuantity = Q;
  QS.FunctionSpace = FS;
  QS.TypeQuantity = FS->Type;
  QS.BasisFunctionsFor = QS.DofsDefinedFor = QS.EquationsDefinedFor = 0;
  QS.NbrElementaryBasisFunction = 0;

  struct Element Element;
  Get_InitDofOfElement(&Element);
  for(int i = 0; i < Geo_GetNbrGeoElements(); i++) {
    if(Dof_UseLocalDofs() && !IsElementOfThisRank(i)) continue;
    Element.GeoElement = Geo_GetGeoElement(i);
    Element.Num = Element.GeoElement->Num;
    Element.Type = Element.GeoElement->Type;
    Element.Region = Current.Region = Element.GeoElement->Region;
    Get_DofOfElement(&Element, FS, &QS, Q->IndexInFunctionSpace);
    for(int k = 0; k < QS.NbrElementaryBasisFunction; k++) {
      struct QuantityStorageBasisFunction *BF = &QS.BasisFunction[k];
      bool exists = Dof_IsDefined(BF->CodeBasisFunction, BF->CodeEntity);
      if(Run.Status == STATUS_PRE) {
        bool link =
          (BF->Constraint == CST_LINK || BF->Constraint == CST_LINKCPLX);
        bool fixed = (BF->Constraint == ASSIGN ||
                      BF->Constraint == ASSIGNFROMRESOLUTION);
        if(exists || (pass == 0 && !fixed) ||
           (pass == 1 &&
            (!link || !Dof_IsDefined(BF->CodeBasisFunction,
                                     BF->CodeEntity_Link))))
          continue;
        // (see Pre_TermOfFemEquation)
        bool NonLocal = BF->BasisFunction && BF->BasisFunction->ExtendedSupport;
        Pre_DefineConstrainedDof(BF,
                                 NonLocal ? -1 : Element.GeoElement->Partition);
        defined++;
      }
      else if(exists)
        Cst_UpdateConstrainedDof(BF);
    }
  }
  QuantityStorage_Free(&QS);
  return defined;
}

void Pre_QuantitiesWithoutTerms(struct Formulation *Formulation_P,
                                std::vector<int> &SpacesOfSystems)
{
  // the test functions of terms without Dof{} only
  if(Formulation_P->Type == FEMEQUATION) {
    for(int iq = 0; iq < List_Nbr(Formulation_P->DefineQuantity); iq++) {
      struct DefineQuantity *Q = (struct DefineQuantity *)List_Pointer(
        Formulation_P->DefineQuantity, iq);
      if(Q->Type != LOCALQUANTITY || Q->DofDataIndex >= 0 ||
         std::find(SpacesOfSystems.begin(), SpacesOfSystems.end(),
                   Q->FunctionSpaceIndex) != SpacesOfSystems.end() ||
         !Is_TestQuantity(Formulation_P, iq))
        continue;
      Dof_AddFunctionSpaceIndex(Q->FunctionSpaceIndex);
      SpacesOfSystems.push_back(Q->FunctionSpaceIndex);
    }
  }
  // the quantities without terms
  for(struct DefineQuantity *Q : Get_QuantitiesWithoutTerms(Formulation_P)) {
    if(std::find(SpacesOfSystems.begin(), SpacesOfSystems.end(),
                 Q->FunctionSpaceIndex) != SpacesOfSystems.end())
      continue;
    Message::Info("Quantity '%s' of Formulation '%s' without terms: the Dofs "
                  "fixed by its constraints", Q->Name, Formulation_P->Name);
    Dof_AddFunctionSpaceIndex(Q->FunctionSpaceIndex);
    SpacesOfSystems.push_back(Q->FunctionSpaceIndex);
    Treatment_ConstrainedDofsOfQuantity(Q, 0);
    while(Treatment_ConstrainedDofsOfQuantity(Q, 1)) {}
  }
}

// (with UpdateConstraint: the quantities whose Dofs are in the current system,
// see Pre_QuantitiesWithoutTerms)
static void Cst_QuantitiesWithoutTerms(struct Formulation *Formulation_P)
{
  for(struct DefineQuantity *Q : Get_QuantitiesWithoutTerms(Formulation_P)) {
    if(Current.DofData->FunctionSpaceIndex &&
       List_Search(Current.DofData->FunctionSpaceIndex, &Q->FunctionSpaceIndex,
                   fcmp_int))
      Treatment_ConstrainedDofsOfQuantity(Q);
  }
}

void Treatment_Formulation(struct Formulation *Formulation_P)
{
  switch(Formulation_P->Type) {
  case FEMEQUATION: Treatment_FemFormulation(Formulation_P); break;

  case GLOBALEQUATION: Treatment_GlobalFormulation(Formulation_P); break;

  default:
    Message::Error("Unknown type for Formulation '%s'", Formulation_P->Name);
    break;
  }
}
