// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#ifndef CAL_POST_QUANTITY_H
#define CAL_POST_QUANTITY_H

#include <vector>
#include "ProData.h"

// PerRegion: the quantity is computed as a value per region (Print OnRegion
// on regions, OnGlobal, a quantity integrated over a support), in the region
// of Element, which has no element (NO_REGION for OnGlobal); otherwise it is
// evaluated in Element (no element: a point outside the mesh or the
// partition, where it is zero). Support_P is the support of the Print (q[S]),
// if any: the integrals are restricted to its regions, and to its elements if
// it is a group of elements (ElementsOf).
void Cal_PostQuantity(struct PostQuantity *PostQuantity_P,
                      struct DefineQuantity *DefineQuantity_P0,
                      struct QuantityStorage *QuantityStorage_P0,
                      bool singleProcess,
                      struct Group *Support_P, struct Element *Element,
                      double u, double v, double w, struct Value *Value,
                      bool PerRegion = false);

// The Integrals of Type Global of a quantity, computed for each time step of
// a Print by all the ranks together before the Print evaluates the quantity
// element by element (see Cal_PostQuantity.cpp), and cleared after the Print
void Cal_PrepareGlobalIntegrals(struct PostQuantity *PostQuantity_P,
                                struct DefineQuantity *DefineQuantity_P0,
                                struct QuantityStorage *QuantityStorage_P0,
                                bool singleProcess, List_T *TimeStep_L);
void Cal_ClearGlobalIntegrals();

std::vector<struct Group *>
Cal_GroupsOfPostQuantity(struct PostQuantity *PostQuantity_P);

void Cal_PostIntegratedQuantity(List_T *Region_L, int SupportIndex,
                                List_T *TimeStep_L,
                                struct PostQuantity *PostQuantity_P,
                                struct DefineQuantity *DefineQuantity_P0,
                                struct QuantityStorage *QuantityStorage_P0,
                                bool singleProcess, struct Value **Value);

#endif
