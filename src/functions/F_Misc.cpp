// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include <algorithm>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "GetDPConfig.h"
#include "ProData.h"
#include "ProParser.h"
#include "F.h"
#include "Message.h"
#include "OS.h"
#include "Cal_Value.h"
#include "Cal_Quantity.h"

void F_Printf(F_ARG)
{
  Print_Value(A);
  printf("\n");
}

void F_Rand(F_ARG)
{
  int k;

  if(A->Type != SCALAR)
    Message::Error("Non scalar argument for function 'Rand");

  V->Val[0] = A->Val[0] * (double)rand() / (double)RAND_MAX;

  if(Current.NbrHar != 1) {
    V->Val[MAX_DIM] = 0.;
    for(k = 2; k < std::min(NBR_MAX_HARMONIC, Current.NbrHar); k += 2) {
      V->Val[MAX_DIM * k] = V->Val[0];
      V->Val[MAX_DIM * (k + 1)] = V->Val[MAX_DIM];
    }
  }

  V->Type = SCALAR;
}

void F_CompElementNum(F_ARG)
{
  if(!Current.Element || !Current.ElementSource)
    Message::Error("Uninitialized Element in 'F_CompElementNum'");

  V->Type = SCALAR;
  V->Val[0] = (Current.Element->Num == Current.ElementSource->Num);
  if(Current.NbrHar > 1) Cal_SetHarmonicValue(V);
}

void F_ElementNum(F_ARG)
{
  if(!Current.Element)
    Message::Error("Uninitialized Element in 'F_ElementNum'");

  V->Type = SCALAR;
  V->Val[0] = Current.Element->Num;
  if(Current.NbrHar > 1) Cal_SetHarmonicValue(V);
}

void F_QuadraturePointIndex(F_ARG)
{
  V->Type = SCALAR;
  V->Val[0] = Current.QuadraturePointIndex;
  if(Current.NbrHar > 1) Cal_SetHarmonicValue(V);
}

// Values shared by the terms of an element at the same quadrature point:
// SetQuadraturePointValue[value, slot] stores (and returns) value,
// QuadraturePointValue[slot] reads it back.  Faster than SetVariable /
// GetVariable (no string key, no export), and a value stored for another
// element is an error, not a stale value.
struct QuadraturePointValue {
  int ElementNum;
  struct Value Value;
};

static std::vector<std::vector<struct QuadraturePointValue> >
  QuadraturePointValues;

void F_SetQuadraturePointValue(F_ARG)
{
  if((A + 1)->Type != SCALAR || (A + 1)->Val[0] < 0) {
    Message::Error("Slot of SetQuadraturePointValue must be a nonnegative "
                   "scalar");
    return;
  }
  std::size_t slot = (std::size_t)(A + 1)->Val[0];
  std::size_t qp = (std::size_t)Current.QuadraturePointIndex;
  if(slot >= QuadraturePointValues.size())
    QuadraturePointValues.resize(slot + 1);
  std::vector<struct QuadraturePointValue> &v = QuadraturePointValues[slot];
  if(qp >= v.size()) v.resize(qp + 1);
  v[qp].ElementNum = Current.Element ? Current.Element->Num : -1;
  Cal_CopyValue(A, &v[qp].Value);
  Cal_CopyValue(A, V);
}

void F_QuadraturePointValue(F_ARG)
{
  std::size_t slot = (A->Type == SCALAR && A->Val[0] >= 0) ?
                       (std::size_t)A->Val[0] : QuadraturePointValues.size();
  std::size_t qp = (std::size_t)Current.QuadraturePointIndex;
  int ele = Current.Element ? Current.Element->Num : -1;
  if(slot >= QuadraturePointValues.size() ||
     qp >= QuadraturePointValues[slot].size() ||
     QuadraturePointValues[slot][qp].ElementNum != ele) {
    Message::Error("QuadraturePointValue[%g]: no value stored for element "
                   "%d at quadrature point %d", A->Val[0], ele, (int)qp);
    Cal_ZeroValue(V);
    V->Type = SCALAR;
    return;
  }
  Cal_CopyValue(&QuadraturePointValues[slot][qp].Value, V);
}

void F_GetCpuTime(F_ARG)
{
  double s = 0.;
  std::size_t mem = 0;
  GetResources(&s, &mem);
  V->Type = SCALAR;
  V->Val[0] = s;
  if(Current.NbrHar > 1) Cal_SetHarmonicValue(V);
}

