// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.
//
// Contributor(s):
//   Johan Gyselinck
//

#include <algorithm>
#include <math.h>
#include "GetDPConfig.h"
#include "ProData.h"
#include "ProDefine.h"
#include "F.h"
#include "MallocUtils.h"
#include "Message.h"
#include "Cal_Quantity.h"

#if defined(HAVE_KERNEL)
#include "DofData.h"
#include "Get_Geometry.h"
#include "Get_FunctionValue.h"
#endif

#define TWO_PI 6.2831853071795865

#if defined(HAVE_KERNEL)

struct MH_InitData {
  int Case;
  int NbrPoints, NbrPointsX; // number of samples per smallest and fundamental
                             // period resp.
  struct DofData *DofData;
  // the pulsations of the system (which SetFrequency can change)
  double Pulsation[NBR_MAX_HARMONIC / 2 + 1];
  double **H, ***HH;
  double *t, *w;
};

static List_T *MH_InitData_L = NULL;

int fcmp_MH_InitData(const void *a, const void *b)
{
  int Result;
  if((Result = ((struct MH_InitData *)a)->DofData -
               ((struct MH_InitData *)b)->DofData) != 0)
    return Result;
  if((Result =
        ((struct MH_InitData *)a)->Case - ((struct MH_InitData *)b)->Case) != 0)
    return Result;
  if(((struct MH_InitData *)a)->Case != 3)
    Result = ((struct MH_InitData *)a)->NbrPoints -
             ((struct MH_InitData *)b)->NbrPoints;
  else
    Result = ((struct MH_InitData *)a)->NbrPointsX -
             ((struct MH_InitData *)b)->NbrPointsX;
  if(Result) return Result;
  for(int i = 0; i < NBR_MAX_HARMONIC / 2 + 1; i++) {
    double pa = ((struct MH_InitData *)a)->Pulsation[i];
    double pb = ((struct MH_InitData *)b)->Pulsation[i];
    if(pa != pb) return (pa < pb) ? -1 : 1;
  }
  return 0;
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
                     double ****HH_P, double **t_P, double **w_P)
{
#if !defined(HAVE_KERNEL)
  Message::Error("MH_Get_InitData requires Kernal");
#else
  int NbrHar, iPul, iTime, NbrPointsX;
  double *Val_Pulsation, MaxPuls, MinPuls;
  double **H, ***HH = 0, *t, *w;
  struct MH_InitData MH_InitData_S, *MH_InitData_P;

  MH_InitData_S.Case = Case;
  MH_InitData_S.DofData = Current.DofData;
  MH_InitData_S.NbrPoints = NbrPoints;
  MH_InitData_S.NbrPointsX = NbrPointsX = *NbrPointsX_P;
  for(int i = 0; i < NBR_MAX_HARMONIC / 2 + 1; i++)
    MH_InitData_S.Pulsation[i] =
      (i < Current.NbrHar / 2) ? Current.DofData->Val_Pulsation[i] : 0.;

  if(MH_InitData_L == NULL)
    MH_InitData_L = List_Create(1, 1, sizeof(struct MH_InitData));

  if((MH_InitData_P = (struct MH_InitData *)List_PQuery(
        MH_InitData_L, &MH_InitData_S, fcmp_MH_InitData))) {
    *H_P = MH_InitData_P->H;
    *HH_P = MH_InitData_P->HH;
    *t_P = MH_InitData_P->t;
    *w_P = MH_InitData_P->w;
    *NbrPointsX_P = MH_InitData_P->NbrPointsX;
    return;
  }

  NbrHar = Current.NbrHar;

  Val_Pulsation = Current.DofData->Val_Pulsation;
  MaxPuls = 0.;
  MinPuls = 1.e99;

  for(iPul = 0; iPul < NbrHar / 2; iPul++) {
    if(Val_Pulsation[iPul]) {
      MinPuls = std::min(Val_Pulsation[iPul], MinPuls);
      MaxPuls = std::max(Val_Pulsation[iPul], MaxPuls);
    }
  }

  if(Case != 3)
    NbrPointsX = (int)((MaxPuls / MinPuls * (double)NbrPoints));
  else
    NbrPoints = (int)((MinPuls / MaxPuls * (double)NbrPointsX));

  if(Case == 1)
    Message::Info(
      "MH_Get_InitData (MHFromTime) => NbrHar = %d  NbrPoints = %d|%d", NbrHar,
      NbrPoints, NbrPointsX);
  if(Case == 2)
    Message::Info(
      "MH_Get_InitData (MHCouplingFromTime) => NbrHar = %d  NbrPoints = %d|%d", NbrHar,
      NbrPoints, NbrPointsX);
  if(Case == 3)
    Message::Info(
      "MH_Get_InitData (HarmonicToTime) => NbrHar = %d  NbrPoints = %d|%d",
      NbrHar, NbrPoints, NbrPointsX);

  t = (double *)Malloc(sizeof(double) * NbrPointsX);

  if(Case != 3)
    for(iTime = 0; iTime < NbrPointsX; iTime++)
      t[iTime] = (double)iTime / (double)NbrPointsX / (MinPuls / TWO_PI);
  else
    for(iTime = 0; iTime < NbrPointsX; iTime++)
      t[iTime] = (double)iTime / ((double)NbrPointsX - 1.) / (MinPuls / TWO_PI);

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

  // (HH, the products of the time functions of the harmonics at the instants
  // of the period, is no longer built: MHCouplingFromTime combines the sines
  // and cosines of the sums and differences of the pulsations instead, see
  // MH_CouplingTable)

  *H_P = MH_InitData_S.H = H;
  *t_P = MH_InitData_S.t = t;
  *w_P = MH_InitData_S.w = w;
  *HH_P = MH_InitData_S.HH = HH;
  *NbrPointsX_P = MH_InitData_S.NbrPointsX = NbrPointsX;
  List_Add(MH_InitData_L, &MH_InitData_S);
#endif
}

