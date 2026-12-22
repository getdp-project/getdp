// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include <algorithm>
#include <array>
#include <climits>
#include <map>
#include <math.h>
#include <set>
#include <stdarg.h>
#include <string.h>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include "GetDPConfig.h"
#include "ProDefine.h"
#include "GeoData.h"
#include "DofData.h"
#include "Pos_Iso.h"
#include "Pos_Format.h"
#include "Pos_FormatView.h"
#include "Pos_Formulation.h"
#include "Pos_Print.h"
#include "Pos_Parallel.h"
#include "F.h"
#include "Cal_Value.h"
#include "Message.h"

#if defined(HAVE_MPI)
#include <mpi.h>
#endif

#if defined(HAVE_GMSH)
#include <gmsh/PView.h>
#include <gmsh/PViewDataList.h>
#include <gmsh/PViewDataGModel.h>
#include <gmsh/BasisFactory.h>
#include <gmsh/ElementType.h>
#include <gmsh/polynomialBasis.h>
#include <gmsh/pyramidalBasis.h>
#endif

// The Gmsh formats: list-based views (in the parsed format, or in the binary
// format of Gmsh 1.2), mesh-based views in MSH 4.2 (the mesh of the view and
// its $ElementNodeData), and the fields stored in Gmsh (StoreInField)

// Gmsh writes the values of a tensor with 9 components: component j (0 to 8)
// of a value of a type, and the number of components written for a type (1,
// 3 or 9; 0 for an unknown type)
static double Gmsh_Component(int Type, const double *Val, int j)
{
  static const int symIndex[9] = {0, 1, 2, 1, 3, 4, 2, 4, 5};
  static const int diagIndex[9] = {0, -1, -1, -1, 1, -1, -1, -1, 2};
  if(Type == TENSOR_SYM) return Val[symIndex[j]];
  if(Type == TENSOR_DIAG) return (diagIndex[j] < 0) ? 0. : Val[diagIndex[j]];
  return Val[j];
}

static int Gmsh_NumComponents(int Type)
{
  switch(Type) {
  case SCALAR: return 1;
  case VECTOR: return 3;
  case TENSOR_DIAG:
  case TENSOR_SYM:
  case TENSOR: return 9;
  default: return 0;
  }
}

// A Gmsh view is written either "mesh-based", i.e. as the values of the
// elements of the mesh, identified by their number ($ElementNodeData), or
// "list-based", i.e. as lists of independent elements given by the coordinates
// of their nodes. A Print on the elements of the mesh is mesh-based (unless
// -list-based); all the others, which create their own elements (cuts, grids,
// skins, iso-values, values at Gauss points, ...), move the nodes (also a
// Print appended to a file after the mesh has moved) or need what
// only the list-based format has (the frequencies of a FrequencyLegend), are
// list-based. (A mesh-based view needs no TimeLegend nor EigenvalueLegend: the
// time or the eigenvalue of each step is in the file, and Gmsh shows it with
// the scale; with HarmonicToTime each instant is a step.)
// The list-based fields of which each rank has stored the part on its mesh
// partition (see POS_MODE_BY_PARTITION), until BroadcastFields puts the parts
// together on all the ranks
static std::set<int> FieldsInParts;
void Format_SetFieldInParts(int field, bool parts)
{
  if(parts)
    FieldsInParts.insert(field);
  else
    FieldsInParts.erase(field);
}
bool Format_IsFieldInParts(int field) { return FieldsInParts.count(field); }

bool Format_GmshMeshBased(struct PostSubOperation *PSO_P)
{
  if(PSO_P->StoreInMeshBasedField >= 0) return true;
  return !Opt.GmshListBased && PSO_P->Type == POP_PRINT &&
         PSO_P->SubType == PRINT_ONELEMENTSOF && PSO_P->Depth == 1 &&
         PSO_P->StoreInField < 0 && !PSO_P->Skin && !PSO_P->Iso &&
         !PSO_P->DecomposeInSimplex && !PSO_P->Gauss &&
         PSO_P->ChangeOfCoordinates[0] < 0 &&
         PSO_P->Legend != LEGEND_FREQUENCY &&
         !(PSO_P->CatFile && Current.GeoData && Current.GeoData->Moved);
}

void Gmsh_ResetStaticLists()
{
  for(int shape = 0; shape < GmshNumShapes; shape++) {
    for(int kind = 0; kind < GmshNumKinds; kind++) {
      View.GmshNb[shape][kind] = 0;
      View.GmshList[shape][kind].clear();
    }
  }
  View.NbT2 = 0;
  View.T2D.clear();
  View.T2C.clear();
  if(!View.TimeValues)
    View.TimeValues = List_Create(100, 1000000, sizeof(double));
  else
    List_Reset(View.TimeValues);
}

void Gmsh_StringStart(int Format, double x, double y, double style)
{
  if(Opt.Binary && Format != FORMAT_GMSH_PARSED) {
    // (a legend that comes before the first element of the view, as that of
    // iso-values, whose elements are made at the end, starts its lists)
    if(View.GmshStartNew) {
      View.GmshStartNew = 0;
      Gmsh_ResetStaticLists();
    }
    View.T2D.push_back(x);
    View.T2D.push_back(y);
    View.T2D.push_back(style);
    View.T2D.push_back(View.T2C.size());
    View.NbT2++;
  }
  else if(View.Stream) {
    fprintf(View.Stream, "T2(%g,%g,%g){", x, y, style);
  }
}

void Gmsh_StringAdd(int Format, int first, char *text)
{
  int i;
  if(Opt.Binary && Format != FORMAT_GMSH_PARSED) {
    for(i = 0; i < (int)strlen(text) + 1; i++) View.T2C.push_back(text[i]);
  }
  else if(View.Stream) {
    if(!first) fprintf(View.Stream, ",");
    fprintf(View.Stream, "\"%s\"", text);
  }
}

void Gmsh_StringEnd(int Format)
{
  if(Opt.Binary && Format != FORMAT_GMSH_PARSED) {
  }
  else if(View.Stream) {
    fprintf(View.Stream, "};\n");
  }
}

// In parallel a mesh-based view is evaluated by all the ranks, each one on the
// elements of its mesh partition (the Print mode POS_MODE_ALL_RANKS_WRITE).
// Each rank formats its values as a $ElementNodeData section of its own, tagged
// with its rank as "partition", in View.GmshBuffer; the sections are then
// written one after the other in the file (see Message::WriteParallelSections).
// Gmsh assembles the sections of a view when it reads the file.
static bool GmshParallel()
{ return View.PrintMode == POS_MODE_ALL_RANKS_WRITE; }

bool Format_CanGmshParallel(struct PostSubOperation *PSO_P)
{
#if defined(HAVE_MPI)
  return Message::GetCommSize() > 1 && Message::GetIsCommWorld() &&
         PSO_P->Format == FORMAT_GMSH && Format_GmshMeshBased(PSO_P) &&
         PSO_P->FileOut &&
         (PSO_P->StoreInMeshBasedField < 0 || !View.StoreFields) &&
         PSO_P->StoreInRegister < 0 && !PSO_P->StoreInVariable &&
         !PSO_P->SingleProcess && !PSO_P->Smoothing && !PSO_P->Sort &&
         !Pos_StoresMinMax(PSO_P);
#else
  return false;
#endif
}