void F_GetWallClockTime(F_ARG)
{
  V->Type = SCALAR;
  V->Val[0] = Message::GetWallClockTime();
  if(Current.NbrHar > 1) Cal_SetHarmonicValue(V);
}

void F_GetMemory(F_ARG)
{
  double s = 0.;
  std::size_t mem = 0;
  GetResources(&s, &mem);
  double val = (double)mem / 1024. / 1024.;
  V->Type = SCALAR;
  V->Val[0] = val;
  if(Current.NbrHar > 1) Cal_SetHarmonicValue(V);
}

void F_GetRank(F_ARG)
{
  V->Type = SCALAR;
  V->Val[0] = Message::GetCommRank();
  if(Current.NbrHar > 1) Cal_SetHarmonicValue(V);
}

void F_SetNumberRunTime(F_ARG)
{
  double val = A->Val[0];
  int type = A->Type;

  for(int k = 0; k < Current.NbrHar; k++) V->Val[MAX_DIM * k] = 0.;
  V->Type = SCALAR;
  if(type != SCALAR) {
    Message::Error("Non scalar argument for function 'SetNumberRunTime'");
    return;
  }
  if(!Fct->String) {
    Message::Error(
      "Missing ONELAB variable name: use SetNumberRunTime[value]{\"name\"}");
    return;
  }

  Message::SetOnelabNumber(Fct->String, val);
  V->Val[0] = val;
  if(Current.NbrHar > 1) Cal_SetHarmonicValue(V);
}

void F_SetNumberRunTimeWithChoices(F_ARG)
{
  double val = A->Val[0];
  int type = A->Type;

  for(int k = 0; k < Current.NbrHar; k++) V->Val[MAX_DIM * k] = 0.;
  V->Type = SCALAR;
  if(type != SCALAR) {
    Message::Error("Non scalar argument for function 'SetNumberRunTime'");
    return;
  }
  if(!Fct->String) {
    Message::Error(
      "Missing ONELAB variable name: use SetNumberRunTime[value]{\"name\"}");
    return;
  }

  std::vector<double> v(1, val);
  Message::AddOnelabNumberChoice(Fct->String, v);
  V->Val[0] = val;
  if(Current.NbrHar > 1) Cal_SetHarmonicValue(V);
}

void F_GetNumberRunTime(F_ARG)
{
  if(Fct->NbrArguments) { Cal_CopyValue(A, V); }
  else {
    for(int k = 0; k < Current.NbrHar; k++) V->Val[MAX_DIM * k] = 0.;
    V->Type = SCALAR;
  }
  if(!Fct->String) {
    Message::Error(
      "Missing ONELAB variable name: use GetNumberRunTime[]{\"name\"}");
    return;
  }
  if(Message::UseOnelab()) {
    V->Val[0] = Message::GetOnelabNumber(Fct->String);
    if(Current.NbrHar > 1 && V->Type == SCALAR) Cal_SetHarmonicValue(V);
  }
}

void F_SetVariable(F_ARG)
{
  if(!Fct->String) {
    Message::Error(
      "Missing runtime variable name: use SetVariable[...]{$name}");
    return;
  }

  if(Fct->NbrArguments < 1) {
    Message::Error("Missing argument in SetVariable[...]{$name}");
    return;
  }

  Cal_CopyValue(A, V);

  char tmp[256];
  strcpy(tmp, Fct->String);
  for(int i = 1; i < Fct->NbrArguments; i++) {
    if((A + i)->Type != SCALAR) {
      Message::Error("Non-scalar argument in SetVariable");
      return;
    }
    char tmp2[256];
    sprintf(tmp2, "_%g", (A + i)->Val[0]);
    strcat(tmp, tmp2);
  }
  Cal_StoreInVariable(V, tmp);
}

void F_SetCumulativeVariable(F_ARG)
{
  if(!Fct->String) {
    Message::Error("Missing runtime variable name: use "
                   "SetCumulativeVariable[...]{$name}");
    return;
  }

  if(Fct->NbrArguments < 1) {
    Message::Error("Missing argument in SetCumulativeVariable[...]{$name}");
    return;
  }

  Cal_CopyValue(A, V);

  char tmp[256];
  strcpy(tmp, Fct->String);
  for(int i = 1; i < Fct->NbrArguments; i++) {
    if((A + i)->Type != SCALAR) {
      Message::Error("Non-scalar argument in SetCumulativeVariable");
      return;
    }
    char tmp2[256];
    sprintf(tmp2, "_%g", (A + i)->Val[0]);
    strcat(tmp, tmp2);
  }

  // (a missing variable is zero, whatever the type of the value)
  std::map<std::string, struct Value> &values = Get_AllValueSaved();
  auto it = values.find(tmp);
  if(it != values.end()) Cal_AddValue(V, &it->second, V);

  Cal_StoreInVariable(V, tmp);
}

