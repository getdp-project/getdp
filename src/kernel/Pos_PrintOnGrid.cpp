// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include <math.h>
#include <string.h>
#include <vector>
#include "DofData.h"
#include "Cal_PostQuantity.h"
#include "Get_DofOfElement.h"
#include "Cal_Quantity.h"
#include "Pos_Formulation.h"
#include "Pos_Element.h"
#include "Pos_Search.h"
#include "Pos_Print.h"
#include "Pos_Format.h"
#include "MallocUtils.h"
#include "Message.h"

#define SQU(a) ((a) * (a))

// Print OnPoint, OnLine, OnPlane, OnBox and OnGrid (parametric): the quantity
// is interpolated at the points of a grid

// The value of harmonic k at time step t at the point (i, j) of the grid of a
// Print OnPlane with Depth > 1, kept in Array to be printed on the triangles of
// the grid
#define ARRAY(i, j, k, t)                                                      \
  Array[(((t) * Current.NbrHar + (k)) * (PSO_P->Case.OnGrid.n[1] + 1) + (j)) * \
          (PSO_P->Case.OnGrid.n[0] + 1) +                                      \
        (i)]

// Prints the points of a line (Print OnLine), from its first point to the
// second, with their distance to the first in Normal[0]
template <class P>
static void Pos_PrintOnLine(struct PostSubOperation *PSO_P, double *Normal,
                            P &printPoint)
{
  const double *X = PSO_P->Case.OnGrid.x, *Y = PSO_P->Case.OnGrid.y,
               *Z = PSO_P->Case.OnGrid.z;
  const int *N = PSO_P->Case.OnGrid.n;
  double Length, S[1];

  Normal[1] = Normal[2] = 0.0;
  Length = sqrt(SQU(X[1] - X[0]) + SQU(Y[1] - Y[0]) + SQU(Z[1] - Z[0]));
  for(int i1 = 0; i1 <= N[0]; i1++) {
    S[0] = (double)i1 / (double)(N[0] ? N[0] : 1);
    Normal[0] = Length * S[0];
    Current.x = X[0] + (X[1] - X[0]) * S[0];
    Current.y = Y[0] + (Y[1] - Y[0]) * S[0];
    Current.z = Z[0] + (Z[1] - Z[0]) * S[0];
    printPoint(0, 0);
  }
}

// The unit normal to the plane of a Print OnPlane (through its 3 points), in
// Normal: returns false if it is null
static bool Pos_NormalOfPlane(struct PostSubOperation *PSO_P, double *Normal)
{
  const double *X = PSO_P->Case.OnGrid.x, *Y = PSO_P->Case.OnGrid.y,
               *Z = PSO_P->Case.OnGrid.z;
  double Length, S[3], N[3];

  S[0] = X[1] - X[0];
  S[1] = Y[1] - Y[0];
  S[2] = Z[1] - Z[0];
  N[0] = X[2] - X[0];
  N[1] = Y[2] - Y[0];
  N[2] = Z[2] - Z[0];
  prodvec(S, N, Normal);
  Length = sqrt(SQU(Normal[0]) + SQU(Normal[1]) + SQU(Normal[2]));
  if(!Length) {
    Message::Warning("Bad plane (null normal)");
    return false;
  }
  Normal[0] /= Length;
  Normal[1] /= Length;
  Normal[2] /= Length;
  return true;
}

