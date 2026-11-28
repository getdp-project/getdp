// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#ifndef GET_DOF_OF_ELEMENT_H
#define GET_DOF_OF_ELEMENT_H

#include "ProData.h"

void Get_InitDofOfElement(struct Element *Element);

void Get_DofOfElement(struct Element *Element,
                      struct FunctionSpace *FunctionSpace_P,
                      struct QuantityStorage *QuantityStorage_P,
                      List_T *BasisFunctionIndex_L);

void Get_DofOfRegion(int Num_Region, struct GlobalQuantity *GlobalQuantity_P,
                     struct FunctionSpace *FunctionSpace_P,
                     struct QuantityStorage *QuantityStorage_P);

#endif
