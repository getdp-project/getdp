// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include <algorithm>
#include <math.h>
#include <sstream>
#include <string.h>
#include <vector>
#include "GetDPVersion.h"
#include "GetDPConfig.h"
#include "GeoData.h"
#include "DofData.h"
#include "Pos_Formulation.h"
#include "Pos_Iso.h"
#include "Pos_Format.h"
#include "Pos_FormatView.h"
#include "F.h"
#include "Cal_Value.h"
#include "Cal_Quantity.h"
#include "MallocUtils.h"
#include "Message.h"

#define TWO_PI 6.2831853071795865

#define NBR_MAX_ISO 200

#define SQU(a) ((a) * (a))

// The number of components of a value of a type (0 for an unknown type)
int Size_OfValue(int Type)
{
  switch(Type) {
  case SCALAR: return 1;
  case VECTOR:
  case TENSOR_DIAG: return 3;
  case TENSOR_SYM: return 6;
  case TENSOR: return 9;
  default: return 0;
  }
}

// The state of the Print and of the view that is being written (see
// Pos_Format.h)
struct ViewState View;

bool Format_IsVTU(int Format)
{
  return Format == FORMAT_NODE_VTU || Format == FORMAT_NODE_VTU_COMPONENT ||
         Format == FORMAT_ELEMENT_VTU;
}

void Format_PostFormat(struct PostSubOperation *PSO_P)
{
  // in parallel the mesh of a mesh-based view is written by all the ranks
  if((!View.Stream && View.PrintMode != POS_MODE_ALL_RANKS_WRITE) ||
     PSO_P->Type == POP_EXPRESSION)
    return;

  int Format = PSO_P->Format;

  switch(Format) {
  case FORMAT_GMSH: Gmsh_PostFormat(PSO_P); break;
  case FORMAT_GNUPLOT:
    fprintf(View.Stream, "# GetDP %s, %s\n", GETDP_VERSION,
            Opt.Binary ? "binary" : "ascii");
    break;
  }
}

void Format_PostHeader(struct PostSubOperation *PSO_P, int NbTimeStep,
                       const char *Name)
{
  int Format = PSO_P->Format;
  double Time = Pos_StepValue();
  int TimeStep = Current.TimeStep;
  int Contour = PSO_P->Iso;

  char name[256];

  View.PartitionNumber = 0;

  if(Contour) {
    if(!View.IsoElements)
      View.IsoElements = List_Create(20, 20, sizeof(struct PostElement *));
    else
      List_Reset(View.IsoElements);
  }

  strcpy(name, Name ? Name : "unnamed");

  strcpy(View.Name, name);

  switch(Format) {
  case FORMAT_GMSH_PARSED:
    if(View.Stream) fprintf(View.Stream, "View \"%s\" {\n", name);
    View.GmshStartNew = 1;
    break;
  case FORMAT_GMSH:
    View.GmshStartNew = 1;
    if((PSO_P->StoreInField >= 0 || PSO_P->StoreInMeshBasedField >= 0) &&
       !PSO_P->FileOut)
      break;
    if(View.Stream && !Format_GmshMeshBased(PSO_P)) {
      if(Opt.Binary) { // hack
        fprintf(View.Stream, "$View /* %s */\n", name);
        // old binary format does not support names with whitespace:
        for(std::size_t i = 0; i < strlen(name); i++) {
          if(name[i] == ' ') name[i] = '^';
        }
        fprintf(View.Stream, "%s ", name);
      }
      else {
        fprintf(View.Stream, "View \"%s\" {\n", name);
      }
    }
    break;
  case FORMAT_NXUNV:
    if(View.Stream) {
      View.NodeTableStartNew = 1;
      Unv_PrintHeader(View.Stream, name, Time, TimeStep, View.UnvUnitFactor,
                      View.UnvDatasetLocation);
    }
    break;
  case FORMAT_NODE_VTU:
  case FORMAT_NODE_VTU_COMPONENT:
  case FORMAT_ELEMENT_VTU: VTU_PrintHeader(name, Time); break;
  case FORMAT_GNUPLOT:
    if(View.Stream) {
      fprintf(View.Stream, "# PostData '%s'\n", name);
      fprintf(View.Stream,
              "# Type Num  X Y Z  N1 N2 N3  Values  <Values>...\n");
    }
    break;
  // (cleared here too: a Print without elements, e.g. on an empty group, would
  // otherwise write the table of the previous one)
  case FORMAT_NODE_TABLE:
    View.NodeTable.clear();
    View.NodeTableStartNew = 1;
    break;
  case FORMAT_ELEMENT_TABLE:
    View.ElementTable.clear();
    View.ElementTableStartNew = 1;
    break;
  case FORMAT_SPACE_TABLE:
  case FORMAT_TIME_TABLE:
  case FORMAT_SIMPLE_SPACE_TABLE:
  case FORMAT_VALUE_ONLY: View.TableStartNew = 1; break;
  }
}

