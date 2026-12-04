// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#ifndef CAL_INTERFACE_MASS_MATRIX_ORAS_H
#define CAL_INTERFACE_MASS_MATRIX_ORAS_H

#include "ProData.h"

void Cal_InterfaceMassMatrixORAS(struct Element *Element,
                                 struct QuantityStorage *QuantityStorage_P0,
                                 int Nbr_DefineQuantity,
                                 struct DefineQuantity *DefineQuantity_P0);

#endif
