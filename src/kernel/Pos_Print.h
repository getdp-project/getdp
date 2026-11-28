// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#ifndef POS_PRINT_H
#define POS_PRINT_H

#include "ProData.h"

#define ARG                                                                    \
  struct PostQuantity *PQ_P, struct DefineQuantity *DefineQuantity_P0,         \
    struct QuantityStorage *QuantityStorage_P0,                                \
    struct PostSubOperation *PostSubOperation_P

void Pos_PrintOnRegion(ARG);
void Pos_PrintOnElementsOf(ARG);
void Pos_PrintOnSection(ARG);
void Pos_PrintOnGrid(ARG);
void Pos_PrintWithArgument(ARG);

#undef ARG

// whether a Print stores the minimum or the maximum of its values, or their
// coordinates, in registers (StoreMinInRegister, StoreMaxXinRegister, ...)
bool Pos_StoresMinMax(struct PostSubOperation *PostSubOperation_P);

// the vector product c = a x b, and the normalization of a (see
// Pos_PrintOnSection.cpp)
void prodvec(double *a, double *b, double *c);
void normvec(double *a);

void Pos_PrintGroup(struct PostSubOperation *PostSubOperation_P);
void Pos_PrintExpression(struct PostSubOperation *PostSubOperation_P);

#endif