// F_MHToTime0 (HarmonicToTime in PostOperation)

void F_MHToTime0(int init, struct Value *A, struct Value *V, int iTime,
                 int NbrPointsX, double *TimeMH)
{
  static double **H, ***HH, *t, *weight;
  int iVal, nVal, iHar;

  if(Current.NbrHar == 1) return;

  if(!init) MH_Get_InitData(3, 0, &NbrPointsX, &H, &HH, &t, &weight);

  *TimeMH = t[iTime];
  V->Type = A->Type;
  nVal = NbrValues_Type(A->Type);

  for(iVal = 0; iVal < nVal; iVal++) {
    V->Val[iVal] = 0;
    for(iHar = 0; iHar < Current.NbrHar; iHar++)
      V->Val[iVal] += H[iTime][iHar] * A->Val[iHar * MAX_DIM + iVal];
  }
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
  double **H, ***HH, *t, *weight;
  int NbrPointsX;
  MH_Get_InitData(1, NbrPoints, &NbrPointsX, &H, &HH, &t, &weight);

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
    for(int j = 0; j < N; j++) {
      int nVal1 = NbrValues_Type(MH_Inputs[j].Type);
      t_Values[j].Type = MH_Inputs[j].Type;
      for(int iVal = 0; iVal < nVal1; iVal++) {
        t_Values[j].Val[iVal] = 0.;
        for(int iHar = 0; iHar < NbrHar; iHar++)
          t_Values[j].Val[iVal] +=
            H[iTime][iHar] * MH_Inputs[j].Val[iHar * MAX_DIM + iVal];
      }
    }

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
                  &FI->MHBilinear_HH, &FI->MHBilinear_t, &FI->MHBilinear_w);
}