static void Gmsh_Write(const void *data, size_t size)
{
  if(GmshParallel())
    View.GmshBuffer.append((const char *)data, size);
  else
    fwrite(data, 1, size, View.Stream);
}

static void Gmsh_Printf(const char *fmt, ...)
{
  char str[1024];
  va_list args;
  va_start(args, fmt);
  int n = vsnprintf(str, sizeof(str), fmt, args);
  va_end(args);
  Gmsh_Write(str, std::min(n, (int)sizeof(str) - 1));
}

static void Gmsh_WriteSizeTs(const std::size_t *v, int n, const char *sep)
{
  if(Opt.Binary)
    Gmsh_Write(v, n * sizeof(std::size_t));
  else
    for(int i = 0; i < n; i++)
      Gmsh_Printf("%zu%s", v[i], (i == n - 1) ? "\n" : sep);
}

// With InterpolationScheme a Print with an order gives its field on the
// elements of the mesh, by its values at the nodes of the Lagrange elements of
// that order on them (as many values per element as these have nodes), instead
// of on new elements with new nodes. The shape functions that interpolate
// these values are given to Gmsh in an $InterpolationScheme section, which
// the $ElementNodeData sections name: for each shape of element of the region,
// the coefficients of the shape functions in a list of monomials, and the
// exponents of these monomials. They are those of the nodal bases of Gmsh, at
// whose nodes the field is evaluated (see Get_LagrangePostElement). The
// geometry is that of the elements of the mesh.
static bool Gmsh_InterpolationScheme(struct PostSubOperation *PSO_P)
{ return PSO_P->ExportOrder && PSO_P->InterpolationScheme; }

static std::string Gmsh_InterpolationSchemeName(struct PostSubOperation *PSO_P)
{ return "Lagrange" + std::to_string(PSO_P->ExportOrder); }

static void Gmsh_WriteInterpolationScheme(struct PostSubOperation *PSO_P)
{
#if defined(HAVE_GMSH)
  // the types of the elements of the region, on all the ranks
  struct Group *Group_P = (struct Group *)List_Pointer(
    Problem_S.Group, PSO_P->Case.OnRegion.RegionIndex);
  unsigned int types = 0;
  for(int i = 0; i < Geo_GetNbrGeoElements(); i++) {
    struct Geo_Element *e = Geo_GetGeoElement(i);
    if(Group_P->Type == ELEMENTLIST ||
       List_Search(Group_P->InitialList, &e->Region, fcmp_int))
      types |= (unsigned int)e->Type;
  }
#if defined(HAVE_MPI)
  if(GmshParallel())
    MPI_Allreduce(MPI_IN_PLACE, &types, 1, MPI_UNSIGNED, MPI_BOR,
                  MPI_COMM_WORLD);
#endif
  if(!View.Stream) return;

  // the matrices of each shape (the type of its elements of all orders in
  // Gmsh): one value per point needs none
  std::map<int, std::pair<const fullMatrix<double> *,
                          const fullMatrix<double> *> >
    matrices;
  for(int bit = 0; bit < 31; bit++) {
    if(!(types & (1u << bit)) || (1 << bit) == POINT_ELEMENT) continue;
    const int type = GetDP2Gmsh(1 << bit);
    if(type <= 0) continue;
    const int parent = ElementType::getParentType(type);
    const nodalBasis *basis = BasisFactory::getNodalBasis(
      ElementType::getType(parent, PSO_P->ExportOrder));
    if(auto b = dynamic_cast<const polynomialBasis *>(basis))
      matrices[parent] = {&b->coefficients, &b->monomials};
    else if(auto b = dynamic_cast<const pyramidalBasis *>(basis))
      matrices[parent] = {&b->coefficients, &b->monomials};
  }
  fprintf(View.Stream, "$InterpolationScheme\n\"%s\"\n%zu\n",
          Gmsh_InterpolationSchemeName(PSO_P).c_str(), matrices.size());
  for(auto &m : matrices) {
    fprintf(View.Stream, "%d\n2\n", m.first);
    for(const fullMatrix<double> *a : {m.second.first, m.second.second}) {
      fprintf(View.Stream, "%d %d\n", a->size1(), a->size2());
      for(int i = 0; i < a->size1(); i++)
        for(int j = 0; j < a->size2(); j++)
          fprintf(View.Stream, (j == a->size2() - 1) ? "%.16g\n" : "%.16g ",
                  (*a)(i, j));
    }
  }
  fprintf(View.Stream, "$EndInterpolationScheme\n");
#endif
}

