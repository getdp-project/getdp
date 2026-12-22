// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include <algorithm>
#include <map>
#include <string>
#include <string.h>
#include <vector>
#include "GetDPConfig.h"
#include "ProDefine.h"
#include "Cal_Value.h"
#include "ProParser.h"
#include "GeoData.h"
#include "DofData.h"
#include "Pos_Iso.h"
#include "Pos_FormatView.h"
#include "Pos_Formulation.h"
#include "F.h"
#include "MallocUtils.h"
#include "Message.h"

#if defined(HAVE_MPI)
#include <mpi.h>
#endif

// The tables (Table, SimpleTable, TimeTable, ValueOnly, NodeTable,
// ElementTable) and the other formats (Gnuplot, UNV, VTU, and the values of a
// loop, Loop)

// Gnuplot format

void Gnuplot_PrintElement(int Format, double Time, int TimeStep,
                          int NbrTimeSteps, int NbrHarmonics,
                          int HarmonicToTime, int ElementType, int NumElement,
                          int NbrNodes, double *x, double *y, double *z,
                          double *ExtraColumns, struct Value *Value)
{
  static int Size, TmpIndex;
  static double *TmpValues;
  int i, j, k, t, i2, k2;
  double TimeMH;
  struct Value TmpValue;

  if(!View.Stream) return;

  if(TimeStep == 0) {
    Size = Size_OfValue(Value->Type);
    TmpValues = (double *)Malloc(NbrTimeSteps * NbrNodes * NbrHarmonics * Size *
                                 sizeof(double));
    TmpIndex = 0;
  }

  for(i = 0; i < NbrNodes; i++)
    for(k = 0; k < NbrHarmonics; k++)
      for(j = 0; j < Size; j++)
        TmpValues[TmpIndex++] = Value[i].Val[MAX_DIM * k + j];

  if(TimeStep == NbrTimeSteps - 1) {
    for(i = 0; i <= NbrNodes;
        i++) { // New line for each node, closed loop for tri/qua

      if(i != NbrNodes)
        i2 = i;
      else {
        if(NbrNodes < 3)
          break;
        else
          i2 = 0;
      }

      fprintf(View.Stream, "%d %d ", GetDP2Gmsh(ElementType), NumElement);
      fprintf(View.Stream, " %.16g %.16g %.16g ", x[i2], y[i2], z[i2]);
      if(ExtraColumns) {
        if(ExtraColumns[3] < 0) {
          if(!i)
            fprintf(View.Stream, " %.16g %.16g 0 ", ExtraColumns[0],
                    ExtraColumns[2]);
          else
            fprintf(View.Stream, " %.16g %.16g 0 ", ExtraColumns[1],
                    ExtraColumns[2]);
        }
        else
          fprintf(View.Stream, " %.16g %.16g %.16g ", ExtraColumns[0],
                  ExtraColumns[1], ExtraColumns[2]);
      }
      else
        fprintf(View.Stream, " 0 0 0 ");

      for(t = 0; t < NbrTimeSteps; t++) {
        if(HarmonicToTime == 1) {
          for(k = 0; k < NbrHarmonics; k++) {
            for(j = 0; j < Size; j++) {
              fprintf(View.Stream, " %.16g",
                      TmpValues[t * NbrNodes * NbrHarmonics * Size +
                                i2 * NbrHarmonics * Size + k * Size + j]);
            }
            fprintf(View.Stream, " ");
          }
        }
        else {
          TmpValue.Type = Value->Type;
          for(k = 0; k < HarmonicToTime; k++) {
            for(k2 = 0; k2 < NbrHarmonics; k2++)
              for(j = 0; j < Size; j++)
                TmpValue.Val[MAX_DIM * k2 + j] =
                  TmpValues[t * NbrNodes * NbrHarmonics * Size +
                            i2 * NbrHarmonics * Size + k2 * Size + j];

            F_MHToTime0(k, &TmpValue, &TmpValue, k, HarmonicToTime, &TimeMH);
            for(j = 0; j < Size; j++)
              fprintf(View.Stream, " %.16g", TmpValue.Val[j]);
            fprintf(View.Stream, " ");
          }
        }
        fprintf(View.Stream, " ");
      } // for t
      fprintf(View.Stream, "\n");
    } // for i
    if(NbrNodes > 1) fprintf(View.Stream, "\n");

    Free(TmpValues);
  }
}

// Tabular format

// the values of a table, kept in GetDPNumbers (see Format_PostFooter)

