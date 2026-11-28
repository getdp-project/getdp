// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#ifndef POS_FORMAT_VIEW_H
#define POS_FORMAT_VIEW_H

// What the files of the output formats share (Pos_Format.cpp, which dispatches
// the values to the format of the Print, Pos_FormatGmsh.cpp and
// Pos_FormatTable.cpp)

#include <map>
#include <string>
#include <vector>
#include <stdio.h>
#include "ProData.h"
#include "ListUtils.h"

// The shapes of the elements of a Gmsh view (point, line, triangle,
// quadrangle, tetrahedron, hexahedron, prism, pyramid) and the kinds of values
// (scalar, vector, tensor, with 1, 3 and 9 components)
static const int GmshNumShapes = 8, GmshNumKinds = 3;
static const int GmshNumComp[GmshNumKinds] = {1, 3, 9};

// The state of the view that is being written, from Format_PostHeader to
// Format_PostFooter: what the formats keep from one element to the next,
// until the view is complete
struct ViewState {
  // the name of the view, and the number of its part (a large mesh-based view
  // is written in parts)
  char Name[256] = "";
  int PartitionNumber = 0;
  // with Iso: the elements of the view, cut at the iso-values at the end
  List_T *IsoElements = NULL;
  // the time values of the steps of a list-based Gmsh view
  List_T *TimeValues = NULL;
  // Gmsh: whether the lists below are reset at the next element; the values
  // of the elements of each shape and kind, with the number of elements in
  // each list; the strings (e.g. the legend) of a binary list-based view
  int GmshStartNew = 0;
  int GmshNb[GmshNumShapes][GmshNumKinds];
  std::vector<double> GmshList[GmshNumShapes][GmshNumKinds];
  int NbT2 = 0;
  std::vector<double> T2D;
  std::vector<char> T2C;
  // in parallel, the sections of a mesh-based view formatted by this rank
  std::string GmshBuffer;
  // the tables (Format Table, NodeTable, ElementTable), reset at the next
  // element if TableStartNew...
  int TableStartNew = 0;
  std::vector<double> Table;
  int NodeTableStartNew = 0;
  std::map<int, std::vector<double> > NodeTable;
  std::map<int, std::vector<int> > ElementNodeTable;
  int ElementTableStartNew = 0;
  std::map<int, std::vector<double> > ElementTable;
  // the values of Format Loop (the errors of an iterative loop)
  List_T *PostOpResults = NULL;
  // the name of the field of a VTU file
  std::string VTU_FieldName;
};
extern struct ViewState View;

// The number of components of a value of a type (0 for an unknown type)
int Size_OfValue(int Type);

// Gmsh formats (Pos_FormatGmsh.cpp)
void Gmsh_ResetStaticLists();
void Gmsh_StringStart(int Format, double x, double y, double style);
void Gmsh_StringAdd(int Format, int first, char *text);
void Gmsh_StringEnd(int Format);
void GmshParsed_PrintElement(double Time, int TimeStep, int NbTimeStep,
                             int NbHarmonic, int HarmonicToTime, int Type,
                             int NbrNodes, double *x, double *y, double *z,
                             struct Value *Value);
void Gmsh_PrintElement(double Time, int TimeStep, int NbTimeStep,
                       int NbHarmonic, int HarmonicToTime, int Type,
                       int ElementNum, int NbrNodes, double *x, double *y,
                       double *z, struct Value *Value,
                       struct PostSubOperation *PSO_P, int Store);
void Gmsh_PostFormat(struct PostSubOperation *PSO_P);
void Gmsh_PrintLegend(struct PostSubOperation *PSO_P, int NbTimeStep);
void Gmsh_PostFooter(struct PostSubOperation *PSO_P, int NbTimeStep);

// Tables and other formats (Pos_FormatTable.cpp)
void Gnuplot_PrintElement(int Format, double Time, int TimeStep,
                          int NbrTimeSteps, int NbrHarmonics,
                          int HarmonicToTime, int ElementType, int NumElement,
                          int NbrNodes, double *x, double *y, double *z,
                          double *ExtraColumns, struct Value *Value);
void Tabular_PrintElement(struct PostSubOperation *PSO_P, int Format,
                          double Time, int TimeStep, int NbrTimeSteps,
                          int NbrHarmonics, int HarmonicToTime, int ElementType,
                          int NumElement, int NbrNodes, double *x, double *y,
                          double *z, double *ExtraColumns, struct Value *Value);
void NodeTable_PrintElement(int TimeStep, int NbTimeStep, int NbrHarmonics,
                            struct PostElement *PE,
                            bool StoreElementNodes = false);
void ElementTable_PrintElement(int TimeStep, int NbTimeStep, int NbrHarmonics,
                               struct PostElement *PE);
void StorePostOpResult(int NbrHarmonics, struct PostElement *PE);
void StorePostOpResult(int NbrHarmonics, struct Value *Value);
// the UNV format (NX: data at the nodes 1, on the elements 2, at the nodes of
// the elements 3) and the VTU format
extern double NXUnv_UnitFactor;
extern int NXUnv_DatasetLocation;
void Unv_PrintHeader(FILE *PostStream, char *name, double Time, int TimeStep,
                     double &NXUnv_UnitFactor, int &NXUnv_DatasetLocation);
void Unv_PrintFooter(FILE *PostStream);
void Unv_PrintElement(FILE *PostStream, int Num_Element, int NbrNodes,
                      struct Value *Value, int NbrHarmonics,
                      int &NXUnv_DatasetLocation, double &NXUnv_UnitFactor);
void Unv_PrintNodeTable(FILE *PostStream,
                        std::map<int, std::vector<double> > &NodeTable,
                        double &NXUnv_UnitFactor);
void Unv_PrintRegion(FILE *PostStream, int Flag_Comma, int numRegion,
                     int NbrHarmonics, int Size, struct Value *Value,
                     double &NXUnv_UnitFactor);
void VTU_PrintHeader(FILE *PostStream, char *name, double Time, int TimeStep);
void VTU_PrintFooter(FILE *PostStream);
void VTU_PrintNodeTable(FILE *PostStream, bool multiComponent);
void Table_PostFooter(struct PostSubOperation *PSO_P, bool SendToServer);

#endif
