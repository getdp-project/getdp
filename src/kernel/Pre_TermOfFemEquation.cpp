// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include "ProData.h"
#include "DofData.h"
#include "Get_DofOfElement.h"
#include "Message.h"

void Pre_InitTermOfFemEquation(struct EquationTerm *EquationTerm_P,
                               struct QuantityStorage *QuantityStorage_P0)
{
  struct DefineQuantity *DefineQuantity_P;

  if(EquationTerm_P->Case.LocalTerm.Term.DefineQuantityIndexDof >= 0) {
    DefineQuantity_P =
      (QuantityStorage_P0 +
       EquationTerm_P->Case.LocalTerm.Term.DefineQuantityIndexDof)
        ->DefineQuantity;
    Dof_AddFunctionSpaceIndex(DefineQuantity_P->FunctionSpaceIndex);
  }

  if(EquationTerm_P->Case.LocalTerm.Term.DefineQuantityIndexNoDof >= 0) {
    DefineQuantity_P =
      (QuantityStorage_P0 +
       EquationTerm_P->Case.LocalTerm.Term.DefineQuantityIndexNoDof)
        ->DefineQuantity;
    Dof_AddFunctionSpaceIndex(DefineQuantity_P->FunctionSpaceIndex);
  }
}

// Pre_TermOfFemFormulation

// Defines the Dof of a basis function of a quantity, according to the
// constraint found for it (see Treatment_ConstraintForElement): an unknown, a
// fixed value (Assign), an initial value (Init), a value given by another
// resolution, or a link to another Dof. Partition is the mesh partition of the
// element for the Dofs that are (or become) unknowns, or -1 for the non-local
// ones (the Dofs of the global quantities, which have no owning partition:
// they are numbered after the Dofs of the partitions, see
// Dof_NumberUnknownDof). Without Unknowns the unconstrained Dofs are left
// alone: a Dof becomes an unknown through the equation that it gets from a
// test function, not by being used as a shape function.
static void Pre_DefineDof(struct QuantityStorageBasisFunction *BF,
                          int Partition, bool Unknowns)
{
  switch(BF->Constraint) {
  case NONE:
    if(Unknowns)
      Dof_DefineUnknownDof(BF->CodeBasisFunction, BF->CodeEntity,
                           Current.NbrHar, Partition);
    break;
  case ASSIGN:
    Dof_DefineAssignFixedDof(BF->CodeBasisFunction, BF->CodeEntity,
                             Current.NbrHar, BF->Value, BF->TimeFunctionIndex,
                             Partition);
    break;
  case INIT:
    Dof_DefineInitFixedDof(BF->CodeBasisFunction, BF->CodeEntity,
                           Current.NbrHar, BF->Value, BF->Value2, Partition);
    break;
  case ASSIGNFROMRESOLUTION:
    Dof_DefineAssignSolveDof(BF->CodeBasisFunction, BF->CodeEntity,
                             Current.NbrHar, BF->TimeFunctionIndex, Partition);
    break;
  case INITFROMRESOLUTION:
    Dof_DefineInitSolveDof(BF->CodeBasisFunction, BF->CodeEntity,
                           Current.NbrHar, Partition);
    break;
  case CST_LINK:
    Dof_DefineLinkDof(BF->CodeBasisFunction, BF->CodeEntity, Current.NbrHar,
                      BF->Value, BF->CodeEntity_Link);
    break;
  case CST_LINKCPLX:
    Dof_DefineLinkCplxDof(BF->CodeBasisFunction, BF->CodeEntity,
                          Current.NbrHar, BF->Value, BF->CodeEntity_Link);
    break;
  }
}

// Defines the Dof of a basis function only if a constraint gives it (see
// Pre_QuantitiesWithoutTerms): an unconstrained Dof, which has no equation, is
// not an unknown
void Pre_DefineConstrainedDof(struct QuantityStorageBasisFunction *BF,
                              int Partition)
{
  Pre_DefineDof(BF, Partition, false);
}