// The iso-values (Iso) of a scalar view: the elements of the view have been
// collected (see Format_PostElement with Contour), and they are now cut at the
// iso-values (NbrIso values evenly spread between the minimum and the maximum,
// or those of a list), the cuts being written as the elements of the view
static void Format_IsoValues(struct PostSubOperation *PSO_P, int Store)
{
  List_T *Iso_L[NBR_MAX_ISO];
  double IsoMin = 1.e200, IsoMax = -1.e200, IsoVal = 0.0;
  int NbrIso = 0, iPost, iNode, iIso;
  struct PostElement *PE;

  for(iPost = 0; iPost < List_Nbr(View.IsoElements); iPost++) {
    PE = *(struct PostElement **)List_Pointer(View.IsoElements, iPost);
    for(iNode = 0; iNode < PE->NbrNodes; iNode++) {
      IsoMin = std::min(IsoMin, PE->Value[iNode].Val[0]);
      IsoMax = std::max(IsoMax, PE->Value[iNode].Val[0]);
    }
  }

  if((NbrIso = PSO_P->Iso) < 0) NbrIso = List_Nbr(PSO_P->Iso_L);
  if(NbrIso > NBR_MAX_ISO) {
    Message::Error("Too many Iso values");
    NbrIso = NBR_MAX_ISO;
  }

  if(View.Stream && PSO_P->Format == FORMAT_GNUPLOT)
    fprintf(View.Stream, "# NbIso = %d, Min = %g, Max = %g\n", NbrIso, IsoMin,
            IsoMax);

  for(iIso = 0; iIso < NbrIso; iIso++)
    Iso_L[iIso] = List_Create(10, 10, sizeof(struct PostElement *));

  for(iPost = 0; iPost < List_Nbr(View.IsoElements); iPost++) {
    PE = *(struct PostElement **)List_Pointer(View.IsoElements, iPost);
    for(iIso = 0; iIso < NbrIso; iIso++) {
      if(PSO_P->Iso > 0) {
        Cal_Iso(PE, Iso_L[iIso],
                IsoMin + iIso * (IsoMax - IsoMin) / (double)(NbrIso - 1),
                PSO_P->DecomposeInSimplex);
      }
      else {
        List_Read(PSO_P->Iso_L, iIso, &IsoVal);
        Cal_Iso(PE, Iso_L[iIso], IsoVal, PSO_P->DecomposeInSimplex);
      }
    }
    if(!Store) Destroy_PostElement(PE);
  }

  for(iIso = 0; iIso < NbrIso; iIso++) {
    for(iPost = 0; iPost < List_Nbr(Iso_L[iIso]); iPost++) {
      PE = *(struct PostElement **)List_Pointer(Iso_L[iIso], iPost);
      Format_PostElement(PSO_P, 0, 0, Pos_StepValue(), 0, 1, Current.NbrHar,
                         PSO_P->HarmonicToTime, NULL, PE);
      Destroy_PostElement(PE);
    }
    List_Delete(Iso_L[iIso]);
    if(View.Stream && PSO_P->Format == FORMAT_GNUPLOT)
      fprintf(View.Stream, "\n");
  }
}

void Format_PostFooter(struct PostSubOperation *PSO_P, int Store,
                       bool SendToServer)
{
  int NbTimeStep;
  if(!(NbTimeStep = List_Nbr(PSO_P->TimeStep_L)))
    NbTimeStep = List_Nbr(Current.DofData->Solutions);

  if(PSO_P->Format == FORMAT_GMSH_PARSED ||
     (PSO_P->Format == FORMAT_GMSH && !Format_GmshMeshBased(PSO_P)))
    Gmsh_PrintLegend(PSO_P, NbTimeStep);

  if(PSO_P->Iso) Format_IsoValues(PSO_P, Store);

  switch(PSO_P->Format) {
  case FORMAT_GMSH_PARSED:
  case FORMAT_GMSH:
    // (the elements that were stored, for a Smoothing or a Sort, have the
    // values of the last time step only)
    Gmsh_PostFooter(PSO_P, NbTimeStep, Store ? NbTimeStep - 1 : 0);
    break;
  default: Table_PostFooter(PSO_P, SendToServer); break;
  }
}