void Tabular_PrintElement(struct PostSubOperation *PSO_P, int Format,
                          double Time, int TimeStep, int NbrTimeSteps,
                          int NbrHarmonics, int HarmonicToTime, int ElementType,
                          int NumElement, int NbrNodes, double *x, double *y,
                          double *z, double *ExtraColumns, struct Value *Value)
{
  static int Size;
  int i, j, k;
  double TimeMH;
  struct Value TmpValue;

  if(View.TableStartNew) {
    View.TableStartNew = 0;
    View.Table.clear();
    View.TableToSend.clear();
  }

  if(!View.Stream) return;

  if(TimeStep == 0) { Size = Size_OfValue(Value->Type); }

  if(Format == FORMAT_SPACE_TABLE || Format == FORMAT_SIMPLE_SPACE_TABLE ||
     Format == FORMAT_VALUE_ONLY) {
    if(TimeStep == 0) {
      if(Format != FORMAT_SIMPLE_SPACE_TABLE && Format != FORMAT_VALUE_ONLY) {
        fprintf(View.Stream, "%d %d  ", GetDP2Gmsh(ElementType), NumElement);
        View.Table.push_back(GetDP2Gmsh(ElementType));
        View.Table.push_back(NumElement);
      }
      if(Format != FORMAT_VALUE_ONLY)
        for(i = 0; i < NbrNodes; i++) {
          fprintf(View.Stream, "%.16g %.16g %.16g  ", x[i], y[i], z[i]);
          View.Table.push_back(x[i]);
          View.Table.push_back(y[i]);
          View.Table.push_back(z[i]);
        }
      if(Format != FORMAT_SIMPLE_SPACE_TABLE && Format != FORMAT_VALUE_ONLY) {
        if(ExtraColumns) {
          fprintf(View.Stream, "%.16g %.16g %.16g  ", ExtraColumns[0],
                  ExtraColumns[1], ExtraColumns[2]);
          View.Table.push_back(ExtraColumns[0]);
          View.Table.push_back(ExtraColumns[1]);
          View.Table.push_back(ExtraColumns[2]);
        }
        else {
          fprintf(View.Stream, "0 0 0  ");
          View.Table.push_back(0);
          View.Table.push_back(0);
          View.Table.push_back(0);
        }
      }
    }
  }

  if(HarmonicToTime == 1) {
    if(Format == FORMAT_TIME_TABLE) {
      fprintf(View.Stream, "%d %.16g ", TimeStep, Time);
      View.Table.push_back(TimeStep);
      View.Table.push_back(Time);
      for(i = 0; i < NbrNodes; i++) {
        fprintf(View.Stream, " %.16g %.16g %.16g ", x[i], y[i], z[i]);
        View.Table.push_back(x[i]);
        View.Table.push_back(y[i]);
        View.Table.push_back(z[i]);
      }
    }
    for(k = 0; k < NbrHarmonics; k++) {
      for(i = 0; i < NbrNodes; i++) {
        for(j = 0; j < Size; j++) {
          if(Format != FORMAT_VALUE_ONLY) {
            fprintf(View.Stream, " %.16g", Value[i].Val[MAX_DIM * k + j]);
            View.Table.push_back(Value[i].Val[MAX_DIM * k + j]);
          }
          else {
            if(PSO_P->ValueName) {
              // (each value on a line of its own)
              if(!j && (TimeStep || k || i)) fprintf(View.Stream, "\n");
              fprintf(View.Stream, " %s_%d_%d = %.16g", PSO_P->ValueName, j,
                      PSO_P->ValueIndex, Value[i].Val[MAX_DIM * k + j]);
            }
            else
              fprintf(View.Stream, " %.16g", Value[i].Val[MAX_DIM * k + j]);
            View.Table.push_back(Value[i].Val[MAX_DIM * k + j]);
            if(j < Size - 1) fprintf(View.Stream, "\n");
          }
        }
        fprintf(View.Stream, " ");
      }
      fprintf(View.Stream, " ");
    }
    // the harmonics sent to ONELAB
    if(Format == FORMAT_VALUE_ONLY && PSO_P->SendToServerList)
      for(i = 0; i < NbrNodes; i++)
        Export_Value(&Value[i], View.TableToSend, PSO_P->SendToServerList,
                     true);
  }
  else {
    for(k = 0; k < HarmonicToTime; k++) {
      for(i = 0; i < NbrNodes; i++) {
        F_MHToTime0(k + i, &Value[i], &TmpValue, k, HarmonicToTime, &TimeMH);
        if(!i && Format == FORMAT_TIME_TABLE) {
          fprintf(View.Stream, "%d %.16g ", TimeStep, TimeMH);
          View.Table.push_back(TimeStep);
          View.Table.push_back(TimeMH);
          for(int n = 0; n < NbrNodes; n++) {
            fprintf(View.Stream, " %.16g %.16g %.16g ", x[n], y[n], z[n]);
            View.Table.push_back(x[n]);
            View.Table.push_back(y[n]);
            View.Table.push_back(z[n]);
          }
        }
        for(j = 0; j < Size; j++) {
          fprintf(View.Stream, " %.16g", TmpValue.Val[j]);
          View.Table.push_back(TmpValue.Val[j]);
        }
        fprintf(View.Stream, " ");
      }
      if(Format == FORMAT_TIME_TABLE) fprintf(View.Stream, "\n");
    }
  }

  if(TimeStep == NbrTimeSteps - 1 || Format == FORMAT_TIME_TABLE)
    fprintf(View.Stream, "\n");
}

