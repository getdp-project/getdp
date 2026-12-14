// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.
//
// Contributor(s):
//   Johan Gyselinck
//

#include <algorithm>
#include <deque>
#include <utility>
#include <vector>
#include <math.h>
#include "GetDPConfig.h"
#include "ProData.h"
#include "ProDefine.h"
#include "F.h"
#include "MallocUtils.h"
#include "Message.h"
#include "Cal_Quantity.h"
#include "Cal_Value.h"
#include "Cal_GalerkinTermOfFemEquation.h"

#if defined(HAVE_KERNEL)
#include "DofData.h"
#include "Get_Geometry.h"
#include "Get_FunctionValue.h"
#endif

#define TWO_PI 6.2831853071795865

#if defined(HAVE_KERNEL)

// The instants of the period and the time functions of the harmonics, kept
// for each system, case, number of instants and pulsations (the pulsations of
// a system change while its solutions are post-processed, see
// Dof_SetPulsationsOfCurrentSolution)
struct MH_InitData {
  const struct DofData *DofData;
  int Case;
  int NbrPoints, NbrPointsX; // number of instants per smallest and
                             // fundamental period resp.
  std::vector<double> Pulsation;
  double **H;
  double *t, *w;
};

static std::vector<MH_InitData> MH_InitData_L;

// The greatest common divisor of two pulsations, with the tolerance tol
// (Euclid's algorithm; the rounding errors of the remainders are amplified by
// the quotients, so that the result is the larger pulsation divided by the
// nearest integer)
static double MH_Gcd(double a, double b, double tol)
{
  if(a < b) std::swap(a, b);
  const double a0 = a;
  while(b > tol) {
    double r = fmod(a, b);
    if(r > b - tol) r = 0.;
    a = b;
    b = r;
  }
  return a0 / floor(a0 / a + 0.5);
}

// The fundamental pulsation of the system, whose period is a period of all
// the harmonics: the smallest nonzero pulsation if the others are multiples of
// it (also if they are rounded, e.g. 16.67 and 50 Hz), their greatest common
// divisor otherwise (e.g. 50 Hz for 100 and 150 Hz); any value if there are
// none (the harmonics are then constant), 0 if there is no common period.
static double MH_GetFundamentalPulsation(const double *Val_Pulsation,
                                         int NbrPulsation, double *MaxPuls)
{
  double Min = 0., Max = 0.;
  for(int i = 0; i < NbrPulsation; i++) {
    const double p = fabs(Val_Pulsation[i]);
    if(!p) continue;
    Min = Min ? std::min(Min, p) : p;
    Max = std::max(Max, p);
  }
  if(!Max) {
    *MaxPuls = TWO_PI;
    return TWO_PI;
  }
  *MaxPuls = Max;
  // (multiples up to 2e-3 of the smallest one: the harmonic is then out of
  // phase by 1e-2 at most at the end of the period; different pulsations
  // must be different multiples)
  bool multiples = true;
  std::vector<std::pair<double, double> > multiple; // (pulsation, multiple)
  for(int i = 0; i < NbrPulsation && multiples; i++) {
    const double p = fabs(Val_Pulsation[i]);
    if(!p) continue;
    const double k = floor(p / Min + 0.5);
    multiples = (fabs(p / Min - k) < 2e-3);
    for(auto &m : multiple)
      if(m.second == k && fabs(m.first - p) > 1e-12 * Max) multiples = false;
    multiple.push_back(std::make_pair(p, k));
  }
  double Fund = Min;
  if(!multiples) {
    Fund = 0.;
    for(int i = 0; i < NbrPulsation; i++) {
      const double p = fabs(Val_Pulsation[i]);
      if(p) Fund = Fund ? MH_Gcd(Fund, p, 1e-9 * Max) : p;
    }
    // (a whole number of periods of the highest frequency)
    Fund = Max / floor(Max / Fund + 0.5);
  }
  // (beyond 1e5 periods of the highest frequency, the greatest common divisor
  // is not reliable, and the instants are too many anyway)
  return (Max / Fund > 1e5) ? 0. : Fund;
}


#endif

int NbrValues_Type(int Type)
{
  switch(Type) {
  case SCALAR: return 1;
  case VECTOR:
  case TENSOR_DIAG: return 3;
  case TENSOR_SYM: return 6;
  case TENSOR: return 9;
  default: Message::Error("Unknown type in NbrValues_Type"); return 0;
  }
}

// The value at the instant iTime of the period of the multi-harmonic value A:
// the sum of its harmonics times their time functions H[iTime][iHar] (see
// MH_Get_InitData). V can be A.
static void MH_ValueAtInstant(double **H, int iTime, int NbrHar,
                              const struct Value *A, struct Value *V)
{
  const int nVal = NbrValues_Type(A->Type);
  double v[MAX_DIM];
  for(int iVal = 0; iVal < nVal; iVal++) {
    double s = 0.;
    for(int iHar = 0; iHar < NbrHar; iHar++)
      s += H[iTime][iHar] * A->Val[iHar * MAX_DIM + iVal];
    v[iVal] = s;
  }
  V->Type = A->Type;
  for(int iVal = 0; iVal < nVal; iVal++) V->Val[iVal] = v[iVal];
}

