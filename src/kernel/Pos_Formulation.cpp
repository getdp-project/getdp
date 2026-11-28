// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include <string.h>
#include <math.h>
#include <algorithm>
#include <set>
#include "GetDPConfig.h"
#include "ProData.h"
#include "DofData.h"
#include "GeoData.h"
#include "Get_DofOfElement.h"
#include "Get_FunctionValue.h"
#include "BF.h"
#include "Cal_Quantity.h"
#include "Pos_Print.h"
#include "Pos_Format.h"
#include "ListUtils.h"
#include "Message.h"
#include "OS.h"
#if defined(HAVE_GMSH)
#include <gmsh/GmshGlobal.h>
#include <gmsh/MVertex.h>
#include <gmsh/GModel.h>
#include <gmsh/PView.h>
#include <gmsh/PViewData.h>
#endif
#include "MallocUtils.h"
#if defined(HAVE_MPI)
#include <mpi.h>
#endif
#include "SolvingAnalyse.h"
#if defined(HAVE_GSL)
#include <gsl/gsl_errno.h>
#include <gsl/gsl_spline.h>
#endif

#define TWO_PI 6.2831853071795865

extern struct Problem Problem_S;
extern struct CurrentData Current;
extern int Flag_BIN;
extern char *Name_Path;

FILE *PostStream = stdout;
char PostFileName[256];

/* ------------------------------------------------------------------------ */
/*  P o s _ F e m F o r m u l a t i o n                                     */
/* ------------------------------------------------------------------------ */

void Pos_FemFormulation(struct Formulation *Formulation_P,
                        struct PostQuantity *NCPQ_P, struct PostQuantity *CPQ_P,
                        int NonCumulativeFirst,
                        struct PostSubOperation *PostSubOperation_P)
{
  struct Element Element;
  struct DefineQuantity *DefineQuantity_P0;
  struct QuantityStorage *QuantityStorage_P0, QuantityStorage;

  List_T *QuantityStorage_L;
  int i;

  Get_InitDofOfElement(&Element);

  DefineQuantity_P0 =
    (struct DefineQuantity *)List_Pointer(Formulation_P->DefineQuantity, 0);
  QuantityStorage_L = List_Create(List_Nbr(Formulation_P->DefineQuantity), 1,
                                  sizeof(struct QuantityStorage));

  for(i = 0; i < List_Nbr(Formulation_P->DefineQuantity); i++) {
    QuantityStorage.DefineQuantity = DefineQuantity_P0 + i;

    if(QuantityStorage.DefineQuantity->Type == INTEGRALQUANTITY &&
       QuantityStorage.DefineQuantity->IntegralQuantity.DefineQuantityIndexDof <
         0) {
      QuantityStorage.TypeQuantity = VECTOR; /* (unknown at this point) */
    }
    else {
      QuantityStorage.TypeQuantity =
        ((struct FunctionSpace *)List_Pointer(
           Problem_S.FunctionSpace,
           (DefineQuantity_P0 + i)->FunctionSpaceIndex))
          ->Type;
    }

    QuantityStorage.NumLastElementForFunctionSpace = 0;
    List_Add(QuantityStorage_L, &QuantityStorage);
  }

  QuantityStorage_P0 =
    (struct QuantityStorage *)List_Pointer(QuantityStorage_L, 0);

  switch(PostSubOperation_P->Type) {
  case POP_PRINT:
    switch(PostSubOperation_P->SubType) {
    case PRINT_ONREGION:
      Pos_PrintOnRegion(NCPQ_P, CPQ_P, NonCumulativeFirst, DefineQuantity_P0,
                        QuantityStorage_P0, PostSubOperation_P);
      break;
    case PRINT_ONELEMENTSOF:
    case PRINT_ONGRID:
      Pos_PrintOnElementsOf(NCPQ_P, CPQ_P, NonCumulativeFirst,
                            DefineQuantity_P0, QuantityStorage_P0,
                            PostSubOperation_P);
      break;
    case PRINT_ONSECTION_2D:
      Pos_PrintOnSection(NCPQ_P, CPQ_P, NonCumulativeFirst, DefineQuantity_P0,
                         QuantityStorage_P0, PostSubOperation_P);
      break;
    case PRINT_ONGRID_0D:
    case PRINT_ONGRID_1D:
    case PRINT_ONGRID_2D:
    case PRINT_ONGRID_3D:
    case PRINT_ONGRID_PARAM:
      Pos_PrintOnGrid(NCPQ_P, CPQ_P, NonCumulativeFirst, DefineQuantity_P0,
                      QuantityStorage_P0, PostSubOperation_P);
      break;
    case PRINT_WITHARGUMENT:
      Pos_PrintWithArgument(NCPQ_P, CPQ_P, NonCumulativeFirst,
                            DefineQuantity_P0, QuantityStorage_P0,
                            PostSubOperation_P);
      break;
    default: Message::Error("Unknown Operation type for Print"); break;
    }
    break;

  case POP_EXPRESSION: Pos_PrintExpression(PostSubOperation_P); break;

  case POP_GROUP: Pos_PrintGroup(PostSubOperation_P); break;

  default: Message::Error("Unknown PostSubOperation type"); break;
  }