void Format_PostElement(struct PostSubOperation *PSO_P, int Contour, int Store,
                        double Time, int TimeStep, int NbTimeStep,
                        int NbrHarmonics, int HarmonicToTime,
                        double *ExtraColumns, struct PostElement *PE)
{
  int i, j, k, l, Num_Element;
  struct PostElement *PE2;
  struct Value Value;

  static MessageOnce Warning_FirstHarmonic;

  if(PE->NumElement)
    Num_Element = PE->NumElement;
  else if(PE->Index != NO_ELEMENT)
    Num_Element = Geo_GetGeoElement(PE->Index)->Num;
  else
    Num_Element = 0;

  if(Contour) {
    if(PE->Value[0].Type != SCALAR) {
      Message::Error("Non scalar Element %d in contour creation", Num_Element);
      return;
    }
    if(NbTimeStep != 1) {
      Message::Error("Contour creation not allowed for multiple time steps");
      return;
    }
    if(Current.NbrHar != 1 && Warning_FirstHarmonic.first())
      Message::Warning(
        "Contour creation done only for first harmonic (use Re[] or Im[])");
    if(Store)
      List_Add(View.IsoElements, &PE);
    else {
      PE2 = PartialCopy_PostElement(PE);
      List_Add(View.IsoElements, &PE2);
    }
    return;
  }

  struct Element *old = Current.Element;
  // to force expression evaluator to use Current.{x,y,z}
  Current.Element = nullptr;

  // (the points of the element are used again at the next time step, to evaluate
  // the quantity and to change their coordinates: they are restored at the end)
  std::vector<double> xyz;

  if(PSO_P->ChangeOfCoordinates[0] >= 0) {
    for(i = 0; i < PE->NbrNodes; i++) {
      xyz.insert(xyz.end(), {PE->x[i], PE->y[i], PE->z[i]});
      Current.x = PE->x[i];
      Current.y = PE->y[i];
      Current.z = PE->z[i];
      for(j = 0; j < 9; j++) Current.Val[j] = PE->Value[i].Val[j];
      Get_ValueOfExpressionByIndex(PSO_P->ChangeOfCoordinates[0], NULL, 0., 0.,
                                   0., &Value);
      PE->x[i] = Value.Val[0];
      Get_ValueOfExpressionByIndex(PSO_P->ChangeOfCoordinates[1], NULL, 0., 0.,
                                   0., &Value);
      PE->y[i] = Value.Val[0];
      Get_ValueOfExpressionByIndex(PSO_P->ChangeOfCoordinates[2], NULL, 0., 0.,
                                   0., &Value);
      PE->z[i] = Value.Val[0];
    }
  }

  if(PSO_P->ChangeOfValues && List_Nbr(PSO_P->ChangeOfValues) > 0) {
    for(i = 0; i < PE->NbrNodes; i++) {
      Current.x = PE->x[i];
      Current.y = PE->y[i];
      Current.z = PE->z[i];
      for(k = 0; k < Current.NbrHar; k++) {
        for(j = 0; j < 9; j++)
          Current.Val[j] = PE->Value[i].Val[MAX_DIM * k + j];
        for(l = 0; l < List_Nbr(PSO_P->ChangeOfValues); l++) {
          Get_ValueOfExpressionByIndex(
            *(int *)List_Pointer(PSO_P->ChangeOfValues, l), NULL, 0., 0., 0.,
            &Value);
          PE->Value[i].Val[MAX_DIM * k + l] = Value.Val[0];
        }
      }
    }
  }

  Current.Element = old;

  switch(PSO_P->Format) {
  case FORMAT_GMSH_PARSED:
    GmshParsed_PrintElement(Time, TimeStep, NbTimeStep, NbrHarmonics,
                            HarmonicToTime, PE->Type, PE->NbrNodes, PE->x,
                            PE->y, PE->z, PE->Value);
    break;
  case FORMAT_NXUNV:
    if(View.Stream) {
      if(View.UnvDatasetLocation == 1) // Data at nodes
        NodeTable_PrintElement(TimeStep, NbTimeStep, NbrHarmonics, PE);
      else if(View.UnvDatasetLocation == 2 ||
              View.UnvDatasetLocation ==
                3) // Data at elements or nodes on elements
        Unv_PrintElement(View.Stream, Num_Element, PE->NbrNodes, PE->Value,
                         NbrHarmonics, View.UnvDatasetLocation,
                         View.UnvUnitFactor);
    }
    break;
  case FORMAT_NODE_VTU:
  case FORMAT_NODE_VTU_COMPONENT:
  case FORMAT_ELEMENT_VTU:
    if(View.Stream) {
      VTU_FillTensors(PE, NbrHarmonics);
      VTU_PrintElement(TimeStep, NbTimeStep, NbrHarmonics, HarmonicToTime, PE,
                       PSO_P->Format == FORMAT_ELEMENT_VTU);
    }
    break;
  case FORMAT_GMSH:
    if(PSO_P->StoreInField >= 0 || PSO_P->StoreInMeshBasedField >= 0) {
      Gmsh_PrintElement(Time, TimeStep, NbTimeStep, NbrHarmonics,
                        HarmonicToTime, PE->Type, Num_Element, PE->NbrNodes,
                        PE->x, PE->y, PE->z, PE->Value, PSO_P, Store);
      if(!PSO_P->FileOut || Format_GmshMeshBased(PSO_P) || Opt.Binary) break;
    }
    if(Format_GmshMeshBased(PSO_P) || Opt.Binary) { // hack
      Gmsh_PrintElement(Time, TimeStep, NbTimeStep, NbrHarmonics,
                        HarmonicToTime, PE->Type, Num_Element, PE->NbrNodes,
                        PE->x, PE->y, PE->z, PE->Value, PSO_P, Store);
    }
    else {
      GmshParsed_PrintElement(Time, TimeStep, NbTimeStep, NbrHarmonics,
                              HarmonicToTime, PE->Type, PE->NbrNodes, PE->x,
                              PE->y, PE->z, PE->Value);
    }
    break;
  case FORMAT_GNUPLOT:
    Gnuplot_PrintElement(PSO_P->Format, Time, TimeStep, NbTimeStep,
                         NbrHarmonics, HarmonicToTime, PE->Type, Num_Element,
                         PE->NbrNodes, PE->x, PE->y, PE->z, ExtraColumns,
                         PE->Value);
    break;
  case FORMAT_SPACE_TABLE:
  case FORMAT_TIME_TABLE:
  case FORMAT_SIMPLE_SPACE_TABLE:
  case FORMAT_VALUE_ONLY:
    Tabular_PrintElement(PSO_P, PSO_P->Format, Time, TimeStep, NbTimeStep,
                         NbrHarmonics, HarmonicToTime, PE->Type, Num_Element,
                         PE->NbrNodes, PE->x, PE->y, PE->z, ExtraColumns,
                         PE->Value);
    break;
  case FORMAT_NODE_TABLE:
    NodeTable_PrintElement(TimeStep, NbTimeStep, NbrHarmonics, PE);
    break;
  case FORMAT_ELEMENT_TABLE:
    ElementTable_PrintElement(TimeStep, NbTimeStep, NbrHarmonics, PE);
    break;
  case FORMAT_LOOP_ERROR: StorePostOpResult(NbrHarmonics, PE); break;
  default: Message::Error("Unknown format in Format_PostElement");
  }

  for(i = 0; i < (int)xyz.size() / 3; i++) {
    PE->x[i] = xyz[3 * i];
    PE->y[i] = xyz[3 * i + 1];
    PE->z[i] = xyz[3 * i + 2];
  }

  if(PE->NbrNodes == 1 &&
     PSO_P->Format != FORMAT_NODE_TABLE &&
     PSO_P->Format != FORMAT_ELEMENT_TABLE &&
     PSO_P->Format != FORMAT_SPACE_TABLE &&
     PSO_P->Format != FORMAT_TIME_TABLE &&
     PSO_P->Format != FORMAT_SIMPLE_SPACE_TABLE &&
     PSO_P->Format != FORMAT_VALUE_ONLY) {
    if(PSO_P->SendToServer && strcmp(PSO_P->SendToServer, "No")) {
      std::vector<double> v;
      Export_Value(&PE->Value[0], v, PSO_P->SendToServerList);
      Message::AddOnelabNumberChoice(PSO_P->SendToServer, v, PSO_P->Color,
                                     PSO_P->Units, PSO_P->Label, PSO_P->Visible,
                                     PSO_P->Closed);
    }
  }
}