// Updates the value of the constraint of the Dof of a basis function (when the
// constraints are evaluated again, e.g. at a new time step): the fixed values
// (and the initial ones with Init) and the coefficients of the links
static void Cst_UpdateDof(struct QuantityStorageBasisFunction *BF, bool Init)
{
  switch(BF->Constraint) {
  case INIT:
    if(!Init) break;
    // (and as Assign)
  case ASSIGN:
    Dof_UpdateAssignFixedDof(BF->CodeBasisFunction, BF->CodeEntity,
                             Current.NbrHar, BF->Value, BF->Value2);
    break;
  case CST_LINK:
  case CST_LINKCPLX:
    Dof_UpdateLinkDof(BF->CodeBasisFunction, BF->CodeEntity, Current.NbrHar,
                      BF->Value, BF->CodeEntity_Link);
    break;
  }
}

void Cst_UpdateConstrainedDof(struct QuantityStorageBasisFunction *BF)
{
  Cst_UpdateDof(BF, true);
}

void Pre_TermOfFemEquation(struct Element *Element,
                           struct EquationTerm *EquationTerm_P,
                           struct QuantityStorage *QuantityStorage_P0)
{
  struct QuantityStorage *QuantityStorageEqu_P, *QuantityStorageDof_P;
  int i;

  QuantityStorageEqu_P =
    QuantityStorage_P0 +
    EquationTerm_P->Case.LocalTerm.Term.DefineQuantityIndexEqu;
  QuantityStorageDof_P =
    (EquationTerm_P->Case.LocalTerm.Term.DefineQuantityIndexDof >= 0) ?
      QuantityStorage_P0 +
        EquationTerm_P->Case.LocalTerm.Term.DefineQuantityIndexDof :
      NULL;

  if(QuantityStorageEqu_P->EquationsDefinedFor != Element->Num) {
    QuantityStorageEqu_P->EquationsDefinedFor = Element->Num;

    // (the type of the quantity, not QuantityStorage.TypeQuantity, which is
    // the type of the field: Form3 has the value of INTEGRALQUANTITY)
    if(QuantityStorageEqu_P->DefineQuantity->Type == INTEGRALQUANTITY &&
       Dof_UseLocalDofs()) {
      Message::Error("Rank-local Dofs (use -all-dofs) do not handle integral quantities yet");
      return;
    }

    for(i = 0; i < QuantityStorageEqu_P->NbrElementaryBasisFunction; i++) {
      struct QuantityStorageBasisFunction *BF =
        &QuantityStorageEqu_P->BasisFunction[i];
      // With rank-local Dofs, a Dof belongs to the partition of the element,
      // unless its function is not confined to a few elements: an integral
      // quantity, or a function of a region, of a global quantity or of a
      // group of entities (a cut, BF_Global...; BF_HasExtendedSupport). Such
      // a non-local Dof (-1) is used by elements of many partitions.
      bool NonLocal =
        (QuantityStorageEqu_P->DefineQuantity->Type == INTEGRALQUANTITY) ||
        (BF->BasisFunction && BF->BasisFunction->ExtendedSupport);
      Pre_DefineDof(BF, NonLocal ? -1 : Element->GeoElement->Partition, true);
      Dof_AddSubdomainDof(BF->CodeBasisFunction, BF->CodeEntity);
    }
  }

  if(QuantityStorageDof_P && (QuantityStorageDof_P != QuantityStorageEqu_P) &&
     (QuantityStorageDof_P->DofsDefinedFor != Element->Num)) {
    QuantityStorageDof_P->DofsDefinedFor = Element->Num;

    for(i = 0; i < QuantityStorageDof_P->NbrElementaryBasisFunction; i++) {
      struct QuantityStorageBasisFunction *BF =
        &QuantityStorageDof_P->BasisFunction[i];
      bool NonLocal =
        (QuantityStorageDof_P->DefineQuantity->Type == INTEGRALQUANTITY) ||
        (BF->BasisFunction && BF->BasisFunction->ExtendedSupport);
      Pre_DefineDof(BF, NonLocal ? -1 : Element->GeoElement->Partition, false);
      Dof_AddSubdomainDof(BF->CodeBasisFunction, BF->CodeEntity);
    }
  }
}