  for(i = 0; i < List_Nbr(QuantityStorage_L); i++)
    QuantityStorage_Free(
      (struct QuantityStorage *)List_Pointer(QuantityStorage_L, i));
  List_Delete(QuantityStorage_L);
}

/* ------------------------------------------------------------------------ */
/*  P o s _ I n i t T i m e S t e p s                                       */
/* ------------------------------------------------------------------------ */

int Pos_InitTimeSteps(struct PostSubOperation *PostSubOperation_P)
{
  int iTime, NbTimeStep;
  double TOL = 1.e-15;

  // last time step only
  if(PostSubOperation_P->LastTimeStepOnly ||
     PostSubOperation_P->AppendTimeStepToFileName) {
    iTime = List_Nbr(Current.DofData->Solutions) - 1;
    List_Reset(PostSubOperation_P->TimeStep_L);
    List_Add(PostSubOperation_P->TimeStep_L, &iTime);
    return 1;
  }

  // specific time values or time interval
  if(PostSubOperation_P->TimeInterval_Flag ||
     List_Nbr(PostSubOperation_P->TimeValue_L) ||
     List_Nbr(PostSubOperation_P->TimeImagValue_L)) {
    List_Reset(PostSubOperation_P->TimeStep_L);
    for(int i = 0; i < List_Nbr(Current.DofData->Solutions); i++) {
      Solution *s =
        (struct Solution *)List_Pointer(Current.DofData->Solutions, i);
      int step = s->TimeStep;
      double time = s->Time, timeImag = s->TimeImag;
      if(PostSubOperation_P->TimeInterval_Flag) {
        if((time >= PostSubOperation_P->TimeInterval[0] - TOL) &&
           (time <= PostSubOperation_P->TimeInterval[1] + TOL)) {
          List_Insert(PostSubOperation_P->TimeStep_L, &step, fcmp_int);
        }
      }
      else {
        for(int j = 0; j < List_Nbr(PostSubOperation_P->TimeValue_L); j++) {
          double t;
          List_Read(PostSubOperation_P->TimeValue_L, j, &t);
          if(fabs(t - time) < TOL) {
            List_Insert(PostSubOperation_P->TimeStep_L, &step, fcmp_int);
          }
        }
        for(int j = 0; j < List_Nbr(PostSubOperation_P->TimeImagValue_L); j++) {
          double t;
          List_Read(PostSubOperation_P->TimeImagValue_L, j, &t);
          if(fabs(t - timeImag) < TOL)
            List_Insert(PostSubOperation_P->TimeStep_L, &step, fcmp_int);
        }
      }
    }
    NbTimeStep = List_Nbr(PostSubOperation_P->TimeStep_L);
    if(NbTimeStep) return NbTimeStep;
  }

  // specific time steps
  NbTimeStep = List_Nbr(PostSubOperation_P->TimeStep_L);

  if(!NbTimeStep || !PostSubOperation_P->FrozenTimeStepList) {
    NbTimeStep = List_Nbr(Current.DofData->Solutions);
    List_Reset(PostSubOperation_P->TimeStep_L);
    for(iTime = 0; iTime < NbTimeStep; iTime++)
      List_Add(PostSubOperation_P->TimeStep_L, &iTime);
  }

  return NbTimeStep;
}

/* ------------------------------------------------------------------------ */
/*  P o s _ I n i t A l l S o l u t i o n s                                 */
/* ------------------------------------------------------------------------ */