// Prints the points of the grid of a plane (Print OnPlane), from its first
// point along the directions to the second (i1) and to the third (i2)
template <class P>
static void Pos_PrintOnPlane(struct PostSubOperation *PSO_P, bool print,
                             P &printPoint)
{
  const double *X = PSO_P->Case.OnGrid.x, *Y = PSO_P->Case.OnGrid.y,
               *Z = PSO_P->Case.OnGrid.z;
  const int *N = PSO_P->Case.OnGrid.n;
  double S[2];

  for(int i1 = 0; i1 <= N[0]; i1++) {
    S[0] = (double)i1 / (double)(N[0] ? N[0] : 1);
    for(int i2 = 0; i2 <= N[1]; i2++) {
      S[1] = (double)i2 / (double)(N[1] ? N[1] : 1);
      Current.x = X[0] + (X[1] - X[0]) * S[0] + (X[2] - X[0]) * S[1];
      Current.y = Y[0] + (Y[1] - Y[0]) * S[0] + (Y[2] - Y[0]) * S[1];
      Current.z = Z[0] + (Z[1] - Z[0]) * S[0] + (Z[2] - Z[0]) * S[1];
      printPoint(i1, i2);
    }
    if(print && View.Stream && PSO_P->Depth < 2 && !Opt.Binary)
      fprintf(View.Stream, "\n");
  }
}

// Prints the values at the points of the grid of a plane, kept in Array (Print
// OnPlane with Depth > 1), on the two triangles of each cell of the grid
static void Pos_PrintOnPlaneTriangles(struct PostSubOperation *PSO_P,
                                      int NbTimeStep, float *Array,
                                      double *Normal)
{
  const double *X = PSO_P->Case.OnGrid.x, *Y = PSO_P->Case.OnGrid.y,
               *Z = PSO_P->Case.OnGrid.z;
  const int *N = PSO_P->Case.OnGrid.n;
  struct PostElement *PE2;
  double S[4], tmp[3];
  int i1, i2, k, ts;

  PE2 = Create_PostElement(0, TRIANGLE, 3, 0);
  PE2->Value[0].Type = PE2->Value[1].Type = PE2->Value[2].Type = SCALAR;
  for(i1 = 0; i1 < N[0]; i1++) {
    S[0] = (double)i1 / (double)(N[0] ? N[0] : 1);
    S[2] = (double)(i1 + 1) / (double)(N[0] ? N[0] : 1);
    for(i2 = 0; i2 < N[1]; i2++) {
      S[1] = (double)i2 / (double)(N[1] ? N[1] : 1);
      S[3] = (double)(i2 + 1) / (double)(N[1] ? N[1] : 1);
      PE2->x[0] = X[0] + (X[1] - X[0]) * S[0] + (X[2] - X[0]) * S[1];
      PE2->y[0] = Y[0] + (Y[1] - Y[0]) * S[0] + (Y[2] - Y[0]) * S[1];
      PE2->z[0] = Z[0] + (Z[1] - Z[0]) * S[0] + (Z[2] - Z[0]) * S[1];
      PE2->x[1] = X[0] + (X[1] - X[0]) * S[2] + (X[2] - X[0]) * S[1];
      PE2->y[1] = Y[0] + (Y[1] - Y[0]) * S[2] + (Y[2] - Y[0]) * S[1];
      PE2->z[1] = Z[0] + (Z[1] - Z[0]) * S[2] + (Z[2] - Z[0]) * S[1];
      PE2->x[2] = X[0] + (X[1] - X[0]) * S[0] + (X[2] - X[0]) * S[3];
      PE2->y[2] = Y[0] + (Y[1] - Y[0]) * S[0] + (Y[2] - Y[0]) * S[3];
      PE2->z[2] = Z[0] + (Z[1] - Z[0]) * S[0] + (Z[2] - Z[0]) * S[3];
      for(ts = 0; ts < NbTimeStep; ts++) {
        Pos_InitAllSolutions(PSO_P->TimeStep_L, ts);
        for(k = 0; k < Current.NbrHar; k++) {
          PE2->Value[0].Val[MAX_DIM * k] = ARRAY(i1, i2, k, ts);
          PE2->Value[1].Val[MAX_DIM * k] = ARRAY(i1 + 1, i2, k, ts);
          PE2->Value[2].Val[MAX_DIM * k] = ARRAY(i1, i2 + 1, k, ts);
        }
        Format_PostElement(PSO_P, PSO_P->Iso, 0, Pos_StepValue(), ts, NbTimeStep,
                           Current.NbrHar, PSO_P->HarmonicToTime, Normal, PE2);
      }
      PE2->x[0] = X[0] + (X[1] - X[0]) * S[2] + (X[2] - X[0]) * S[3];
      PE2->y[0] = Y[0] + (Y[1] - Y[0]) * S[2] + (Y[2] - Y[0]) * S[3];
      PE2->z[0] = Z[0] + (Z[1] - Z[0]) * S[2] + (Z[2] - Z[0]) * S[3];
      tmp[0] = PE2->x[1];
      PE2->x[1] = PE2->x[2];
      PE2->x[2] = tmp[0];
      tmp[1] = PE2->y[1];
      PE2->y[1] = PE2->y[2];
      PE2->y[2] = tmp[1];
      tmp[2] = PE2->z[1];
      PE2->z[1] = PE2->z[2];
      PE2->z[2] = tmp[2];
      for(ts = 0; ts < NbTimeStep; ts++) {
        Pos_InitAllSolutions(PSO_P->TimeStep_L, ts);
        for(k = 0; k < Current.NbrHar; k++) {
          PE2->Value[0].Val[MAX_DIM * k] = ARRAY(i1 + 1, i2 + 1, k, ts);
          PE2->Value[1].Val[MAX_DIM * k] = ARRAY(i1, i2 + 1, k, ts);
          PE2->Value[2].Val[MAX_DIM * k] = ARRAY(i1 + 1, i2, k, ts);
        }
        Format_PostElement(PSO_P, PSO_P->Iso, 0, Pos_StepValue(), ts, NbTimeStep,
                           Current.NbrHar, PSO_P->HarmonicToTime, Normal, PE2);
      }
    }
  }
  Destroy_PostElement(PE2);
}