double Product_SCALARxSCALARxSCALAR(double *V1, double *V2, double *V3)
{
  return V1[0] * V2[0] * V3[0];
}

double Product_VECTORxTENSOR_SYMxVECTOR(double *V1, double *V2, double *V3)
{
  return V3[0] * (V1[0] * V2[0] + V1[1] * V2[1] + V1[2] * V2[2]) +
         V3[1] * (V1[0] * V2[1] + V1[1] * V2[3] + V1[2] * V2[4]) +
         V3[2] * (V1[0] * V2[2] + V1[1] * V2[4] + V1[2] * V2[5]);
}

double Product_VECTORxTENSOR_DIAGxVECTOR(double *V1, double *V2, double *V3)
{
  return V1[0] * V2[0] * V3[0] + V1[1] * V2[1] * V3[1] + V1[2] * V2[2] * V3[2];
}

double Product_VECTORxSCALARxVECTOR(double *V1, double *V2, double *V3)
{
  return V2[0] * (V1[0] * V3[0] + V1[1] * V3[1] + V1[2] * V3[2]);
}

double Product_VECTORxTENSORxVECTOR(double *V1, double *V2, double *V3)
{
  return V3[0] * (V1[0] * V2[0] + V1[1] * V2[3] + V1[2] * V2[6]) +
         V3[1] * (V1[0] * V2[1] + V1[1] * V2[4] + V1[2] * V2[7]) +
         V3[2] * (V1[0] * V2[2] + V1[1] * V2[5] + V1[2] * V2[8]);
}

void *Get_RealProductFunction_Type1xType2xType1(int Type1, int Type2)
{
  if(Type1 == SCALAR && Type2 == SCALAR) {
    return (void *)Product_SCALARxSCALARxSCALAR;
  }
  else if(Type1 == VECTOR && Type2 == TENSOR_SYM) {
    return (void *)Product_VECTORxTENSOR_SYMxVECTOR;
  }
  else if(Type1 == VECTOR && Type2 == TENSOR_DIAG) {
    return (void *)Product_VECTORxTENSOR_DIAGxVECTOR;
  }
  else if(Type1 == VECTOR && Type2 == SCALAR) {
    return (void *)Product_VECTORxSCALARxVECTOR;
  }
  else if(Type1 == VECTOR && Type2 == TENSOR) {
    return (void *)Product_VECTORxTENSORxVECTOR;
  }
  else {
    Message::Error(
      "Not allowed types in Get_RealProductFunction_Type1xType2xType1");
    return 0;
  }
}

// Case = 1 : MHTransform     NbrPoints (samples per smallest period) given,
//                            NbrPointsX (samples per fundamental period) derived
// Case = 2 : MHBilinear      NbrPoints given, NbrPointsX derived
// Case = 3 : HarmonicToTime  NbrPointsX given, NbrPoints derived