void Pos_InitAllSolutions(List_T *TimeStep_L, int Index_TimeStep)
{
  int TimeStepIndex, k, Num_Solution;

  List_Read(TimeStep_L, Index_TimeStep, &TimeStepIndex);

  for(k = 0; k < Current.NbrSystem; k++)
    if((Num_Solution =
          std::min(List_Nbr((Current.DofData_P0 + k)->Solutions) - 1,
                   TimeStepIndex)) >= 0)
      (Current.DofData_P0 + k)->CurrentSolution =
        (struct Solution *)List_Pointer((Current.DofData_P0 + k)->Solutions,
                                        Num_Solution);

  if(TimeStepIndex >= 0 &&
     TimeStepIndex < List_Nbr(Current.DofData->Solutions)) {
    Solution *Solution_P = ((struct Solution *)List_Pointer(
      Current.DofData->Solutions, TimeStepIndex));
    Current.TimeStep = Solution_P->TimeStep;
    Current.Time = Solution_P->Time;
    Current.TimeImag = Solution_P->TimeImag;
  }
  else { // Warning: this can be wrong
    Current.TimeStep = TimeStepIndex;
    if(Current.DofData->CurrentSolution) {
      Current.Time = Current.DofData->CurrentSolution->Time;
      Current.TimeImag = Current.DofData->CurrentSolution->TimeImag;
    }
  }
}

/* ------------------------------------------------------------------------ */
/*  P o s _ R e s a m p l e T i m e                                         */
/* ------------------------------------------------------------------------ */

#if !defined(HAVE_GSL)

void Pos_ResampleTime(struct PostOperation *PostOperation_P)
{
  Message::Error("ResampleTime requires the GSL");
}

#else