void F_GetVariable(F_ARG)
{
  if(!Fct->String) {
    Message::Error(
      "Missing runtime variable name: use GetVariable[...]{$name}");
    return;
  }

  char tmp[256];
  strcpy(tmp, Fct->String);
  for(int i = 0; i < Fct->NbrArguments; i++) {
    if((A + i)->Type != SCALAR) {
      Message::Error("Non-scalar argument in GetVariable");
      return;
    }
    char tmp2[256];
    sprintf(tmp2, "_%g", (A + i)->Val[0]);
    strcat(tmp, tmp2);
  }

  Cal_GetValueSaved(V, tmp);
}

void F_ValueFromMap(F_ARG)
{
  if(!Fct->String) {
    Message::Error("Missing map name: use ValueFromMap[key]{name}");
    return;
  }
  if(Fct->NbrArguments != 1 || A->Type != SCALAR) {
    Message::Error("ValueFromMap requires a single scalar argument");
    return;
  }

  std::map<int, std::vector<double> > &table(GetDPNumbersMap[Fct->String]);
  int key = (int)A->Val[0];
  std::vector<double> &val(table[key]);
  if(val.size() == 0) {
    Message::Error("No entry found in map '%s' for key '%d'",
                   Fct->String, key);
    return;
  }
  if(val.size() == 1) {
    V->Val[0] = val[0];
    V->Type = SCALAR;
    if(Current.NbrHar > 1) Cal_SetHarmonicValue(V);
    return;
  }
  else {
    Message::Error("ValueFromMap should updated to handle values of size %zu",
                   val.size());
  }
}

void F_ValueFromTable(F_ARG)
{
  if(!Fct->String) {
    Message::Error(
      "Missing ElementTable or NodeTable name: use ValueFromTable[...]{name}");
    return;
  }

  std::map<int, std::vector<double> > &table(GetDPNumbersMap[Fct->String]);
  std::vector<double> &val(table[Current.NumEntity]);
  if(val.size() == 1) {
    V->Val[0] = val[0];
    V->Type = SCALAR;
    if(Current.NbrHar > 1) Cal_SetHarmonicValue(V);
    return;
  }

  // if no value is found, return as default the first argument of the function
  for(int i = 0; i < Fct->NbrArguments; i++) {
    if(i != 0) {
      Message::Warning("Ignoring %d-th argument in ValueFromTable", i + 1);
      continue;
    }
    if((A + i)->Type != SCALAR) {
      Message::Error("Non-scalar default argument in ValueFromTable");
      return;
    }
    Cal_CopyValue(A + i, V);
    return;
  }

  Message::Warning("Missing table data or default value in ValueFromTable");
  V->Val[0] = 0.;
  V->Type = SCALAR;
  if(Current.NbrHar > 1) Cal_SetHarmonicValue(V);
}

void F_ValueFromFile(F_ARG)
{
  V->Val[0] = 0.;
  V->Type = SCALAR;
  if(Current.NbrHar > 1) Cal_SetHarmonicValue(V);

  if(!Fct->String) {
    Message::Error("Missing filename: use ValueFromFile[]{filename}");
    return;
  }

  FILE *fp = FOpen(Fix_RelativePath(Fct->String).c_str(), "r");
  if(!fp) {
    Message::Error("Could not open file '%s'", Fct->String);
    return;
  }
  double val;
  if(fscanf(fp, "%lf", &val) != 1) {
    Message::Error("Could not read value from file '%s'", Fct->String);
    fclose(fp);
    return;
  }
  fclose(fp);
  V->Val[0] = val;
  if(Current.NbrHar > 1) Cal_SetHarmonicValue(V);
}

// Helpers for the force functions below, evaluated for the node
// Current.NumEntity of the current element

// Local index of the node in the current element, or -1 if the node is not in
// the element; if assDiag is set, flag the term for diagonal assembly
// (provisional)
static int LocalNodeIndex(const char *name, bool assDiag)
{
  if(!Current.Element) Message::Error("Uninitialized Element in '%s'", name);

  if(assDiag) Current.flagAssDiag = 1; // provisional

  int numNode = Current.NumEntity;

  int i = 0;
  while(i < Current.Element->GeoElement->NbrNodes &&
        Current.Element->GeoElement->NumNodes[i] != numNode)
    i++;

  return (i < Current.Element->GeoElement->NbrNodes) ? i : -1;
}