// The values of a mesh-based view, as $ElementNodeData sections of MSH 4.2
// (one for each time step and harmonic, or with HarmonicToTime for each time
// step and instant): one block for the elements of each shape, with their tags
// and then their values. The real tags of a section are the time value of its
// step (with HarmonicToTime, the instant), or for an eigenvector the real and
// imaginary parts of its eigenvalue, followed for a complex one by the part of
// it the section holds (0 for the real part, 1 for the imaginary part). The
// time steps are those from firstStep to numTimeStep - 1 (the last one alone
// for the elements that were stored, see Format_PostFooter).
static void Gmsh_PrintElementNodeData(struct PostSubOperation *PSO_P,
                                      int firstStep, int numTimeStep,
                                      int numComp,
                                      int Nb[GmshNumShapes],
                                      std::vector<double> *L[GmshNumShapes])
{
  if(!View.Stream && !GmshParallel()) return;
  std::size_t N = 0, numBlocks = 0, minTag = 0, maxTag = 0;
  for(int i = 0; i < GmshNumShapes; i++) {
    if(!Nb[i]) continue;
    N += Nb[i];
    numBlocks++;
    int stride = (*L[i]).size() / Nb[i];
    for(unsigned int j = 0; j < (*L[i]).size(); j += stride) {
      std::size_t num = (std::size_t)(*L[i])[j];
      minTag = (minTag && minTag < num) ? minTag : num;
      maxTag = std::max(maxTag, num);
    }
  }
  if(!N) return;
  // the parts of each time step: its harmonics, or the instants of
  // HarmonicToTime (real values)
  const bool toTime = (PSO_P->HarmonicToTime > 1);
  const int numParts = toTime ? PSO_P->HarmonicToTime : Current.NbrHar;
  int step = 0;
  for(int ts = firstStep; ts < numTimeStep; ts++) {
    Pos_InitAllSolutions(PSO_P->TimeStep_L, ts);
    for(int har = 0; har < numParts; har++) {
      Gmsh_Printf("$ElementNodeData\n");
      // (the name of the view, and of its interpolation scheme if any)
      const bool scheme = Gmsh_InterpolationScheme(PSO_P);
      Gmsh_Printf(scheme ? "2\n" : "1\n");
      Gmsh_Printf("\"%s\"\n", View.Name);
      if(scheme)
        Gmsh_Printf("\"%s\"\n", Gmsh_InterpolationSchemeName(PSO_P).c_str());
      struct Solution *Solution_P = Current.DofData->CurrentSolution;
      if(toTime) {
        Gmsh_Printf("1\n");
        const std::size_t i = (std::size_t)ts * numParts + har;
        Gmsh_Printf("%.16g\n", (i < View.HarmonicTimes.size()) ?
                                  View.HarmonicTimes[i] :
                                  0.);
      }
      else if(Solution_P && Solution_P->HasEigenvalue) {
        Gmsh_Printf(Current.NbrHar > 1 ? "3\n" : "2\n");
        Gmsh_Printf("%.16g\n%.16g\n", Pos_StepValue(),
                    Pos_StepValue(NULL, true));
        if(Current.NbrHar > 1) Gmsh_Printf("%d\n", har % 2);
      }
      else {
        Gmsh_Printf("1\n");
        Gmsh_Printf("%.16g\n", Pos_StepValue());
      }
      Gmsh_Printf("4\n");
      Gmsh_Printf("%d\n",
                  (PSO_P->OverrideTimeStepValue >= 0) ?
                    PSO_P->OverrideTimeStepValue :
                    (numParts > 1 ? step : (int)Current.TimeStep));
      Gmsh_Printf("%d\n", numComp);
      Gmsh_Printf("%zu\n", N);
      Gmsh_Printf("%d\n", GmshParallel() ? Message::GetCommRank() :
                                           View.PartitionNumber);
      std::size_t header[4] = {numBlocks, N, minTag, maxTag};
      Gmsh_WriteSizeTs(header, 4, " ");
      for(int i = 0; i < GmshNumShapes; i++) {
        if(!Nb[i]) continue;
        int stride = (*L[i]).size() / Nb[i];
        int mult =
          (stride - 1) / (numTimeStep - firstStep) / numParts / numComp;
        // (the element is in the mesh of the rank that evaluated it)
        struct Geo_Element *GE = Geo_GetGeoElementOfNum((int)(*L[i])[0]);
        int type[2] = {GetDP2Gmsh(GE->Type), mult};
        // (the elements of the order of the Print, unless the field is
        // given on those of the mesh with an interpolation scheme)
        if(PSO_P->ExportOrder && !scheme) {
          const struct LagrangePostElement *LE =
            Get_LagrangePostElement(GE, PSO_P->ExportOrder);
          if(LE) type[0] = LE->GmshType;
        }
        std::size_t n = Nb[i];
        if(Opt.Binary) {
          Gmsh_Write(type, 2 * sizeof(int));
          Gmsh_Write(&n, sizeof(std::size_t));
        }
        else
          Gmsh_Printf("%d %d %zu\n", type[0], type[1], n);
        for(unsigned int j = 0; j < (*L[i]).size(); j += stride) {
          std::size_t num = (std::size_t)(*L[i])[j];
          Gmsh_WriteSizeTs(&num, 1, "");
        }
        for(unsigned int j = 0; j < (*L[i]).size(); j += stride) {
          double *values = &(*L[i])[j + 1 + step * mult * numComp];
          if(Opt.Binary)
            Gmsh_Write(values, sizeof(double) * mult * numComp);
          else {
            for(int k = 0; k < mult * numComp; k++)
              Gmsh_Printf((k ? " %.16g" : "%.16g"), values[k]);
            Gmsh_Printf("\n");
          }
        }
      }
      if(Opt.Binary) Gmsh_Printf("\n");
      Gmsh_Printf("$EndElementNodeData\n");
      step++;
    }
  }
}

static int Gmsh_ShapeOfElement(int Type);

// the number of vertices of the elements of each shape: an element of higher
// order, kept as such for a field (StoreInField), is written in the file of a
// list-based view with its vertices only, which are its first nodes
static const int GmshNbrVertices[GmshNumShapes] = {1, 2, 3, 4, 4, 8, 6, 5};

// An element of a list-based view in the parsed format: e.g. "ST(x1,y1,z1,
// x2,y2,z2,x3,y3,z3){v1,v2,v3,...};", with the values of all the time steps
// (or harmonics) in the braces; written one time step at a time
void GmshParsed_PrintElement(double Time, int TimeStep, int NbTimeStep,
                             int NbHarmonic, int HarmonicToTime, int Type,
                             int NbrNodes, double *x, double *y, double *z,
                             struct Value *Value)
{
  if(View.GmshStartNew) {
    View.GmshStartNew = 0;
    Gmsh_ResetStaticLists();
  }

  if(HarmonicToTime == 1) {
    if(NbHarmonic == 2 && NbTimeStep == 1) { // classical complex case
      double zero = 0., one = 1.;
      List_Put(View.TimeValues, 0, &zero);
      List_Put(View.TimeValues, 1, &one);
    }
    else {
      for(int k = 0; k < NbHarmonic; k++)
        List_Put(View.TimeValues, NbHarmonic * TimeStep + k, &Time);
    }
  }
  else
    // the instants of the period (as in a mesh-based view)
    for(int k = 0; k < HarmonicToTime; k++) {
      struct Value Zero, TmpValue;
      Cal_ZeroValue(&Zero);
      Zero.Type = SCALAR;
      double TimeMH = Time;
      F_MHToTime0(k, &Zero, &TmpValue, k, HarmonicToTime, &TimeMH);
      List_Put(View.TimeValues, HarmonicToTime * TimeStep + k, &TimeMH);
    }

  if(!View.Stream) return;

  const int ValueType = Value[0].Type, NbComp = Gmsh_NumComponents(ValueType);
  const int shape = Gmsh_ShapeOfElement(Type);
  if(!NbComp || shape < 0) return;

  NbrNodes = std::min(NbrNodes, GmshNbrVertices[shape]);

  if(TimeStep == 0) {
    // the kind of value (S, V or T) and the shape of the element
    fprintf(View.Stream, "%c%c(",
            (NbComp == 1) ? 'S' :
            (NbComp == 3) ? 'V' :
                            'T',
            "PLTQSHIY"[shape]);
    for(int i = 0; i < NbrNodes; i++) {
      if(i) fprintf(View.Stream, ",");
      fprintf(View.Stream, "%.16g,%.16g,%.16g", x[i], y[i], z[i]);
    }
    fprintf(View.Stream, "){");
  }

  // the values of the harmonics, or of the time steps of a period
  // (HarmonicToTime)
  const int NbSteps = (HarmonicToTime == 1) ? NbHarmonic : HarmonicToTime;
  for(int k = 0; k < NbSteps; k++) {
    if(k || TimeStep) fprintf(View.Stream, ",");
    for(int i = 0; i < NbrNodes; i++) {
      if(i) fprintf(View.Stream, ",");
      const double *Val = &Value[i].Val[MAX_DIM * k];
      struct Value TmpValue;
      if(HarmonicToTime != 1) {
        double TimeMH;
        F_MHToTime0(k + i, &Value[i], &TmpValue, k, HarmonicToTime, &TimeMH);
        Val = TmpValue.Val;
      }
      for(int j = 0; j < NbComp; j++) {
        if(j) fprintf(View.Stream, ",");
        fprintf(View.Stream, "%.16g", Gmsh_Component(ValueType, Val, j));
      }
    }
  }