void Pos_ResampleTime(struct PostOperation *PostOperation_P)
{
  double ResampleTimeStart, ResampleTimeStop, ResampleTimeStep;
  double OriginalStopTime, *OriginalTime_P, *OriginalValueR_P,
    *OriginalValueI_P;
  double InterpValueRe, InterpValueIm;
  int OriginalNbrOfSolutions, NewNbrOfSolutions, xLength;
  Solution *Solution_P, Solution_S;
  List_T *NewSolutions_L;

  ResampleTimeStart = PostOperation_P->ResampleTimeStart;
  ResampleTimeStop = PostOperation_P->ResampleTimeStop;
  ResampleTimeStep = PostOperation_P->ResampleTimeStep;
  OriginalNbrOfSolutions = List_Nbr(Current.DofData->Solutions);

  OriginalTime_P = (double *)Malloc(OriginalNbrOfSolutions * sizeof(double));
  OriginalValueR_P = (double *)Malloc(OriginalNbrOfSolutions * sizeof(double));
  if(gSCALAR_SIZE == 2)
    OriginalValueI_P =
      (double *)Malloc(OriginalNbrOfSolutions * sizeof(double));
  else
    OriginalValueI_P = NULL;

  Solution_P = (struct Solution *)List_Pointer(Current.DofData->Solutions,
                                               OriginalNbrOfSolutions - 1);
  OriginalStopTime = Solution_P->Time;
  ResampleTimeStop =
    (OriginalStopTime < ResampleTimeStop) ? OriginalStopTime : ResampleTimeStop;
  for(int i = 0; i < OriginalNbrOfSolutions; i++) {
    Solution_P = (struct Solution *)List_Pointer(Current.DofData->Solutions, i);
    if(!Solution_P->SolutionExist) Message::Error("Empty solution(s) found");
    OriginalTime_P[i] = Solution_P->Time;
  }

  LinAlg_GetVectorSize(&Solution_P->x, &xLength);

  NewNbrOfSolutions =
    floor((ResampleTimeStop - ResampleTimeStart) / ResampleTimeStep) + 1;
  if(NewNbrOfSolutions < 1)
    Message::Error(
      "Invalid ResampleTime settings - t_start: %.6g  t_stop: %.6g  "
      "t_sample: %.6g",
      ResampleTimeStart, ResampleTimeStop, ResampleTimeStep);
  NewSolutions_L = List_Create(NewNbrOfSolutions, 1, sizeof(Solution));
  for(int i = 0; i < NewNbrOfSolutions; i++) {
    // Create new Solutions list
    Solution_S.TimeStep = i;
    Solution_S.Time = ResampleTimeStart + i * ResampleTimeStep;
    Solution_S.TimeImag = 0.0;
    Solution_S.SolutionExist = 1;
    LinAlg_CreateVector(&Solution_S.x, &Current.DofData->Solver, xLength,
                        true); // sequential!
    List_Add(NewSolutions_L, &Solution_S);
  }

  for(int i = 0; i < xLength; i++) {
    if(gSCALAR_SIZE == 1) {
      for(int j = 0; j < OriginalNbrOfSolutions; j++) {
        Solution_P =
          (struct Solution *)List_Pointer(Current.DofData->Solutions, j);
        LinAlg_GetDoubleInVector(&OriginalValueR_P[j], &Solution_P->x, i);
      }
      gsl_interp_accel *acc = gsl_interp_accel_alloc();
      gsl_spline *spline =
        gsl_spline_alloc(gsl_interp_cspline, OriginalNbrOfSolutions);
      gsl_spline_init(spline, OriginalTime_P, OriginalValueR_P,
                      OriginalNbrOfSolutions);

      for(int j = 0; j < NewNbrOfSolutions; j++) {
        Solution_P = (struct Solution *)List_Pointer(NewSolutions_L, j);
        InterpValueRe = gsl_spline_eval(spline, Solution_P->Time, acc);
        LinAlg_SetDoubleInVector(InterpValueRe, &Solution_P->x, i);
      }

      gsl_spline_free(spline);
      gsl_interp_accel_free(acc);
    }
    if(gSCALAR_SIZE == 2) {
      for(int j = 0; j < OriginalNbrOfSolutions; j++) {
        Solution_P =
          (struct Solution *)List_Pointer(Current.DofData->Solutions, j);
        LinAlg_GetComplexInVector(&OriginalValueR_P[j], &OriginalValueI_P[j],
                                  &Solution_P->x, i, -1);
      }
      gsl_interp_accel *accRe = gsl_interp_accel_alloc();
      gsl_interp_accel *accIm = gsl_interp_accel_alloc();
      gsl_spline *splineRe =
        gsl_spline_alloc(gsl_interp_cspline, OriginalNbrOfSolutions);
      gsl_spline *splineIm =
        gsl_spline_alloc(gsl_interp_cspline, OriginalNbrOfSolutions);
      gsl_spline_init(splineRe, OriginalTime_P, OriginalValueR_P,
                      OriginalNbrOfSolutions);
      gsl_spline_init(splineIm, OriginalTime_P, OriginalValueI_P,
                      OriginalNbrOfSolutions);

      for(int j = 0; j < NewNbrOfSolutions; j++) {
        Solution_P = (struct Solution *)List_Pointer(NewSolutions_L, j);
        InterpValueRe = gsl_spline_eval(splineRe, Solution_P->Time, accRe);
        InterpValueIm = gsl_spline_eval(splineIm, Solution_P->Time, accIm);
        LinAlg_SetComplexInVector(InterpValueRe, InterpValueIm, &Solution_P->x,
                                  i, -1);
      }

      gsl_spline_free(splineRe);
      gsl_spline_free(splineIm);
      gsl_interp_accel_free(accRe);
      gsl_interp_accel_free(accIm);
    }
  }
  LinAlg_AssembleVector(&Solution_P->x);
  Current.DofData->Solutions = NewSolutions_L;
  Current.DofData->CurrentSolution = (struct Solution *)List_Pointer(
    NewSolutions_L, List_Nbr(NewSolutions_L) - 1);
  for(int j = 0; j < NewNbrOfSolutions; j++) {
    Solution_P = (struct Solution *)List_Pointer(Current.DofData->Solutions, j);
    // gathering appropriate DofData and Time values for each solution, 
    // before calling Get_TimeFunctionValues which requires
    // these quantities to be set correctly, see e.g. SolvingAnalyse.cpp
    Current.DofData->CurrentSolution = Solution_P;
    Current.Time = Solution_P->Time;
    Current.TimeImag = Solution_P->TimeImag;
    Solution_P->TimeFunctionValues = Get_TimeFunctionValues(Current.DofData);
  }
  Current.DofData->CurrentSolution = (struct Solution *)List_Pointer(
    NewSolutions_L, List_Nbr(NewSolutions_L) - 1);
  Current.Time = Current.DofData->CurrentSolution->Time;
  Current.TimeImag = Current.DofData->CurrentSolution->TimeImag;

  Free(OriginalTime_P);
  Free(OriginalValueR_P);
  Free(OriginalValueI_P);
}
#endif

/* ------------------------------------------------------------------------ */
/*  P o s _ F o r m u l a t i o n                                           */
/* ------------------------------------------------------------------------ */

// With rank-local Dofs the quantities on regions are integrated by all the
// ranks, each one on the elements of its mesh partition, and the Prints at
// given points (OnPoint, OnLine, OnPlane, OnGrid) are evaluated by all the
// ranks, each one at the points that are in its mesh partition. A mesh-based
// Gmsh view of a single local quantity is also evaluated by all the ranks, each
// one on the elements of its mesh partition, and written by all of them in the
// file (with or without rank-local Dofs).
bool Pos_IsParallelView(struct Formulation *Formulation_P,
                        struct PostSubOperation *PostSubOperation_P)
{
  return Pos_IsLocalPrint(PostSubOperation_P) &&
         Format_CanGmshParallel(PostSubOperation_P) &&
         Formulation_P->Type == FEMEQUATION;
}