// Gradient of the shape function of local node i, multiplied by the
// determinant of the Jacobian (cofactors of the Jacobian times dndu[i]);
// returns false, with a warning, if the determinant is zero
static bool NodeGradient(const char *name, int i, double gn[3], double &detJac)
{
  detJac = Current.Element->DetJac;
  const MATRIX3x3 &Jac = Current.Element->Jac;
  const double *dndu = Current.Element->dndu[i];

  gn[0] = dndu[0] * (Jac.c22 * Jac.c33 - Jac.c23 * Jac.c32) -
          dndu[1] * (Jac.c12 * Jac.c33 - Jac.c13 * Jac.c32) +
          dndu[2] * (Jac.c12 * Jac.c23 - Jac.c22 * Jac.c13);

  gn[1] = -dndu[0] * (Jac.c21 * Jac.c33 - Jac.c23 * Jac.c31) +
          dndu[1] * (Jac.c11 * Jac.c33 - Jac.c13 * Jac.c31) -
          dndu[2] * (Jac.c11 * Jac.c23 - Jac.c13 * Jac.c21);

  gn[2] = dndu[0] * (Jac.c21 * Jac.c32 - Jac.c22 * Jac.c31) -
          dndu[1] * (Jac.c11 * Jac.c32 - Jac.c12 * Jac.c31) +
          dndu[2] * (Jac.c11 * Jac.c22 - Jac.c12 * Jac.c21);

  if(detJac == 0) {
    Message::Warning("Zero determinant in '%s'", name);
    return false;
  }
  return true;
}

// Both of the above: false if the node is not in the element or if the
// determinant is zero
static bool NodeShapeGradient(const char *name, bool assDiag, double gn[3],
                              double &detJac)
{
  int i = LocalNodeIndex(name, assDiag);
  return i >= 0 && NodeGradient(name, i, gn, detJac);
}

// Squares (F[0..2]) and cross products (F[3] = xy, F[4] = yz, F[5] = zx) of
// the components of the vector A
static void ProductsOfVector(const struct Value *A, double F[6])
{
  for(int j = 0; j < 3; j++) {
    F[j] = A->Val[j] * A->Val[j];
    F[j + 3] = A->Val[j] * A->Val[(j < 2) ? j + 1 : 0];
  }
}

static void SetVector(struct Value *V, const double s[3])
{
  V->Type = VECTOR;
  V->Val[0] = s[0];
  V->Val[1] = s[1];
  V->Val[2] = s[2];
  // a real value, the same at all the frequencies (V can be the argument:
  // its imaginary part must not be left in the result)
  if(Current.NbrHar > 1) Cal_SetHarmonicValue(V);
}

void F_VirtualWork(F_ARG)
{
  double DetJac, DetJac_dx[3], squF[6];
  double s[3] = {0., 0., 0.};

  if(NodeShapeGradient("F_VirtualWork", true, DetJac_dx, DetJac)) {
    ProductsOfVector(A, squF);

    s[0] = (DetJac_dx[0] * (-squF[0] + squF[1] + squF[2]) -
            2 * DetJac_dx[1] * squF[3] - 2 * DetJac_dx[2] * squF[5]) /
           DetJac;

    s[1] = (DetJac_dx[1] * (squF[0] - squF[1] + squF[2]) -
            2 * DetJac_dx[0] * squF[3] - 2 * DetJac_dx[2] * squF[4]) /
           DetJac;

    s[2] = (DetJac_dx[2] * (squF[0] + squF[1] - squF[2]) -
            2 * DetJac_dx[0] * squF[5] - 2 * DetJac_dx[1] * squF[4]) /
           DetJac;
  }

  SetVector(V, s);
}

