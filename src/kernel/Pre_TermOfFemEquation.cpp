// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include "ProData.h"
#include "DofData.h"
#include "Get_DofOfElement.h"
#include "ExtendedGroup.h"
#include "BF.h"
#include "Message.h"

extern struct Problem Problem_S;
extern struct CurrentData Current;

/* ------------------------------------------------------------------------ */
/*  P r e _ I n i t T e r m O f F e m F o r m u l a t i o n                 */
/* ------------------------------------------------------------------------ */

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

/* ------------------------------------------------------------------------ */
/*  P r e _ T e r m O f F e m F o r m u l a t i o n                         */
/* ------------------------------------------------------------------------ */

static bool IsFunctionNonLocal(void (*Function)())
{
  if(Function == (void (*)())BF_Region ||
     Function == (void (*)())BF_RegionX ||
     Function == (void (*)())BF_RegionY ||
     Function == (void (*)())BF_RegionZ ||
     Function == (void (*)())BF_Global ||
     Function == (void (*)())BF_dGlobal ||
     Function == (void (*)())BF_Zero ||
     Function == (void (*)())BF_One ||
     Function == (void (*)())BF_GroupOfNodes ||
     Function == (void (*)())BF_GroupOfNodes_2E ||
     Function == (void (*)())BF_GroupOfNodes_2F ||
     Function == (void (*)())BF_GroupOfNodes_2V ||
     Function == (void (*)())BF_GroupOfNodes_3E ||
     Function == (void (*)())BF_GroupOfNodes_3F ||
     Function == (void (*)())BF_GroupOfNodes_3V ||
     Function == (void (*)())BF_GradGroupOfNodes ||
     Function == (void (*)())BF_GradGroupOfNodes_2E ||
     Function == (void (*)())BF_GradGroupOfNodes_2F ||
     Function == (void (*)())BF_GradGroupOfNodes_2V ||
     Function == (void (*)())BF_GradGroupOfNodes_3E ||
     Function == (void (*)())BF_GradGroupOfNodes_3F ||
     Function == (void (*)())BF_GradGroupOfNodes_3V ||
     Function == (void (*)())BF_GroupOfEdges ||
     Function == (void (*)())BF_GroupOfEdges_2E ||
     Function == (void (*)())BF_GroupOfEdges_2F ||
     Function == (void (*)())BF_GroupOfEdges_2V ||
     Function == (void (*)())BF_GroupOfEdges_3E ||
     Function == (void (*)())BF_GroupOfEdges_3F_a ||
     Function == (void (*)())BF_GroupOfEdges_3F_b ||
     Function == (void (*)())BF_GroupOfEdges_3F_c ||
     Function == (void (*)())BF_GroupOfEdges_3V ||
     Function == (void (*)())BF_GroupOfEdges_4E ||
     Function == (void (*)())BF_GroupOfEdges_4F ||
     Function == (void (*)())BF_GroupOfEdges_4V ||
     Function == (void (*)())BF_CurlGroupOfEdges ||
     Function == (void (*)())BF_CurlGroupOfEdges_2E ||
     Function == (void (*)())BF_CurlGroupOfEdges_2F ||
     Function == (void (*)())BF_CurlGroupOfEdges_2V ||
     Function == (void (*)())BF_CurlGroupOfEdges_3E ||
     Function == (void (*)())BF_CurlGroupOfEdges_3F_a ||
     Function == (void (*)())BF_CurlGroupOfEdges_3F_b ||
     Function == (void (*)())BF_CurlGroupOfEdges_3F_c ||
     Function == (void (*)())BF_CurlGroupOfEdges_3V ||
     Function == (void (*)())BF_CurlGroupOfEdges_4E ||
     Function == (void (*)())BF_CurlGroupOfEdges_4F ||
     Function == (void (*)())BF_CurlGroupOfEdges_4V ||
     Function == (void (*)())BF_GroupOfPerpendicularEdges ||
     Function == (void (*)())BF_GroupOfPerpendicularEdges_2E ||
     Function == (void (*)())BF_GroupOfPerpendicularEdges_2F ||
     Function == (void (*)())BF_GroupOfPerpendicularEdges_2V ||
     Function == (void (*)())BF_GroupOfPerpendicularEdges_3E ||
     Function == (void (*)())BF_GroupOfPerpendicularEdges_3F ||
     Function == (void (*)())BF_GroupOfPerpendicularEdges_3V ||
     Function == (void (*)())BF_CurlGroupOfPerpendicularEdges ||
     Function == (void (*)())BF_CurlGroupOfPerpendicularEdges_2E ||
     Function == (void (*)())BF_CurlGroupOfPerpendicularEdges_2F ||
     Function == (void (*)())BF_CurlGroupOfPerpendicularEdges_2V ||
     Function == (void (*)())BF_CurlGroupOfPerpendicularEdges_3E ||
     Function == (void (*)())BF_CurlGroupOfPerpendicularEdges_3F ||
     Function == (void (*)())BF_CurlGroupOfPerpendicularEdges_3V ||
     Function == (void (*)())BF_GroupOfNodesX ||
     Function == (void (*)())BF_GroupOfNodesY ||
     Function == (void (*)())BF_GroupOfNodesZ ||
     Function == (void (*)())BF_GroupOfNodesX_D1 ||
     Function == (void (*)())BF_GroupOfNodesY_D1 ||
     Function == (void (*)())BF_GroupOfNodesZ_D1 ||
     Function == (void (*)())BF_GroupOfNodesX_D2 ||
     Function == (void (*)())BF_GroupOfNodesY_D2 ||
     Function == (void (*)())BF_GroupOfNodesZ_D2 ||
     Function == (void (*)())BF_GroupOfNodesX_D12 ||
     Function == (void (*)())BF_GroupOfNodesY_D12 ||
     Function == (void (*)())BF_GroupOfNodesZ_D12)
    return true;
  return false;
}