// The first harmonic coupled with the harmonic iHar, with the offset of the
// frequencies of MHCouplingFromTime (0 without offset)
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
  const struct DofData *DofData = nullptr;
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
  static std::vector<MH_CouplingTable> tables;
  for(auto &T : tables)
    if(T.DofData == Current.DofData && T.NbrHar == NbrHar &&
       T.NbrPointsX == NbrPointsX)
      return T;
  tables.emplace_back();
  MH_CouplingTable &T = tables.back();
  T.DofData = Current.DofData;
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

void Cal_GalerkinTermOfFemEquation_MHBilinear(
  struct Element *Element, struct EquationTerm *EquationTerm_P,
  struct QuantityStorage *QuantityStorage_P0)
{
  struct FemLocalTermActive *FI;
  struct QuantityStorage *QuantityStorage_P;
  struct IntegrationCase *IntegrationCase_P;
  struct Quadrature *Quadrature_P;

  int Nbr_Dof, NbrHar;
  StackArray<double[MAX_DIM], NBR_BASISFUNCTIONS_ON_STACK> vBFuDof, vBFxDof;
  StackArray<double[NBR_MAX_HARMONIC], NBR_BASISFUNCTIONS_ON_STACK> Val_Dof;
  double Val[3 * NBR_MAX_HARMONIC]; // 3 components for each harmonic

  int i, j, k, Type_Dimension, Nbr_IntPoints, i_IntPoint;
  int iTime, iDof, jDof, iHar, jHar, nVal1, nVal2 = 0, iVal1, iVal2, Type1;
  double **H, *t, weightIntPoint;
  int NbrPointsX, OffSet;
  struct Expression *Expression_P;

  int iPul, ZeroHarmonic, DcHarmonic;

  typedef void (*BF_Function)(struct Element *Element, int NumEntity, double u,
                              double v, double w, double Value[]);
  StackArray<BF_Function, NBR_BASISFUNCTIONS_ON_STACK> xFunctionBFDof;
  double (*Get_Jacobian)(struct Element *, MATRIX3x3 *);
  void (*Get_IntPoint)(int, int, double *, double *, double *, double *);
  double (*Get_Product)(double *, double *, double *) = 0;

  FI = EquationTerm_P->Case.LocalTerm.Active;
  QuantityStorage_P = FI->QuantityStorageDof_P;

  // Get FunctionValue for test functions

  if(!(Nbr_Dof = QuantityStorage_P->NbrElementaryBasisFunction)) { return; }

  vBFuDof.resize(Nbr_Dof);
  vBFxDof.resize(Nbr_Dof);
  Val_Dof.resize(Nbr_Dof);
  xFunctionBFDof.resize(Nbr_Dof);

  NbrHar = Current.NbrHar;

  // the elementary matrix of each pair of basis functions and of harmonics,
  // E_MH[((iDof * Nbr_Dof + jDof) * NbrHar + iHar) * NbrHar + jHar] (jDof <=
  // iDof and jHar <= iHar), and the integrals over the period of the function
  // times the time functions of each pair of harmonics, E_D[(iHar * NbrHar +
  // jHar) * MAX_DIM + iVal2]
  static std::vector<double> E_MH, E_D, D, C, S;
  E_MH.assign((std::size_t)Nbr_Dof * Nbr_Dof * NbrHar * NbrHar, 0.);
  E_D.resize((std::size_t)NbrHar * NbrHar * MAX_DIM);
  auto e_mh = [&](int iDof, int jDof, int iHar, int jHar) -> double & {
    return E_MH[(((std::size_t)iDof * Nbr_Dof + jDof) * NbrHar + iHar) *
                  NbrHar + jHar];
  };

  Get_FunctionValue(Nbr_Dof, (void (**)())xFunctionBFDof.data(),
                    EquationTerm_P->Case.LocalTerm.Term.TypeOperatorDof,
                    QuantityStorage_P, &FI->Type_FormDof);

  for(j = 0; j < Nbr_Dof; j++)
    for(k = 0; k < NbrHar; k += 2)
      Dof_GetComplexDofValue(QuantityStorage_P->FunctionSpace->DofData,
                             QuantityStorage_P->BasisFunction[j].Dof +
                               k / 2 * gCOMPLEX_INCREMENT,
                             &Val_Dof[j][k], &Val_Dof[j][k + 1]);