// Prints the points of the grid of a box (Print OnBox), from its first point
// along the directions to the second (i1), the third (i2) and the fourth (i3)
template <class P>
static void Pos_PrintOnBox(struct PostSubOperation *PSO_P, bool print,
                           double *Normal, P &printPoint)
{
  const double *X = PSO_P->Case.OnGrid.x, *Y = PSO_P->Case.OnGrid.y,
               *Z = PSO_P->Case.OnGrid.z;
  const int *N = PSO_P->Case.OnGrid.n;
  double S[3];

  Normal[0] = Normal[1] = Normal[2] = 0.0;
  for(int i1 = 0; i1 <= N[0]; i1++) {
    S[0] = (double)i1 / (double)(N[0] ? N[0] : 1);
    for(int i2 = 0; i2 <= N[1]; i2++) {
      S[1] = (double)i2 / (double)(N[1] ? N[1] : 1);
      for(int i3 = 0; i3 <= N[2]; i3++) {
        S[2] = (double)i3 / (double)(N[2] ? N[2] : 1);
        Current.x = X[0] + (X[1] - X[0]) * S[0] + (X[2] - X[0]) * S[1] +
                    (X[3] - X[0]) * S[2];
        Current.y = Y[0] + (Y[1] - Y[0]) * S[0] + (Y[2] - Y[0]) * S[1] +
                    (Y[3] - Y[0]) * S[2];
        Current.z = Z[0] + (Z[1] - Z[0]) * S[0] + (Z[2] - Z[0]) * S[1] +
                    (Z[3] - Z[0]) * S[2];
        printPoint(0, 0);
      }
      if(print && View.Stream && !Opt.Binary) fprintf(View.Stream, "\n");
    }
    if(print && View.Stream && !Opt.Binary) fprintf(View.Stream, "\n\n");
    // two blanks lines for -index in gnuplot
  }
}

