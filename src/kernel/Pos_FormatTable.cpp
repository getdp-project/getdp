// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include <map>
#include <string.h>
#include <vector>
#include "GetDPConfig.h"
#include "ProDefine.h"
#include "ProParser.h"
#include "GeoData.h"
#include "DofData.h"
#include "Pos_Iso.h"
#include "Pos_FormatView.h"
#include "F.h"
#include "MallocUtils.h"
#include "Message.h"

#define TWO_PI 6.2831853071795865

#define NBR_MAX_ISO 200

extern struct CurrentData Current;

extern FILE *PostStream;

// The tables (Table, SimpleTable, TimeTable, ValueOnly, NodeTable,
// ElementTable) and the other formats (Gnuplot, UNV, VTU, and the values of a
// loop, Loop)

/* ------------------------------------------------------------------------ */
/*  Gnuplot format                                                          */
/* ------------------------------------------------------------------------ */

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

  if(!PostStream) return;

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
        i++) { /* New line for each node, closed loop for tri/qua */

      if(i != NbrNodes)
        i2 = i;
      else {
        if(NbrNodes < 3)
          break;
        else
          i2 = 0;
      }

      fprintf(PostStream, "%d %d ", GetDP2Gmsh(ElementType), NumElement);
      fprintf(PostStream, " %.16g %.16g %.16g ", x[i2], y[i2], z[i2]);
      if(ExtraColumns) {
        if(ExtraColumns[3] < 0) {
          if(!i)
            fprintf(PostStream, " %.16g %.16g 0 ", ExtraColumns[0],
                    ExtraColumns[2]);
          else
            fprintf(PostStream, " %.16g %.16g 0 ", ExtraColumns[1],
                    ExtraColumns[2]);
        }
        else
          fprintf(PostStream, " %.16g %.16g %.16g ", ExtraColumns[0],
                  ExtraColumns[1], ExtraColumns[2]);
      }
      else
        fprintf(PostStream, " 0 0 0 ");

      for(t = 0; t < NbrTimeSteps; t++) {
        if(HarmonicToTime == 1) {
          for(k = 0; k < NbrHarmonics; k++) {
            for(j = 0; j < Size; j++) {
              fprintf(PostStream, " %.16g",
                      TmpValues[t * NbrNodes * NbrHarmonics * Size +
                                i2 * NbrHarmonics * Size + k * Size + j]);
            }
            fprintf(PostStream, " ");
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
              fprintf(PostStream, " %.16g", TmpValue.Val[j]);
            fprintf(PostStream, " ");
          }
        }
        fprintf(PostStream, " ");

      } /* for t */
      fprintf(PostStream, "\n");

    } /* for i */
    if(NbrNodes > 1) fprintf(PostStream, "\n");

    Free(TmpValues);
  }
}