  nVal1 = NbrValues_Type(Type1 = Get_ValueFromForm(FI->Type_FormDof));

  // Get Jacobian Method

  i = 0;
  while((i < FI->NbrJacobianCase) &&
        ((j = (FI->JacobianCase_P0 + i)->RegionIndex) >= 0) &&
        !List_Search(
          ((struct Group *)List_Pointer(Problem_S.Group, j))->InitialList,
          &Element->Region, fcmp_int))
    i++;

  if(i == FI->NbrJacobianCase)
    Message::Error("Undefined Jacobian in Region %d", Element->Region);

  Element->JacobianCase = FI->JacobianCase_P0 + i;

  Get_Jacobian =
    (double (*)(struct Element *, MATRIX3x3 *))Get_JacobianFunction(
      Element->JacobianCase->TypeJacobian, Element->Type, &Type_Dimension);

  if(FI->Flag_ChangeCoord) Get_NodesCoordinatesOfElement(Element);

  // integration in space

  IntegrationCase_P =
    Get_IntegrationCase(Element, FI->IntegrationCase_L, FI->CriterionIndex);

  switch(IntegrationCase_P->Type) {
  case ANALYTIC:
    Message::Error("Analytical integration not implemented for MHCouplingFromTime");
  }

  Quadrature_P = Get_QuadratureOfElement(
    IntegrationCase_P, Element,
    2 * Get_IntegrationDegree(
          Element, FI->QuantityStorageEqu_P,
          EquationTerm_P->Case.LocalTerm.Term.TypeOperatorEqu) +
      Get_GeometricIntegrationDegree(Element));

  if(!Quadrature_P)
    Message::Error("Unknown type of Element (%s) for Integration method (%s)",
                   Get_StringForDefine(Element_Type, Element->Type),
                   ((struct IntegrationMethod *)List_Pointer(
                      Problem_S.IntegrationMethod,
                      EquationTerm_P->Case.LocalTerm.IntegrationMethodIndex))
                     ->Name);

  Nbr_IntPoints = Quadrature_P->NumberOfPoints;
  Get_IntPoint = (void (*)(int, int, double *, double *, double *,
                           double *))Quadrature_P->Function;

  // integration in fundamental time period

  NbrPointsX = FI->MHBilinear_NbrPointsX;
  H = FI->MHBilinear_H;
  t = FI->MHBilinear_t;
  Expression_P = (struct Expression *)List_Pointer(Problem_S.Expression,
                                                   FI->MHBilinear_Index);
  OffSet = FI->MHBilinear_HarOffSet;
  const MH_CouplingTable &T = MH_GetCouplingTable(NbrHar, NbrPointsX, t);
  D.resize((std::size_t)NbrPointsX * MAX_DIM);
  C.resize((std::size_t)T.NbrPuls * MAX_DIM);
  S.resize((std::size_t)T.NbrPuls * MAX_DIM);

  // special treatment of DC-term and associated dummy sinus-term
  DcHarmonic = NbrHar;
  ZeroHarmonic = 0;
  for(iPul = 0; iPul < NbrHar / 2; iPul++)
    if(!Current.DofData->Val_Pulsation[iPul]) {
      DcHarmonic = 2 * iPul;
      ZeroHarmonic = 2 * iPul + 1;
      break;
    }

  // the function is evaluated at the instants of the period (the time of the
  // system is restored afterwards)
  const double saveTime = Current.Time;