// View.NodeTable format

// global static map for node table output (cannot be saved incrementally for
// each element)

void NodeTable_PrintElement(int TimeStep, int NbTimeStep, int NbrHarmonics,
                            struct PostElement *PE)
{
  if(View.NodeTableStartNew) {
    View.NodeTableStartNew = 0;
    View.NodeTable.clear();
  }
  for(int i = 0; i < PE->NbrNodes; i++) {
    int n = PE->NumNodes[i];
    int Size = 0;
    Size = Size_OfValue(PE->Value[0].Type);
    if(n > 0 && Size) { // we have data on an actual node
      View.NodeTable[n].resize(NbTimeStep * NbrHarmonics * Size, 0.);
      for(int k = 0; k < NbrHarmonics; k++) {
        for(int j = 0; j < Size; j++) {
          double val = PE->Value[i].Val[MAX_DIM * k + j];
          int idx = NbrHarmonics * Size * TimeStep + k * Size + j;
          View.NodeTable[n][idx] = val;
        }
      }
    }
  }
}

// View.ElementTable format

// global static map for element table output (cannot be saved incrementally for
// each element)

void ElementTable_PrintElement(int TimeStep, int NbTimeStep, int NbrHarmonics,
                               struct PostElement *PE)
{
  if(View.ElementTableStartNew) {
    View.ElementTableStartNew = 0;
    View.ElementTable.clear();
  }
  int numEle = -1;
  if(PE->NumElement ||
     (PE->Index >= 0 && PE->Index < Geo_GetNbrGeoElements())) {
    numEle =
      PE->NumElement ? PE->NumElement : Geo_GetGeoElement(PE->Index)->Num;
    int Size = 0;
    Size = Size_OfValue(PE->Value[0].Type);
    if(Size) {
      View.ElementTable[numEle].resize(
        NbTimeStep * PE->NbrNodes * NbrHarmonics * Size, 0.);
      for(int i = 0; i < PE->NbrNodes; i++) {
        for(int k = 0; k < NbrHarmonics; k++) {
          for(int j = 0; j < Size; j++) {
            double val = PE->Value[i].Val[MAX_DIM * k + j];
            int idx = TimeStep * PE->NbrNodes * NbrHarmonics * Size +
                      i * NbrHarmonics * Size + k * Size + j;
            View.ElementTable[numEle][idx] = val;
          }
        }
      }
    }
  }
}

// The values of all the Prints of the post-operation of a convergence criterion
// (see InitLEPostOperation), kept as a "solution" of the current time step
static std::vector<double> LoopErrorValues;
static bool HaveLoopErrorValues = false;

void Format_StoreLoopErrorValues()
{
  if(!HaveLoopErrorValues) return; // not a convergence criterion
  List_T *Solutions_L =
    ((struct PostOpSolutions *)List_Pointer(Run.PostOpData_L,
                                            Run.PostOpDataIndex))
      ->Solutions_L;
  struct Solution *Solution_P = NULL;
  if(List_Nbr(Solutions_L) > 0) {
    Solution_P =
      (struct Solution *)List_Pointer(Solutions_L, List_Nbr(Solutions_L) - 1);
    if(Solution_P->TimeStep != (int)Current.TimeStep) Solution_P = NULL;
  }
  if(!Solution_P) {
    struct Solution Solution_S;
    Solution_S.Time = Current.Time;
    Solution_S.TimeStep = Current.TimeStep;
    Solution_S.SolutionExist = 1;
    Solution_S.TimeFunctionValues = NULL;
    LinAlg_CreateVector(&Solution_S.x, Current.DofData, LoopErrorValues.size(),
                        true); // sequential!
    List_Add(Solutions_L, &Solution_S);
    Solution_P =
      (struct Solution *)List_Pointer(Solutions_L, List_Nbr(Solutions_L) - 1);
  }
  for(std::size_t i = 0; i < LoopErrorValues.size(); i++)
    LinAlg_SetDoubleInVector(LoopErrorValues[i], &Solution_P->x, i);
  LinAlg_AssembleVector(&Solution_P->x);
  LoopErrorValues.clear();
  HaveLoopErrorValues = false;
}