/* ------------------------------------------------------------------------ */
/*  Tabular format                                                          */
/* ------------------------------------------------------------------------ */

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
  }

  if(!PostStream) return;

  if(TimeStep == 0) { Size = Size_OfValue(Value->Type); }

  if(Format == FORMAT_SPACE_TABLE || Format == FORMAT_SIMPLE_SPACE_TABLE ||
     Format == FORMAT_VALUE_ONLY) {
    if(TimeStep == 0) {
      if(Format != FORMAT_SIMPLE_SPACE_TABLE && Format != FORMAT_VALUE_ONLY) {
        fprintf(PostStream, "%d %d  ", GetDP2Gmsh(ElementType), NumElement);
        View.Table.push_back(GetDP2Gmsh(ElementType));
        View.Table.push_back(NumElement);
      }
      if(Format != FORMAT_VALUE_ONLY)
        for(i = 0; i < NbrNodes; i++) {
          fprintf(PostStream, "%.16g %.16g %.16g  ", x[i], y[i], z[i]);
          View.Table.push_back(x[i]);
          View.Table.push_back(y[i]);
          View.Table.push_back(z[i]);
        }
      if(Format != FORMAT_SIMPLE_SPACE_TABLE && Format != FORMAT_VALUE_ONLY) {
        if(ExtraColumns) {
          fprintf(PostStream, "%.16g %.16g %.16g  ", ExtraColumns[0],
                  ExtraColumns[1], ExtraColumns[2]);
          View.Table.push_back(ExtraColumns[0]);
          View.Table.push_back(ExtraColumns[1]);
          View.Table.push_back(ExtraColumns[2]);
        }
        else {
          fprintf(PostStream, "0 0 0  ");
          View.Table.push_back(0);
          View.Table.push_back(0);
          View.Table.push_back(0);
        }
      }
    }
  }

  if(HarmonicToTime == 1) {
    if(Format == FORMAT_TIME_TABLE) {
      fprintf(PostStream, "%d %.16g ", TimeStep, Time);
      View.Table.push_back(TimeStep);
      View.Table.push_back(Time);
      for(i = 0; i < NbrNodes; i++) {
        fprintf(PostStream, " %.16g %.16g %.16g ", x[i], y[i], z[i]);
        View.Table.push_back(x[i]);
        View.Table.push_back(y[i]);
        View.Table.push_back(z[i]);
      }
    }
    for(k = 0; k < NbrHarmonics; k++) {
      for(i = 0; i < NbrNodes; i++) {
        for(j = 0; j < Size; j++) {
          if(Format != FORMAT_VALUE_ONLY) {
            fprintf(PostStream, " %.16g", Value[i].Val[MAX_DIM * k + j]);
            View.Table.push_back(Value[i].Val[MAX_DIM * k + j]);
          }
          else {
            if(PSO_P->ValueName)
              fprintf(PostStream, " %s_%d_%d = %.16g", PSO_P->ValueName, j,
                      PSO_P->ValueIndex, Value[i].Val[MAX_DIM * k + j]);
            else
              fprintf(PostStream, " %.16g", Value[i].Val[MAX_DIM * k + j]);
            View.Table.push_back(Value[i].Val[MAX_DIM * k + j]);
            if(j < Size - 1) fprintf(PostStream, "\n");
          }
        }
        fprintf(PostStream, " ");
      }
      fprintf(PostStream, " ");
    }
  }
  else {
    for(k = 0; k < HarmonicToTime; k++) {
      for(i = 0; i < NbrNodes; i++) {
        F_MHToTime0(k + i, &Value[i], &TmpValue, k, HarmonicToTime, &TimeMH);
        if(!i && Format == FORMAT_TIME_TABLE) {
          fprintf(PostStream, "%d %.16g ", TimeStep, TimeMH);
          View.Table.push_back(TimeStep);
          View.Table.push_back(TimeMH);
          for(i = 0; i < NbrNodes; i++) {
            fprintf(PostStream, " %.16g %.16g %.16g ", x[i], y[i], z[i]);
            View.Table.push_back(x[i]);
            View.Table.push_back(y[i]);
            View.Table.push_back(z[i]);
          }
        }
        for(j = 0; j < Size; j++) {
          fprintf(PostStream, " %.16g", TmpValue.Val[j]);
          View.Table.push_back(TmpValue.Val[j]);
        }
        fprintf(PostStream, " ");
      }
      if(Format == FORMAT_TIME_TABLE) fprintf(PostStream, "\n");
    }
  }

  if(TimeStep == NbrTimeSteps - 1 || Format == FORMAT_TIME_TABLE)
    fprintf(PostStream, "\n");
}

/* ------------------------------------------------------------------------ */
/*  View.NodeTable format */
/* ------------------------------------------------------------------------ */

// global static map for node table output (cannot be saved incrementally for
// each element)