// Defines the auxiliary unknowns of the subdomain of the rank for a term that
// is only in its local matrix (see DofData.AuxiliaryDofs), those of the
// interface with a neighbor (-1 without interfaces). As in
// Pre_TermOfFemEquation, an unconstrained Dof needs an equation.
void Pre_AuxiliaryDofsOfTerm(struct EquationTerm *EquationTerm_P,
                             struct QuantityStorage *QuantityStorage_P0,
                             int Neighbor)
{
  const int Index[2] = {
    EquationTerm_P->Case.LocalTerm.Term.DefineQuantityIndexEqu,
    EquationTerm_P->Case.LocalTerm.Term.DefineQuantityIndexDof};
  for(int k = 0; k < 2; k++) {
    if(Index[k] < 0 || (k == 1 && Index[1] == Index[0])) continue;
    struct QuantityStorage *QuantityStorage_P = QuantityStorage_P0 + Index[k];
    for(int i = 0; i < QuantityStorage_P->NbrElementaryBasisFunction; i++) {
      struct QuantityStorageBasisFunction *BF =
        &QuantityStorage_P->BasisFunction[i];
      if(k == 1 && BF->Constraint == NONE) continue;
      Dof_DefineAuxiliaryDof(BF->CodeBasisFunction, BF->CodeEntity, Neighbor,
                             BF->Constraint, BF->Value, BF->CodeEntity_Link);
    }
  }
}

void Pre_InitGlobalTermOfFemEquation(struct EquationTerm *EquationTerm_P,
                                     struct QuantityStorage *QuantityStorage_P0)
{
  struct DefineQuantity *DefineQuantity_P;

  if(EquationTerm_P->Case.GlobalTerm.Term.DefineQuantityIndexDof >= 0) {
    DefineQuantity_P =
      (QuantityStorage_P0 +
       EquationTerm_P->Case.GlobalTerm.Term.DefineQuantityIndexDof)
        ->DefineQuantity;
    Dof_AddFunctionSpaceIndex(DefineQuantity_P->FunctionSpaceIndex);
  }

  if(EquationTerm_P->Case.GlobalTerm.Term.DefineQuantityIndexNoDof >= 0) {
    DefineQuantity_P =
      (QuantityStorage_P0 +
       EquationTerm_P->Case.GlobalTerm.Term.DefineQuantityIndexNoDof)
        ->DefineQuantity;
    Dof_AddFunctionSpaceIndex(DefineQuantity_P->FunctionSpaceIndex);
  }
}

void Pre_GlobalTermOfFemEquation(struct EquationTerm *EquationTerm_P)
{
  struct QuantityStorage *QuantityStorageEqu_P, *QuantityStorageDof_P;

  QuantityStorageEqu_P =
    EquationTerm_P->Case.GlobalTerm.Active->QuantityStorageEqu_P;
  QuantityStorageDof_P =
    EquationTerm_P->Case.GlobalTerm.Active->QuantityStorageDof_P;

  // (the Dofs of the global quantities are non-local)
  if(QuantityStorageEqu_P->NbrElementaryBasisFunction == 1)
    Pre_DefineDof(&QuantityStorageEqu_P->BasisFunction[0], -1, true);

  if(QuantityStorageDof_P && (QuantityStorageDof_P != QuantityStorageEqu_P) &&
     QuantityStorageDof_P->NbrElementaryBasisFunction == 1) {
    struct QuantityStorageBasisFunction *BF =
      &QuantityStorageDof_P->BasisFunction[0];
    // an unconstrained global quantity that is associated with another one
    // (e.g. a voltage with a current) is not an unknown of its own
    // (with Init, it has an initial value)
    if((BF->Constraint == NONE || BF->Constraint == INIT) &&
       BF->CodeAssociateBasisFunction)
      Dof_DefineAssociateDof(BF->CodeAssociateBasisFunction, BF->CodeEntity,
                             BF->CodeBasisFunction, BF->CodeEntity,
                             Current.NbrHar, BF->Constraint == INIT, BF->Value,
                             BF->Value2);
    else
      Pre_DefineDof(BF, -1, true);
  }
}