// Prints the points of a parametric grid (Print OnGrid): the points given by 3
// expressions of the parameters $A, $B and $C, which are put in Normal
template <class P>
static void Pos_PrintOnParamGrid(struct PostSubOperation *PSO_P, bool print,
                                 double *Normal, P &printPoint)
{
  struct Value Value;

  for(int i1 = 0; i1 < List_Nbr(PSO_P->Case.OnParamGrid.ParameterValue[0]);
      i1++) {
    List_Read(PSO_P->Case.OnParamGrid.ParameterValue[0], i1, &Current.a);
    for(int i2 = 0; i2 < List_Nbr(PSO_P->Case.OnParamGrid.ParameterValue[1]);
        i2++) {
      List_Read(PSO_P->Case.OnParamGrid.ParameterValue[1], i2, &Current.b);
      for(int i3 = 0; i3 < List_Nbr(PSO_P->Case.OnParamGrid.ParameterValue[2]);
          i3++) {
        List_Read(PSO_P->Case.OnParamGrid.ParameterValue[2], i3, &Current.c);
        Get_ValueOfExpressionByIndex(PSO_P->Case.OnParamGrid.ExpressionIndex[0],
                                     NULL, 0., 0., 0., &Value);
        Current.x = Value.Val[0];
        Get_ValueOfExpressionByIndex(PSO_P->Case.OnParamGrid.ExpressionIndex[1],
                                     NULL, 0., 0., 0., &Value);
        Current.y = Value.Val[0];
        Get_ValueOfExpressionByIndex(PSO_P->Case.OnParamGrid.ExpressionIndex[2],
                                     NULL, 0., 0., 0., &Value);
        Current.z = Value.Val[0];
        Normal[0] = Current.a;
        Normal[1] = Current.b;
        Normal[2] = Current.c;
        printPoint(0, 0);
      }
      if(print && View.Stream &&
         List_Nbr(PSO_P->Case.OnParamGrid.ParameterValue[2]) > 1 && !Opt.Binary)
        fprintf(View.Stream, "\n");
    }
    if(print && View.Stream &&
       List_Nbr(PSO_P->Case.OnParamGrid.ParameterValue[1]) > 1 && !Opt.Binary)
      fprintf(View.Stream, "\n\n");
    // two blanks lines for -index in gnuplot
  }
}

void Pos_PrintOnGrid(struct PostQuantity *PQ_P,
                     struct DefineQuantity *DefineQuantity_P0,
                     struct QuantityStorage *QuantityStorage_P0,
                     struct PostSubOperation *PSO_P)
{
  // (the quantity is integrated over a support)
  const bool Integrated = (PSO_P->PostQuantitySupport >= 0);
  struct Element Element;
  struct Value *IntegratedValues = NULL;
  struct PostElement *PE;

  int NbTimeStep;
  float *Array = NULL;
  double Normal[4] = {0., 0., 0., 0.};

  Get_InitDofOfElement(&Element);

  NbTimeStep = Pos_InitTimeSteps(PSO_P);

  // (the Integrals of Type Global of the quantity, by all the ranks at once)
  Cal_PrepareGlobalIntegrals(PQ_P, DefineQuantity_P0, QuantityStorage_P0,
                             PSO_P->SingleProcess, PSO_P->TimeStep_L);

  // the regions where the quantity has a value: a point between several regions
  // is taken in one of them
  List_T *InRegion_L = Integrated ? NULL : Cal_RegionsOfPostQuantity(PQ_P);

  if(Integrated) {
    Cal_PostIntegratedQuantity(NULL, PSO_P->PostQuantitySupport,
                               PSO_P->TimeStep_L, PQ_P, DefineQuantity_P0,
                               QuantityStorage_P0, PSO_P->SingleProcess,
                               &IntegratedValues);
  }

  // With rank-local Dofs the points are visited twice. All the ranks first
  // evaluate the points that they find in an element of their mesh partition
  // (pass 0); the first rank then gets what they computed and prints all the
  // points (pass 1), those that no rank found as without MPI. A point between
  // two partitions is taken from the element with the lowest number (in
  // InRegion_L first), as without MPI (see InWhichElement).
  const bool overRanks = Dof_UseLocalDofs();
  const bool printHere = !overRanks || !Message::GetCommRank();
  const int nbVal = Current.NbrHar * MAX_DIM; // numbers stored for a value
  int pass = 0, point = 0; // index of the current point
  bool print = false; // whether the points are printed in this pass
  // (the blank lines between the lines of the grid are for the text formats: a
  // VTU file, written at the end, must begin with its XML declaration)
  const bool blankLines = !Format_IsVTU(PSO_P->Format);
  // what this rank evaluated, then (on the first rank) what they all did: for
  // each point evaluated by a rank, its index, the number, the region and the
  // dimension of the element found, whether it is in InRegion_L, and its values
  // (their type and numbers, for each time step)
  std::vector<int> points, elements, regions, dims, inRegions, types;
  std::vector<double> vals;
  std::vector<int> evaluated; // where is each point in these vectors (or -1)