// What the footer of a Print keeps in memory for the rest of the run: the
// values of a convergence criterion (FORMAT_LOOP_ERROR), or a table of values
// by node or element number (NodeTable, ElementTable), given as its number of
// rows and then, for each row, its number and its values
static std::vector<double> KeptValues;
static int KeptFormat = -1;
static std::string KeptName; // of the table

static void StoreKeptTable(const char *name)
{
  std::map<int, std::vector<double> > table;
  const std::size_t rows = KeptValues.empty() ? 0 : (std::size_t)KeptValues[0];
  const std::size_t width = rows ? (KeptValues.size() - 1) / rows : 0;
  for(std::size_t r = 0; r < rows; r++) {
    std::vector<double>::const_iterator row = KeptValues.begin() + 1 + r * width;
    table[(int)*row].assign(row + 1, row + width);
  }
  GetDPNumbers[name] = KeptValues;
  GetDPNumbersMap[name] = table;
}

// Called by all the ranks after a Print. With rank-local Dofs most Prints are
// formatted by the first rank alone: it sends what it keeps to the other
// ranks, so that they all test the convergence, or evaluate functions with the
// table.
void Format_ShareKeptValues(struct PostSubOperation *PSO_P)
{
  if(PSO_P->Format != FORMAT_LOOP_ERROR && PSO_P->Format != FORMAT_NODE_TABLE &&
     PSO_P->Format != FORMAT_ELEMENT_TABLE)
    return;
#if defined(HAVE_MPI)
  // (with all the Dofs on all the ranks each rank formats its Prints itself)
  if(Dof_UseLocalDofs()) {
    int n = (KeptFormat == PSO_P->Format) ? (int)KeptValues.size() : -1;
    MPI_Bcast(&n, 1, MPI_INT, 0, MPI_COMM_WORLD);
    if(n >= 0) {
      KeptFormat = PSO_P->Format;
      KeptValues.resize(n);
      if(n) MPI_Bcast(KeptValues.data(), n, MPI_DOUBLE, 0, MPI_COMM_WORLD);
      int length = (int)KeptName.size();
      MPI_Bcast(&length, 1, MPI_INT, 0, MPI_COMM_WORLD);
      KeptName.resize(length);
      if(length) MPI_Bcast(&KeptName[0], length, MPI_CHAR, 0, MPI_COMM_WORLD);
    }
    else
      KeptFormat = -1;
  }
#endif
  if(KeptFormat == FORMAT_LOOP_ERROR) {
    LoopErrorValues.insert(LoopErrorValues.end(), KeptValues.begin(),
                           KeptValues.end());
    HaveLoopErrorValues = true;
  }
  else if(KeptFormat == PSO_P->Format)
    StoreKeptTable(KeptName.c_str());
  KeptFormat = -1;
  KeptValues.clear();
}

void StorePostOpResult(int NbrHarmonics, struct PostElement *PE)
{
  int Size;
  double val;

  if(!View.PostOpResults)
    View.PostOpResults = List_Create(1000, 1000, sizeof(double));

  for(int i = 0; i < PE->NbrNodes; i++) {
    Size = 0;
    Size = Size_OfValue(PE->Value[0].Type);
    if(Size) { // we have data
      for(int k = 0; k < NbrHarmonics; k++) {
        for(int j = 0; j < Size; j++) {
          val = PE->Value[i].Val[MAX_DIM * k + j];
          List_Add(View.PostOpResults, &val);
        }
      }
    }
  }
}

void StorePostOpResult(int NbrHarmonics, struct Value *Value)
{
  int Size;
  double val;

  if(!View.PostOpResults)
    View.PostOpResults = List_Create(1000, 1000, sizeof(double));

  Size = 0;
  Size = Size_OfValue(Value[0].Type);
  if(Size) { // we have data
    for(int k = 0; k < NbrHarmonics; k++) {
      for(int j = 0; j < Size; j++) {
        val = Value[0].Val[MAX_DIM * k + j];
        List_Add(View.PostOpResults, &val);
      }
    }
  }
}

// UNV format