void MH_Get_InitData(int Case, int NbrPoints, int *NbrPointsX_P, double ***H_P,
                     double **t_P, double **w_P)
{
#if !defined(HAVE_KERNEL)
  Message::Error("MH_Get_InitData requires Kernal");
#else
  int NbrHar = Current.NbrHar, iPul, iTime, NbrPointsX = *NbrPointsX_P;
  double *Val_Pulsation = Current.DofData->Val_Pulsation;
  double **H, *t, *w;

  std::vector<double> Pulsation(Val_Pulsation, Val_Pulsation + NbrHar / 2);
  for(auto &D : MH_InitData_L)
    if(D.DofData == Current.DofData && D.Case == Case &&
       ((Case != 3) ? (D.NbrPoints == NbrPoints) :
                      (D.NbrPointsX == NbrPointsX)) &&
       D.Pulsation == Pulsation) {
      *H_P = D.H;
      *t_P = D.t;
      *w_P = D.w;
      *NbrPointsX_P = D.NbrPointsX;
      return;
    }

  // The fundamental pulsation and the largest one
  double MaxPuls = 0.;
  const double FundPuls =
    MH_GetFundamentalPulsation(Val_Pulsation, NbrHar / 2, &MaxPuls);
  if(!FundPuls) {
    Message::Error("The frequencies of the system have no common period (of "
                   "less than 1e5 periods of the highest one)");
    *H_P = NULL;
    *t_P = NULL;
    *w_P = NULL;
    *NbrPointsX_P = 0;
    return;
  }
  if(MaxPuls / FundPuls > 1000.) {
    static MessageOnce warned;
    if(warned.first())
      Message::Warning("The common period of the frequencies (%g s) has %g "
                       "periods of the highest one: many instants",
                       TWO_PI / FundPuls, MaxPuls / FundPuls);
  }

  if(Case != 3)
    NbrPointsX = (int)lround(MaxPuls / FundPuls * (double)NbrPoints);
  else
    NbrPoints = (int)lround(FundPuls / MaxPuls * (double)NbrPointsX);

  if(Case == 1)
    Message::Info(
      "MH_Get_InitData (MHFromTime) => NbrHar = %d  NbrPoints = %d|%d", NbrHar,
      NbrPoints, NbrPointsX);
  if(Case == 2)
    Message::Info(
      "MH_Get_InitData (MHCouplingFromTime) => NbrHar = %d  NbrPoints = %d|%d",
      NbrHar, NbrPoints, NbrPointsX);
  if(Case == 3)
    Message::Info(
      "MH_Get_InitData (HarmonicToTime) => NbrHar = %d  NbrPoints = %d|%d",
      NbrHar, NbrPoints, NbrPointsX);

  // the instants of the fundamental period (both ends for HarmonicToTime)
  t = (double *)Malloc(sizeof(double) * NbrPointsX);
  for(iTime = 0; iTime < NbrPointsX; iTime++)
    t[iTime] = (double)iTime /
               ((Case != 3) ? (double)NbrPointsX : (double)NbrPointsX - 1.) /
               (FundPuls / TWO_PI);

  w = (double *)Malloc(sizeof(double) * NbrHar);
  for(iPul = 0; iPul < NbrHar / 2; iPul++)
    if(Val_Pulsation[iPul]) {
      w[2 * iPul] = 2. / (double)NbrPointsX;
      w[2 * iPul + 1] = 2. / (double)NbrPointsX;
    }
    else {
      w[2 * iPul] = 1. / (double)NbrPointsX;
      w[2 * iPul + 1] = 1. / (double)NbrPointsX;
    }

  H = (double **)Malloc(sizeof(double *) * NbrPointsX);
  for(iTime = 0; iTime < NbrPointsX; iTime++) {
    H[iTime] = (double *)Malloc(sizeof(double) * NbrHar);
    for(iPul = 0; iPul < NbrHar / 2; iPul++) {
      H[iTime][2 * iPul] = cos(Val_Pulsation[iPul] * t[iTime]);
      H[iTime][2 * iPul + 1] = -sin(Val_Pulsation[iPul] * t[iTime]);
    }
  }

  MH_InitData_L.push_back(
    {Current.DofData, Case, NbrPoints, NbrPointsX, Pulsation, H, t, w});
  *H_P = H;
  *t_P = t;
  *w_P = w;
  *NbrPointsX_P = NbrPointsX;
#endif
}

// F_MHToTime0 (HarmonicToTime in PostOperation)

void F_MHToTime0(int init, struct Value *A, struct Value *V, int iTime,
                 int NbrPointsX, double *TimeMH)
{
  // (init is 0 at the first call of a series, which gets the instants and
  // the time functions H, kept for the next ones)
  static double **H, *t, *weight;

  if(Current.NbrHar == 1) return;

  if(!init) MH_Get_InitData(3, 0, &NbrPointsX, &H, &t, &weight);
  if(!t) { // (no common period)
    *TimeMH = 0.;
    if(V != A) Cal_CopyValue(A, V);
    return;
  }

  *TimeMH = t[iTime];
  MH_ValueAtInstant(H, iTime, Current.NbrHar, A, V);
}

void F_MHToTime(struct Function *Fct, struct Value *A, struct Value *V)
{
#if !defined(HAVE_KERNEL)
  Message::Error("F_MHToTime requires Kernel");
#else
  int iHar, iVal, nVal;
  double time, H[NBR_MAX_HARMONIC];
  struct Value Vtemp;

  if(Current.NbrHar == 1)
    Message::Error("'F_MHToTime' only for Multi-Harmonic stuff");
  if((A + 1)->Type != SCALAR)
    Message::Error("'F_MHToTime' requires second scalar argument (time)");
  time = (A + 1)->Val[0];

  for(iHar = 0; iHar < Current.NbrHar / 2; iHar++) {
    H[2 * iHar] = cos(Current.DofData->Val_Pulsation[iHar] * time);
    H[2 * iHar + 1] = -sin(Current.DofData->Val_Pulsation[iHar] * time);
  }

  nVal = NbrValues_Type(A->Type);

  for(iVal = 0; iVal < MAX_DIM; iVal++)
    for(iHar = 0; iHar < Current.NbrHar; iHar++)
      Vtemp.Val[iHar * MAX_DIM + iVal] = 0.;

  for(iVal = 0; iVal < nVal; iVal++)
    for(iHar = 0; iHar < Current.NbrHar; iHar++)
      Vtemp.Val[iVal] += H[iHar] * A->Val[iHar * MAX_DIM + iVal];

  V->Type = A->Type;
  for(iVal = 0; iVal < MAX_DIM; iVal++)
    for(iHar = 0; iHar < Current.NbrHar; iHar++)
      V->Val[iHar * MAX_DIM + iVal] = Vtemp.Val[iHar * MAX_DIM + iVal];
#endif
}

void MHTransform(struct Element *Element,
                 struct QuantityStorage *QuantityStorage_P0, double u, double v,
                 double w, std::vector<struct Value> &MH_Inputs,
                 struct Expression *Expression_P, int NbrPoints,
                 struct Value &MH_Output)
{
  double **H, *t, *weight;
  int NbrPointsX;
  MH_Get_InitData(1, NbrPoints, &NbrPointsX, &H, &t, &weight);