  // evaluates the quantity at the current point and prints it, or stores it in
  // Array at the point (i1, i2) of the grid (for OnPlane with Depth > 1)
  auto printPoint = [&](int i1, int i2) {
    const int other = (overRanks && pass == 1) ? evaluated[point] : -1;
    point++;
    PE->x[0] = Current.xp = Current.x;
    PE->y[0] = Current.yp = Current.y;
    PE->z[0] = Current.zp = Current.z;

    auto output = [&](int ts) {
      if(PSO_P->Depth < 2 || PSO_P->SubType != PRINT_ONGRID_2D)
        Format_PostElement(PSO_P, PSO_P->Iso, 0, Pos_StepValue(), ts, NbTimeStep,
                           Current.NbrHar, PSO_P->HarmonicToTime, Normal, PE);
      else if(PE->Value[0].Type != SCALAR)
        Message::Error(
          "Print OnPlane not designed for non scalars with Depth > 1");
      else
        for(int k = 0; k < Current.NbrHar; k++)
          ARRAY(i1, i2, k, ts) = (float)PE->Value[0].Val[MAX_DIM * k];
    };

    if(Integrated) { // the same integrated value at all the points
      for(int ts = 0; ts < NbTimeStep && print; ts++) {
        // (the time of the step, for the format)
        Pos_InitAllSolutions(PSO_P->TimeStep_L, ts);
        PE->Value[0] = IntegratedValues[ts];
        output(ts);
      }
      return;
    }

    double u = 0., v = 0., w = 0.;
    if(other < 0) {
      InWhichElement(Current.GeoData, NULL, &Element, PSO_P->Dimension,
                     Current.x, Current.y, Current.z, &u, &v, &w,
                     InRegion_L);
      if(!print) {
        if(Element.Num == NO_ELEMENT)
          return; // not in the partition of this rank
        points.push_back(point - 1);
        elements.push_back(Element.Num);
        regions.push_back(Element.Region);
        dims.push_back(DimensionOfElementType(Element.Type));
        inRegions.push_back(
          InRegion_L && List_Search(InRegion_L, &Element.Region, fcmp_int));
      }
      Current.Region = Element.Region;
      PE->Index = (Element.Num != NO_ELEMENT) ?
                    Geo_GetGeoElementIndex(Element.GeoElement) :
                    NO_ELEMENT;
      PE->NumElement = 0;
    }
    else {
      // the element of another rank, which the first rank need not have
      Current.Region = regions[other];
      PE->Index = NO_ELEMENT;
      PE->NumElement = elements[other];
    }

    for(int ts = 0; ts < NbTimeStep; ts++) {
      Pos_InitAllSolutions(PSO_P->TimeStep_L, ts);
      if(other < 0) {
        Cal_PostQuantity(PQ_P, DefineQuantity_P0, QuantityStorage_P0,
                         PSO_P->SingleProcess, NULL, &Element, u, v, w,
                         &PE->Value[0]);
      }
      else {
        PE->Value[0].Type = types[other * NbTimeStep + ts];
        memcpy(PE->Value[0].Val, &vals[(other * NbTimeStep + ts) * nbVal],
               nbVal * sizeof(double));
      }
      if(print)
        output(ts);
      else {
        types.push_back(PE->Value[0].Type);
        vals.insert(vals.end(), PE->Value[0].Val, PE->Value[0].Val + nbVal);
      }
    }
  };