// (the UNV export is provided by the NX module)
#if !defined(HAVE_NX)
void Unv_PrintHeader(FILE *PostStream, char *name, double Time, int TimeStep,
                     double &NXUnv_UnitFactor, int &NXUnv_DatasetLocation)
{ Message::Error("UNV export not available in this version"); }
void Unv_PrintFooter(FILE *PostStream)
{ Message::Error("UNV export not available in this version"); }
void Unv_PrintElement(FILE *PostStream, int Num_Element, int NbrNodes,
                      struct Value *Value, int NbrHarmonics,
                      int &NXUnv_DatasetLocation, double &NXUnv_UnitFactor)
{ Message::Error("UNV export not available in this version"); }
void Unv_PrintNodeTable(FILE *PostStream,
                        std::map<int, std::vector<double> > &NodeTable,
                        double &NXUnv_UnitFactor)
{ Message::Error("UNV export not available in this version"); }
void Unv_PrintRegion(FILE *PostStream, int Flag_Comma, int numRegion,
                     int NbrHarmonics, int Size, struct Value *Value,
                     double &NXUnv_UnitFactor)
{ Message::Error("UNV export not available in this version"); }
#endif

// VTU (Unstructured VTK) format: an unstructured grid, made of the post
// elements of the Print (its cells: the elements of order 1, or their pieces
// with Depth), with the values at their points. With NodeVTU the points are
// those of the nodes of the mesh, shared by the elements (a point that is not
// a node, e.g. inside an element divided with Depth, is not shared); with
// ElementVTU each element has its own points, for fields that are
// discontinuous between the elements. The values of each time step and
// harmonic are a separate array, named after the quantity (with "_real" and
// "_imag", or "_harmonic<k>", and "_step<k>" if there are several); with
// HarmonicToTime, the instants are steps, of real values.

void VTU_PrintHeader(const char *name, double Time)
{
  View.VTU.clear();
  View.VTU.Name = name;
  View.VTU.Time = Time;
}

// Symmetric and diagonal tensors are given all their 9 components
void VTU_FillTensors(struct PostElement *PE, int NbrHarmonics)
{
  for(int i = 0; i < PE->NbrNodes; i++) {
    struct Value &V = PE->Value[i];
    if(V.Type != TENSOR_SYM && V.Type != TENSOR_DIAG) continue;
    for(int k = 0; k < NbrHarmonics; k++) {
      double *v = &V.Val[MAX_DIM * k];
      const double a = v[0], b = v[1], c = v[2];
      if(V.Type == TENSOR_SYM) {
        const double d = v[3], e = v[4], f = v[5];
        const double full[9] = {a, b, c, b, d, e, c, e, f};
        std::copy(full, full + 9, v);
      }
      else {
        const double full[9] = {a, 0., 0., 0., b, 0., 0., 0., c};
        std::copy(full, full + 9, v);
      }
    }
    V.Type = TENSOR;
  }
}

// the VTK type and number of nodes of the cell of a post element (0 if none)
static int VTU_CellType(int Type, int &NbrNodes)
{
  switch(Type) {
  case POINT_ELEMENT: NbrNodes = 1; return 1; // VTK_VERTEX
  case LINE: NbrNodes = 2; return 3; // VTK_LINE
  case TRIANGLE: NbrNodes = 3; return 5; // VTK_TRIANGLE
  case QUADRANGLE: NbrNodes = 4; return 9; // VTK_QUAD
  case TETRAHEDRON: NbrNodes = 4; return 10; // VTK_TETRA
  case HEXAHEDRON: NbrNodes = 8; return 12; // VTK_HEXAHEDRON
  // (VTK_LAGRANGE_WEDGE, of order 1, whose nodes are in the order of Gmsh: VTK
  // 9.7 reversed that of VTK_WEDGE (13), whose volume is thus negative either
  // in ParaView 6.2 or in the older versions)
  case PRISM: NbrNodes = 6; return 73;
  case PYRAMID: NbrNodes = 5; return 14; // VTK_PYRAMID
  default: NbrNodes = 0; return 0;
  }
}

// whether a value is a scalar zero: that of a quantity, of any type, where it
// is not defined
static bool VTU_IsScalarZero(const struct Value *V, int NbrHarmonics)
{
  if(V->Type != SCALAR) return false;
  for(int k = 0; k < NbrHarmonics; k++)
    if(V->Val[MAX_DIM * k] != 0.) return false;
  return true;
}

