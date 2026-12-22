// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#ifndef POS_FORMULATION_H
#define POS_FORMULATION_H

#include <math.h>
#include "ProData.h"
#include "ListUtils.h"

struct Solution;

void Pos_Formulation(struct Formulation *Formulation_P,
                     struct PostProcessing *PostProcessing_P,
                     struct PostSubOperation *PostSubOperation_P);

void Pos_FemFormulation(struct Formulation *Formulation_P,
                        struct PostQuantity *PQ_P,
                        struct PostSubOperation *PostSubOperation_P);

// The rounding errors of a time that is a sum of time steps
inline double Pos_TimeTolerance(double time)
{
  return 1.e-15 + 1.e-10 * fabs(time);
}

int Pos_InitTimeSteps(struct PostSubOperation *PostSubOperation_P);
void Pos_InitAllSolutions(List_T *TimeStep_L, int Index_TimeStep);
// the index (in the time steps of the Print) of the time step of the solutions
// set by Pos_InitAllSolutions
int Pos_GetTimeStepIndex();
double Pos_StepValue(struct Solution *Solution_P = NULL, bool Imag = false);
void Pos_ResampleTime(struct PostOperation *PostOperation_P);

#endif