void Cst_GlobalTermOfFemEquation(struct EquationTerm *EquationTerm_P)
{
  struct QuantityStorage *QuantityStorageEqu_P, *QuantityStorageDof_P;

  QuantityStorageEqu_P =
    EquationTerm_P->Case.GlobalTerm.Active->QuantityStorageEqu_P;
  QuantityStorageDof_P =
    EquationTerm_P->Case.GlobalTerm.Active->QuantityStorageDof_P;

  if(QuantityStorageEqu_P->NbrElementaryBasisFunction == 1)
    Cst_UpdateDof(&QuantityStorageEqu_P->BasisFunction[0], false);

  if(QuantityStorageDof_P && (QuantityStorageDof_P != QuantityStorageEqu_P) &&
     QuantityStorageDof_P->NbrElementaryBasisFunction == 1)
    Cst_UpdateDof(&QuantityStorageDof_P->BasisFunction[0], false);
}

// Pre_FemGlobalEquation

void Pre_FemGlobalEquation2(int Index_DefineQuantity, int Num_Region,
                            struct DefineQuantity *DefineQuantity_P0,
                            struct QuantityStorage *QuantityStorage_P0)
{
  struct DefineQuantity *DefineQuantity_P;
  struct QuantityStorage *QuantityStorage_P;
  struct GlobalQuantity *GlobalQuantity_P;
  struct QuantityStorage QuaSto_S;

  DefineQuantity_P = DefineQuantity_P0 + Index_DefineQuantity;
  QuantityStorage_P = QuantityStorage_P0 + Index_DefineQuantity;
  GlobalQuantity_P = (struct GlobalQuantity *)List_Pointer(
    QuantityStorage_P->FunctionSpace->GlobalQuantity,
    *(int *)List_Pointer(DefineQuantity_P->IndexInFunctionSpace, 0));
  Get_DofOfRegion(Num_Region, GlobalQuantity_P,
                  QuantityStorage_P->FunctionSpace, &QuaSto_S);

  // (the Dofs of the global quantities are non-local)
  if(QuaSto_S.NbrElementaryBasisFunction == 1)
    Pre_DefineDof(&QuaSto_S.BasisFunction[0], -1, true);
}

void Pre_FemGlobalEquation(struct EquationTerm *EquationTerm_P,
                           struct DefineQuantity *DefineQuantity_P0,
                           struct QuantityStorage *QuantityStorage_P0)
{
  int Nbr_GlobalEquationTerm, i_GlobalEquationTerm;

  struct Constraint *Constraint_P;
  struct GlobalEquationTerm *GlobalEquationTerm_P;

  int Nbr_EquAndDof;

  List_T *InitialListInIndex_L, *RegionIndex_L;
  int Nbr_Region, i_Region, Num_Region;

  int Nbr_MCPR, i_MCPR, Nbr_CPR, i_CPR, Nbr_GlobalEqu;
  struct MultiConstraintPerRegion *MCPR_P;
  struct ConstraintPerRegion *CPR_P;
  struct Group *Group_P;

  struct DofGlobal {
    int NumRegion;
    struct Dof *Dof;
  };

  // the list of the regions with which equations of type 'Network' are
  // associated

  RegionIndex_L = List_Create(50, 50, sizeof(int));

  Constraint_P = (struct Constraint *)List_Pointer(
    Problem_S.Constraint, EquationTerm_P->Case.GlobalEquation.ConstraintIndex);
  Nbr_MCPR = List_Nbr(Constraint_P->MultiConstraintPerRegion);
  for(i_MCPR = 0; i_MCPR < Nbr_MCPR; i_MCPR++) {
    MCPR_P = (struct MultiConstraintPerRegion *)List_Pointer(
      Constraint_P->MultiConstraintPerRegion, i_MCPR);
    Nbr_CPR = List_Nbr(MCPR_P->ConstraintPerRegion);
    for(i_CPR = 0; i_CPR < Nbr_CPR; i_CPR++) {
      CPR_P = (struct ConstraintPerRegion *)List_Pointer(
        MCPR_P->ConstraintPerRegion, i_CPR);
      Group_P =
        (struct Group *)List_Pointer(Problem_S.Group, CPR_P->RegionIndex);
      if(List_Nbr(Group_P->InitialList) == 1) {
        List_Read(Group_P->InitialList, 0, &Num_Region);
        if(!List_Search(RegionIndex_L, &Num_Region, fcmp_int))
          List_Add(RegionIndex_L, &Num_Region);
        else
          Message::Error(
            "2 occurences of Elementary Region #%d in Contraint '%s'",
            Num_Region, Constraint_P->Name);
      }
      else
        Message::Error("Not 1 Elementary Region in Group '%s'", Group_P->Name);
    }
  }
  Nbr_EquAndDof = List_Nbr(RegionIndex_L);
  if(!Nbr_EquAndDof) { return; }