void F_NodeForceDensity(F_ARG)
{
  double DetJac, Grad_n[3];
  double s11 = 0., s12 = 0., s13 = 0.;
  double s21 = 0., s22 = 0., s23 = 0.;
  double s31 = 0., s32 = 0., s33 = 0.;
  double s[3] = {0., 0., 0.};

  int i = LocalNodeIndex("F_NodeForceDensity", true);

  if(i >= 0) {
    if(A->Type == TENSOR_SYM) {
      s11 = A->Val[0];
      s12 = A->Val[1];
      s13 = A->Val[2];
      s21 = s12;
      s22 = A->Val[3];
      s23 = A->Val[4];
      s31 = s13;
      s32 = s23;
      s33 = A->Val[5];
    }
    else if(A->Type == TENSOR) {
      s11 = A->Val[0];
      s12 = A->Val[1];
      s13 = A->Val[2];
      s21 = A->Val[3];
      s22 = A->Val[4];
      s23 = A->Val[5];
      s31 = A->Val[6];
      s32 = A->Val[7];
      s33 = A->Val[8];
    }
    else {
      Message::Error("Unknown tensor type in 'F_NodeForceDensity'");
    }

    if(NodeGradient("F_NodeForceDensity", i, Grad_n, DetJac)) {
      s[0] = (Grad_n[0] * s11 + Grad_n[1] * s12 + Grad_n[2] * s13) / DetJac;
      s[1] = (Grad_n[0] * s21 + Grad_n[1] * s22 + Grad_n[2] * s23) / DetJac;
      s[2] = (Grad_n[0] * s31 + Grad_n[1] * s32 + Grad_n[2] * s33) / DetJac;
    }
  }

  SetVector(V, s);
}

// In the functions below, dsdx is the derivative of the shape function with
// respect to x, y and z

void F_Felec(F_ARG)
{
  double DetJac, DetJac_dx[3], squF[6], dsdx[3];
  double s[3] = {0., 0., 0.};

  if(NodeShapeGradient("F_Felec", true, DetJac_dx, DetJac)) {
    ProductsOfVector(A, squF);

    dsdx[0] = DetJac_dx[0] / DetJac;
    dsdx[1] = DetJac_dx[1] / DetJac;
    dsdx[2] = DetJac_dx[2] / DetJac;

    s[0] = -0.5 * (dsdx[0] * (squF[0] - squF[1] - squF[2]) +
                   2 * dsdx[1] * squF[3] + 2 * dsdx[2] * squF[5]);

    s[1] = -0.5 * (dsdx[1] * (-squF[0] + squF[1] - squF[2]) +
                   2 * dsdx[0] * squF[3] + 2 * dsdx[2] * squF[4]);

    s[2] = -0.5 * (dsdx[2] * (-squF[0] - squF[1] + squF[2]) +
                   2 * dsdx[0] * squF[5] + 2 * dsdx[1] * squF[4]);
  }

  SetVector(V, s);
}

void F_dFxdux(F_ARG)
{
  double DetJac, DetJac_dx[3], squF[6], dsdx[3];
  double s[3] = {0., 0., 0.};

  if(NodeShapeGradient("F_dFxdux", false, DetJac_dx, DetJac)) {
    ProductsOfVector(A, squF);

    dsdx[0] = DetJac_dx[0] / DetJac;
    dsdx[1] = DetJac_dx[1] / DetJac;
    dsdx[2] = DetJac_dx[2] / DetJac;

    s[0] = -squF[0] * dsdx[0];

    s[1] = -squF[0] * dsdx[1];

    s[2] = -squF[0] * dsdx[2];
  }

  SetVector(V, s);
}

void F_dFydux(F_ARG)
{
  double DetJac, DetJac_dx[3], squF[6], dsdx[3];
  double s[3] = {0., 0., 0.};

  if(NodeShapeGradient("F_dFydux", false, DetJac_dx, DetJac)) {
    ProductsOfVector(A, squF);

    dsdx[0] = DetJac_dx[0] / DetJac;
    dsdx[1] = DetJac_dx[1] / DetJac;
    dsdx[2] = DetJac_dx[2] / DetJac;

    s[0] =
      -0.5 * (2 * squF[3] * dsdx[0] + (-squF[0] - squF[1] + squF[2]) * dsdx[1] -
              2 * squF[4] * dsdx[2]);

    s[1] = -0.5 * ((squF[0] + squF[1] - squF[2]) * dsdx[0] +
                   2 * squF[3] * dsdx[1] + 2 * squF[5] * dsdx[2]);

    s[2] = -0.5 * (2 * squF[4] * dsdx[0] - 2 * squF[5] * dsdx[1] +
                   2 * squF[3] * dsdx[2]);
  }

  SetVector(V, s);
}

