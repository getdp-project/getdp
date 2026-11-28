// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#ifndef POS_FORMAT_H
#define POS_FORMAT_H

#include "ProData.h"
#include "ListUtils.h"

bool Format_GmshMeshBased(struct PostSubOperation *PSO_P);
bool Format_CanGmshParallel(struct PostSubOperation *PSO_P);
void Format_SetGmshParallel(bool parallel);
bool Format_GetGmshParallel();
void Format_PostFormat(struct PostSubOperation *PSO_P);

void Format_PostHeader(struct PostSubOperation *PSO_P, int NbTimeStep,
                       const char *Name);

void Format_PostFooter(struct PostSubOperation *PSO_P, int Store,
                       bool SendToServer = true);

// Writes a post element in the format of the Print. ExtraColumns (or NULL for
// 0 0 0) gives the three values written after the coordinates of each node in
// the Gnuplot and Table formats: the parameters of a grid (OnLine, OnPlane,
// OnGrid), or, with ExtraColumns[3] < 0, the curvilinear coordinate of a
// sorted segment (ExtraColumns[0] at its first node, [1] at its second node)
// and its parametric coordinate ([2])
void Format_PostElement(struct PostSubOperation *PSO_P, int Contour, int Store,
                        double Time, int TimeStep, int NbTimeStep,
                        int NbrHarmonics, int HarmonicToTime,
                        double *ExtraColumns, struct PostElement *PE);

void Format_PostValue(struct PostQuantity *PQ_P, struct PostSubOperation *PSO_P,
                      int Format, char *Comma, int Group_FunctionType,
                      int iTime, double Time, int NbrTimeStep, int iRegion,
                      int numRegion, int NbrRegion, int NbrHarmonics,
                      int HarmonicToTime, int FourierTransform,
                      int Flag_NoNewLine, struct Value *Value);

// The Fourier series of a time history: the values of the first region at the
// times Times[0], ..., Times[NbrTimeStep - 1] (Values[iTime * NbrRegion]), the
// last time being one period after the first (its value is not used). For
// each frequency k / Period, k = 0, ..., NbrFreq - 1 (at most (NbrTimeStep -
// 1) / 2), and each component j of the values, gives the cosine and sine
// parts a and b (in a[k * Size + j], b[k * Size + j]), the value being the
// sum over k of a_k Cos[2 Pi k t / Period] - b_k Sin[2 Pi k t / Period] (a_0
// is the mean value)
void Pos_FourierSeries(int NbrTimeStep, int NbrRegion, double *Times,
                       struct Value *Values, int Size, int NbrFreq,
                       double *Frequencies, double *a, double *b);

#endif