void NodeTable_PrintElement(int TimeStep, int NbTimeStep, int NbrHarmonics,
                            struct PostElement *PE, bool StoreElementNodes)
{
  if(View.NodeTableStartNew) {
    View.NodeTableStartNew = 0;
    View.NodeTable.clear();
    View.ElementNodeTable.clear();
  }
  if(StoreElementNodes) {
    if(PE->Index >= 0 && PE->Index < Geo_GetNbrGeoElements()) {
      int numEle = Geo_GetGeoElement(PE->Index)->Num;
      View.ElementNodeTable[numEle].resize(PE->NbrNodes);
      for(int i = 0; i < PE->NbrNodes; i++)
        View.ElementNodeTable[numEle][i] = PE->NumNodes[i];
    }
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

/* ------------------------------------------------------------------------ */
/*  View.ElementTable format */
/* ------------------------------------------------------------------------ */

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

/* ------------------------------------------------------------------------ */
/*  S t o r e P o s t O p R e s u l t                                       */
/* ------------------------------------------------------------------------ */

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

/* ------------------------------------------------------------------------ */
/*  UNV format                                                              */
/* ------------------------------------------------------------------------ */

double NXUnv_UnitFactor = 1;
int NXUnv_DatasetLocation =
  3; // 1: Data at nodes, 2: Data on elements, 3: Data at nodes on elements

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

/* ------------------------------------------------------------------------ */
/*  VTU (Unstructured VTK) format                                           */
/* ------------------------------------------------------------------------ */

void VTU_PrintHeader(FILE *PostStream, char *name, double Time, int TimeStep)
{
  fprintf(PostStream, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n");
  fprintf(PostStream, "<VTKFile type=\"UnstructuredGrid\" version=\"0.1\" "
                      "byte_order=\"LittleEndian\">\n");
  fprintf(PostStream, "<UnstructuredGrid>\n");
  View.VTU_FieldName = name;
}

void VTU_PrintFooter(FILE *PostStream)
{
  fprintf(PostStream, "</UnstructuredGrid>\n");
  fprintf(PostStream, "</VTKFile>\n");
}

void VTU_PrintNodeTable(FILE *PostStream, bool multiComponent)
{
  if(View.NodeTable.empty()) {
    Message::Warning("Empty node data for VTU export");
    return;
  }

  fprintf(PostStream, "<Piece NumberOfPoints=\"%zu\" NumberOfCells=\"%zu\">\n",
          View.NodeTable.size(), View.ElementNodeTable.size());

  fprintf(PostStream, "<PointData>\n");

  fprintf(PostStream, "<DataArray type=\"Float64\" "
                      "Name=\"Material_settings\" Format=\"ascii\">\n");
  // TODO
  for(std::size_t i = 0; i < View.NodeTable.size(); i++) {
    fprintf(PostStream, "0\n");
  }
  fprintf(PostStream, "</DataArray>\n");

  int numComp = View.NodeTable.begin()->second.size();
  if(multiComponent) {
    if(numComp > 1)
      fprintf(PostStream,
              "<DataArray type=\"Float64\" NumberOfComponents=\"%d\" "
              "Name=\"%s\" Format=\"ascii\">\n",
              numComp, View.VTU_FieldName.c_str());
    else
      fprintf(PostStream,
              "<DataArray type=\"Float64\" "
              "Name=\"%s\" Format=\"ascii\">\n",
              View.VTU_FieldName.c_str());
    for(auto &it : View.NodeTable) {
      for(std::size_t i = 0; i < it.second.size(); i++) {
        fprintf(PostStream, " %.16g", it.second[i]);
      }
      fprintf(PostStream, "\n");
    }
    fprintf(PostStream, "</DataArray>\n");
  }
  else {
    for(int comp = 0; comp < numComp; comp++) {
      fprintf(PostStream,
              "<DataArray type=\"Float64\" "
              "Name=\"%s,_%s_component\" Format=\"ascii\">\n",
              View.VTU_FieldName.c_str(),
              (comp == 0) ? "x" :
              (comp == 1) ? "y" :
                            "z");
      for(auto &it : View.NodeTable) {
        fprintf(PostStream, "%.16g\n", it.second[comp]);
      }
      fprintf(PostStream, "</DataArray>\n");
    }
  }

  fprintf(PostStream, "</PointData>\n");

  // fprintf(PostStream, "<CellData>\n");
  // fprintf(PostStream, "</CellData>\n");

  fprintf(PostStream, "<Points>\n");

  fprintf(PostStream, "<DataArray type=\"Float64\" NumberOfComponents=\"3\" "
                      "Format=\"ascii\">\n");
  std::map<int, int> nmap;
  int index = 0;
  for(auto &it : View.NodeTable) {
    int num = it.first;
    Geo_Node *n = Geo_GetGeoNodeOfNum(num);
    fprintf(PostStream, "%.16g %.16g %.16g\n", n->x, n->y, n->z);
    nmap[num] = index++;
  }
  fprintf(PostStream, "</DataArray>\n");

  fprintf(PostStream, "</Points>\n");

  fprintf(PostStream, "<Cells>\n");

  fprintf(PostStream, "<DataArray type=\"Int32\" Name=\"connectivity\" "
                      "Format=\"ascii\">\n");
  std::vector<int> offsets, types;
  int o = 0;
  for(auto &it : View.ElementNodeTable) {
    int num = it.first;
    Geo_Element *e = Geo_GetGeoElementOfNum(num);
    switch(e->Type) {
    case POINT_ELEMENT: types.push_back(8); break;
    case LINE: types.push_back(3); break;
    case TRIANGLE: types.push_back(5); break;
    case QUADRANGLE: types.push_back(9); break;
    case TETRAHEDRON: types.push_back(10); break;
    case HEXAHEDRON: types.push_back(12); break;
    case PRISM: types.push_back(13); break;
    case PYRAMID: types.push_back(14); break;
    default: types.push_back(0); break;
    }
    o += e->NbrNodes;
    offsets.push_back(o);
    for(int i = 0; i < e->NbrNodes; i++)
      fprintf(PostStream, " %d", nmap[e->NumNodes[i]]);
    fprintf(PostStream, "\n");
  }
  fprintf(PostStream, "</DataArray>\n");
  fprintf(PostStream, "<DataArray type=\"Int32\" Name=\"offsets\" "
                      "Format=\"ascii\">\n");
  for(auto o : offsets) fprintf(PostStream, "%d\n", o);
  fprintf(PostStream, "</DataArray>\n");
  fprintf(PostStream, "<DataArray type=\"UInt8\" Name=\"types\" "
                      "Format=\"ascii\">\n");
  for(auto t : types) fprintf(PostStream, "%d\n", t);
  fprintf(PostStream, "</DataArray>\n");

  fprintf(PostStream, "</Cells>\n");
  fprintf(PostStream, "</Piece>\n");
}

static void pruneHarmonics(std::vector<double> &v, List_T *harmonics)
{
  std::vector<double> vh;
  std::vector<int> har;
  for(int i = 0; i < List_Nbr(harmonics); i++)
    har.push_back((int)*(double *)List_Pointer(harmonics, i));
  for(std::size_t i = 0; i < v.size(); i += Current.NbrHar) {
    for(std::size_t j = 0; j < har.size(); j++) { vh.push_back(v[i + har[j]]); }
  }
  v = vh;
}
// The end of a table (or of a UNV or VTU file, or of the values of a loop):
// the values of the nodes or of the elements, also sent to ONELAB if asked
void Table_PostFooter(struct PostSubOperation *PSO_P, bool SendToServer)
{
  List_T *Solutions_L;
  double valr;
  bool PostOpSolutionGenerated;
  struct Solution *Solution_P = NULL, Solution_S;

  switch(PSO_P->Format) {
  case FORMAT_NXUNV:
    if(PostStream) {
      if(NXUnv_DatasetLocation == 1) // Data at nodes
        Unv_PrintNodeTable(PostStream, View.NodeTable, NXUnv_UnitFactor);
      Unv_PrintFooter(PostStream);
    }
    break;
  case FORMAT_NODE_VTU:
  case FORMAT_NODE_VTU_COMPONENT:
    if(PostStream) {
      VTU_PrintNodeTable(PostStream, PSO_P->Format == FORMAT_NODE_VTU);
      VTU_PrintFooter(PostStream);
    }
    break;
  case FORMAT_NODE_TABLE:
    if(PostStream && View.NodeTable.size()) {
      fprintf(PostStream, "%d\n", (int)View.NodeTable.size());
      for(std::map<int, std::vector<double> >::iterator it =
            View.NodeTable.begin();
          it != View.NodeTable.end(); it++) {
        fprintf(PostStream, "%d", it->first);
        for(unsigned int i = 0; i < it->second.size(); i++)
          fprintf(PostStream, " %.16g", it->second[i]);
        fprintf(PostStream, "\n");
      }
    }
    {
      std::vector<double> exp;
      exp.push_back(View.NodeTable.size());
      for(std::map<int, std::vector<double> >::iterator it =
            View.NodeTable.begin();
          it != View.NodeTable.end(); it++) {
        exp.push_back(it->first);
        for(unsigned int i = 0; i < it->second.size(); i++)
          exp.push_back(it->second[i]);
      }
      GetDPNumbers[View.Name] = exp;
      GetDPNumbersMap[View.Name] = View.NodeTable;
      if(SendToServer && PSO_P->SendToServer &&
         strcmp(PSO_P->SendToServer, "No"))
        Message::AddOnelabNumberChoice(PSO_P->SendToServer, exp, PSO_P->Color,
                                       PSO_P->Units, PSO_P->Label,
                                       PSO_P->Visible, PSO_P->Closed);
    }
    break;
  case FORMAT_ELEMENT_TABLE:
    if(PostStream) {
      fprintf(PostStream, "%d\n", (int)View.ElementTable.size());
      for(std::map<int, std::vector<double> >::iterator it =
            View.ElementTable.begin();
          it != View.ElementTable.end(); it++) {
        fprintf(PostStream, "%d", it->first);
        for(unsigned int i = 0; i < it->second.size(); i++)
          fprintf(PostStream, " %.16g", it->second[i]);
        fprintf(PostStream, "\n");
      }
    }
    {
      std::vector<double> exp;
      exp.push_back(View.ElementTable.size());
      for(std::map<int, std::vector<double> >::iterator it =
            View.ElementTable.begin();
          it != View.ElementTable.end(); it++) {
        exp.push_back(it->first);
        for(unsigned int i = 0; i < it->second.size(); i++)
          exp.push_back(it->second[i]);
      }
      GetDPNumbers[View.Name] = exp;
      GetDPNumbersMap[View.Name] = View.ElementTable;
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
        std::vector<double> v(numbers);
        if(PSO_P->Format == FORMAT_VALUE_ONLY && PSO_P->SendToServerList)
          pruneHarmonics(v, PSO_P->SendToServerList);
        Message::AddOnelabNumberChoice(PSO_P->SendToServer, v, PSO_P->Color,
                                       PSO_P->Units, PSO_P->Label,
                                       PSO_P->Visible, PSO_P->Closed);
      }
    }
  } break;
  case FORMAT_LOOP_ERROR:
    Solutions_L = ((struct PostOpSolutions *)List_Pointer(
                     Current.PostOpData_L, Current.PostOpDataIndex))
                    ->Solutions_L;
    PostOpSolutionGenerated = false;
    if(List_Nbr(Solutions_L) > 0) {
      Solution_P =
        (struct Solution *)List_Pointer(Solutions_L, List_Nbr(Solutions_L) - 1);
      PostOpSolutionGenerated = (Solution_P->TimeStep == (int)Current.TimeStep);
    }
    if(!PostOpSolutionGenerated) {
      Solution_S.Time = Current.Time;
      Solution_S.TimeImag = Current.TimeImag;
      Solution_S.TimeStep = Current.TimeStep;
      Solution_S.SolutionExist = 1;
      Solution_S.TimeFunctionValues = NULL;
      LinAlg_CreateVector(&Solution_S.x, &Current.DofData->Solver,
                          List_Nbr(View.PostOpResults), true); // sequential!
      for(int i = 0; i < List_Nbr(View.PostOpResults); i++) {
        List_Read(View.PostOpResults, i, &valr);
        LinAlg_SetDoubleInVector(valr, &Solution_S.x, i);
      }
      LinAlg_AssembleVector(&Solution_S.x);
      List_Add(Solutions_L, &Solution_S);
    }
    else {
      for(int i = 0; i < List_Nbr(View.PostOpResults); i++) {
        List_Read(View.PostOpResults, i, &valr);
        LinAlg_SetDoubleInVector(valr, &Solution_P->x, i);
      }
      LinAlg_AssembleVector(&Solution_P->x);
    }
    List_Delete(View.PostOpResults);
    View.PostOpResults = NULL;
    break;
  }
}