  if(TimeStep == NbTimeStep - 1) fprintf(View.Stream, "};\n");
}

static int Gmsh_ShapeOfElement(int Type)
{
  switch(Type) {
  case POINT_ELEMENT: return 0;
  case LINE:
  case LINE_2:
  case LINE_3:
  case LINE_4: return 1;
  case TRIANGLE:
  case TRIANGLE_2:
  case TRIANGLE_3:
  case TRIANGLE_4: return 2;
  case QUADRANGLE:
  case QUADRANGLE_2:
  case QUADRANGLE_2_8N:
  case QUADRANGLE_3:
  case QUADRANGLE_4: return 3;
  case TETRAHEDRON:
  case TETRAHEDRON_2:
  case TETRAHEDRON_3:
  case TETRAHEDRON_4: return 4;
  case HEXAHEDRON:
  case HEXAHEDRON_2:
  case HEXAHEDRON_2_20N:
  case HEXAHEDRON_3:
  case HEXAHEDRON_4: return 5;
  case PRISM:
  case PRISM_2:
  case PRISM_2_15N:
  case PRISM_3:
  case PRISM_4: return 6;
  case PYRAMID:
  case PYRAMID_2:
  case PYRAMID_2_13N:
  case PYRAMID_3: return 7;
  default: return -1;
  }
}

// Adds the values of an element, for one time step, to the list of its shape
// and kind. A list-based view (meshBased false) stores for each element the
// coordinates of its nodes, then its values for all the steps; a mesh-based one
// stores the number of the element instead of the coordinates.
void Gmsh_PrintElement(double Time, int TimeStep, int NbTimeStep,
                       int NbHarmonic, int HarmonicToTime, int Type,
                       int ElementNum, int NbrNodes, double *x, double *y,
                       double *z, struct Value *Value,
                       struct PostSubOperation *PSO_P, int Store)
{
  if(View.GmshStartNew) {
    View.GmshStartNew = 0;
    Gmsh_ResetStaticLists();
  }

  // the kind of value: scalar (0), vector (1) or tensor (2)
  const int ValueType = Value[0].Type, NbComp = Gmsh_NumComponents(ValueType);
  const int shape = Gmsh_ShapeOfElement(Type);
  const int kind = (NbComp == 1) ? 0 : (NbComp == 3) ? 1 : 2;
  if(!NbComp || shape < 0) return;
  std::vector<double> &list = View.GmshList[shape][kind];

  if(TimeStep == 0) {
    View.GmshNb[shape][kind]++;
    if(!Format_GmshMeshBased(PSO_P)) {
      for(int i = 0; i < NbrNodes; i++) list.push_back(x[i]);
      for(int i = 0; i < NbrNodes; i++) list.push_back(y[i]);
      for(int i = 0; i < NbrNodes; i++) list.push_back(z[i]);
    }
    else {
      list.push_back(ElementNum);
    }
  }

  if(HarmonicToTime == 1) {
    for(int k = 0; k < NbHarmonic; k++) {
      List_Put(View.TimeValues, NbHarmonic * TimeStep + k, &Time);
      for(int i = 0; i < NbrNodes; i++)
        for(int j = 0; j < NbComp; j++)
          list.push_back(
            Gmsh_Component(ValueType, &Value[i].Val[MAX_DIM * k], j));
    }
  }
  else {
    for(int k = 0; k < HarmonicToTime; k++) {
      for(int i = 0; i < NbrNodes; i++) {
        struct Value TmpValue;
        double TimeMH = Time;
        F_MHToTime0(k + i, &Value[i], &TmpValue, k, HarmonicToTime, &TimeMH);
        for(int j = 0; j < NbComp; j++)
          list.push_back(Gmsh_Component(ValueType, TmpValue.Val, j));
        if(!i) {
          // the instants of the period
          List_Put(View.TimeValues, HarmonicToTime * TimeStep + k, &TimeMH);
          const std::size_t n = (std::size_t)TimeStep * HarmonicToTime + k;
          if(View.HarmonicTimes.size() <= n) View.HarmonicTimes.resize(n + 1);
          View.HarmonicTimes[n] = TimeMH;
        }
      }
    }
  }

  // reduce memory requirements by automatically partitioning large
  // output views into chunks not larger than 1Gb
  // (not in parallel, where each rank only has a part of the view and the
  // footer is an exchange between the ranks)
  if(Format_GmshMeshBased(PSO_P) && !GmshParallel() &&
     TimeStep == NbTimeStep - 1 &&
     list.size() > (int)(1024 * 1024 * 1024 / sizeof(double))) {
    Format_PostFooter(PSO_P, Store);
    View.PartitionNumber++;
    View.GmshStartNew = 1;
  }
}

static void dVecWrite(std::vector<double> &v, FILE *fp, bool binary)
{
  if(v.empty()) return;
  if(binary)
    fwrite(&v[0], sizeof(double), v.size(), fp);
  else
    for(unsigned i = 0; i < v.size(); i++) fprintf(fp, " %.16g", v[i]);
}

static void cVecWrite(std::vector<char> &v, FILE *fp, bool binary)
{
  if(v.empty()) return;
  if(binary)
    fwrite(&v[0], sizeof(char), v.size(), fp);
  else
    for(unsigned i = 0; i < v.size(); i++) fputc(v[i], fp);
}

// The mesh of a mesh-based view, as the blocks of the $Nodes and $Elements
// sections of MSH 4.2: one block for the elements of each entity and type, and
// one for the nodes of each entity. The entities (dimension, tag) are given in
// entities, with their physical groups: as one record (dimension, tag,
// physical group, x, y, z) for each physical group of each entity, x, y, z
// being the coordinates of a point. In parallel (GmshParallel) each rank gives
// the elements of its mesh partition and the nodes that it owns (it is the
// lowest rank of the elements that contain them: a rank has all the elements
// that contain the nodes of its own, see Geo_SendParts). nodeHeader and
// elementHeader get the headers of the sections, over all the ranks.
static void Gmsh_BlockHeader(std::string &text, int a, int b, int c,
                             std::size_t n)
{
  char str[100];
  if(Opt.Binary) {
    int abc[3] = {a, b, c};
    text.append((const char *)abc, sizeof(abc));
    text.append((const char *)&n, sizeof(n));
  }
  else
    text.append(str, snprintf(str, sizeof(str), "%d %d %d %zu\n", a, b, c, n));
}

static void Gmsh_Tag(std::string &text, std::size_t tag, const char *end)
{
  if(Opt.Binary)
    text.append((const char *)&tag, sizeof(tag));
  else
    text += std::to_string(tag) + end;
}