// The other Prints on the mesh are evaluated by all the ranks and written by
// the first rank (see Pos_IsGathered), or stored in a field by each rank for
// its partition (see Pos_IsStoredByPartition), or, for the few that need the
// elements of several partitions at once or store other results, by the first
// rank alone, which needs the Dofs of all the ranks for that: the others have
// nothing to do. (A SingleProcess Print is done by a single rank, with all the
// Dofs, see Treatment_PostOperation.)
bool Pos_IsOnFirstRankOnly(struct Formulation *Formulation_P,
                           struct PostSubOperation *PostSubOperation_P)
{
  if(!Dof_UseLocalDofs() || PostSubOperation_P->Type != POP_PRINT) return false;
  switch(PostSubOperation_P->SubType) {
  case PRINT_ONREGION:
  case PRINT_ONGRID_0D:
  case PRINT_ONGRID_1D:
  case PRINT_ONGRID_2D:
  case PRINT_ONGRID_3D:
  case PRINT_ONGRID_PARAM: return false;
  default:
    return !Pos_IsParallelView(Formulation_P, PostSubOperation_P) &&
           !Pos_IsGathered(PostSubOperation_P) &&
           !Pos_IsStoredByPartition(PostSubOperation_P);
  }
}

// The order of the elements on which a Print with Order exports its field
// (ExportOrder): the one that is given or, with Auto, the highest order of the
// basis functions of the quantities of the Print and of the elements of its
// region. The field is then evaluated at the nodes of the Lagrange elements of
// that order, which are written as the mesh of the view: this is only possible
// in a mesh-based Gmsh view of a quantity without cumulative part. The other
// Prints on the elements of a region divide the elements instead (Depth), so
// that there are as many intervals along an edge.
static void Pos_SetExportOrder(struct Formulation *Formulation_P,
                               struct PostProcessing *PostProcessing_P,
                               struct PostSubOperation *PSO_P)
{
  PSO_P->ExportOrder = 0;
  if(!PSO_P->RequestedExportOrder || PSO_P->Type != POP_PRINT ||
     PSO_P->SubType != PRINT_ONELEMENTSOF || PSO_P->Depth != 1 ||
     Formulation_P->Type != FEMEQUATION)
    return;
  int order = PSO_P->RequestedExportOrder;
  if(order < 0) {
    // the types of the elements of the region, and their highest order
    struct Group *Group_P = (struct Group *)List_Pointer(
      Problem_S.Group, PSO_P->Case.OnRegion.RegionIndex);
    std::set<int> types;
    for(int i = 0; i < Geo_GetNbrGeoElements(); i++) {
      struct Geo_Element *GE = Geo_GetGeoElement(i);
      if(Group_P->Type == ELEMENTLIST ||
         List_Search(Group_P->InitialList, &GE->Region, fcmp_int))
        types.insert(GE->Type);
    }
    order = 1;
    for(int type : types) {
      bool simplex;
      order = std::max(order, Get_GeometricOrder(type, &simplex));
    }
    // the highest order of the basis functions of the quantities on these
    // elements
    for(int k = 0; k < 2; k++) {
      if(PSO_P->PostQuantityIndex[k] < 0) continue;
      struct PostQuantity *PQ = (struct PostQuantity *)List_Pointer(
        PostProcessing_P->PostQuantity, PSO_P->PostQuantityIndex[k]);
      for(int i = 0; i < List_Nbr(PQ->PostQuantityTerm); i++) {
        struct PostQuantityTerm *T =
          (struct PostQuantityTerm *)List_Pointer(PQ->PostQuantityTerm, i);
        for(int j = 0; j < T->NbrQuantityIndex; j++) {
          struct DefineQuantity *DQ = (struct DefineQuantity *)List_Pointer(
            Formulation_P->DefineQuantity, T->QuantityIndexTable[j]);
          if(DQ->Type != LOCALQUANTITY || DQ->FunctionSpaceIndex < 0) continue;
          struct FunctionSpace *FS = (struct FunctionSpace *)List_Pointer(
            Problem_S.FunctionSpace, DQ->FunctionSpaceIndex);
          for(int l = 0; l < List_Nbr(FS->BasisFunction); l++) {
            struct BasisFunction *BF =
              (struct BasisFunction *)List_Pointer(FS->BasisFunction, l);
            for(int type : types) {
              if(!(BF->ElementType & type)) continue;
              // (the order of a Legendre function depends on the element)
              double o =
                BF_GetLegendreOrder(BF->Function, type, BF->EntityFilter);
              if(o < 0.) {
                if(BF_IsLegendre(BF->Function)) continue;
                o = BF->Order;
              }
              // (the orders of the incomplete polynomials are half integers)
              order = std::max(order, (int)ceil(o - 1.e-6));
            }
          }
        }
      }
    }
#if defined(HAVE_MPI)
    // (a view written by all the ranks: each one has the elements of its
    // partition)
    if(Pos_IsParallelView(Formulation_P, PSO_P))
      MPI_Allreduce(MPI_IN_PLACE, &order, 1, MPI_INT, MPI_MAX, MPI_COMM_WORLD);
#endif
    order = std::min(order, 9);
  }
#if defined(HAVE_GMSH)
  if(PSO_P->Format == FORMAT_GMSH && Format_GmshMeshBased(PSO_P) &&
     PSO_P->StoreInMeshBasedField < 0 && !PSO_P->NoMesh &&
     !PSO_P->Smoothing && !PSO_P->Adapt && !PSO_P->Sort &&
     PSO_P->PostQuantityIndex[0] >= 0 && PSO_P->PostQuantitySupport[0] < 0 &&
     PSO_P->PostQuantityIndex[1] < 0 && !Pos_StoresMinMax(PSO_P)) {
    PSO_P->ExportOrder = order;
    return;
  }
#endif
  // (2^(Depth - 1) intervals along an edge)
  for(int n = 1; n < order; n *= 2) PSO_P->Depth++;
  Message::Info("Print with Order %d done with Depth %d (the Lagrange "
                "elements are only available in mesh-based Gmsh views)",
                order, PSO_P->Depth);
}