  int NbrHar = Current.NbrHar; // save NbrHar
  Current.NbrHar = 1; // evaluation in time domain!
  // (the function is evaluated at the instants of the period, as with
  // MHCouplingFromTime; the time of the system is restored afterwards)
  const double saveTime = Current.Time;

  for(int iVal = 0; iVal < MAX_DIM; iVal++)
    for(int iHar = 0; iHar < NbrHar; iHar++)
      MH_Output.Val[iHar * MAX_DIM + iVal] = 0.;

  int N = MH_Inputs.size(), nVal2 = 0;
  std::vector<struct Value> t_Values(N + 1); // in case N==0

  for(int iTime = 0; iTime < NbrPointsX; iTime++) {
    Current.Time = t[iTime];
    // evaluate MH_Inputs at iTime-th time point
    for(int j = 0; j < N; j++)
      MH_ValueAtInstant(H, iTime, NbrHar, &MH_Inputs[j], &t_Values[j]);

    // evaluate the function, passing the N time-domain values as arguments
    Get_ValueOfExpression(Expression_P, QuantityStorage_P0, u, v, w,
                          &t_Values[0], N);

    if(!iTime) {
      nVal2 = NbrValues_Type(t_Values[0].Type);
      MH_Output.Type = t_Values[0].Type;
    }
    for(int iVal = 0; iVal < nVal2; iVal++)
      for(int iHar = 0; iHar < NbrHar; iHar++)
        MH_Output.Val[iHar * MAX_DIM + iVal] +=
          weight[iHar] * H[iTime][iHar] * t_Values[0].Val[iVal];
  }

  Current.NbrHar = NbrHar; // reset NbrHar
  Current.Time = saveTime;
}

#if defined(HAVE_KERNEL)

void Cal_InitGalerkinTermOfFemEquation_MHBilinear(
  struct EquationTerm *EquationTerm_P)
{
  struct FemLocalTermActive *FI;
  List_T *WholeQuantity_L;
  struct WholeQuantity *WholeQuantity_P0;
  int i_WQ;

  FI = EquationTerm_P->Case.LocalTerm.Active;
  FI->MHBilinear = 0;

  // search for MHBilinear-term(s)
  WholeQuantity_L = EquationTerm_P->Case.LocalTerm.Term.WholeQuantity;
  WholeQuantity_P0 = (struct WholeQuantity *)List_Pointer(WholeQuantity_L, 0);
  i_WQ = 0;
  while(i_WQ < List_Nbr(WholeQuantity_L) &&
        (WholeQuantity_P0 + i_WQ)->Type != WQ_MHBILINEAR)
    i_WQ++;

  if(i_WQ == List_Nbr(WholeQuantity_L))
    return; // no MHBilinear stuff, let's get the hell out of here !

  // (with complex unknowns, one per frequency, the term would couple them
  // with their conjugates: it is not linear in them)
  if(gSCALAR_SIZE == 2) {
    Message::Error("MHCouplingFromTime requires GetDP in real arithmetic");
    return;
  }
  if(Current.NbrHar == 1) {
    Message::Error("MHCouplingFromTime can only be used in a harmonic system");
    return;
  }

  // check if Galerkin term produces symmetrical contribution to system matrix
  if(!FI->SymmetricalMatrix)
    Message::Error("Galerkin term with MHCouplingFromTime must be symmetrical");

  if(EquationTerm_P->Case.LocalTerm.Term.CanonicalWholeQuantity_Equ != CWQ_NONE)
    Message::Error("Not allowed expression in Galerkin term with MHCouplingFromTime");

  if(List_Nbr(WholeQuantity_L) == 3) {
    if(i_WQ != 0 ||
       EquationTerm_P->Case.LocalTerm.Term.DofIndexInWholeQuantity != 1 ||
       (WholeQuantity_P0 + 2)->Type != WQ_BINARYOPERATOR ||
       (WholeQuantity_P0 + 2)->Case.Operator.TypeOperator != OP_TIME)
      Message::Error("Not allowed expression in Galerkin term with MHCouplingFromTime");
  }
  else {
    Message::Error(
      "Not allowed expression in Galerkin term with MHCouplingFromTime (%d terms) ",
      List_Nbr(WholeQuantity_L));
  }