static void Gmsh_GetMesh(struct PostSubOperation *PSO_P, std::string &nodeText,
                         std::string &elementText, std::size_t nodeHeader[4],
                         std::size_t elementHeader[4],
                         std::vector<double> &entities)
{
  List_T *Region_L = NULL;
  if(PSO_P->SubType == PRINT_ONELEMENTSOF)
    Region_L = ((struct Group *)List_Pointer(Problem_S.Group,
                                             PSO_P->Case.OnRegion.RegionIndex))
                 ->InitialList;
  const int me = GmshParallel() ? Message::GetCommRank() : 0;

  // With an order (ExportOrder) the elements are those of the Lagrange
  // elements of that order on the elements of the mesh, with new nodes (after
  // the nodes of the mesh) other than the vertices: the nodes on the edges and
  // the faces are shared by the elements (they are identified by the vertices
  // on which they depend, see LagrangePostElement). In parallel each rank
  // shares the new nodes among its elements, and numbers each one from the
  // number of the first of its elements that has it: the ranks need not
  // exchange anything for their numbers to differ (the numbers are sparse),
  // and only the nodes on the interfaces of the partitions are duplicated.
  // With an interpolation scheme the elements are those of the mesh.
  const int order = Gmsh_InterpolationScheme(PSO_P) ? 0 : PSO_P->ExportOrder;
  for(int i = 0; i < 4; i++) nodeHeader[i] = elementHeader[i] = 0;
  auto lagrange = [&](Geo_Element *e) {
    const struct LagrangePostElement *L = Get_LagrangePostElement(e, order);
    if(!L)
      Message::Error("No element of order %d for elements of type %s", order,
                     Get_StringForDefine(Element_Type, e->Type));
    return L;
  };

  // the elements of this rank by entity (dimension, tag) and type, and the
  // lowest rank of the elements that contain each node
  std::map<std::vector<int>, std::vector<Geo_Element *> > elements;
  // (per node number: the numbers of the nodes of a mesh are dense in
  // general; in a map otherwise)
  int maxNodeNum = 0;
  for(int i = 0; i < Geo_GetNbrGeoNodes(); i++)
    maxNodeNum = std::max(maxNodeNum, Geo_GetGeoNode(i)->Num);
  const bool dense =
    (std::size_t)maxNodeNum < 16 * (std::size_t)Geo_GetNbrGeoNodes() + 1024;
  const int noRank = INT_MAX;
  std::vector<int> lowestDense(dense ? maxNodeNum + 1 : 0, noRank);
  std::unordered_map<int, int> lowestSparse;
  auto lowest = [&](int num) -> int & {
    if(dense) return lowestDense[num];
    return lowestSparse.insert({num, noRank}).first->second;
  };
  std::vector<bool> doneDense(dense ? maxNodeNum + 1 : 0, false);
  std::unordered_set<int> doneSparse;
  // whether the node is met for the first time
  auto firstTime = [&](int num) {
    if(!dense) return doneSparse.insert(num).second;
    if(doneDense[num]) return false;
    doneDense[num] = true;
    return true;
  };
  {
    // (the elements of a region and type follow each other)
    int lastRegion = 0, lastEntity = 0, lastType = 0;
    bool inRegion = false;
    std::vector<Geo_Element *> *block = NULL;
    for(int i = 0; i < Geo_GetNbrGeoElements(); i++) {
      Geo_Element *e = Geo_GetGeoElement(i);
      if(!i || e->Region != lastRegion) {
        inRegion = !Region_L || List_Search(Region_L, &e->Region, fcmp_int);
        lastRegion = e->Region;
        block = NULL;
      }
      if(!inRegion) continue;
      int rank = !GmshParallel() ? 0 : Geo_RankOfPartition(e->Partition);
      if(rank == me) {
        if(!block || e->ElementaryRegion != lastEntity || e->Type != lastType) {
          int type = GetDP2Gmsh(e->Type);
          if(order) {
            const struct LagrangePostElement *L = lagrange(e);
            if(!L) return;
            type = L->GmshType;
          }
          block = &elements[{Geo_GetDimOfElement(e->Type), e->ElementaryRegion,
                             type}];
          lastEntity = e->ElementaryRegion;
          lastType = e->Type;
        }
        block->push_back(e);
      }
      for(int j = 0; j < e->NbrNodes; j++) {
        int &l = lowest(abs(e->NumNodes[j]));
        if(rank < l) l = rank;
      }
    }
  }

  // the first new node, and the numbers kept for the new nodes of each
  // element in parallel
  std::size_t newNode = 0;
  const std::size_t newPerElement =
    (std::size_t)(order + 1) * (order + 1) * (order + 1);
  if(order) {
    unsigned long long maxNode = 0;
    for(int i = 0; i < Geo_GetNbrGeoNodes(); i++)
      maxNode = std::max(maxNode, (unsigned long long)Geo_GetGeoNode(i)->Num);
#if defined(HAVE_MPI)
    if(GmshParallel())
      MPI_Allreduce(MPI_IN_PLACE, &maxNode, 1, MPI_UNSIGNED_LONG_LONG, MPI_MAX,
                    MPI_COMM_WORLD);
#endif
    newNode = maxNode + 1;
  }
  // the new nodes shared by the elements: the vertices on which they depend,
  // with their weights, sorted
  typedef std::array<int, 8> SharedNode;
  struct HashSharedNode {
    std::size_t operator()(const SharedNode &n) const
    {
      std::size_t h = 0;
      for(int i : n) h = h * 1000003u + (std::size_t)i + 0x9e3779b9u;
      return h;
    }
  };
  std::unordered_map<SharedNode, std::size_t, HashSharedNode> shared;

  // the elements, and the nodes of this rank, in the entity of the first of
  // its elements that has them (tags and coordinates), and the physical groups
  // of the entities
  std::map<std::vector<int>,
           std::pair<std::vector<std::size_t>, std::vector<double> > >
    nodes;
  std::set<std::vector<int> > physicals;
  std::size_t min[2] = {SIZE_MAX, SIZE_MAX}, max[2] = {0, 0};
  std::size_t numNodes = 0;
  std::vector<std::size_t> tags;
  std::vector<double> x, y, z;
  elementHeader[0] = elements.size();
  elementHeader[1] = 0;
  for(auto &b : elements) {
    auto &entityNodes = nodes[{b.first[0], b.first[1]}];
    auto addNode = [&](std::size_t tag, double X, double Y, double Z) {
      entityNodes.first.push_back(tag);
      entityNodes.second.insert(entityNodes.second.end(), {X, Y, Z});
      min[0] = std::min(min[0], tag);
      max[0] = std::max(max[0], tag);
      numNodes++;
    };
    Gmsh_BlockHeader(elementText, b.first[0], b.first[1], b.first[2],
                     b.second.size());
    int lastRegion = 0;
    for(auto e : b.second) {
      // (the elements made by GetDP, e.g. in a moving band, have none)
      const bool newRegion = (e->Region != lastRegion);
      lastRegion = e->Region;
      if(e->Region > 0 && newRegion &&
         physicals.insert({b.first[0], b.first[1], e->Region}).second) {
        Geo_Node *n = Geo_GetGeoNodeOfNum(abs(e->NumNodes[0]));
        double record[6] = {(double)b.first[0],
                            (double)b.first[1],
                            (double)e->Region,
                            n->x,
                            n->y,
                            n->z};
        entities.insert(entities.end(), record, record + 6);
      }
      const struct LagrangePostElement *L = order ? lagrange(e) : NULL;
      const int numVertices = L ? L->NbrVertices : e->NbrNodes;
      for(int j = 0; j < numVertices; j++) {
        int num = abs(e->NumNodes[j]);
        if(lowest(num) == me && firstTime(num)) {
          Geo_Node *n = Geo_GetGeoNodeOfNum(num);
          addNode(num, n->x, n->y, n->z);
        }
      }
      tags.resize(L ? L->NbrNodes : e->NbrNodes);
      if(!L)
        for(int j = 0; j < e->NbrNodes; j++) tags[j] = abs(e->NumNodes[j]);
      else {
        x.resize(e->NbrNodes);
        y.resize(e->NbrNodes);
        z.resize(e->NbrNodes);
        Geo_GetNodesCoordinates(e->NbrNodes, e->NumNodes, x.data(), y.data(),
                                z.data());
        for(int k = 0; k < L->NbrNodes; k++) {
          const std::vector<std::pair<int, int> > &v = L->Vertices[k];
          if(v.size() == 1) {
            tags[k] = abs(e->NumNodes[v[0].first]);
            continue;
          }
          // (in parallel, from the number of the element, which no other
          // rank has)
          auto newTag = [&]() {
            return GmshParallel() ?
                     newNode + (std::size_t)e->Num * newPerElement + k :
                     newNode++;
          };
          std::size_t *sharedTag = NULL;
          if(L->Dimension == 3 && (int)v.size() == L->NbrVertices)
            tags[k] = newTag();
          else {
            std::pair<int, int> s[4];
            for(std::size_t i = 0; i < v.size() && i < 4; i++)
              s[i] = {abs(e->NumNodes[v[i].first]), v[i].second};
            std::sort(s, s + std::min<std::size_t>(v.size(), 4));
            SharedNode key = {{0, 0, 0, 0, 0, 0, 0, 0}};
            for(std::size_t i = 0; i < v.size() && i < 4; i++) {
              key[2 * i] = s[i].first;
              key[2 * i + 1] = s[i].second;
            }
            auto it = shared.insert({key, 0});
            if(!it.second) {
              tags[k] = it.first->second;
              continue;
            }
            sharedTag = &it.first->second;
            tags[k] = newTag();
          }
          if(sharedTag) *sharedTag = tags[k];
          const double *n = &L->n[(std::size_t)k * e->NbrNodes];
          double X = 0., Y = 0., Z = 0.;
          for(int j = 0; j < e->NbrNodes; j++) {
            X += x[j] * n[j];
            Y += y[j] * n[j];
            Z += z[j] * n[j];
          }
          addNode(tags[k], X, Y, Z);
        }
      }
      Gmsh_Tag(elementText, e->Num, " ");
      for(std::size_t j = 0; j < tags.size(); j++)
        Gmsh_Tag(elementText, tags[j], (j == tags.size() - 1) ? "\n" : " ");
      min[1] = std::min(min[1], (std::size_t)e->Num);
      max[1] = std::max(max[1], (std::size_t)e->Num);
      elementHeader[1]++;
    }
  }

  nodeHeader[0] = 0;
  nodeHeader[1] = numNodes;
  for(auto &b : nodes) {
    if(b.second.first.empty()) continue;
    nodeHeader[0]++;
    Gmsh_BlockHeader(nodeText, b.first[0], b.first[1], 0,
                     b.second.first.size());
    for(std::size_t tag : b.second.first) Gmsh_Tag(nodeText, tag, "\n");
    if(Opt.Binary)
      nodeText.append((const char *)b.second.second.data(),
                      b.second.second.size() * sizeof(double));
    else
      for(std::size_t i = 0; i < b.second.second.size(); i += 3) {
        char str[100];
        nodeText.append(str,
                        snprintf(str, sizeof(str), "%.16g %.16g %.16g\n",
                                 b.second.second[i], b.second.second[i + 1],
                                 b.second.second[i + 2]));
      }
  }
#if defined(HAVE_MPI)
  if(GmshParallel()) {
    unsigned long long n[4] = {nodeHeader[0], nodeHeader[1], elementHeader[0],
                               elementHeader[1]};
    unsigned long long m[4] = {min[0], min[1], max[0], max[1]};
    MPI_Allreduce(MPI_IN_PLACE, n, 4, MPI_UNSIGNED_LONG_LONG, MPI_SUM,
                  MPI_COMM_WORLD);
    MPI_Allreduce(MPI_IN_PLACE, m, 2, MPI_UNSIGNED_LONG_LONG, MPI_MIN,
                  MPI_COMM_WORLD);
    MPI_Allreduce(MPI_IN_PLACE, m + 2, 2, MPI_UNSIGNED_LONG_LONG, MPI_MAX,
                  MPI_COMM_WORLD);
    nodeHeader[0] = n[0];
    nodeHeader[1] = n[1];
    elementHeader[0] = n[2];
    elementHeader[1] = n[3];
    min[0] = m[0];
    min[1] = m[1];
    max[0] = m[2];
    max[1] = m[3];
  }
#endif
  nodeHeader[2] = nodeHeader[1] ? min[0] : 0;
  nodeHeader[3] = max[0];
  elementHeader[2] = elementHeader[1] ? min[1] : 0;
  elementHeader[3] = max[1];
}