void F_dFzdux(F_ARG)
{
  double DetJac, DetJac_dx[3], squF[6], dsdx[3];
  double s[3] = {0., 0., 0.};

  if(NodeShapeGradient("F_dFzdux", false, DetJac_dx, DetJac)) {
    ProductsOfVector(A, squF);

    dsdx[0] = DetJac_dx[0] / DetJac;
    dsdx[1] = DetJac_dx[1] / DetJac;
    dsdx[2] = DetJac_dx[2] / DetJac;

    s[0] = -0.5 * (2 * squF[5] * dsdx[0] - 2 * squF[4] * dsdx[1] +
                   (-squF[0] + squF[1] - squF[2]) * dsdx[2]);

    s[1] = -0.5 * (2 * squF[4] * dsdx[0] + 2 * squF[5] * dsdx[1] -
                   2 * squF[3] * dsdx[2]);

    s[2] = -0.5 * ((squF[0] - squF[1] + squF[2]) * dsdx[0] +
                   2 * squF[3] * dsdx[1] + 2 * squF[5] * dsdx[2]);
  }

  SetVector(V, s);
}

void F_dFxduy(F_ARG)
{
  double DetJac, DetJac_dx[3], squF[6], dsdx[3];
  double s[3] = {0., 0., 0.};

  if(NodeShapeGradient("F_dFxduy", false, DetJac_dx, DetJac)) {
    ProductsOfVector(A, squF);

    dsdx[0] = DetJac_dx[0] / DetJac;
    dsdx[1] = DetJac_dx[1] / DetJac;
    dsdx[2] = DetJac_dx[2] / DetJac;

    s[0] =
      -0.5 * (2 * squF[3] * dsdx[0] + (squF[0] + squF[1] - squF[2]) * dsdx[1] +
              2 * squF[4] * dsdx[2]);

    s[1] = -0.5 * ((-squF[0] - squF[1] + squF[2]) * dsdx[0] +
                   2 * squF[3] * dsdx[1] - 2 * squF[5] * dsdx[2]);

    s[2] = -0.5 * (-2 * squF[4] * dsdx[0] + 2 * squF[5] * dsdx[1] +
                   2 * squF[3] * dsdx[2]);
  }

  SetVector(V, s);
}

void F_dFyduy(F_ARG)
{
  double DetJac, DetJac_dx[3], squF[6], dsdx[3];
  double s[3] = {0., 0., 0.};

  if(NodeShapeGradient("F_dFyduy", false, DetJac_dx, DetJac)) {
    ProductsOfVector(A, squF);

    dsdx[0] = DetJac_dx[0] / DetJac;
    dsdx[1] = DetJac_dx[1] / DetJac;
    dsdx[2] = DetJac_dx[2] / DetJac;

    s[0] = -squF[1] * dsdx[0];

    s[1] = -squF[1] * dsdx[1];

    s[2] = -squF[1] * dsdx[2];
  }

  SetVector(V, s);
}

void F_dFzduy(F_ARG)
{
  double DetJac, DetJac_dx[3], squF[6], dsdx[3];
  double s[3] = {0., 0., 0.};

  if(NodeShapeGradient("F_dFzduy", false, DetJac_dx, DetJac)) {
    ProductsOfVector(A, squF);

    dsdx[0] = DetJac_dx[0] / DetJac;
    dsdx[1] = DetJac_dx[1] / DetJac;
    dsdx[2] = DetJac_dx[2] / DetJac;

    s[0] = -0.5 * (2 * squF[4] * dsdx[0] + 2 * squF[5] * dsdx[1] -
                   2 * squF[3] * dsdx[2]);

    s[1] = -0.5 * (-2 * squF[5] * dsdx[0] + 2 * squF[4] * dsdx[1] +
                   (squF[0] - squF[1] - squF[2]) * dsdx[2]);

    s[2] =
      -0.5 * (2 * squF[3] * dsdx[0] + (-squF[0] + squF[1] + squF[2]) * dsdx[1] +
              2 * squF[4] * dsdx[2]);
  }

  SetVector(V, s);
}

void F_dFxduz(F_ARG)
{
  double DetJac, DetJac_dx[3], squF[6], dsdx[3];
  double s[3] = {0., 0., 0.};

  if(NodeShapeGradient("F_dFxduz", false, DetJac_dx, DetJac)) {
    ProductsOfVector(A, squF);

    dsdx[0] = DetJac_dx[0] / DetJac;
    dsdx[1] = DetJac_dx[1] / DetJac;
    dsdx[2] = DetJac_dx[2] / DetJac;

    s[0] = -0.5 * (2 * squF[5] * dsdx[0] + 2 * squF[4] * dsdx[1] +
                   (squF[0] - squF[1] + squF[2]) * dsdx[2]);

    s[1] = -0.5 * (-2 * squF[4] * dsdx[0] + 2 * squF[5] * dsdx[1] +
                   2 * squF[3] * dsdx[2]);

    s[2] = -0.5 * ((-squF[0] + squF[1] - squF[2]) * dsdx[0] -
                   2 * squF[3] * dsdx[1] + 2 * squF[5] * dsdx[2]);
  }

  SetVector(V, s);
}