  FI->MHBilinear = 1;
  // index of function, e.g. dhdb[{d a}]
  FI->MHBilinear_Index = (WholeQuantity_P0 + i_WQ)->Case.MHBilinear.Index;
  // list of quantities to transform (arguments of the function)
  FI->MHBilinear_WholeQuantity_L =
    (WholeQuantity_P0 + i_WQ)->Case.MHBilinear.WholeQuantity_L;
  if(Message::GetVerbosity() == 10)
    Message::Info("FreqOffSet in 'MHCouplingFromTime' == %d ",
                  (WholeQuantity_P0 + i_WQ)->Case.MHBilinear.FreqOffSet);
  FI->MHBilinear_HarOffSet =
    2 * (WholeQuantity_P0 + i_WQ)->Case.MHBilinear.FreqOffSet;
  if(FI->MHBilinear_HarOffSet > Current.NbrHar - 2) {
    Message::Warning(
      "FreqOffSet in 'MHCouplingFromTime' cannot exceed %d => set to %d ",
      Current.NbrHar / 2 - 1, Current.NbrHar / 2 - 1);
    FI->MHBilinear_HarOffSet = Current.NbrHar - 2;
  }
  FI->MHBilinear_JacNL =
    (EquationTerm_P->Case.LocalTerm.Term.TypeTimeDerivative == JACNL_);

  MH_Get_InitData(2, (WholeQuantity_P0 + i_WQ)->Case.MHBilinear.NbrPoints,
                  &FI->MHBilinear_NbrPointsX, &FI->MHBilinear_H,
                  &FI->MHBilinear_t, &FI->MHBilinear_w);
}

// The first harmonic coupled with the harmonic iHar, with the offset of the
// frequencies of MHCouplingFromTime (0 without offset): e.g. with 3
// frequencies (NbrHar = 6) and an offset of one frequency (OffSet = 2), the
// harmonics 4 and 5 of the highest frequency are coupled with those from 2 on,
// and the others with all of them
#define OFFSET                                                                 \
  ((iHar < NbrHar - OffSet) ? 0 : iHar - NbrHar + OffSet + 2 - iHar % 2)

// The time functions of the harmonics, cos(w_p t) for the harmonic 2p and
// -sin(w_p t) for 2p+1, have products that are sums of cosines and sines of
// the sums and of the differences of the pulsations:
//
//   cos(A) cos(B) = (cos(A-B) + cos(A+B)) / 2
//   cos(A) -sin(B) = (sin(A-B) - sin(A+B)) / 2
//   -sin(A) cos(B) = (-sin(A-B) - sin(A+B)) / 2
//   sin(A) sin(B) = (cos(A-B) - cos(A+B)) / 2
//
// The block of the matrix that couples two harmonics, the integral over the
// period of a function of time times the product of their time functions, is
// thus a combination of the integrals of the function times the cosine and
// the sine of a few pulsations: 2N+1 of them for the harmonics 0 to N of a
// fundamental, instead of the (2N+1)(N+1) products of the pairs of harmonics.
// The table of a multi-harmonic system: the distinct pulsations, their cosine
// and sine at the instants of the period, and for each pair of harmonics the
// pulsations and the coefficients of their cosine and sine integrals.
struct MH_CouplingTable {
  // the instants of the period, whose table of MH_Get_InitData is that of a
  // system with a set of pulsations
  const double *t = nullptr;
  int NbrHar = 0, NbrPointsX = 0;
  std::vector<double> cosT, sinT; // [pulsation][instant]
  int NbrPuls = 0;
  // for each pair (iHar, jHar <= iHar): the pulsations of the difference and
  // of the sum, and the coefficients of the integrals with their cosine and
  // their sine (including the weight of the pair, 1 / NbrPointsX or 2 /
  // NbrPointsX if no pulsation is zero)
  struct Pair {
    int d, s;
    double cd, sd, cs, ss;
  };
  std::vector<Pair> pairs; // [iHar * NbrHar + jHar]
};

static const MH_CouplingTable &MH_GetCouplingTable(int NbrHar, int NbrPointsX,
                                                   const double *t)
{
  // (a deque: the tables returned are not moved when one is added)
  static std::deque<MH_CouplingTable> tables;
  for(auto &T : tables)
    if(T.t == t && T.NbrHar == NbrHar && T.NbrPointsX == NbrPointsX) return T;
  tables.emplace_back();
  MH_CouplingTable &T = tables.back();
  T.t = t;
  T.NbrHar = NbrHar;
  T.NbrPointsX = NbrPointsX;
  const double *w = Current.DofData->Val_Pulsation;
  double wmax = 0.;
  for(int p = 0; p < NbrHar / 2; p++) wmax = std::max(wmax, fabs(w[p]));
  std::vector<double> puls; // the distinct pulsations (>= 0)
  auto index = [&](double x) {
    for(std::size_t k = 0; k < puls.size(); k++)
      if(fabs(puls[k] - x) <= 1e-10 * std::max(1., wmax)) return (int)k;
    puls.push_back(x);
    return (int)puls.size() - 1;
  };
  T.pairs.resize((std::size_t)NbrHar * NbrHar);
  for(int iHar = 0; iHar < NbrHar; iHar++) {
    for(int jHar = 0; jHar <= iHar; jHar++) {
      const double A = w[iHar / 2], B = w[jHar / 2], d = A - B;
      const double sgn = (d < 0.) ? -1. : 1.;
      const double f =
        ((A && B) ? 2. : 1.) / (double)NbrPointsX * 0.5; // weight and 1/2
      MH_CouplingTable::Pair &P = T.pairs[(std::size_t)iHar * NbrHar + jHar];
      P.d = index(fabs(d));
      P.s = index(A + B);
      const int a = iHar % 2, b = jHar % 2;
      P.cd = P.sd = P.cs = P.ss = 0.;
      if(!a && !b) { P.cd = f; P.cs = f; }
      else if(!a && b) { P.sd = sgn * f; P.ss = -f; }
      else if(a && !b) { P.sd = -sgn * f; P.ss = -f; }
      else { P.cd = f; P.cs = -f; }
    }
  }
  T.NbrPuls = (int)puls.size();
  T.cosT.resize((std::size_t)T.NbrPuls * NbrPointsX);
  T.sinT.resize((std::size_t)T.NbrPuls * NbrPointsX);
  for(int k = 0; k < T.NbrPuls; k++)
    for(int iTime = 0; iTime < NbrPointsX; iTime++) {
      T.cosT[(std::size_t)k * NbrPointsX + iTime] = cos(puls[k] * t[iTime]);
      T.sinT[(std::size_t)k * NbrPointsX + iTime] = sin(puls[k] * t[iTime]);
    }
  return T;
}