// Writes the $Entities section, from the records of Gmsh_GetMesh of all the
// ranks (a point is at the coordinates of its node, the other entities have
// no bounding box nor bounding entities)
static void Gmsh_WriteEntities(std::vector<double> &records)
{
#if defined(HAVE_MPI)
  if(GmshParallel()) Message::Gather(records, false);
#endif
  if(!View.Stream) return;
  // (dimension, tag) -> physical groups and coordinates
  std::map<std::pair<int, int>, std::pair<std::set<int>, std::vector<double> > >
    entities;
  for(std::size_t i = 0; i < records.size(); i += 6) {
    auto &e = entities[{(int)records[i], (int)records[i + 1]}];
    e.first.insert((int)records[i + 2]);
    e.second.assign(&records[i + 3], &records[i + 6]);
  }
  std::size_t num[4] = {0, 0, 0, 0};
  for(auto &e : entities) num[e.first.first]++;
  fprintf(View.Stream, "$Entities\n");
  if(Opt.Binary)
    fwrite(num, sizeof(std::size_t), 4, View.Stream);
  else
    fprintf(View.Stream, "%zu %zu %zu %zu\n", num[0], num[1], num[2], num[3]);
  for(auto &e : entities) {
    int dim = e.first.first, tag = e.first.second;
    std::vector<int> phys(e.second.first.begin(), e.second.first.end());
    // a point: its coordinates; another entity: an empty box
    std::vector<double> box = e.second.second;
    if(dim) box.assign(6, 0.);
    std::size_t nphys = phys.size(), zero[2] = {0, 0};
    if(Opt.Binary) {
      fwrite(&tag, sizeof(int), 1, View.Stream);
      fwrite(box.data(), sizeof(double), box.size(), View.Stream);
      fwrite(&nphys, sizeof(std::size_t), 1, View.Stream);
      fwrite(phys.data(), sizeof(int), nphys, View.Stream);
      // no bounding entities, no embedded entities
      if(dim) fwrite(zero, sizeof(std::size_t), 2, View.Stream);
    }
    else {
      fprintf(View.Stream, "%d", tag);
      for(double x : box) fprintf(View.Stream, " %.16g", x);
      fprintf(View.Stream, " %zu", nphys);
      for(int p : phys) fprintf(View.Stream, " %d", p);
      fprintf(View.Stream, dim ? " 0 0\n" : "\n");
    }
  }
  fprintf(View.Stream, Opt.Binary ? "\n$EndEntities\n" : "$EndEntities\n");
}

