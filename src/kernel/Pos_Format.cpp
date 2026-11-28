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

extern struct CurrentData Current;

extern int Flag_BIN, Flag_GMSH_LIST_BASED;

extern FILE *PostStream;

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

// The state of the view that is being written (see Pos_FormatView.h)
struct ViewState View;

/* ------------------------------------------------------------------------ */
/*  F o r m a t _ P o s t F o r m a t                                       */
/* ------------------------------------------------------------------------ */

void Format_PostFormat(struct PostSubOperation *PSO_P)
{
  // in parallel the mesh of a mesh-based view is written by all the ranks
  if((!PostStream && !Format_GetGmshParallel()) ||
     PSO_P->Type == POP_EXPRESSION)
    return;

  int Format = PSO_P->Format;

  switch(Format) {
  case FORMAT_GMSH: Gmsh_PostFormat(PSO_P); break;
  case FORMAT_GNUPLOT:
    fprintf(PostStream, "# GetDP %s, %s\n", GETDP_VERSION,
            Flag_BIN ? "binary" : "ascii");
    break;
  }
}

/* ------------------------------------------------------------------------ */
/*  F o r m a t _ P o s t H e a d e r                                       */
/* ------------------------------------------------------------------------ */

void Format_PostHeader(struct PostSubOperation *PSO_P, int NbTimeStep,
                       const char *Name)
{
  int Format = PSO_P->Format;
  double Time = Current.Time;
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
    if(PostStream) fprintf(PostStream, "View \"%s\" {\n", name);
    View.GmshStartNew = 1;
    break;
  case FORMAT_GMSH:
    View.GmshStartNew = 1;
    if((PSO_P->StoreInField >= 0 || PSO_P->StoreInMeshBasedField >= 0) &&
       !PSO_P->FileOut)
      break;
    if(PostStream && !Format_GmshMeshBased(PSO_P)) {
      if(Flag_BIN) { /* bricolage */
        fprintf(PostStream, "$View /* %s */\n", name);
        // old binary format does not support names with whitespace:
        for(int i = 0; i < strlen(name); i++) {
          if(name[i] == ' ') name[i] = '^';
        }
        fprintf(PostStream, "%s ", name);
      }
      else {
        fprintf(PostStream, "View \"%s\" {\n", name);
      }
    }
    break;
  case FORMAT_NXUNV:
    if(PostStream) {
      View.NodeTableStartNew = 1;
      Unv_PrintHeader(PostStream, name, Time, TimeStep, NXUnv_UnitFactor,
                      NXUnv_DatasetLocation);
    }
    break;
  case FORMAT_NODE_VTU:
  case FORMAT_NODE_VTU_COMPONENT:
    if(PostStream) {
      View.NodeTableStartNew = 1;
      VTU_PrintHeader(PostStream, name, Time, TimeStep);
    }
    break;
  case FORMAT_GNUPLOT:
    if(PostStream) {
      fprintf(PostStream, "# PostData '%s'\n", name);
      fprintf(PostStream, "# Type Num  X Y Z  N1 N2 N3  Values  <Values>...\n");
    }
    break;
  case FORMAT_NODE_TABLE: View.NodeTableStartNew = 1; break;
  case FORMAT_ELEMENT_TABLE: View.ElementTableStartNew = 1; break;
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

  if(PostStream && PSO_P->Format == FORMAT_GNUPLOT)
    fprintf(PostStream, "# NbIso = %d, Min = %g, Max = %g\n", NbrIso, IsoMin,
            IsoMax);

  for(iIso = 0; iIso < NbrIso; iIso++)
    Iso_L[iIso] = List_Create(10, 10, sizeof(struct PostElement *));

  for(iPost = 0; iPost < List_Nbr(View.IsoElements); iPost++) {
    PE = *(struct PostElement **)List_Pointer(View.IsoElements, iPost);
    for(iIso = 0; iIso < NbrIso; iIso++) {
      if(PSO_P->Iso > 0) {
        Cal_Iso(PE, Iso_L[iIso],
                IsoMin + iIso * (IsoMax - IsoMin) / (double)(NbrIso - 1),
                IsoMin, IsoMax, PSO_P->DecomposeInSimplex);
      }
      else {
        List_Read(PSO_P->Iso_L, iIso, &IsoVal);
        Cal_Iso(PE, Iso_L[iIso], IsoVal, IsoMin, IsoMax,
                PSO_P->DecomposeInSimplex);
      }
    }
    if(!Store) Destroy_PostElement(PE);
  }

  for(iIso = 0; iIso < NbrIso; iIso++) {
    for(iPost = 0; iPost < List_Nbr(Iso_L[iIso]); iPost++) {
      PE = *(struct PostElement **)List_Pointer(Iso_L[iIso], iPost);
      Format_PostElement(PSO_P, 0, 0, Current.Time, 0, 1, Current.NbrHar,
                         PSO_P->HarmonicToTime, NULL, PE);
      Destroy_PostElement(PE);
    }
    List_Delete(Iso_L[iIso]);
    if(PostStream && PSO_P->Format == FORMAT_GNUPLOT) fprintf(PostStream, "\n");
  }
}