// The integrals over the period of a function of time, given by its values D
// at the instants of the table (D[iTime * MAX_DIM + iVal], nVal components),
// times the time functions of each pair of harmonics iHar >= jHar >= OFFSET:
// E_D[(iHar * NbrHar + jHar) * MAX_DIM + iVal], with the weight of the pair
// (see MH_CouplingTable)
static void MH_GetCouplingIntegrals(const MH_CouplingTable &T, int NbrHar,
                                    int NbrPointsX, int OffSet, int nVal,
                                    const double *D, double *E_D)
{
  // the integrals with the cosine and the sine of the pulsations of the table
  static std::vector<double> C, S;
  C.resize((std::size_t)T.NbrPuls * MAX_DIM);
  S.resize((std::size_t)T.NbrPuls * MAX_DIM);
  for(int k = 0; k < T.NbrPuls; k++) {
    const double *ct = &T.cosT[(std::size_t)k * NbrPointsX];
    const double *st = &T.sinT[(std::size_t)k * NbrPointsX];
    for(int iVal = 0; iVal < nVal; iVal++) {
      double c = 0., s = 0.;
      for(int iTime = 0; iTime < NbrPointsX; iTime++) {
        const double d = D[(std::size_t)iTime * MAX_DIM + iVal];
        c += ct[iTime] * d;
        s += st[iTime] * d;
      }
      C[(std::size_t)k * MAX_DIM + iVal] = c;
      S[(std::size_t)k * MAX_DIM + iVal] = s;
    }
  }
  // and from them those with the time functions of each pair of harmonics
  for(int iHar = 0; iHar < NbrHar; iHar++)
    for(int jHar = OFFSET; jHar <= iHar; jHar++) {
      const MH_CouplingTable::Pair &P =
        T.pairs[(std::size_t)iHar * NbrHar + jHar];
      double *e = &E_D[((std::size_t)iHar * NbrHar + jHar) * MAX_DIM];
      for(int iVal = 0; iVal < nVal; iVal++)
        e[iVal] = P.cd * C[(std::size_t)P.d * MAX_DIM + iVal] +
                  P.sd * S[(std::size_t)P.d * MAX_DIM + iVal] +
                  P.cs * C[(std::size_t)P.s * MAX_DIM + iVal] +
                  P.ss * S[(std::size_t)P.s * MAX_DIM + iVal];
    }
}

void MH_GetCouplingIntegrals(int NbrPointsX, const double *t, int OffSet,
                             int nVal, const double *D, double *E_D)
{
  const int NbrHar = Current.NbrHar;
  MH_GetCouplingIntegrals(MH_GetCouplingTable(NbrHar, NbrPointsX, t), NbrHar,
                          NbrPointsX, OffSet, nVal, D, E_D);
}

// The DC harmonic (the cosine of the zero pulsation, NbrHar if there is none)
// and its sine, a dummy unknown (0 if there is no DC harmonic)
static void MH_GetDcHarmonic(int NbrHar, int *DcHarmonic, int *ZeroHarmonic)
{
  *DcHarmonic = NbrHar;
  *ZeroHarmonic = 0;
  for(int iPul = 0; iPul < NbrHar / 2; iPul++)
    if(!Current.DofData->Val_Pulsation[iPul]) {
      *DcHarmonic = 2 * iPul;
      *ZeroHarmonic = 2 * iPul + 1;
      return;
    }
}

// MHCouplingFromTime in a Galerkin term, 'f[{q}, ...] * Dof{q}, {q}' (see
// Cal_InitGalerkinTermOfFemEquation_MHBilinear): its elementary matrix is
// computed by GalerkinTerm (Cal_GalerkinTermOfFemEquation.cpp) like that of
// the other terms, except that it couples the harmonics. It is
// E_MH[((iDof * Nbr_Dof + jDof) * NbrHar + iHar) * NbrHar + jHar], for jHar <=
// iHar (it is symmetric in the harmonics), the integral over the element of
// the basis function iDof (the test function) times f times the basis function
// jDof, f being integrated over the period with the time functions of the two
// harmonics. It is also symmetric in the basis functions unless f is a
// nonsymmetric tensor. f is evaluated in time, at the instants of the period, with the
// field q of the current solution and the other arguments of f.