// Format_PostValue

static void Pos_PrintFourierSeries(int NbrTimeStep, int NbrRegion,
                                   double *Times, struct Value *Values,
                                   int Size, int Transform, int Nb_Freq_Select);

void Format_PostValue(struct PostQuantity *PQ_P, struct PostSubOperation *PSO_P,
                      int Format, char *Comma, int Group_FunctionType,
                      int iTime, double Time, int NbrTimeStep, int iRegion,
                      int numRegion, int NbrRegion, int NbrHarmonics,
                      int HarmonicToTime, int FourierTransform,
                      int Flag_NoNewLine, struct Value *Value)
{
  static int Size;
  int j, k;
  double TimeMH, Freq;
  double x, y, z;
  int flag_storeAllTimeResults, indexInTmpValues;
  static struct Value TmpValue, *TmpValues;
  static double *Times;

  flag_storeAllTimeResults = FourierTransform || PSO_P->TimeToHarmonic;
  indexInTmpValues = flag_storeAllTimeResults ? iTime * NbrRegion : 0;

  if(iRegion == 0) { Size = Size_OfValue(Value->Type); }

  if(Format == FORMAT_REGION_TABLE) {
    if(iRegion == 0) {
      if(View.Stream == stdout || View.Stream == stderr) {
        Message::Direct("%d%s", NbrRegion, Comma ? Comma : "");
      }
      else if(View.Stream) {
        fprintf(View.Stream, "%d%s\n", NbrRegion, Comma ? Comma : "");
      }
    }
    std::ostringstream sstream;
    sstream.precision(16);
    sstream << numRegion;
    for(k = 0; k < NbrHarmonics; k++) {
      for(j = 0; j < Size; j++) {
        sstream << " " << Value->Val[MAX_DIM * k + j];
        if(Comma) sstream << Comma;
      }
    }
    if(View.Stream == stdout || View.Stream == stderr)
      Message::Direct("%s", sstream.str().c_str());
    else if(View.Stream)
      fprintf(View.Stream, "%s\n", sstream.str().c_str());
  }
  else if(Format == FORMAT_GETDP) {
    std::ostringstream sstream;
    sstream.precision(16);
    sstream << (PSO_P->ValueName ? PSO_P->ValueName : PQ_P->Name);
    if(numRegion != NO_REGION) sstream << "~{" << numRegion << "}";

    if(NbrHarmonics >= 2 || Size > 1)
      sstream << "() = {";
    else
      sstream << " =";

    for(k = 0; k < NbrHarmonics; k++) {
      for(j = 0; j < Size; j++) {
        if(k || j) sstream << ",";
        sstream << " " << Value->Val[MAX_DIM * k + j];
      }
    }

    sstream << ((NbrHarmonics >= 2 || Size > 1) ? " };" : ";");

    if(View.Stream == stdout || View.Stream == stderr)
      Message::Direct("%s", sstream.str().c_str());
    else if(View.Stream)
      fprintf(View.Stream, "%s\n", sstream.str().c_str());
  }
  else if((Format == FORMAT_GMSH && !Format_GmshMeshBased(PSO_P)) ||
          Format == FORMAT_GMSH_PARSED) {
    if(Group_FunctionType == NODESOF)
      Geo_GetNodesCoordinates(1, &numRegion, &x, &y, &z);
    else {
      x = y = z = 0.;
      Message::Warning(
        "Post Format \'Gmsh\' not adapted for global quantities supported"
        " by Regions. Zero coordinates are considered.");
    }
    // (GmshParsed is always parsed)
    if(Opt.Binary && Format == FORMAT_GMSH)
      Gmsh_PrintElement(Time, 0, 1, NbrHarmonics, HarmonicToTime,
                        POINT_ELEMENT, 0, 1, &x, &y, &z, Value, PSO_P, 0);
    else
      GmshParsed_PrintElement(Time, 0, 1, NbrHarmonics, HarmonicToTime,
                              POINT_ELEMENT, 1, &x, &y, &z, Value);
  }
  else if(Format == FORMAT_NXUNV) {
    if(View.Stream)
      Unv_PrintRegion(View.Stream, Comma ? 1 : 0, numRegion, NbrHarmonics, Size,
                      Value, View.UnvUnitFactor);
  }
  else if(Format == FORMAT_LOOP_ERROR) {
    StorePostOpResult(NbrHarmonics, Value);
  }
  else if(Format == FORMAT_NODE_TABLE && Group_FunctionType == NODESOF) {
    // The values at the nodes of a group of nodes go in the table of the
    // nodes, as with OnElementsOf: Table_PostFooter writes it (with the
    // number of nodes first) and keeps it as a run-time table
    if(View.NodeTableStartNew) {
      View.NodeTableStartNew = 0;
      View.NodeTable.clear();
    }
    if(numRegion > 0 && Size) {
      std::vector<double> &values = View.NodeTable[numRegion];
      values.resize(NbrTimeStep * NbrHarmonics * Size, 0.);
      for(k = 0; k < NbrHarmonics; k++)
        for(j = 0; j < Size; j++)
          values[NbrHarmonics * Size * iTime + k * Size + j] =
            Value->Val[MAX_DIM * k + j];
    }
  }
  else if(Format == FORMAT_NODE_TABLE) {
    if(!View.Stream) return;
    fprintf(View.Stream, "%d", numRegion);
    Geo_GetNodesCoordinates(1, &numRegion, &x, &y, &z);
    fprintf(View.Stream, " %.16g %.16g %.16g", x, y, z);
    for(k = 0; k < NbrHarmonics; k++) {
      for(j = 0; j < Size; j++) {
        fprintf(View.Stream, " %.16g", Value->Val[MAX_DIM * k + j]);
      }
    }
    fprintf(View.Stream, "\n");
  }
  // else, for other FORMATs, e.g., FORMAT_FREQUENCY_TABLE
  else {
    if(iRegion == 0) {
      if(!flag_storeAllTimeResults)
        TmpValues = (struct Value *)Malloc(NbrRegion * sizeof(struct Value));
      else {
        if(iTime == 0) {
          TmpValues = (struct Value *)Malloc(NbrTimeStep * NbrRegion *
                                             sizeof(struct Value));
          Times = (double *)Malloc(NbrTimeStep * sizeof(double));
        }
        Times[iTime] = Time;
      }
    }

    Cal_CopyValue(Value, &TmpValues[indexInTmpValues + iRegion]);

    if(!flag_storeAllTimeResults && iRegion == NbrRegion - 1) {
      if(View.Stream && HarmonicToTime == 1) {
        switch(Format) {
        case FORMAT_FREQUENCY_TABLE:
        case FORMAT_FREQUENCY_REGION_VALUE:
          if(NbrHarmonics == 1) {
            Message::Error(
              "FrequencyTable format not allowed (only one harmonic)");
            return;
          }
          break;
        case FORMAT_VALUE_ONLY: break;
        default:
          fprintf(View.Stream, " %.16g", Time);
          if(Comma) fprintf(View.Stream, "%s", Comma);
          break;
        }
        for(iRegion = 0; iRegion < NbrRegion; iRegion++) {
          for(k = 0; k < NbrHarmonics; k++) {
            if((Format == FORMAT_FREQUENCY_TABLE ||
                Format == FORMAT_FREQUENCY_REGION_VALUE) &&
               !(k % 2) && iRegion == 0) {
              Freq = Current.DofData->Val_Pulsation[k / 2] / TWO_PI;
              fprintf(View.Stream, " %.16g", Freq);
              if(Comma) fprintf(View.Stream, "%s", Comma);
            }
            for(j = 0; j < Size; j++) {
              if(Format != FORMAT_REGION_VALUE &&
                 Format != FORMAT_FREQUENCY_REGION_VALUE) {
                fprintf(
                  View.Stream, " %.16g",
                  TmpValues[indexInTmpValues + iRegion].Val[MAX_DIM * k + j]);
                if(Comma) fprintf(View.Stream, "%s", Comma);
              }
            }
          }
        }
        if(Flag_NoNewLine || Format == FORMAT_REGION_VALUE ||
           Format == FORMAT_FREQUENCY_REGION_VALUE)
          fprintf(View.Stream, " ");
        else
          fprintf(View.Stream, "\n");
      }
      else if(View.Stream) {
        for(k = 0; k < HarmonicToTime; k++) {
          for(iRegion = 0; iRegion < NbrRegion; iRegion++) {
            F_MHToTime0(k + iRegion, &TmpValues[indexInTmpValues + iRegion],
                        &TmpValue, k, HarmonicToTime, &TimeMH);
            if(iRegion == 0) {
              fprintf(View.Stream, " %.16g", TimeMH);
              if(Comma) fprintf(View.Stream, "%s", Comma);
            }
            for(j = 0; j < Size; j++) {
              fprintf(View.Stream, " %.16g", TmpValue.Val[j]);
              if(Comma) fprintf(View.Stream, "%s", Comma);
            }
          }
          fprintf(View.Stream, "\n");
        }
      }

      if(flag_storeAllTimeResults) Free(Times);
      Free(TmpValues);
    }

    else if(flag_storeAllTimeResults && iTime == NbrTimeStep - 1 &&
            iRegion == NbrRegion - 1) {
      Pos_PrintFourierSeries(NbrTimeStep, NbrRegion, Times, TmpValues, Size,
                             FourierTransform ? FourierTransform : 1,
                             PSO_P->TimeToHarmonic);

      Free(Times);
      Free(TmpValues);
    }
  }
}