/* ------------------------------------------------------------------------ */
/*  F o r m a t _ P o s t F o o t e r                                       */
/* ------------------------------------------------------------------------ */

void Format_PostFooter(struct PostSubOperation *PSO_P, int Store,
                       bool SendToServer)
{
  int NbTimeStep;
  if(!(NbTimeStep = List_Nbr(PSO_P->TimeStep_L)))
    NbTimeStep = List_Nbr(Current.DofData->Solutions);

  if((PSO_P->Format == FORMAT_GMSH || PSO_P->Format == FORMAT_GMSH_PARSED) &&
     !Format_GmshMeshBased(PSO_P))
    Gmsh_PrintLegend(PSO_P, NbTimeStep);

  if(PSO_P->Iso) Format_IsoValues(PSO_P, Store);

  switch(PSO_P->Format) {
  case FORMAT_GMSH_PARSED:
  case FORMAT_GMSH: Gmsh_PostFooter(PSO_P, NbTimeStep); break;
  default: Table_PostFooter(PSO_P, SendToServer); break;
  }
}

/* ------------------------------------------------------------------------ */
/*  F o r m a t _ P o s t E l e m e n t                                     */
/* ------------------------------------------------------------------------ */

void Format_PostElement(struct PostSubOperation *PSO_P, int Contour, int Store,
                        double Time, int TimeStep, int NbTimeStep,
                        int NbrHarmonics, int HarmonicToTime,
                        double *ExtraColumns, struct PostElement *PE)
{
  int i, j, k, l, Num_Element;
  struct PostElement *PE2;
  struct Value Value;

  static int Warning_FirstHarmonic = 0;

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
    if(Current.NbrHar != 1 && !Warning_FirstHarmonic) {
      Message::Warning(
        "Contour creation done only for first harmonic (use Re[] or Im[])");
      Warning_FirstHarmonic = 1;
    }
    if(Store)
      List_Add(View.IsoElements, &PE);
    else {
      PE2 = PartialCopy_PostElement(PE);
      List_Add(View.IsoElements, &PE2);
    }
    return;
  }

  struct Element *old = Current.Element;
  Current.Element = nullptr; // to force expression evaluator to use Current.{x,y,z}

  if(PSO_P->ChangeOfCoordinates[0] >= 0) {
    for(i = 0; i < PE->NbrNodes; i++) {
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
    if(PostStream) {
      if(NXUnv_DatasetLocation == 1) // Data at nodes
        NodeTable_PrintElement(TimeStep, NbTimeStep, NbrHarmonics, PE);
      else if(NXUnv_DatasetLocation == 2 ||
              NXUnv_DatasetLocation ==
                3) // Data at elements or nodes on elements
        Unv_PrintElement(PostStream, Num_Element, PE->NbrNodes, PE->Value,
                         NbrHarmonics, NXUnv_DatasetLocation, NXUnv_UnitFactor);
    }
    break;
  case FORMAT_NODE_VTU:
  case FORMAT_NODE_VTU_COMPONENT:
    if(PostStream) {
      NodeTable_PrintElement(TimeStep, NbTimeStep, NbrHarmonics, PE, true);
    }
    break;
  case FORMAT_GMSH:
    if(PSO_P->StoreInField >= 0 || PSO_P->StoreInMeshBasedField >= 0) {
      Gmsh_PrintElement(Time, TimeStep, NbTimeStep, NbrHarmonics,
                        HarmonicToTime, PE->Type, Num_Element, PE->NbrNodes,
                        PE->x, PE->y, PE->z, PE->Value, PSO_P, Store);
      if(!PSO_P->FileOut || Format_GmshMeshBased(PSO_P) || Flag_BIN) break;
    }
    if(Format_GmshMeshBased(PSO_P) || Flag_BIN) { /* bricolage */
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

/* ------------------------------------------------------------------------ */
/*  F o r m a t _ P o s t V a l u e                                         */
/* ------------------------------------------------------------------------ */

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
      if(PostStream == stdout || PostStream == stderr) {
        Message::Direct("%d%s", NbrRegion, Comma ? Comma : "");
      }
      else if(PostStream) {
        fprintf(PostStream, "%d%s\n", NbrRegion, Comma ? Comma : "");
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
    if(PostStream == stdout || PostStream == stderr)
      Message::Direct(sstream.str().c_str());
    else if(PostStream)
      fprintf(PostStream, "%s\n", sstream.str().c_str());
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

    if(NbrHarmonics >= 2 || Size > 1) sstream << " };";

    if(PostStream == stdout || PostStream == stderr)
      Message::Direct(sstream.str().c_str());
    else if(PostStream)
      fprintf(PostStream, "%s\n", sstream.str().c_str());
  }
  else if(Format == FORMAT_GMSH && !Format_GmshMeshBased(PSO_P)) {
    if(Group_FunctionType == NODESOF)
      Geo_GetNodesCoordinates(1, &numRegion, &x, &y, &z);
    else {
      x = y = z = 0.;
      Message::Warning(
        "Post Format \'Gmsh\' not adapted for global quantities supported"
        " by Regions. Zero coordinates are considered.");
    }
    GmshParsed_PrintElement(Time, 0, 1, NbrHarmonics, HarmonicToTime,
                            POINT_ELEMENT, 1, &x, &y, &z, Value);
  }
  else if(Format == FORMAT_NXUNV) {
    if(PostStream)
      Unv_PrintRegion(PostStream, Comma ? 1 : 0, numRegion, NbrHarmonics, Size,
                      Value, NXUnv_UnitFactor);
  }
  else if(Format == FORMAT_LOOP_ERROR) {
    StorePostOpResult(NbrHarmonics, Value);
  }
  else if(Format == FORMAT_NODE_TABLE) {
    // FIXME: this leads to output files without the total number of nodes at
    // the beginning (i.e. not compatible with View.NodeTable obtained e.g. for
    // OnElementsOf)
    if(!PostStream) return;
    fprintf(PostStream, "%d", numRegion);
    Geo_GetNodesCoordinates(1, &numRegion, &x, &y, &z);
    fprintf(PostStream, " %.16g %.16g %.16g", x, y, z);
    for(k = 0; k < NbrHarmonics; k++) {
      for(j = 0; j < Size; j++) {
        fprintf(PostStream, " %.16g", Value->Val[MAX_DIM * k + j]);
      }
    }
    fprintf(PostStream, "\n");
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
      if(PostStream && HarmonicToTime == 1) {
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
          fprintf(PostStream, " %.16g", Time);
          if(Comma) fprintf(PostStream, "%s", Comma);
          break;
        }
        for(iRegion = 0; iRegion < NbrRegion; iRegion++) {
          for(k = 0; k < NbrHarmonics; k++) {
            if((Format == FORMAT_FREQUENCY_TABLE ||
                Format == FORMAT_FREQUENCY_REGION_VALUE) &&
               !(k % 2) && iRegion == 0) {
              Freq = Current.DofData->Val_Pulsation[0] / TWO_PI;
              fprintf(PostStream, " %.16g", Freq);
              if(Comma) fprintf(PostStream, "%s", Comma);
            }
            for(j = 0; j < Size; j++) {
              if(Format != FORMAT_REGION_VALUE &&
                 Format != FORMAT_FREQUENCY_REGION_VALUE) {
                fprintf(
                  PostStream, " %.16g",
                  TmpValues[indexInTmpValues + iRegion].Val[MAX_DIM * k + j]);
                if(Comma) fprintf(PostStream, "%s", Comma);
              }
            }
          }
        }
        if(Flag_NoNewLine || Format == FORMAT_REGION_VALUE ||
           Format == FORMAT_FREQUENCY_REGION_VALUE)
          fprintf(PostStream, " ");
        else
          fprintf(PostStream, "\n");
      }
      else if(PostStream) {
        for(k = 0; k < HarmonicToTime; k++) {
          for(iRegion = 0; iRegion < NbrRegion; iRegion++) {
            F_MHToTime0(k + iRegion, &TmpValues[indexInTmpValues + iRegion],
                        &TmpValue, k, HarmonicToTime, &TimeMH);
            if(iRegion == 0) {
              fprintf(PostStream, " %.16g", TimeMH);
              if(Comma) fprintf(PostStream, "%s", Comma);
            }
            for(j = 0; j < Size; j++) {
              fprintf(PostStream, " %.16g", TmpValue.Val[j]);
              if(Comma) fprintf(PostStream, "%s", Comma);
            }
          }
          fprintf(PostStream, "\n");
        }
      }

      if(flag_storeAllTimeResults) Free(Times);
      Free(TmpValues);
    }

    else if(flag_storeAllTimeResults && iTime == NbrTimeStep - 1 &&
            iRegion == NbrRegion - 1) {
      Pos_FourierTransform(NbrTimeStep, NbrRegion, Times, TmpValues, Size, 1,
                           PSO_P->TimeToHarmonic, NULL, NULL, NULL);

      Free(Times);
      Free(TmpValues);
    }
  }
}