// The contribution of an integration point, with the values x of the basis
// functions (the test functions, which are the shape functions) and the weight
// of the point
void MH_AddBilinearTerm(struct Element *Element,
                        struct QuantityStorage *QuantityStorage_P0,
                        struct FemLocalTermActive *FI, int Nbr_Dof,
                        double (*x)[MAX_DIM], double weight, double *E_MH)
{
  const int NbrHar = Current.NbrHar;
  const int NbrPointsX = FI->MHBilinear_NbrPointsX;
  const int OffSet = FI->MHBilinear_HarOffSet;
  double **H = FI->MHBilinear_H;
  const double *t = FI->MHBilinear_t;
  struct QuantityStorage *QuantityStorage_P = FI->QuantityStorageDof_P;

  // the first argument of f: the field q of the Dof, at all the harmonics,
  // from the values of the Dofs in the current solution (the expression
  // written in its place is not evaluated)
  const int Type1 = Get_ValueFromForm(FI->Type_FormDof);
  const int nVal1 = NbrValues_Type(Type1);
  const int N = List_Nbr(FI->MHBilinear_WholeQuantity_L);
  std::vector<struct Value> MH_Values(std::max(N, 1));
  struct Value &q = MH_Values[0];
  Cal_ZeroValue(&q);
  q.Type = Type1;
  for(int j = 0; j < Nbr_Dof; j++)
    for(int k = 0; k < NbrHar; k += 2) {
      double re, im;
      Dof_GetComplexDofValue(QuantityStorage_P->FunctionSpace->DofData,
                             QuantityStorage_P->BasisFunction[j].Dof +
                               k / 2 * gCOMPLEX_INCREMENT,
                             &re, &im);
      for(int c = 0; c < nVal1; c++) {
        q.Val[MAX_DIM * k + c] += x[j][c] * re;
        q.Val[MAX_DIM * (k + 1) + c] += x[j][c] * im;
      }
    }

  // the other arguments
  for(int j = 1; j < N; j++) {
    List_T *WQ;
    List_Read(FI->MHBilinear_WholeQuantity_L, j, &WQ);
    Cal_WholeQuantity(Element, QuantityStorage_P0, WQ, Current.u, Current.v,
                      Current.w, -1, 0, &MH_Values[j]);
  }

  // f at the instants of the period (in the time domain, with the time of the
  // system restored afterwards)
  struct Expression *Expression_P = (struct Expression *)List_Pointer(
    Problem_S.Expression, FI->MHBilinear_Index);
  static std::vector<double> D, E_D;
  D.resize((std::size_t)NbrPointsX * MAX_DIM);
  E_D.resize((std::size_t)NbrHar * NbrHar * MAX_DIM);
  std::vector<struct Value> t_Values(std::max(N, 1));
  const double saveTime = Current.Time;
  int Type2 = SCALAR;
  Current.NbrHar = 1;
  for(int iTime = 0; iTime < NbrPointsX; iTime++) {
    Current.Time = t[iTime];
    for(int j = 0; j < N; j++)
      MH_ValueAtInstant(H, iTime, NbrHar, &MH_Values[j], &t_Values[j]);
    Get_ValueOfExpression(Expression_P, QuantityStorage_P0, Current.u,
                          Current.v, Current.w, &t_Values[0], N);
    Type2 = t_Values[0].Type;
    for(int iVal = 0; iVal < NbrValues_Type(Type2); iVal++)
      D[(std::size_t)iTime * MAX_DIM + iVal] = t_Values[0].Val[iVal];
  }
  Current.NbrHar = NbrHar;
  Current.Time = saveTime;

  // its integrals with the time functions of each pair of harmonics
  MH_GetCouplingIntegrals(MH_GetCouplingTable(NbrHar, NbrPointsX, t), NbrHar,
                          NbrPointsX, OffSet, NbrValues_Type(Type2), D.data(),
                          E_D.data());

  // times the basis functions (x[iDof] . f x[jDof])
  double (*Get_Product)(double *, double *, double *) =
    (double (*)(double *, double *, double *))
      Get_RealProductFunction_Type1xType2xType1(Type1, Type2);
  const bool symmetric = (Type2 != TENSOR);
  auto e_mh = [&](int iDof, int jDof, int iHar, int jHar) -> double & {
    return E_MH[(((std::size_t)iDof * Nbr_Dof + jDof) * NbrHar + iHar) *
                  NbrHar +
                jHar];
  };
  for(int iDof = 0; iDof < Nbr_Dof; iDof++)
    for(int jDof = 0; jDof <= iDof; jDof++)
      for(int iHar = 0; iHar < NbrHar; iHar++)
        for(int jHar = OFFSET; jHar <= iHar; jHar++) {
          double *f = &E_D[((std::size_t)iHar * NbrHar + jHar) * MAX_DIM];
          const double e = weight * Get_Product(x[iDof], f, x[jDof]);
          e_mh(iDof, jDof, iHar, jHar) += e;
          if(jDof != iDof)
            e_mh(jDof, iDof, iHar, jHar) +=
              symmetric ? e : weight * Get_Product(x[jDof], f, x[iDof]);
        }
}