// called for each basis function of each element: the answer for the last
// function is remembered, as the list of comparisons above is long
static bool IsEquationNonLocal(BasisFunction *bf)
{
  static void (*last)() = nullptr;
  static bool lastNonLocal = false;
  if(!bf) return false;
  if(bf->Function != last) {
    last = bf->Function;
    lastNonLocal = IsFunctionNonLocal(last);
  }
  return lastNonLocal;
}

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
                             Current.NbrHar, BF->Value, BF->TimeFunctionIndex);
    break;
  case INIT:
    Dof_DefineInitFixedDof(BF->CodeBasisFunction, BF->CodeEntity,
                           Current.NbrHar, BF->Value, BF->Value2, Partition);
    break;
  case ASSIGNFROMRESOLUTION:
    Dof_DefineAssignSolveDof(BF->CodeBasisFunction, BF->CodeEntity,
                             Current.NbrHar, BF->TimeFunctionIndex);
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

  if(QuantityStorageEqu_P->NumLastElementForEquDefinition != Element->Num) {
    QuantityStorageEqu_P->NumLastElementForEquDefinition = Element->Num;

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
      bool NonLocal =
        (QuantityStorageEqu_P->DefineQuantity->Type == INTEGRALQUANTITY) ||
        IsEquationNonLocal(BF->BasisFunction);
      Pre_DefineDof(BF, NonLocal ? -1 : Element->GeoElement->Partition, true);
    }
  }

  if(QuantityStorageDof_P && (QuantityStorageDof_P != QuantityStorageEqu_P) &&
     (QuantityStorageDof_P->NumLastElementForDofDefinition != Element->Num)) {
    QuantityStorageDof_P->NumLastElementForDofDefinition = Element->Num;

    for(i = 0; i < QuantityStorageDof_P->NbrElementaryBasisFunction; i++) {
      struct QuantityStorageBasisFunction *BF =
        &QuantityStorageDof_P->BasisFunction[i];
      bool NonLocal =
        (QuantityStorageDof_P->DefineQuantity->Type == INTEGRALQUANTITY) ||
        IsEquationNonLocal(BF->BasisFunction);
      Pre_DefineDof(BF, NonLocal ? -1 : Element->GeoElement->Partition, false);
    }
  }
}

/* ------------------------------------------------------------------------ */
/*  P r e _ I n i t G l o b a l T e r m O f F e m F o r m u l a t i o n     */
/* ------------------------------------------------------------------------ */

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

/* ------------------------------------------------------------------------ */
/*  P r e _ G l o b a l T e r m O f F e m F o r m u l a t i o n             */
/* ------------------------------------------------------------------------ */

void Pre_GlobalTermOfFemEquation(int Num_Region,
                                 struct EquationTerm *EquationTerm_P,
                                 struct QuantityStorage *QuantityStorage_P0)
{
  struct QuantityStorage *QuantityStorageEqu_P, *QuantityStorageDof_P;

  // (Num_Region and QuantityStorage_P0 are not used any more)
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
    if(BF->Constraint == NONE && BF->CodeAssociateBasisFunction)
      Dof_DefineAssociateDof(BF->CodeAssociateBasisFunction, BF->CodeEntity,
                             BF->CodeBasisFunction, BF->CodeEntity,
                             Current.NbrHar, 0, NULL);
    else
      Pre_DefineDof(BF, -1, true);
  }
}

/* ------------------------------------------------------------------------ */
/*  C s t _ G l o b a l T e r m O f F e m F o r m u l a t i o n             */
/* ------------------------------------------------------------------------ */

void Cst_GlobalTermOfFemEquation(int Num_Region,
                                 struct EquationTerm *EquationTerm_P,
                                 struct QuantityStorage *QuantityStorage_P0)
{
  struct QuantityStorage *QuantityStorageEqu_P, *QuantityStorageDof_P;

  // (Num_Region and QuantityStorage_P0 are not used any more)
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

/* ------------------------------------------------------------------------ */
/*  P r e _ F e m G l o b a l E q u a t i o n                               */
/* ------------------------------------------------------------------------ */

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

  /* Liste des Regions auxquelles on associe des Equations de Type 'Network' */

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

  /* the codes of the global Dofs for Equ, DofNode and DofLoop */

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

/* ------------------------------------------------------------------------ */
/*  C s t _ T e r m O f F e m F o r m u l a t i o n                         */
/* ------------------------------------------------------------------------ */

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

  if(QuantityStorageEqu_P->NumLastElementForEquDefinition != Element->Num) {
    QuantityStorageEqu_P->NumLastElementForEquDefinition = Element->Num;

    for(i = 0; i < QuantityStorageEqu_P->NbrElementaryBasisFunction; i++)
      Cst_UpdateDof(&QuantityStorageEqu_P->BasisFunction[i], true);
  }

  if(QuantityStorageDof_P && (QuantityStorageDof_P != QuantityStorageEqu_P) &&
     (QuantityStorageDof_P->NumLastElementForDofDefinition != Element->Num)) {
    QuantityStorageDof_P->NumLastElementForDofDefinition = Element->Num;

    for(i = 0; i < QuantityStorageDof_P->NbrElementaryBasisFunction; i++)
      Cst_UpdateDof(&QuantityStorageDof_P->BasisFunction[i], true);
  }
}