  if(printHere)
    Format_PostHeader(PSO_P, NbTimeStep,
                      PSO_P->Label ? PSO_P->Label : PQ_P->Name);

  PE = Create_PostElement(0, POINT_ELEMENT, 1, 0);

  Pos_SearchInPartitionOfThisRank(overRanks);

  for(pass = 0; pass < (overRanks ? 2 : 1); pass++) {
    print = !overRanks || pass == 1;
#if defined(HAVE_MPI)
    if(overRanks && pass == 1) {
      Message::Gather(points, false);
      Message::Gather(elements, false);
      Message::Gather(regions, false);
      Message::Gather(dims, false);
      Message::Gather(inRegions, false);
      Message::Gather(types, false);
      Message::Gather(vals, false);
      if(!printHere) break;
      // a rank without the volume that contains a point can find it in a
      // surface or a curve close to it: the volumes come first, as without MPI
      evaluated.assign(point, -1);
      // and among them those in InRegion_L, then the element with the lowest
      // number, as without MPI
      auto before = [&](int i, int j) {
        if(dims[i] != dims[j]) return dims[i] > dims[j];
        if(inRegions[i] != inRegions[j]) return inRegions[i] > inRegions[j];
        return elements[i] < elements[j];
      };
      for(int i = 0; i < (int)points.size(); i++) {
        int &first = evaluated[points[i]];
        if(first < 0 || before(i, first)) first = i;
      }
    }
#endif
    point = 0;

    switch(PSO_P->SubType) {
    case PRINT_ONGRID_0D:
      Current.x = PSO_P->Case.OnGrid.x[0];
      Current.y = PSO_P->Case.OnGrid.y[0];
      Current.z = PSO_P->Case.OnGrid.z[0];
      Normal[0] = Normal[1] = Normal[2] = 0.0;
      printPoint(0, 0);

      if(print && PSO_P->StoreInRegister >= 0)
        Cal_StoreInRegister(&PE->Value[0], PSO_P->StoreInRegister);
      if(print && PSO_P->StoreInVariable)
        Cal_StoreInVariable(&PE->Value[0], PSO_P->StoreInVariable);
      break;

    case PRINT_ONGRID_1D: Pos_PrintOnLine(PSO_P, Normal, printPoint); break;

    case PRINT_ONGRID_2D:
      if(!Pos_NormalOfPlane(PSO_P, Normal)) break;
      if(PSO_P->Depth > 1 && print)
        Array = (float *)Malloc(
          NbTimeStep * Current.NbrHar *
          ((PSO_P->Case.OnGrid.n[0] + 1) * (PSO_P->Case.OnGrid.n[1] + 1)) *
          sizeof(float));
      Pos_PrintOnPlane(PSO_P, print && blankLines, printPoint);
      if(PSO_P->Depth > 1 && print) {
        Pos_PrintOnPlaneTriangles(PSO_P, NbTimeStep, Array, Normal);
        Free(Array);
        Array = NULL;
      }
      break;

    case PRINT_ONGRID_3D:
      Pos_PrintOnBox(PSO_P, print && blankLines, Normal, printPoint);
      break;

    case PRINT_ONGRID_PARAM:
      Pos_PrintOnParamGrid(PSO_P, print && blankLines, Normal, printPoint);
      break;
    }
  }

  Pos_SearchInPartitionOfThisRank(false);

  // the value at a point, stored by the first rank, is sent to the others
  if(overRanks && PSO_P->SubType == PRINT_ONGRID_0D) {
    if(PSO_P->StoreInRegister >= 0)
      Cal_BroadcastValueInRegister(PSO_P->StoreInRegister, 0);
    if(PSO_P->StoreInVariable)
      Cal_BroadcastValueInVariable(PSO_P->StoreInVariable, 0);
  }

  Destroy_PostElement(PE);

  if(printHere) Format_PostFooter(PSO_P, 0);

  if(Integrated) Free(IntegratedValues);
  if(InRegion_L) List_Delete(InRegion_L);
}

#undef ARRAY