// The assembly of the elementary matrix, on the unknowns of all the harmonics
// of the basis functions at once (see Dof_AssembleElementaryMatrix), in the
// Jacobian matrix (JacNL) or in the matrix of the system
void MH_AssembleBilinearTerm(struct FemLocalTermActive *FI, int Nbr_Dof,
                             double *E_MH)
{
  const int NbrHar = Current.NbrHar;
  const int OffSet = FI->MHBilinear_HarOffSet;
  struct QuantityStorage *QuantityStorage_P = FI->QuantityStorageDof_P;
  auto e_mh = [&](int iDof, int jDof, int iHar, int jHar) -> double & {
    return E_MH[(((std::size_t)iDof * Nbr_Dof + jDof) * NbrHar + iHar) *
                  NbrHar +
                jHar];
  };
  int iHar, DcHarmonic, ZeroHarmonic;
  MH_GetDcHarmonic(NbrHar, &DcHarmonic, &ZeroHarmonic);

  // the dummy sine term of the DC harmonic gets the same diagonal block as its
  // cosine term (instead of dummy 1's on the diagonal)
  if(ZeroHarmonic) {
    for(int iDof = 0; iDof < Nbr_Dof; iDof++)
      for(int jDof = 0; jDof < Nbr_Dof; jDof++)
        e_mh(iDof, jDof, ZeroHarmonic, ZeroHarmonic) =
          e_mh(iDof, jDof, DcHarmonic, DcHarmonic);
  }

  // The matrix is symmetric in the harmonics, except that the equations of the
  // harmonics other than DC have twice the weight of the DC one
  gMatrix *matrix;
  gVector *rhs = NULL;
  if(FI->MHBilinear_JacNL) { matrix = &Current.DofData->Jac; }
  else {
    matrix = &Current.DofData->A;
    rhs = &Current.DofData->b;
  }

  const int n = Nbr_Dof * NbrHar;
  static std::vector<struct Dof *> Dofs;
  static std::vector<double> M;
  Dofs.resize(n);
  M.assign((std::size_t)n * n, 0.);
  for(int iDof = 0; iDof < Nbr_Dof; iDof++)
    for(iHar = 0; iHar < NbrHar; iHar++)
      Dofs[iDof * NbrHar + iHar] =
        QuantityStorage_P->BasisFunction[iDof].Dof + iHar;
  auto m = [&](int iDof, int iHar, int jDof, int jHar) -> double & {
    return M[(std::size_t)(iDof * NbrHar + iHar) * n + jDof * NbrHar + jHar];
  };
  // (the weight of the pairs with the DC harmonic is that of its equation:
  // the equation of another harmonic gets twice the weight)
  auto weight = [&](int row, int col) {
    return (col == DcHarmonic && row != DcHarmonic) ? 2. : 1.;
  };
  for(int iDof = 0; iDof < Nbr_Dof; iDof++)
    for(int jDof = 0; jDof <= iDof; jDof++)
      for(iHar = 0; iHar < NbrHar; iHar++)
        for(int jHar = OFFSET; jHar <= iHar; jHar++) {
          const double e = e_mh(iDof, jDof, iHar, jHar);
          m(iDof, iHar, jDof, jHar) += weight(iHar, jHar) * e;
          if(iHar != jHar) m(iDof, jHar, jDof, iHar) += weight(jHar, iHar) * e;
          if(iDof != jDof) {
            const double et = e_mh(jDof, iDof, iHar, jHar);
            m(jDof, iHar, iDof, jHar) += weight(iHar, jHar) * et;
            if(iHar != jHar)
              m(jDof, jHar, iDof, iHar) += weight(jHar, iHar) * et;
          }
        }
  // (in real arithmetic: one unknown for each real and imaginary part, see
  // Cal_AssembleTerm for the assembly in complex arithmetic)
  if(!OffSet) {
    const double one[2] = {1., 0.};
    Dof_AssembleElementaryMatrix(n, Dofs.data(), n, Dofs.data(), 1, M.data(),
                                 n, one, matrix, rhs, NULL);
    return;
  }
  // with an offset, only the couplings that it keeps are assembled (the matrix
  // is then sparser)
  for(int a = 0; a < Nbr_Dof; a++)
    for(int b = 0; b < Nbr_Dof; b++)
      for(int ha = 0; ha < NbrHar; ha++)
        for(int hb = 0; hb < NbrHar; hb++) {
          iHar = std::max(ha, hb); // (for OFFSET)
          if(std::min(ha, hb) < OFFSET) continue;
          Dof_AssembleInMat(Dofs[a * NbrHar + ha], Dofs[b * NbrHar + hb], 1,
                            &m(a, ha, b, hb), matrix, rhs);
        }
}

#undef OFFSET

#endif