void Pos_Formulation(struct Formulation *Formulation_P,
                     struct PostProcessing *PostProcessing_P,
                     struct PostSubOperation *PostSubOperation_P)
{
  struct PostQuantity *NCPQ_P = NULL, *CPQ_P = NULL;
  double Pulsation;
  int i, NonCumulativeFirst = 0;

  if(PostSubOperation_P->Type == POP_MERGE) {
    Message::SendMergeFileRequest(
      Fix_RelativePath(PostSubOperation_P->FileOut, Name_Path));
    return;
  }

  if(PostSubOperation_P->Type == POP_DELETEFILE) {
    std::string name = Fix_RelativePath(PostSubOperation_P->FileOut, Name_Path);
    Message::Info("DeleteFile[%s]", name.c_str());
    RemoveFile(name);
    return;
  }

  if(PostSubOperation_P->Type == POP_CREATEDIR) {
    std::string name = Fix_RelativePath(PostSubOperation_P->FileOut, Name_Path);
    Message::Info("CreateDir[%s]", name.c_str());
    CreateDirs(name);
    return;
  }

  // a field stored by each rank for its partition, with a file: the field is
  // stored first (without the file), then the file is written as a gathered
  // Print (without storing the field), as without MPI
  if(Pos_IsStoredByPartition(PostSubOperation_P) &&
     PostSubOperation_P->FileOut && Pos_GetStoreFields()) {
    struct PostSubOperation field = *PostSubOperation_P;
    field.FileOut = NULL;
    Pos_Formulation(Formulation_P, PostProcessing_P, &field);
    Pos_SetStoreFields(false);
    Pos_Formulation(Formulation_P, PostProcessing_P, PostSubOperation_P);
    Pos_SetStoreFields(true);
    return;
  }

  Pos_SetExportOrder(Formulation_P, PostProcessing_P, PostSubOperation_P);

  bool parallelView = Pos_IsParallelView(Formulation_P, PostSubOperation_P);
  Format_SetGmshParallel(parallelView);
  bool rootOnly = Pos_IsOnFirstRankOnly(Formulation_P, PostSubOperation_P);
  if(rootOnly && !Dof_GetAllDofsOnFirstRank()) {
    Message::Error("This Print needs all the Dofs on the first rank (use "
                   "-all-dofs)");
    return;
  }