void VTU_PrintElement(int TimeStep, int NbTimeStep, int NbrHarmonics,
                      int HarmonicToTime, struct PostElement *PE,
                      bool byElement)
{
  struct VTUData &D = View.VTU;
  if(!Size_OfValue(PE->Value[0].Type) || D.Error) return;
  const bool toTime = (HarmonicToTime > 1 && NbrHarmonics > 1);
  if(!D.Size) {
    D.Size = 1;
    D.NbrTimeSteps = toTime ? NbTimeStep * HarmonicToTime : NbTimeStep;
    D.NbrHarmonics = toTime ? 1 : NbrHarmonics;
  }
  // the number of components is that of the values that are not scalar zeros
  // (the zeros written before the first of them are zeros of that type)
  for(int i = 0; i < PE->NbrNodes; i++) {
    if(VTU_IsScalarZero(&PE->Value[i], NbrHarmonics)) {
      if(D.Size > 1) {
        PE->Value[i].Type = (D.Size == 3) ? VECTOR : TENSOR;
        Cal_ZeroValue(&PE->Value[i]);
      }
      continue;
    }
    const int Size = Size_OfValue(PE->Value[i].Type);
    if(!D.SizeKnown && Size != D.Size) {
      D.Size = Size;
      D.Values.assign(D.xyz.size() / 3 * D.NbrTimeSteps * D.NbrHarmonics * Size,
                      0.);
    }
    D.SizeKnown = true;
    if(Size != D.Size) {
      Message::Error("VTU export of values of different types");
      D.Error = true;
      return;
    }
  }
  const int nv = D.NbrTimeSteps * D.NbrHarmonics * D.Size;
  // the cell and its points, at the first time step of the element
  if(TimeStep == 0) {
    // (the time of the step that is printed, not known yet by the header)
    View.VTU.Time = Pos_StepValue();
    int NbrNodes;
    const int type = VTU_CellType(PE->Type, NbrNodes);
    if(!type || NbrNodes != PE->NbrNodes) {
      Message::Error("VTU export of elements of this kind (%d nodes) not "
                     "available (Order: use Depth instead)", PE->NbrNodes);
      D.Error = true;
      return;
    }
    D.LastPoints.clear();
    for(int i = 0; i < PE->NbrNodes; i++) {
      const int num = PE->NumNodes[i];
      int p = -1;
      if(!byElement && num > 0) {
        auto it = D.PointOfNode.find(num);
        if(it != D.PointOfNode.end()) p = it->second;
      }
      if(p < 0) {
        p = (int)(D.xyz.size() / 3);
        D.xyz.insert(D.xyz.end(), {PE->x[i], PE->y[i], PE->z[i]});
        D.Values.resize(D.Values.size() + nv, 0.);
        if(!byElement && num > 0) D.PointOfNode[num] = p;
      }
      D.LastPoints.push_back(p);
      D.Connectivity.push_back(p);
    }
    D.Offsets.push_back((int)D.Connectivity.size());
    D.Types.push_back((unsigned char)type);
  }
  if((int)D.LastPoints.size() != PE->NbrNodes) return;
  for(int i = 0; i < PE->NbrNodes; i++) {
    double *v = &D.Values[(std::size_t)D.LastPoints[i] * nv];
    if(toTime) {
      // (the real values at the instants of a period, as steps)
      for(int k = 0; k < HarmonicToTime; k++) {
        struct Value V;
        double t;
        F_MHToTime0(k + i, &PE->Value[i], &V, k, HarmonicToTime, &t);
        for(int j = 0; j < D.Size; j++)
          v[(TimeStep * HarmonicToTime + k) * D.Size + j] = V.Val[j];
      }
    }
    else if(TimeStep < D.NbrTimeSteps) {
      for(int k = 0; k < D.NbrHarmonics; k++)
        for(int j = 0; j < D.Size; j++)
          v[(TimeStep * D.NbrHarmonics + k) * D.Size + j] =
            PE->Value[i].Val[MAX_DIM * k + j];
    }
  }
}

// the name of the array of a time step and a harmonic (and a component, if
// comp >= 0), escaped for XML
static std::string VTU_ArrayName(int step, int har, int comp)
{
  const struct VTUData &D = View.VTU;
  std::string name = D.Name;
  if(D.NbrHarmonics == 2)
    name += har ? "_imag" : "_real";
  else if(D.NbrHarmonics > 2)
    name += "_harmonic" + std::to_string(har);
  if(D.NbrTimeSteps > 1) name += "_step" + std::to_string(step);
  if(comp >= 0) {
    static const char *vec[3] = {"x", "y", "z"};
    static const char *ten[9] = {"xx", "xy", "xz", "yx", "yy",
                                 "yz", "zx", "zy", "zz"};
    name += std::string("_") + (D.Size == 3 ? vec[comp] : ten[comp]);
  }
  std::string s;
  for(char c : name) {
    switch(c) {
    case '&': s += "&amp;"; break;
    case '<': s += "&lt;"; break;
    case '>': s += "&gt;"; break;
    case '"': s += "&quot;"; break;
    default: s += c; break;
    }
  }
  return s;
}

