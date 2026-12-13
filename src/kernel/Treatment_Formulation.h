// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#ifndef TREATMENT_FORMULATION_H
#define TREATMENT_FORMULATION_H

#include <vector>
#include "ProData.h"

void Treatment_Formulation(struct Formulation *Formulation_P);

// the quantities of a formulation whose function spaces are not in
// SpacesOfSystems (the function spaces of the systems, to which those are
// added): the test functions of terms without Dof{} only, and the quantities
// that appear in no term (the Dofs fixed by their constraints)
void Pre_QuantitiesWithoutTerms(struct Formulation *Formulation_P,
                                std::vector<int> &SpacesOfSystems);

bool Is_BlockPastSolutionsTerm(int TypeTimeDerivative);

#endif