// Writes a section (e.g. "Nodes") with its header and the blocks of all the
// ranks
static void Gmsh_WriteSection(const char *name, const std::size_t header[4],
                              std::string &blocks)
{
  if(View.Stream) {
    fprintf(View.Stream, "$%s\n", name);
    if(Opt.Binary)
      fwrite(header, sizeof(std::size_t), 4, View.Stream);
    else
      fprintf(View.Stream, "%zu %zu %zu %zu\n", header[0], header[1], header[2],
              header[3]);
  }
  if(GmshParallel())
    Message::WriteParallelSections(View.Stream, View.FileName, blocks);
  else if(View.Stream && !blocks.empty())
    fwrite(&blocks[0], 1, blocks.size(), View.Stream);
  if(View.Stream)
    fprintf(View.Stream, Opt.Binary ? "\n$End%s\n" : "$End%s\n", name);
}

// The start of a Gmsh view written in a file: the format, and the mesh of a
// mesh-based view
void Gmsh_PostFormat(struct PostSubOperation *PSO_P)
{
  int NoMesh = PSO_P->NoMesh;
  if((PSO_P->StoreInField >= 0 || PSO_P->StoreInMeshBasedField >= 0) &&
     !PSO_P->FileOut)
    return;
  if(Format_GmshMeshBased(PSO_P)) {
    if(View.Stream) {
      fprintf(View.Stream, "$MeshFormat\n");
      fprintf(View.Stream, "4.2 %d %d\n", Opt.Binary, (int)sizeof(std::size_t));
      if(Opt.Binary) {
        int one = 1;
        fwrite(&one, sizeof(int), 1, View.Stream);
        fprintf(View.Stream, "\n");
      }
      fprintf(View.Stream, "$EndMeshFormat\n");
    }
    if(!NoMesh) {
      std::string nodes, elements;
      std::size_t nodeHeader[4], elementHeader[4];
      std::vector<double> entities;
      Gmsh_GetMesh(PSO_P, nodes, elements, nodeHeader, elementHeader, entities);
      Gmsh_WriteEntities(entities);
      // (as Gmsh does, an empty mesh has no $Nodes nor $Elements section:
      // the bounds of the tags of an empty section are not defined; the
      // headers are those of all the ranks)
      if(nodeHeader[1]) Gmsh_WriteSection("Nodes", nodeHeader, nodes);
      if(elementHeader[1])
        Gmsh_WriteSection("Elements", elementHeader, elements);
    }
    if(Gmsh_InterpolationScheme(PSO_P)) Gmsh_WriteInterpolationScheme(PSO_P);
  }
  else if(View.Stream && Opt.Binary) { // hack
    fprintf(View.Stream, "$PostFormat /* Gmsh 1.2, %s */\n",
            Opt.Binary ? "binary" : "ascii");
    fprintf(View.Stream, "1.2 %d %d\n", Opt.Binary, (int)sizeof(double));
    fprintf(View.Stream, "$EndPostFormat\n");
  }
}

// The legend of a list-based Gmsh view: the time, the frequency or the
// eigenvalue of each step
void Gmsh_PrintLegend(struct PostSubOperation *PSO_P, int NbTimeStep)
{
  double freq, valr, vali;
  int i, j;
  char tmp[1024];
  switch(PSO_P->Legend) {
  case LEGEND_TIME:
    Gmsh_StringStart(PSO_P->Format, PSO_P->LegendPosition[0],
                     PSO_P->LegendPosition[1], PSO_P->LegendPosition[2]);
    for(i = 0; i < NbTimeStep; i++) {
      Pos_InitAllSolutions(PSO_P->TimeStep_L, i);
      valr = Pos_StepValue(Current.DofData->CurrentSolution);
      for(j = 0; j < Current.NbrHar; j++) {
        sprintf(tmp, "Step %d/%d: Time = %g", i + 1, NbTimeStep, valr);
        Gmsh_StringAdd(PSO_P->Format, (!i && !j), tmp);
      }
    }
    Gmsh_StringEnd(PSO_P->Format);
    break;

  case LEGEND_FREQUENCY:
    if(Current.NbrHar > 1) {
      Gmsh_StringStart(PSO_P->Format, PSO_P->LegendPosition[0],
                       PSO_P->LegendPosition[1], PSO_P->LegendPosition[2]);
      for(i = 0; i < NbTimeStep; i++) {
        Pos_InitAllSolutions(PSO_P->TimeStep_L, i);
        for(j = 0; j < Current.NbrHar; j += 2) {
          freq = 0.5 * Current.DofData->Val_Pulsation[j / 2] / M_PI;
          sprintf(tmp, "%g Hz (real part: COSINUS)", freq);
          Gmsh_StringAdd(PSO_P->Format, (!i && !j), tmp);
          sprintf(tmp, "%g Hz (imag part: -SINUS)", freq);
          Gmsh_StringAdd(PSO_P->Format, 0, tmp);
        }
      }
      Gmsh_StringEnd(PSO_P->Format);
    }
    break;

  case LEGEND_EIGENVALUES:
    Gmsh_StringStart(PSO_P->Format, PSO_P->LegendPosition[0],
                     PSO_P->LegendPosition[1], PSO_P->LegendPosition[2]);
    for(i = 0; i < NbTimeStep; i++) {
      Pos_InitAllSolutions(PSO_P->TimeStep_L, i);
      valr = Pos_StepValue(Current.DofData->CurrentSolution);
      vali = Pos_StepValue(Current.DofData->CurrentSolution, true);
      if(Current.NbrHar == 1) {
        sprintf(tmp, "Eigenvalue %d/%d: %g", i + 1, NbTimeStep, valr);
        Gmsh_StringAdd(PSO_P->Format, !i, tmp);
      }
      else {
        for(j = 0; j < Current.NbrHar; j++) {
          if(!(j % 2)) {
            sprintf(tmp, "Eigenvalue %d/%d: %g %s i * %g (Real Part)", i + 1,
                    NbTimeStep, valr, (vali > 0) ? "+" : "-",
                    (vali > 0) ? vali : -vali);
            Gmsh_StringAdd(PSO_P->Format, (!i && !j), tmp);
          }
          else {
            sprintf(tmp, "Eigenvalue %d/%d: %g %s i * %g (Imaginary Part)",
                    i + 1, NbTimeStep, valr, (vali > 0) ? "+" : "-",
                    (vali > 0) ? vali : -vali);
            Gmsh_StringAdd(PSO_P->Format, 0, tmp);
          }
        }
      }
    }
    Gmsh_StringEnd(PSO_P->Format);
    break;
  }
}

