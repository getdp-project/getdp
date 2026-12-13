// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#ifndef CAL_ASSEMBLE_TERM_H
#define CAL_ASSEMBLE_TERM_H

#include "ProData.h"

void Cal_InitSeparate(int k);
// The matrix M<k>, the vector m<k> and the list of vectors m<k>s (one per
// time function) of the separate assembly, for k from 1 to 7
void Cal_GetSeparate(struct DofData *D, int k, gMatrix **M, gVector **m,
                     List_T ***ms);
int Cal_GetSeparateIndex(int TypeTimeDerivative);
bool Cal_HasJacobianMatrix();
double Cal_CurrentStepWeight(struct Dof *Equ);
bool Cal_GetAssembleTermMatrix(int TypeTimeDerivative, gMatrix **Mat,
                               gVector **Vec, List_T **Vecs, double Factor[2],
                               bool *RowWeights);
void Cal_AssembleTerm_NoDt(struct Dof *Equ, struct Dof *Dof, double Val[]);
void Cal_AssembleTerm_DtDof(struct Dof *Equ, struct Dof *Dof, double Val[]);
void Cal_AssembleTerm_Dt(struct Dof *Equ, struct Dof *Dof, double Val[]);
void Cal_AssembleTerm_DtNL(struct Dof *Equ, struct Dof *Dof, double Val[]);
void Cal_AssembleTerm_DtDtDof(struct Dof *Equ, struct Dof *Dof, double Val[]);
void Cal_AssembleTerm_DtDtDtDof(struct Dof *Equ, struct Dof *Dof, double Val[]);
void Cal_AssembleTerm_DtDtDtDtDof(struct Dof *Equ, struct Dof *Dof,
                                  double Val[]);
void Cal_AssembleTerm_DtDtDtDtDtDof(struct Dof *Equ, struct Dof *Dof,
                                    double Val[]);
void Cal_AssembleTerm_NLEig1Dof(struct Dof *Equ, struct Dof *Dof, double Val[]);
void Cal_AssembleTerm_NLEig2Dof(struct Dof *Equ, struct Dof *Dof, double Val[]);
void Cal_AssembleTerm_NLEig3Dof(struct Dof *Equ, struct Dof *Dof, double Val[]);
void Cal_AssembleTerm_NLEig4Dof(struct Dof *Equ, struct Dof *Dof, double Val[]);
void Cal_AssembleTerm_NLEig5Dof(struct Dof *Equ, struct Dof *Dof, double Val[]);
void Cal_AssembleTerm_NLEig6Dof(struct Dof *Equ, struct Dof *Dof, double Val[]);
void Cal_AssembleTerm_DtDt(struct Dof *Equ, struct Dof *Dof, double Val[]);
void Cal_AssembleTerm_JacNL(struct Dof *Equ, struct Dof *Dof, double Val[]);
void Cal_AssembleTerm_DtDofJacNL(struct Dof *Equ, struct Dof *Dof,
                                 double Val[]);
void Cal_AssembleTerm_NeverDt(struct Dof *Equ, struct Dof *Dof, double Val[]);
void Cal_AssembleTerm_MHMoving(struct Dof *Equ, struct Dof *Dof, double Val[]);

// The function that assembles an entry of an elementary matrix, for the time
// derivative of a term (NODT_, DTDOF_, ...): NULL if unknown
typedef void (*AssembleTerm_Pointer)(struct Dof *Equ, struct Dof *Dof,
                                     double Val[]);
AssembleTerm_Pointer Cal_GetAssembleTermFunction(int TypeTimeDerivative);

#endif