  if(PostSubOperation_P->FileOut) {
    strcpy(PostFileName,
           Fix_RelativePath(PostSubOperation_P->FileOut, Name_Path).c_str());

    if(PostSubOperation_P->AppendExpressionToFileName >= 0) {
      struct Value Value;
      Get_ValueOfExpressionByIndex(
        PostSubOperation_P->AppendExpressionToFileName, NULL, 0., 0., 0.,
        &Value);
      char AddExt[100];
      if(PostSubOperation_P->AppendExpressionFormat)
        sprintf(AddExt, PostSubOperation_P->AppendExpressionFormat,
                Value.Val[0]);
      else
        sprintf(AddExt, "%.16g", Value.Val[0]);
      strcat(PostFileName, AddExt);
    }

    if(PostSubOperation_P->AppendTimeStepToFileName) {
      char AddExt[100];
      sprintf(AddExt, "_%03d",
              (PostSubOperation_P->OverrideTimeStepValue >= 0) ?
                PostSubOperation_P->OverrideTimeStepValue :
                (int)Current.TimeStep);
      strcat(PostFileName, AddExt);
    }

    if(PostSubOperation_P->AppendStringToFileName) {
      strcat(PostFileName, PostSubOperation_P->AppendStringToFileName);
    }

    if(!strlen(PostFileName) ||
       (Message::GetIsCommWorld() && Message::GetCommRank() &&
        (!PostSubOperation_P->SingleProcess || Dof_UseLocalDofs())) ||
       Pos_GetGatherPhase() == POS_EVALUATE) {
      // in parallel (SetCommWorld) only the first rank writes to the file,
      // unless the sub-operation is done by a single rank (SingleProcess); a
      // view computed by all the ranks is written by Format_PostFooter (see
      // Format_CanGmshParallel), and a Print evaluated now and written later
      // opens its file then
      PostStream = NULL;
    }
    else if(!PostSubOperation_P->CatFile) {
      if((PostStream = FOpen(PostFileName, Flag_BIN ? "wb" : "w")))
        Message::Direct(4, "          > '%s'", PostFileName);
      else {
        Message::Error("Unable to open file '%s'", PostFileName);
        PostStream = stdout;
      }
    }
    else {
      if((PostStream = FOpen(
            PostFileName,
            Flag_BIN ?
              (PostSubOperation_P->Format == FORMAT_NXUNV ? "r+b" : "ab") :
              "a")))
        Message::Direct(4, "          >> '%s'", PostFileName);
      else {
        Message::Error("Unable to open file '%s'", PostFileName);
        PostStream = stdout;
      }
    }
  }
  else {
    PostStream = stdout;
  }

  if(PostSubOperation_P->StoreInField >= 0 &&
     PostSubOperation_P->Format != FORMAT_GMSH)
    Message::Warning("StoreInField only available with Gmsh output format");

  if(PostSubOperation_P->StoreInMeshBasedField >= 0) {
    if(PostSubOperation_P->SubType != PRINT_ONELEMENTSOF ||
       PostSubOperation_P->Depth != 1)
      Message::Error(
        "StoreInMeshBasedField not compatible with selected options");
  }

  if(PostStream && PostSubOperation_P->CatFile == 2)
    fprintf(PostStream, "\n\n");
  /*  two blanks lines for -index in gnuplot  */

  Format_PostFormat(PostSubOperation_P);

  // (with the deprecated syntax that combines two quantities, one of them
  // integrated over a support (cumulative), NonCumulativeFirst tells whether
  // the other one is the first operand)
  if(PostSubOperation_P->PostQuantityIndex[0] >= 0) {
    if(PostSubOperation_P->PostQuantitySupport[0] < 0) { /* Noncumulative */
      NCPQ_P = (struct PostQuantity *)List_Pointer(
        PostProcessing_P->PostQuantity,
        PostSubOperation_P->PostQuantityIndex[0]);
      CPQ_P = (PostSubOperation_P->PostQuantityIndex[1] >= 0) ?
                (struct PostQuantity *)List_Pointer(
                  PostProcessing_P->PostQuantity,
                  PostSubOperation_P->PostQuantityIndex[1]) :
                NULL;
      NonCumulativeFirst = 1;
    }
    else {
      CPQ_P = (struct PostQuantity *)List_Pointer(
        PostProcessing_P->PostQuantity,
        PostSubOperation_P->PostQuantityIndex[0]);
      NCPQ_P = (PostSubOperation_P->PostQuantityIndex[1] >= 0) ?
                 (struct PostQuantity *)List_Pointer(
                   PostProcessing_P->PostQuantity,
                   PostSubOperation_P->PostQuantityIndex[1]) :
                 NULL;
      NonCumulativeFirst = 0;
    }
  }