void Pos_FourierSeries(int NbrTimeStep, int NbrRegion, double *Times,
                       struct Value *Values, int Size, int NbrFreq,
                       double *Frequencies, double *a, double *b)
{
  const int N = NbrTimeStep - 1;
  const double Period = Times[NbrTimeStep - 1] - Times[0];
  const double w = TWO_PI / Period;
  for(int k = 0; k < NbrFreq; k++) {
    Frequencies[k] = k / Period;
    for(int j = 0; j < Size; j++) {
      double ak = 0., bk = 0.;
      for(int iTime = 0; iTime < N; iTime++) {
        const double val = Values[iTime * NbrRegion].Val[j];
        ak += val * cos(k * w * Times[iTime]);
        bk -= val * sin(k * w * Times[iTime]);
      }
      // (the mean value for k = 0)
      a[k * Size + j] = (k ? 2 : 1) * ak / N;
      b[k * Size + j] = (k ? 2 : 0) * bk / N;
    }
  }
}

// Writes the Fourier series of a time history (see Pos_FourierSeries): for
// each frequency k / Period, k = 0, ..., Nb_Freq_Select (all of them if 0),
// a line with the frequency, then for each region and each component of the
// value its amplitude A_k and its phase phi_k, the value being the sum over k
// of A_k Cos[2 Pi k t / Period + phi_k]. With Transform == 1
// (FourierTransform) the amplitude is positive and the phase is in ]-Pi, Pi];
// with Transform == 2 (CosineTransform) the phase is in [-Pi/2, Pi/2], and the
// amplitude has the sign of the cosine part.
static void Pos_PrintFourierSeries(int NbrTimeStep, int NbrRegion,
                                   double *Times, struct Value *Values,
                                   int Size, int Transform, int Nb_Freq_Select)
{
  // (a rank that does not write the file in parallel)
  if(!View.Stream) return;

  const int Nhalf = (NbrTimeStep - 1) / 2;
  const int NbrFreq = (Nb_Freq_Select > 0 ? Nb_Freq_Select : Nhalf - 1) + 1;
  // (the values of the region r at the time step t are Values[t * NbrRegion
  // + r])
  std::vector<double> Frequencies(NbrFreq), a(NbrRegion * NbrFreq * Size),
    b(NbrRegion * NbrFreq * Size);
  for(int r = 0; r < NbrRegion; r++)
    Pos_FourierSeries(NbrTimeStep, NbrRegion, Times, Values + r, Size, NbrFreq,
                      Frequencies.data(), a.data() + r * NbrFreq * Size,
                      b.data() + r * NbrFreq * Size);

  for(int k = 0; k < NbrFreq; k++) {
    fprintf(View.Stream, "%.16g", Frequencies[k]);
    for(int r = 0; r < NbrRegion; r++)
      for(int j = 0; j < Size; j++) {
        const double ak = a[(r * NbrFreq + k) * Size + j],
                     bk = b[(r * NbrFreq + k) * Size + j];
        double amplitude = sqrt(ak * ak + bk * bk), phase = atan2(bk, ak);
        if(k == 0) { // the mean value
          amplitude = ak;
          phase = 0.;
        }
        else if(Transform == 2) {
          if(ak < 0) amplitude = -amplitude;
          phase = (ak == 0) ? (bk > 0 ? 1 : -1) * TWO_PI / 4 : atan(bk / ak);
        }
        fprintf(View.Stream, " %.16g %.16g", amplitude, phase);
      }
    fprintf(View.Stream, "\n");
  }
}