void F_dFyduz(F_ARG)
{
  double DetJac, DetJac_dx[3], squF[6], dsdx[3];
  double s[3] = {0., 0., 0.};

  if(NodeShapeGradient("F_dFyduz", false, DetJac_dx, DetJac)) {
    ProductsOfVector(A, squF);

    dsdx[0] = DetJac_dx[0] / DetJac;
    dsdx[1] = DetJac_dx[1] / DetJac;
    dsdx[2] = DetJac_dx[2] / DetJac;

    s[0] = -0.5 * (2 * squF[4] * dsdx[0] - 2 * squF[5] * dsdx[1] +
                   2 * squF[3] * dsdx[2]);

    s[1] = -0.5 * (2 * squF[5] * dsdx[0] + 2 * squF[4] * dsdx[1] +
                   (-squF[0] + squF[1] + squF[2]) * dsdx[2]);

    s[2] =
      -0.5 * (-2 * squF[3] * dsdx[0] + (squF[0] - squF[1] - squF[2]) * dsdx[1] +
              2 * squF[4] * dsdx[2]);
  }

  SetVector(V, s);
}

void F_dFzduz(F_ARG)
{
  double DetJac, DetJac_dx[3], squF[6], dsdx[3];
  double s[3] = {0., 0., 0.};

  if(NodeShapeGradient("F_dFzduz", false, DetJac_dx, DetJac)) {
    ProductsOfVector(A, squF);

    dsdx[0] = DetJac_dx[0] / DetJac;
    dsdx[1] = DetJac_dx[1] / DetJac;
    dsdx[2] = DetJac_dx[2] / DetJac;

    s[0] = -squF[2] * dsdx[0];

    s[1] = -squF[2] * dsdx[1];

    s[2] = -squF[2] * dsdx[2];
  }

  SetVector(V, s);
}

void F_dFxdv(F_ARG)
{
  double DetJac, DetJac_dx[3], dsdx[3];
  double s[3] = {0., 0., 0.};

  if(NodeShapeGradient("F_dFxdv", false, DetJac_dx, DetJac)) {
    const double *squF = A->Val;

    dsdx[0] = DetJac_dx[0] / DetJac;
    dsdx[1] = DetJac_dx[1] / DetJac;
    dsdx[2] = DetJac_dx[2] / DetJac;

    s[0] = -squF[0] * dsdx[0] - squF[1] * dsdx[1] - squF[2] * dsdx[2];

    s[1] = squF[1] * dsdx[0] - squF[0] * dsdx[1];

    s[2] = squF[2] * dsdx[0] - squF[0] * dsdx[2];
  }

  SetVector(V, s);
}

void F_dFydv(F_ARG)
{
  double DetJac, DetJac_dx[3], dsdx[3];
  double s[3] = {0., 0., 0.};

  if(NodeShapeGradient("F_dFydv", false, DetJac_dx, DetJac)) {
    const double *squF = A->Val;

    dsdx[0] = DetJac_dx[0] / DetJac;
    dsdx[1] = DetJac_dx[1] / DetJac;
    dsdx[2] = DetJac_dx[2] / DetJac;

    s[0] = -squF[1] * dsdx[0] + squF[0] * dsdx[1];

    s[1] = -squF[0] * dsdx[0] - squF[1] * dsdx[1] - squF[2] * dsdx[2];

    s[2] = squF[2] * dsdx[1] - squF[1] * dsdx[2];
  }

  SetVector(V, s);
}

void F_dFzdv(F_ARG)
{
  double DetJac, DetJac_dx[3], dsdx[3];
  double s[3] = {0., 0., 0.};

  if(NodeShapeGradient("F_dFzdv", false, DetJac_dx, DetJac)) {
    const double *squF = A->Val;

    dsdx[0] = DetJac_dx[0] / DetJac;
    dsdx[1] = DetJac_dx[1] / DetJac;
    dsdx[2] = DetJac_dx[2] / DetJac;

    s[0] = -squF[2] * dsdx[0] + squF[0] * dsdx[2];

    s[1] = -squF[2] * dsdx[1] + squF[1] * dsdx[2];

    s[2] = -squF[0] * dsdx[0] - squF[1] * dsdx[1] - squF[2] * dsdx[2];
  }

  SetVector(V, s);
}