  // the codes of the global Dofs for Equ, DofNode and DofLoop

  Nbr_GlobalEqu = 0;
  Nbr_GlobalEquationTerm =
    List_Nbr(EquationTerm_P->Case.GlobalEquation.GlobalEquationTerm);
  for(i_GlobalEquationTerm = 0; i_GlobalEquationTerm < Nbr_GlobalEquationTerm;
      i_GlobalEquationTerm++) {
    GlobalEquationTerm_P = (struct GlobalEquationTerm *)List_Pointer(
      EquationTerm_P->Case.GlobalEquation.GlobalEquationTerm,
      i_GlobalEquationTerm);
    InitialListInIndex_L = ((struct Group *)List_Pointer(
                              Problem_S.Group, GlobalEquationTerm_P->InIndex))
                             ->InitialList;
    Nbr_Region = List_Nbr(InitialListInIndex_L);
    List_Sort(InitialListInIndex_L, fcmp_int);

    for(i_Region = 0; i_Region < Nbr_Region; i_Region++) {
      List_Read(InitialListInIndex_L, i_Region, &Num_Region);
      if(List_Search(RegionIndex_L, &Num_Region, fcmp_int)) {
        Pre_FemGlobalEquation2(GlobalEquationTerm_P->DefineQuantityIndexEqu,
                               Num_Region, DefineQuantity_P0,
                               QuantityStorage_P0);
        Pre_FemGlobalEquation2(GlobalEquationTerm_P->DefineQuantityIndexNode,
                               Num_Region, DefineQuantity_P0,
                               QuantityStorage_P0);
        Pre_FemGlobalEquation2(GlobalEquationTerm_P->DefineQuantityIndexLoop,
                               Num_Region, DefineQuantity_P0,
                               QuantityStorage_P0);
        Nbr_GlobalEqu++;
      }
    }
  }
  if(Nbr_GlobalEqu != Nbr_EquAndDof) {
    Message::Error("Incompatible number of equations with Contraint '%s'",
                   Constraint_P->Name);
    Message::Error("(%d equations obtained while %d branches are defined)",
                   Nbr_GlobalEqu, Nbr_EquAndDof);
  }

  List_Delete(RegionIndex_L);
}

void Cst_TermOfFemEquation(struct Element *Element,
                           struct EquationTerm *EquationTerm_P,
                           struct QuantityStorage *QuantityStorage_P0)
{
  struct QuantityStorage *QuantityStorageEqu_P, *QuantityStorageDof_P;
  int i;

  QuantityStorageEqu_P =
    QuantityStorage_P0 +
    EquationTerm_P->Case.LocalTerm.Term.DefineQuantityIndexEqu;
  QuantityStorageDof_P =
    (EquationTerm_P->Case.LocalTerm.Term.DefineQuantityIndexDof >= 0) ?
      QuantityStorage_P0 +
        EquationTerm_P->Case.LocalTerm.Term.DefineQuantityIndexDof :
      NULL;

  if(QuantityStorageEqu_P->EquationsDefinedFor != Element->Num) {
    QuantityStorageEqu_P->EquationsDefinedFor = Element->Num;

    for(i = 0; i < QuantityStorageEqu_P->NbrElementaryBasisFunction; i++)
      Cst_UpdateDof(&QuantityStorageEqu_P->BasisFunction[i], true);
  }

  if(QuantityStorageDof_P && (QuantityStorageDof_P != QuantityStorageEqu_P) &&
     (QuantityStorageDof_P->DofsDefinedFor != Element->Num)) {
    QuantityStorageDof_P->DofsDefinedFor = Element->Num;

    for(i = 0; i < QuantityStorageDof_P->NbrElementaryBasisFunction; i++)
      Cst_UpdateDof(&QuantityStorageDof_P->BasisFunction[i], true);
  }
}