  if(List_Nbr(PostSubOperation_P->Frequency_L)) {
    if(List_Nbr(PostSubOperation_P->Frequency_L) >
       List_Nbr(Current.DofData->Pulsation))
      Message::Error("Too many frequencies specified in PostOperation");
    else {
      for(i = 0; i < List_Nbr(PostSubOperation_P->Frequency_L); i++) {
        Pulsation =
          *((double *)List_Pointer(PostSubOperation_P->Frequency_L, i)) *
          TWO_PI;
        List_Write(Current.DofData->Pulsation, i, &Pulsation);
      }
    }
  }

  if(Dof_UseLocalDofs() && PostSubOperation_P->Type == POP_PRINT &&
     PostSubOperation_P->SubType != PRINT_ONREGION &&
     !Pos_IsStoredByPartition(PostSubOperation_P) &&
     (PostSubOperation_P->StoreInField >= 0 ||
      PostSubOperation_P->StoreInMeshBasedField >= 0 ||
      (PostSubOperation_P->SubType != PRINT_ONGRID_0D &&
       (PostSubOperation_P->StoreInRegister >= 0 ||
        PostSubOperation_P->StoreInVariable))))
    Message::Error("Rank-local Dofs (use -all-dofs) do not handle stored Print other than "
                   "OnRegion or OnPoint yet");
  Dof_SetPostOnRootOnly(rootOnly);

  {
    // the messages of the evaluation are only reached by rank 0
    MessageLocalCpu localCpu(rootOnly);

    if(rootOnly && Message::GetCommRank()) {
      // nothing to evaluate
    }
    else switch(Formulation_P->Type) {
    case FEMEQUATION:
      Pos_FemFormulation(Formulation_P, NCPQ_P, CPQ_P, NonCumulativeFirst,
                         PostSubOperation_P);
      break;

    case GLOBALEQUATION: break;

    default:
      Message::Error("Unknown Type for Formulation (%s)", Formulation_P->Name);
      break;
    }
  }

  if(PostStream && PostSubOperation_P->FileOut) {
    fclose(PostStream);

    if(PostSubOperation_P->SendToServer == NULL ||
       strcmp(PostSubOperation_P->SendToServer, "No")) {
      if(PostSubOperation_P->Format == FORMAT_GMSH_PARSED ||
         PostSubOperation_P->Format == FORMAT_GMSH) {
        // send merge request
        Message::SendMergeFileRequest(PostFileName);
      }
      // Add link to file
      Message::AddOnelabStringChoice(Message::GetOnelabClientName() +
                                       "/{Output files",
                                     "file", PostFileName, true, true);
    }

    /* NewCoordinates print option: write a new mesh */
    if(PostSubOperation_P->NewCoordinates) {
#if defined(HAVE_GMSH)

      GmshMergeFile(std::string(PostFileName));
      int iview = PView::list.size() - 1;
      PViewData *data = PView::list[iview]->getData();

      GModel *m = new GModel();
      m->readMSH(std::string(Current.GeoData->Name));

      std::vector<GEntity *> entities;
      m->getEntities(entities);
      std::map<MVertex *, std::vector<double>, MVertexPtrLessThan> newcoords;
      for(unsigned int i = 0; i < entities.size(); i++) {
        for(unsigned int j = 0; j < entities[i]->mesh_vertices.size(); j++) {
          MVertex *v = entities[i]->mesh_vertices[j];
          std::vector<double> xyz(3);
          if(!data->searchVector(v->x(), v->y(), v->z(), &xyz[0]))
            Message::Error(
              "Did not find new coordinate Vector at point (%g,%g,%g) "
              "from file %s",
              v->x(), v->y(), v->z(), PostFileName);
          newcoords[v] = xyz;
        }
      }

      for(std::map<MVertex *, std::vector<double>, MVertexPtrLessThan>::iterator
            it = newcoords.begin();
          it != newcoords.end(); it++) {
        it->first->x() = it->second[0];
        it->first->y() = it->second[1];
        it->first->z() = it->second[2];
      }

      char NewCoordsFileName[256];
      strcpy(NewCoordsFileName,
             Fix_RelativePath(PostSubOperation_P->NewCoordinatesFile, Name_Path)
               .c_str());
      m->writeMSH(NewCoordsFileName);
      Message::Info("Wrote new coordinates in file %s", NewCoordsFileName);
      delete m;
      delete PView::list[iview];
      PView::list.pop_back();

#else
      Message::Error(
        "You need to compile GetDP with Gmsh support to use 'NewCoordinates'");
#endif
    }
  }
}