  // volume integration over element
  for(i_IntPoint = 0; i_IntPoint < Nbr_IntPoints; i_IntPoint++) {
    Get_IntPoint(Nbr_IntPoints, i_IntPoint, &Current.u, &Current.v, &Current.w,
                 &weightIntPoint);

    if(FI->Flag_ChangeCoord) {
      Get_BFGeoElement(Element, Current.u, Current.v, Current.w);

      Element->DetJac = Get_Jacobian(Element, &Element->Jac);
      weightIntPoint *= fabs(Element->DetJac);

      if(FI->Flag_InvJac)
        Get_InverseMatrix(Type_Dimension, Element->Type, Element->DetJac,
                          &Element->Jac, &Element->InvJac);
    }

    // Test and shape Functions (are the same)
    for(i = 0; i < Nbr_Dof; i++) {
      xFunctionBFDof[i](
        Element, QuantityStorage_P->BasisFunction[i].NumEntityInElement + 1,
        Current.u, Current.v, Current.w, vBFuDof[i]);
      ((void (*)(struct Element *, double *,
                 double *))FI->xChangeOfCoordinatesEqu)(Element, vBFuDof[i],
                                                        vBFxDof[i]);
    }

    switch(Type1) {
    case SCALAR:
      for(k = 0; k < NbrHar; k++) {
        Val[k] = 0.;
        for(j = 0; j < Nbr_Dof; j++) Val[k] += vBFxDof[j][0] * Val_Dof[j][k];
      }
      break;
    case VECTOR:
      for(k = 0; k < NbrHar; k++) {
        Val[3 * k] = Val[3 * k + 1] = Val[3 * k + 2] = 0.;
        for(j = 0; j < Nbr_Dof; j++) {
          Val[3 * k] += vBFxDof[j][0] * Val_Dof[j][k];
          Val[3 * k + 1] += vBFxDof[j][1] * Val_Dof[j][k];
          Val[3 * k + 2] += vBFxDof[j][2] * Val_Dof[j][k];
        }
      }
      break;
    }

    // evaluate additional (multi-harmonic) arguments
    int N = List_Nbr(FI->MHBilinear_WholeQuantity_L);

    std::vector<struct Value> MH_Values(N);
    for(int j = 1; j < N; j++) {
      List_T *WQ;
      List_Read(FI->MHBilinear_WholeQuantity_L, j, &WQ);
      Cal_WholeQuantity(Element, QuantityStorage_P0, WQ, Current.u, Current.v,
                        Current.w, -1, 0, &MH_Values[j]);
    }

    Current.NbrHar = 1; // evaluation in time domain

    std::vector<struct Value> t_Values(N + 1); // in case N==0

    // the function at the instants of the fundamental period
    for(iTime = 0; iTime < NbrPointsX; iTime++) {
      Current.Time = t[iTime];

      t_Values[0].Type = Type1;
      for(iVal1 = 0; iVal1 < nVal1; iVal1++) {
        t_Values[0].Val[iVal1] = 0;
        for(iHar = 0; iHar < NbrHar; iHar++)
          t_Values[0].Val[iVal1] += H[iTime][iHar] * Val[iHar * nVal1 + iVal1];
      }
      for(int j = 1; j < N; j++) {
        int nVal1 = NbrValues_Type(MH_Values[j].Type);
        t_Values[j].Type = MH_Values[j].Type;
        for(int iVal = 0; iVal < nVal1; iVal++) {
          t_Values[j].Val[iVal] = 0.;
          for(int iHar = 0; iHar < NbrHar; iHar++)
            t_Values[j].Val[iVal] +=
              H[iTime][iHar] * MH_Values[j].Val[iHar * MAX_DIM + iVal];
        }
      }

      Get_ValueOfExpression(Expression_P, QuantityStorage_P0, Current.u,
                            Current.v, Current.w, &t_Values[0], N);

      if(!iTime && !i_IntPoint) {
        nVal2 = NbrValues_Type(t_Values[0].Type);
        Get_Product = (double (*)(double *, double *, double *))
          Get_RealProductFunction_Type1xType2xType1(Type1, t_Values[0].Type);
      }
      for(iVal2 = 0; iVal2 < nVal2; iVal2++)
        D[(std::size_t)iTime * MAX_DIM + iVal2] = t_Values[0].Val[iVal2];
    }

    // its integrals with the cosine and the sine of the pulsations of the
    // table, and from them those with the time functions of each pair of
    // harmonics (see MH_CouplingTable)
    for(k = 0; k < T.NbrPuls; k++) {
      const double *ct = &T.cosT[(std::size_t)k * NbrPointsX];
      const double *st = &T.sinT[(std::size_t)k * NbrPointsX];
      for(iVal2 = 0; iVal2 < nVal2; iVal2++) {
        double c = 0., s = 0.;
        for(iTime = 0; iTime < NbrPointsX; iTime++) {
          const double d = D[(std::size_t)iTime * MAX_DIM + iVal2];
          c += ct[iTime] * d;
          s += st[iTime] * d;
        }
        C[(std::size_t)k * MAX_DIM + iVal2] = c;
        S[(std::size_t)k * MAX_DIM + iVal2] = s;
      }
    }
    for(iHar = 0; iHar < NbrHar; iHar++)
      for(jHar = OFFSET; jHar <= iHar; jHar++) {
        const MH_CouplingTable::Pair &P =
          T.pairs[(std::size_t)iHar * NbrHar + jHar];
        double *e = &E_D[((std::size_t)iHar * NbrHar + jHar) * MAX_DIM];
        for(iVal2 = 0; iVal2 < nVal2; iVal2++)
          e[iVal2] = P.cd * C[(std::size_t)P.d * MAX_DIM + iVal2] +
                     P.sd * S[(std::size_t)P.d * MAX_DIM + iVal2] +
                     P.cs * C[(std::size_t)P.s * MAX_DIM + iVal2] +
                     P.ss * S[(std::size_t)P.s * MAX_DIM + iVal2];
      }

    for(iDof = 0; iDof < Nbr_Dof; iDof++)
      for(jDof = 0; jDof <= iDof; jDof++)
        for(iHar = 0; iHar < NbrHar; iHar++)
          for(jHar = OFFSET; jHar <= iHar; jHar++)
            e_mh(iDof, jDof, iHar, jHar) +=
              weightIntPoint *
              Get_Product(vBFxDof[iDof],
                          &E_D[((std::size_t)iHar * NbrHar + jHar) * MAX_DIM],
                          vBFxDof[jDof]);

    Current.NbrHar = NbrHar;
  } // for i_IntPoint ...

