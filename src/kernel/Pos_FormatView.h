// GetDP - Copyright (C) 1997-2027 P. Dular and C. Geuzaine, University of Liège
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#ifndef POS_FORMAT_VIEW_H
#define POS_FORMAT_VIEW_H

// What the files of the output formats share (Pos_Format.cpp, which dispatches
// the values to the format of the Print, Pos_FormatGmsh.cpp and
// Pos_FormatTable.cpp)

#include <map>
#include <vector>
#include <stdio.h>
#include "ProData.h"
#include "Pos_Format.h"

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
                       long long ElementNum, int NbrNodes, double *x, double *y,
                       double *z, struct Value *Value,
                       struct PostSubOperation *PSO_P, int Store);
void Gmsh_PostFormat(struct PostSubOperation *PSO_P);
void Gmsh_PrintLegend(struct PostSubOperation *PSO_P, int NbTimeStep);
void Gmsh_PostFooter(struct PostSubOperation *PSO_P, int NbTimeStep,
                     int FirstTimeStep = 0);

// Tables and other formats (Pos_FormatTable.cpp)
void Gnuplot_PrintElement(int Format, double Time, int TimeStep,
                          int NbrTimeSteps, int NbrHarmonics,
                          int HarmonicToTime, int ElementType,
                          long long NumElement, int NbrNodes, double *x,
                          double *y, double *z, double *ExtraColumns,
                          struct Value *Value);
void Tabular_PrintElement(struct PostSubOperation *PSO_P, int Format,
                          double Time, int TimeStep, int NbrTimeSteps,
                          int NbrHarmonics, int HarmonicToTime, int ElementType,
                          long long NumElement, int NbrNodes, double *x,
                          double *y, double *z, double *ExtraColumns,
                          struct Value *Value);
void NodeTable_PrintElement(int TimeStep, int NbTimeStep, int NbrHarmonics,
                            struct PostElement *PE);
void ElementTable_PrintElement(int TimeStep, int NbTimeStep, int NbrHarmonics,
                               struct PostElement *PE);
void StorePostOpResult(int NbrHarmonics, struct PostElement *PE);
void StorePostOpResult(int NbrHarmonics, struct Value *Value);
// the UNV format (NX: data at the nodes 1, on the elements 2, at the nodes of
// the elements 3) and the VTU format
void Unv_PrintHeader(FILE *PostStream, char *name, double Time, int TimeStep,
                     double &NXUnv_UnitFactor, int &NXUnv_DatasetLocation);
void Unv_PrintFooter(FILE *PostStream);
void Unv_PrintElement(FILE *PostStream, long long Num_Element, int NbrNodes,
                      struct Value *Value, int NbrHarmonics,
                      int &NXUnv_DatasetLocation, double &NXUnv_UnitFactor);
void Unv_PrintNodeTable(FILE *PostStream,
                        std::map<long long, std::vector<double> > &NodeTable,
                        double &NXUnv_UnitFactor);
void Unv_PrintRegion(FILE *PostStream, int Flag_Comma, int numRegion,
                     int NbrHarmonics, int Size, struct Value *Value,
                     double &NXUnv_UnitFactor);
void VTU_PrintHeader(const char *name, double Time);
void VTU_FillTensors(struct PostElement *PE, int NbrHarmonics);
void VTU_PrintElement(int TimeStep, int NbTimeStep, int NbrHarmonics,
                      int HarmonicToTime, struct PostElement *PE,
                      bool byElement);
void VTU_PrintFile(FILE *PostStream, bool multiComponent);
void Table_PostFooter(struct PostSubOperation *PSO_P, bool SendToServer);

#endif
