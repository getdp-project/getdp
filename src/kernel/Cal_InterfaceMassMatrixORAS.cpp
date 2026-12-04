// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include <math.h>
#include <vector>
#include "ProData.h"
#include "DofData.h"
#include "Get_DofOfElement.h"
#include "Get_Geometry.h"
#include "LinAlg.h"
#include "Cal_InterfaceMassMatrixORAS.h"

extern struct Problem Problem_S;
extern struct CurrentData Current;

#if defined(HAVE_PETSC)
// ORAS: target of this file's facet mass-matrix scatter, set by
// Operation_Generate.cpp only for the local Neumann pass's duration (see
// ORAS_LocalMatrix/ORAS_LocalDofIndex, DofData.cpp)
extern Mat *ORAS_InterfaceMatrix;
extern std::map<int, int> *ORAS_LocalDofIndex;
#endif

/* ------------------------------------------------------------------------ */
/*  C a l _ I n t e r f a c e M a s s M a t r i x O R A S                   */
/* ------------------------------------------------------------------------ */

// ORAS Robin term: mass matrix Integral_{Gamma_i} phi_i.phi_j on this facet of
// Gamma_i, for any function space, in DofData::MInterface; alpha is applied
// in RAS_SetUp (LinAlg_PETSC.cpp)
void Cal_InterfaceMassMatrixORAS(struct Element *Element,
                                 struct QuantityStorage *QuantityStorage_P0,
                                 int Nbr_DefineQuantity,
                                 struct DefineQuantity *DefineQuantity_P0)
{
#if defined(HAVE_PETSC)
  if(!ORAS_InterfaceMatrix || !ORAS_LocalDofIndex) return;

  int NumPoints;
  void *GaussFct = Get_IntegrationFunctionAuto(Element->Type, 0, &NumPoints);
  if(!GaussFct) return;
  void (*Get_IntPoint)(int, int, double *, double *, double *, double *) =
    (void (*)(int, int, double *, double *, double *, double *))GaussFct;

  int Type_Dimension;
  double (*Get_Jacobian)(struct Element *, MATRIX3x3 *) =
    (double (*)(struct Element *, MATRIX3x3 *))Get_JacobianFunction(
      JACOBIAN_SUR, Element->Type, &Type_Dimension);
  if(!Get_Jacobian) return;

  Get_NodesCoordinatesOfElement(Element);

  for(int i = 0; i < Nbr_DefineQuantity; i++) {
    struct DefineQuantity *DefineQuantity_Pi = DefineQuantity_P0 + i;
    if(DefineQuantity_Pi->Type != LOCALQUANTITY) continue;
    struct QuantityStorage *QuantityStorage_Pi = QuantityStorage_P0 + i;
    struct FunctionSpace *FunctionSpace_Pi = QuantityStorage_Pi->FunctionSpace;
    if(!FunctionSpace_Pi || !List_Nbr(FunctionSpace_Pi->BasisFunction))
      continue;

    struct BasisFunction *BasisFunction_P0i =
      (struct BasisFunction *)List_Pointer(FunctionSpace_Pi->BasisFunction, 0);
    struct Group *GroupSupport_Pi = (struct Group *)List_Pointer(
      Problem_S.Group, BasisFunction_P0i->SupportIndex);
    if(GroupSupport_Pi->Type != REGIONLIST ||
       !List_Nbr(GroupSupport_Pi->InitialList))
      continue; // ELEMENTLIST supports can't be faked this way; skip
    List_Read(GroupSupport_Pi->InitialList, 0, &Element->Region);

    Get_DofOfElement(Element, FunctionSpace_Pi, QuantityStorage_Pi,
                     DefineQuantity_Pi->IndexInFunctionSpace);

    int Nbr = QuantityStorage_Pi->NbrElementaryBasisFunction;
    if(Nbr <= 0) continue;

    typedef void (*BFType)(struct Element *, int, double, double, double,
                           double *);
    std::vector<BFType> BFFunction(Nbr);
    std::vector<int> BFNum(Nbr);
    std::vector<struct Dof *> BFDof(Nbr);
    bool haveAny = false;
    for(int j = 0; j < Nbr; j++) {
      BFDof[j] = QuantityStorage_Pi->BasisFunction[j].Dof;
      struct BasisFunction *BasisFunction_Pj =
        QuantityStorage_Pi->BasisFunction[j].BasisFunction;
      BFFunction[j] = (BFType)BasisFunction_Pj->Function;
      BFNum[j] = QuantityStorage_Pi->BasisFunction[j].NumEntityInElement + 1;
      if(BFDof[j] && BFDof[j]->Type == DOF_UNKNOWN) haveAny = true;
    }
    if(!haveAny) continue;

    std::vector<std::vector<double> > Mk(Nbr, std::vector<double>(Nbr, 0.));
    std::vector<std::vector<double> > val(Nbr, std::vector<double>(3));

    for(int ip = 0; ip < NumPoints; ip++) {
      double u, v, w, weight;
      Get_IntPoint(NumPoints, ip, &u, &v, &w, &weight);
      Get_BFGeoElement(Element, u, v, w);
      double DetJac = Get_Jacobian(Element, &Element->Jac);
      double Factor = weight * fabs(DetJac);

      for(int j = 0; j < Nbr; j++) {
        val[j][0] = val[j][1] = val[j][2] = 0.;
        BFFunction[j](Element, BFNum[j], u, v, w, val[j].data());
      }
      for(int j = 0; j < Nbr; j++)
        for(int k = 0; k < Nbr; k++)
          Mk[j][k] += Factor * Cal_Product123(val[j].data(), val[k].data());
    }

    // Mk is real: with real arithmetic and NbrHar > 1, it goes in the diagonal
    // of the 2x2 block of each complex value (both harmonics); with complex
    // arithmetic each unknown has a single Dof
    bool harmonicBlock = (Current.NbrHar > 1 && gSCALAR_SIZE == 1);
    for(int j = 0; j < Nbr; j++) {
      if(!BFDof[j] || BFDof[j]->Type != DOF_UNKNOWN) continue;
      auto itJ = ORAS_LocalDofIndex->find(BFDof[j]->Case.Unknown.NumDof - 1);
      if(itJ == ORAS_LocalDofIndex->end()) continue;
      std::map<int, int>::iterator itJ2;
      if(harmonicBlock) {
        itJ2 = ORAS_LocalDofIndex->find((BFDof[j] + 1)->Case.Unknown.NumDof -
                                        1);
        if(itJ2 == ORAS_LocalDofIndex->end()) continue;
      }
      for(int k = 0; k < Nbr; k++) {
        if(!BFDof[k] || BFDof[k]->Type != DOF_UNKNOWN) continue;
        auto itK = ORAS_LocalDofIndex->find(BFDof[k]->Case.Unknown.NumDof - 1);
        if(itK == ORAS_LocalDofIndex->end()) continue;
        MatSetValue(*ORAS_InterfaceMatrix, itJ->second, itK->second, Mk[j][k],
                   ADD_VALUES);
        if(harmonicBlock) {
          auto itK2 = ORAS_LocalDofIndex->find(
            (BFDof[k] + 1)->Case.Unknown.NumDof - 1);
          if(itK2 == ORAS_LocalDofIndex->end()) continue;
          MatSetValue(*ORAS_InterfaceMatrix, itJ2->second, itK2->second,
                     Mk[j][k], ADD_VALUES);
        }
      }
    }
  }
#endif
}