  Current.Time = saveTime;

  // the dummy sine term of the DC harmonic gets the same diagonal block as its
  // cosine term (instead of dummy 1's on the diagonal)
  if(ZeroHarmonic) {
    for(iDof = 0; iDof < Nbr_Dof; iDof++)
      for(jDof = 0; jDof <= iDof; jDof++)
        e_mh(iDof, jDof, ZeroHarmonic, ZeroHarmonic) =
          e_mh(iDof, jDof, DcHarmonic, DcHarmonic);
  }

  // The elementary matrix of the term, on the unknowns of all the harmonics
  // of the basis functions, assembled at once (see Dof_AssembleElementaryMatrix)
  // in the Jacobian matrix (or in the matrix of the system). The matrix is
  // symmetric, except that the equations of the harmonics other than DC have
  // twice the weight of the DC one.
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
  for(iDof = 0; iDof < Nbr_Dof; iDof++)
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
  for(iDof = 0; iDof < Nbr_Dof; iDof++)
    for(jDof = 0; jDof <= iDof; jDof++)
      for(iHar = 0; iHar < NbrHar; iHar++)
        for(jHar = OFFSET; jHar <= iHar; jHar++) {
          const double e = e_mh(iDof, jDof, iHar, jHar);
          m(iDof, iHar, jDof, jHar) += weight(iHar, jHar) * e;
          if(iHar != jHar) m(iDof, jHar, jDof, iHar) += weight(jHar, iHar) * e;
          if(iDof != jDof) {
            m(jDof, iHar, iDof, jHar) += weight(iHar, jHar) * e;
            if(iHar != jHar)
              m(jDof, jHar, iDof, iHar) += weight(jHar, iHar) * e;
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