/* ------------------------------------------------------------------------ */
/*  P o s _ F o u r i e r T r a n s f o r m                                 */
/* ------------------------------------------------------------------------ */

void Pos_FourierTransform(int NbrTimeStep, int NbrRegion, double *Times,
                          struct Value *TmpValues, int Size, int TypeOutput,
                          int Nb_Freq_Select_0, int *NbrFreq,
                          double **Frequencies, struct Value **OutValues)
{

  int iTime, iRegion, k_fc, i_k, j, k;
  int N, Nhalf, NbrFourierComps;
  double *val_FourierComps;
  double val, val_r, val_i, norm, Period, w, v_cos, v_sin;

  N = NbrTimeStep - 1;
  Nhalf = N / 2;
  //  Nhalf = 2;
  NbrFourierComps = Nhalf * 2;

  Period = Times[NbrTimeStep - 1] - Times[0];
  w = TWO_PI / Period;

  val_FourierComps =
    (double *)Malloc(NbrFourierComps * MAX_DIM * 2 * sizeof(double));

  for(k_fc = -Nhalf; k_fc < Nhalf; k_fc++) {
    i_k = Nhalf + k_fc;
    for(k = 0; k < 2; k++) {
      for(j = 0; j < Size; j++) {
        val_FourierComps[(2 * i_k + k) * MAX_DIM + j] = 0.;
      }
    }
  }

  for(iTime = 0; iTime < N; iTime++) {
    iRegion = 0; // only for 1 region now!

    for(k_fc = -Nhalf; k_fc < Nhalf; k_fc++) {
      i_k = Nhalf + k_fc;

      v_cos = cos(k_fc * w * Times[iTime]);
      v_sin = sin(-k_fc * w * Times[iTime]);

      for(j = 0; j < Size; j++) {
        val = TmpValues[iTime * NbrRegion + iRegion].Val[j];

        val_FourierComps[(2 * i_k + 0) * MAX_DIM + j] += val * v_cos;
        val_FourierComps[(2 * i_k + 1) * MAX_DIM + j] += val * v_sin;
      }
    }
  }

  for(k_fc = -Nhalf; k_fc < Nhalf; k_fc++) {
    i_k = Nhalf + k_fc;
    for(k = 0; k < 2; k++) {
      for(j = 0; j < Size; j++) {
        val_FourierComps[(2 * i_k + k) * MAX_DIM + j] /= N;
      }
    }
  }

  if(!PostStream) TypeOutput = 2;

  int Nb_Freq_Select = (Nb_Freq_Select_0 > 0) ? Nb_Freq_Select_0 : Nhalf - 1;

  // Limited to cosine transform now
  if(TypeOutput == 2) {
    *NbrFreq = Nhalf + 1;
    *Frequencies = (double *)Malloc(*NbrFreq * sizeof(double));
    *OutValues = (struct Value *)Malloc(*NbrFreq * sizeof(struct Value));
  }

  //  for (k_fc=-Nhalf; k_fc<Nhalf; k_fc++){
  for(k_fc = 0; k_fc <= Nb_Freq_Select; k_fc++) {
    i_k = Nhalf + k_fc;

    if(TypeOutput == 1) { fprintf(PostStream, "%.16g", k_fc * w / TWO_PI); }
    else if(TypeOutput == 2) {
      (*Frequencies)[k_fc] = k_fc * w / TWO_PI;
      (*OutValues)[k_fc].Type = TmpValues[0].Type;
    }

    for(k = 0; k < 2; k++) {
      for(j = 0; j < Size; j++) {
        /*
        if (k_fc != 0)
          val = ((k==0)?1:-1) * 2 * val_FourierComps[(2*i_k+k)*MAX_DIM + j];
        else
          val = val_FourierComps[(2*i_k+k)*MAX_DIM + j];
        */

        if(k_fc != 0) {
          val_r = 2 * val_FourierComps[(2 * i_k + 0) * MAX_DIM + j];
          val_i = -2 * val_FourierComps[(2 * i_k + 1) * MAX_DIM + j];
          norm = sqrt(SQU(val_r) + SQU(val_i));
          // val = (k==0)? norm : -asin(val_i/norm); // Phase for
          // CosineTransform
          val =
            (k == 0) ? norm : atan2(val_i, val_r); // Phase for FourierTransform
        }
        else {
          val = (k == 0) ? val_FourierComps[(2 * i_k + k) * MAX_DIM + j] : 0.;
        }

        if(TypeOutput == 1) { fprintf(PostStream, " %.16g", val); }
        if(k == 0 && TypeOutput == 2) { (*OutValues)[k_fc].Val[j] = val; }
      }
    }
    if(TypeOutput == 1) { fprintf(PostStream, "\n"); }
  }

  Free(val_FourierComps);
}