// Keeps the vertices of the NbElement elements of a list (see
// GmshNbrVertices), which has for each one the coordinates of its nodes, then
// the NbComp components of their values at each step
static void Gmsh_KeepVertices(std::vector<double> &list, int NbElement,
                              int NbVertices, int NbComp, int NbStep)
{
  if(!NbElement) return;
  const std::size_t size = list.size() / NbElement;
  const int n = size / (3 + NbStep * NbComp);
  if(n <= NbVertices) return;
  std::vector<double> v;
  for(int e = 0; e < NbElement; e++) {
    const double *p = &list[e * size];
    for(int i = 0; i < 3; i++, p += n) v.insert(v.end(), p, p + NbVertices);
    for(int i = 0; i < NbStep; i++, p += n * NbComp)
      v.insert(v.end(), p, p + NbVertices * NbComp);
  }
  list.swap(v);
}

// The end of a Gmsh view: the time values of a list-based view, or the
// values of a mesh-based view ($ElementNodeData), or the field in which the
// view is stored (StoreInField, StoreInMeshBasedField)
void Gmsh_PostFooter(struct PostSubOperation *PSO_P, int NbTimeStep,
                     int FirstTimeStep)
{
  int iTime, One = 1;
  if(PSO_P->Format == FORMAT_GMSH_PARSED) {
    if(View.Stream && List_Nbr(View.TimeValues) > 1) {
      fprintf(View.Stream, "TIME{");
      for(iTime = 0; iTime < List_Nbr(View.TimeValues); iTime++) {
        if(iTime) fprintf(View.Stream, ",");
        fprintf(View.Stream, "%.16g",
                *(double *)List_Pointer(View.TimeValues, iTime));
      }
      fprintf(View.Stream, "};\n");
    }
    if(View.Stream) fprintf(View.Stream, "};\n");
    return;
  }
  if(View.GmshStartNew) Gmsh_ResetStaticLists(); // nothing to print!
  // (not while the file of a field stored by partition is written)
  if((PSO_P->StoreInField >= 0 || PSO_P->StoreInMeshBasedField >= 0) &&
     View.StoreFields) {
#if defined(HAVE_GMSH)
    int field = (PSO_P->StoreInField >= 0) ? PSO_P->StoreInField :
                                             PSO_P->StoreInMeshBasedField;
    Message::Info("Storing data in field %d (%s)", field,
                  PSO_P->StoreInField >= 0 ? "list-based" : "mesh-based");
    int NS[GmshNumShapes * GmshNumKinds];
    std::vector<double> *LS[GmshNumShapes * GmshNumKinds];
    for(int shape = 0; shape < GmshNumShapes; shape++) {
      for(int kind = 0; kind < GmshNumKinds; kind++) {
        NS[GmshNumKinds * shape + kind] = View.GmshNb[shape][kind];
        LS[GmshNumKinds * shape + kind] = &View.GmshList[shape][kind];
      }
    }
    // (a rank without any element of its partition in the region stores an
    // empty list-based view: a mesh-based one needs a step on the model)
    bool empty = true;
    for(int i = 0; i < GmshNumShapes * GmshNumKinds; i++)
      if(NS[i]) empty = false;
    PViewData *data;
    if(PSO_P->StoreInField >= 0 || empty)
      data = new PViewDataList();
    else
      data = new PViewDataGModel(PViewDataGModel::ElementNodeData);
    data->importLists(NS, LS);
    new PView(data, field);
    Format_SetFieldInParts(field, PSO_P->StoreInField >= 0 &&
                                    View.PrintMode == POS_MODE_BY_PARTITION);
#else
    Message::Error(
      "GetDP must be compiled with Gmsh support to store data as field");
#endif
    if(!PSO_P->FileOut) return;
  }
  if(Format_GmshMeshBased(PSO_P)) {
    // the scalar zeros of the elements on which a vector or a tensor quantity
    // is not defined would make a second view, of scalars: they are left out
    bool skipScalars = false;
    for(int shape = 0; shape < GmshNumShapes; shape++)
      for(int kind = 1; kind < GmshNumKinds; kind++)
        if(View.GmshNb[shape][kind]) skipScalars = true;
    for(int shape = 0; shape < GmshNumShapes && skipScalars; shape++) {
      const std::vector<double> &list = View.GmshList[shape][0];
      const int nb = View.GmshNb[shape][0];
      if(!nb) continue;
      const std::size_t stride = list.size() / nb;
      for(std::size_t j = 0; j < list.size() && skipScalars; j++)
        if(j % stride && list[j] != 0.) skipScalars = false;
    }
    for(int kind = skipScalars ? 1 : 0; kind < GmshNumKinds; kind++) {
      int N[GmshNumShapes];
      std::vector<double> *L[GmshNumShapes];
      for(int shape = 0; shape < GmshNumShapes; shape++) {
        N[shape] = View.GmshNb[shape][kind];
        L[shape] = &View.GmshList[shape][kind];
      }
      Gmsh_PrintElementNodeData(PSO_P, FirstTimeStep, NbTimeStep,
                                GmshNumComp[kind], N, L);
    }
    if(GmshParallel())
      Message::WriteParallelSections(View.Stream, View.FileName,
                                     View.GmshBuffer);
  }
  else if(View.Stream && Opt.Binary) { // hack
    fprintf(View.Stream, "%d ", List_Nbr(View.TimeValues));
    for(int shape = 0; shape < GmshNumShapes; shape++)
      for(int kind = 0; kind < GmshNumKinds; kind++)
        fprintf(View.Stream, "%d ", View.GmshNb[shape][kind]);
    fprintf(View.Stream, "%d %d 0 0\n", View.NbT2, (int)View.T2C.size());
    fwrite(&One, sizeof(int), 1, View.Stream);
    List_WriteToFile(View.TimeValues, View.Stream, LIST_FORMAT_BINARY);
    bool f = true;
    for(int shape = 0; shape < GmshNumShapes; shape++)
      for(int kind = 0; kind < GmshNumKinds; kind++) {
        Gmsh_KeepVertices(View.GmshList[shape][kind], View.GmshNb[shape][kind],
                          GmshNbrVertices[shape], GmshNumComp[kind],
                          List_Nbr(View.TimeValues));
        dVecWrite(View.GmshList[shape][kind], View.Stream, f);
      }
    dVecWrite(View.T2D, View.Stream, f);
    cVecWrite(View.T2C, View.Stream, f);
    fprintf(View.Stream, "\n");
    fprintf(View.Stream, "$EndView\n");
  }
  else if(View.Stream) {
    if(List_Nbr(View.TimeValues) > 1) {
      fprintf(View.Stream, "TIME{");
      for(iTime = 0; iTime < List_Nbr(View.TimeValues); iTime++) {
        if(iTime) fprintf(View.Stream, ",");
        fprintf(View.Stream, "%.16g",
                *(double *)List_Pointer(View.TimeValues, iTime));
      }
      fprintf(View.Stream, "};\n");
    }
    fprintf(View.Stream, "};\n");
  }
}