void VTU_PrintFile(FILE *PostStream, bool multiComponent)
{
  const struct VTUData &D = View.VTU;
  const std::size_t np = D.xyz.size() / 3, nc = D.Types.size();
  if(!np) Message::Warning("Empty VTU export");
  fprintf(PostStream, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n");
  fprintf(PostStream, "<VTKFile type=\"UnstructuredGrid\" version=\"1.0\" "
                      "byte_order=\"LittleEndian\" "
                      "header_type=\"UInt64\">\n");
  fprintf(PostStream, "<UnstructuredGrid>\n");
  if(D.NbrTimeSteps == 1) {
    // (the time, which ParaView reads)
    fprintf(PostStream, "<FieldData>\n");
    fprintf(PostStream, "<DataArray type=\"Float64\" Name=\"TimeValue\" "
                        "NumberOfTuples=\"1\" format=\"ascii\">\n");
    fprintf(PostStream, "%.16g\n", D.Time);
    fprintf(PostStream, "</DataArray>\n");
    fprintf(PostStream, "</FieldData>\n");
  }
  fprintf(PostStream, "<Piece NumberOfPoints=\"%zu\" NumberOfCells=\"%zu\">\n",
          np, nc);
  fprintf(PostStream, "<PointData>\n");
  const int nv = D.NbrTimeSteps * D.NbrHarmonics * D.Size;
  for(int step = 0; step < D.NbrTimeSteps; step++) {
    for(int har = 0; har < D.NbrHarmonics; har++) {
      const int first = (step * D.NbrHarmonics + har) * D.Size;
      const bool together = (multiComponent || D.Size == 1);
      for(int comp = 0; comp < (together ? 1 : D.Size); comp++) {
        fprintf(PostStream,
                "<DataArray type=\"Float64\" Name=\"%s\" "
                "NumberOfComponents=\"%d\" format=\"ascii\">\n",
                VTU_ArrayName(step, har, together ? -1 : comp).c_str(),
                together ? D.Size : 1);
        for(std::size_t p = 0; p < np; p++) {
          const double *v = &D.Values[p * nv + first];
          if(together)
            for(int j = 0; j < D.Size; j++)
              fprintf(PostStream, j ? " %.16g" : "%.16g", v[j]);
          else
            fprintf(PostStream, "%.16g", v[comp]);
          fprintf(PostStream, "\n");
        }
        fprintf(PostStream, "</DataArray>\n");
      }
    }
  }
  fprintf(PostStream, "</PointData>\n");
  fprintf(PostStream, "<Points>\n");
  fprintf(PostStream, "<DataArray type=\"Float64\" NumberOfComponents=\"3\" "
                      "format=\"ascii\">\n");
  for(std::size_t p = 0; p < np; p++)
    fprintf(PostStream, "%.16g %.16g %.16g\n", D.xyz[3 * p], D.xyz[3 * p + 1],
            D.xyz[3 * p + 2]);
  fprintf(PostStream, "</DataArray>\n");
  fprintf(PostStream, "</Points>\n");
  fprintf(PostStream, "<Cells>\n");
  fprintf(PostStream, "<DataArray type=\"Int64\" Name=\"connectivity\" "
                      "format=\"ascii\">\n");
  for(std::size_t c = 0, k = 0; c < nc; c++) {
    for(; k < (std::size_t)D.Offsets[c]; k++)
      fprintf(PostStream, (k + 1 < (std::size_t)D.Offsets[c]) ? "%d " : "%d",
              D.Connectivity[k]);
    fprintf(PostStream, "\n");
  }
  fprintf(PostStream, "</DataArray>\n");
  fprintf(PostStream, "<DataArray type=\"Int64\" Name=\"offsets\" "
                      "format=\"ascii\">\n");
  for(int o : D.Offsets) fprintf(PostStream, "%d\n", o);
  fprintf(PostStream, "</DataArray>\n");
  fprintf(PostStream, "<DataArray type=\"UInt8\" Name=\"types\" "
                      "format=\"ascii\">\n");
  for(unsigned char t : D.Types) fprintf(PostStream, "%d\n", (int)t);
  fprintf(PostStream, "</DataArray>\n");
  fprintf(PostStream, "</Cells>\n");
  fprintf(PostStream, "</Piece>\n");
  fprintf(PostStream, "</UnstructuredGrid>\n");
  fprintf(PostStream, "</VTKFile>\n");
}

// The end of a table (or of a UNV or VTU file, or of the values of a loop):
// the values of the nodes or of the elements, also sent to ONELAB if asked
void Table_PostFooter(struct PostSubOperation *PSO_P, bool SendToServer)
{

  switch(PSO_P->Format) {
  case FORMAT_NXUNV:
    if(View.Stream) {
      if(View.UnvDatasetLocation == 1) // Data at nodes
        Unv_PrintNodeTable(View.Stream, View.NodeTable, View.UnvUnitFactor);
      Unv_PrintFooter(View.Stream);
    }
    break;
  case FORMAT_NODE_VTU:
  case FORMAT_NODE_VTU_COMPONENT:
  case FORMAT_ELEMENT_VTU:
    if(View.Stream)
      VTU_PrintFile(View.Stream, PSO_P->Format != FORMAT_NODE_VTU_COMPONENT);
    View.VTU.clear();
    break;
  case FORMAT_NODE_TABLE:
    if(View.Stream && View.NodeTable.size()) {
      fprintf(View.Stream, "%d\n", (int)View.NodeTable.size());
      for(std::map<int, std::vector<double> >::iterator it =
            View.NodeTable.begin();
          it != View.NodeTable.end(); it++) {
        fprintf(View.Stream, "%d", it->first);
        for(unsigned int i = 0; i < it->second.size(); i++)
          fprintf(View.Stream, " %.16g", it->second[i]);
        fprintf(View.Stream, "\n");
      }
    }
    {
      std::vector<double> &exp = KeptValues;
      exp.clear();
      exp.push_back(View.NodeTable.size());
      for(std::map<int, std::vector<double> >::iterator it =
            View.NodeTable.begin();
          it != View.NodeTable.end(); it++) {
        exp.push_back(it->first);
        for(unsigned int i = 0; i < it->second.size(); i++)
          exp.push_back(it->second[i]);
      }
      // (stored by Format_ShareKeptValues, on all the ranks)
      KeptFormat = PSO_P->Format;
      KeptName = View.Name;
      if(SendToServer && PSO_P->SendToServer &&
         strcmp(PSO_P->SendToServer, "No"))
        Message::AddOnelabNumberChoice(PSO_P->SendToServer, exp, PSO_P->Color,
                                       PSO_P->Units, PSO_P->Label,
                                       PSO_P->Visible, PSO_P->Closed);
    }
    break;
  case FORMAT_ELEMENT_TABLE:
    if(View.Stream) {
      fprintf(View.Stream, "%d\n", (int)View.ElementTable.size());
      for(std::map<int, std::vector<double> >::iterator it =
            View.ElementTable.begin();
          it != View.ElementTable.end(); it++) {
        fprintf(View.Stream, "%d", it->first);
        for(unsigned int i = 0; i < it->second.size(); i++)
          fprintf(View.Stream, " %.16g", it->second[i]);
        fprintf(View.Stream, "\n");
      }
    }
    {
      std::vector<double> &exp = KeptValues;
      exp.clear();
      exp.push_back(View.ElementTable.size());
      for(std::map<int, std::vector<double> >::iterator it =
            View.ElementTable.begin();
          it != View.ElementTable.end(); it++) {
        exp.push_back(it->first);
        for(unsigned int i = 0; i < it->second.size(); i++)
          exp.push_back(it->second[i]);
      }
      // (stored by Format_ShareKeptValues, on all the ranks)
      KeptFormat = PSO_P->Format;
      KeptName = View.Name;
      if(SendToServer && PSO_P->SendToServer &&
         strcmp(PSO_P->SendToServer, "No"))
        Message::AddOnelabNumberChoice(PSO_P->SendToServer, exp, PSO_P->Color,
                                       PSO_P->Units, PSO_P->Label,
                                       PSO_P->Visible, PSO_P->Closed);
    }
    break;
  case FORMAT_SPACE_TABLE:
  case FORMAT_TIME_TABLE:
  case FORMAT_SIMPLE_SPACE_TABLE:
  case FORMAT_VALUE_ONLY: {
    if(View.Table.size()) {
      // (moved, not copied: a table on the elements can be large)
      std::vector<double> &numbers = GetDPNumbers[View.Name];
      numbers.swap(View.Table);
      std::vector<double>().swap(View.Table);
      if(SendToServer && PSO_P->SendToServer &&
         strcmp(PSO_P->SendToServer, "No")) {
        std::vector<double> v(View.TableToSend.empty() ? numbers :
                                                         View.TableToSend);
        Message::AddOnelabNumberChoice(PSO_P->SendToServer, v, PSO_P->Color,
                                       PSO_P->Units, PSO_P->Label,
                                       PSO_P->Visible, PSO_P->Closed);
      }
    }
  } break;
  case FORMAT_LOOP_ERROR: {
    // (stored by Format_StoreLoopErrorValues, on all the ranks)
    KeptValues.resize(List_Nbr(View.PostOpResults));
    for(std::size_t i = 0; i < KeptValues.size(); i++)
      List_Read(View.PostOpResults, i, &KeptValues[i]);
    KeptFormat = FORMAT_LOOP_ERROR;
    List_Delete(View.PostOpResults);
    View.PostOpResults = NULL;
  } break;
  }
}
