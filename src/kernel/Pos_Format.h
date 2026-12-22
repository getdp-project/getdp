// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#ifndef POS_FORMAT_H
#define POS_FORMAT_H

#include <map>
#include <string>
#include <vector>
#include <stdio.h>
#include "ProData.h"
#include "ListUtils.h"
#include "Pos_Parallel.h"

// The shapes of the elements of a Gmsh view (point, line, triangle,
// quadrangle, tetrahedron, hexahedron, prism, pyramid) and the kinds of values
// (scalar, vector, tensor, with 1, 3 and 9 components)
static const int GmshNumShapes = 8, GmshNumKinds = 3;
static const int GmshNumComp[GmshNumKinds] = {1, 3, 9};

// The state of the Print that is being done and of the view that it writes:
// how it is done in parallel, its file, and what the formats keep from one
// element to the next until the view is complete (from Format_PostHeader to
// Format_PostFooter). These are global variables, gathered in this single
// structure, View.
// The unstructured grid of a VTU file, filled element by element: the points
// (shared by the elements through the numbers of the nodes of the mesh with
// NodeVTU, those of each element with ElementVTU) with their values at each
// time step and harmonic, and the cells
struct VTUData {
  std::string Name;
  double Time = 0.;
  int Size = 0, NbrTimeSteps = 0, NbrHarmonics = 0; // the values of a point
  bool SizeKnown = false; // (not yet if all the values are scalar zeros)
  std::vector<double> xyz, Values;
  std::map<int, int> PointOfNode;
  std::vector<int> Connectivity, Offsets;
  std::vector<unsigned char> Types;
  // the points of the last element (the same at each of its time steps)
  std::vector<int> LastPoints;
  bool Error = false;
  void clear() { *this = VTUData(); }
};

struct ViewState {
  // --- The Print

  // how the Print is done in parallel (POS_MODE_DEFAULT, ...; set by
  // Pos_Formulation, see Pos_Parallel.h)
  int PrintMode = POS_MODE_DEFAULT;
  // the phase of a gathered Print (POS_EVALUATE_AND_WRITE, POS_EVALUATE or
  // POS_WRITE; see Pos_Parallel.h)
  int GatherPhase = POS_EVALUATE_AND_WRITE;
  // reset while the file of a Print that stores a field by partition is
  // written: the field, already stored, is not stored again (see
  // Pos_Formulation)
  bool StoreFields = true;

  // --- The file

  // the file that is written (NULL if this rank does not write) and its name
  FILE *Stream = stdout;
  char FileName[GETDP_MAX_PATH] = "";

  // --- The view

  // the name of the view, and the number of its part (a large mesh-based view
  // is written in parts)
  char Name[256] = "";
  int PartitionNumber = 0;
  // with Iso: the elements of the view, cut at the iso-values at the end
  List_T *IsoElements = NULL;
  // the time values of the steps of a list-based Gmsh view
  List_T *TimeValues = NULL;
  // the instants of HarmonicToTime (in a period), for the steps of a
  // mesh-based Gmsh view: those of the time step t (with its frequencies) at
  // t * HarmonicToTime, ...
  std::vector<double> HarmonicTimes;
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
  // (with Format ValueOnly and SendToServer "name" {harmonics}: the values that
  // are sent)
  std::vector<double> TableToSend;
  int NodeTableStartNew = 0;
  std::map<int, std::vector<double> > NodeTable;
  int ElementTableStartNew = 0;
  std::map<int, std::vector<double> > ElementTable;
  // the values of Format Loop (the errors of an iterative loop)
  List_T *PostOpResults = NULL;
  // the VTU file of a Print (NodeVTU, ElementVTU: see VTU_PrintElement)
  struct VTUData VTU;
  // UNV format: the factor applied to the values, and where the data are
  // (1: at the nodes, 2: on the elements, 3: at the nodes of the elements)
  double UnvUnitFactor = 1.;
  int UnvDatasetLocation = 3;
};
extern struct ViewState View;

bool Format_GmshMeshBased(struct PostSubOperation *PSO_P);
void Format_SetFieldInParts(int field, bool parts);
bool Format_IsFieldInParts(int field);
bool Format_CanGmshParallel(struct PostSubOperation *PSO_P);
// whether a format is one of those of ParaView (NodeVTU, NodeVTUComponent,
// ElementVTU)
bool Format_IsVTU(int Format);

// What the Print keeps in memory (the values of a convergence criterion, a
// NodeTable or an ElementTable), sent by the first rank to the others (see
// Pos_FormatTable.cpp)
void Format_ShareKeptValues(struct PostSubOperation *PSO_P);

// At the end of a post-operation: stores the values of its Prints, if it is
// that of a convergence criterion
void Format_StoreLoopErrorValues();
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