void F_dWedxdv(F_ARG)
{
  double DetJac, DetJac_dx[3], dsdx[3];
  double s[3] = {0., 0., 0.};

  if(NodeShapeGradient("F_dWedxdv", false, DetJac_dx, DetJac)) {
    const double *squF = A->Val;

    dsdx[0] = DetJac_dx[0] / DetJac;
    dsdx[1] = DetJac_dx[1] / DetJac;
    dsdx[2] = DetJac_dx[2] / DetJac;

    s[0] = -squF[0] * dsdx[0] + squF[1] * dsdx[1] + squF[2] * dsdx[2];

    s[1] = -squF[1] * dsdx[0] - squF[0] * dsdx[1];

    s[2] = -squF[2] * dsdx[0] - squF[0] * dsdx[2];
  }

  SetVector(V, s);
}

void F_dWedydv(F_ARG)
{
  double DetJac, DetJac_dx[3], dsdx[3];
  double s[3] = {0., 0., 0.};

  if(NodeShapeGradient("F_dWedydv", false, DetJac_dx, DetJac)) {
    const double *squF = A->Val;

    dsdx[0] = DetJac_dx[0] / DetJac;
    dsdx[1] = DetJac_dx[1] / DetJac;
    dsdx[2] = DetJac_dx[2] / DetJac;

    s[0] = -squF[1] * dsdx[0] - squF[0] * dsdx[1];

    s[1] = squF[0] * dsdx[0] - squF[1] * dsdx[1] + squF[2] * dsdx[2];

    s[2] = -squF[2] * dsdx[1] - squF[1] * dsdx[2];
  }

  SetVector(V, s);
}

void F_dWedzdv(F_ARG)
{
  double DetJac, DetJac_dx[3], dsdx[3];
  double s[3] = {0., 0., 0.};

  if(NodeShapeGradient("F_dWedzdv", false, DetJac_dx, DetJac)) {
    const double *squF = A->Val;

    dsdx[0] = DetJac_dx[0] / DetJac;
    dsdx[1] = DetJac_dx[1] / DetJac;
    dsdx[2] = DetJac_dx[2] / DetJac;

    s[0] = -squF[2] * dsdx[0] - squF[0] * dsdx[2];

    s[1] = -squF[2] * dsdx[1] - squF[1] * dsdx[2];

    s[2] = squF[0] * dsdx[0] + squF[1] * dsdx[1] - squF[2] * dsdx[2];
  }

  SetVector(V, s);
}

void F_AssDiag(F_ARG)
{
  int k;

  if(Fct->NbrParameters == 1)
    Current.flagAssDiag = Fct->Para[0];
  else
    Current.flagAssDiag = 2; // provisional

  V->Val[0] = 1.;

  if(Current.NbrHar != 1) {
    V->Val[MAX_DIM] = 0.;
    for(k = 2; k < std::min(NBR_MAX_HARMONIC, Current.NbrHar); k += 2) {
      V->Val[MAX_DIM * k] = V->Val[0];
      V->Val[MAX_DIM * (k + 1)] = V->Val[MAX_DIM];
    }
  }

  V->Type = SCALAR;
}

void F_AtIndex(F_ARG)
{
  int index = 0;
  double ret = 0.;
  if(A->Type != SCALAR) {
    Message::Error("Non scalar argument for function 'AtIndex");
  }
  else {
    index = (int)A->Val[0];
    if(index < 0 || index >= Fct->NbrParameters) {
      Message::Error("Wrong index in function 'AtIndex': %d not in [0,%d[",
                     index, Fct->NbrParameters);
    }
    else {
      ret = Fct->Para[index];
    }
  }

  V->Type = SCALAR;
  V->Val[0] = ret;
  if(Current.NbrHar != 1) {
    V->Val[MAX_DIM] = 0.;
    for(int k = 2; k < std::min(NBR_MAX_HARMONIC, Current.NbrHar); k += 2) {
      V->Val[MAX_DIM * k] = V->Val[0];
      V->Val[MAX_DIM * (k + 1)] = V->Val[MAX_DIM];
    }
  }
}
