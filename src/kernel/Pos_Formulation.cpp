// GetDP - Copyright (C) 1997-2027 P. Dular and C. Geuzaine, University of Liège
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
#include "Cal_IntegralQuantity.h"
#include "Pos_Print.h"
#include "Pos_Parallel.h"
#include "Pos_Format.h"
#include "Pos_Formulation.h"
#include "ListUtils.h"
#include "Message.h"
#include "OS.h"
#if defined(HAVE_GMSH)
#include <gmsh/GmshGlobal.h>
#include <gmsh/MVertex.h>
#include <gmsh/GModel.h>
#include <gmsh/PView.h>
#include <gmsh/PViewData.h>
#include <gmsh/PViewDataGModel.h>
#include <gmsh/MElement.h>
#endif
#include "MallocUtils.h"
#if defined(HAVE_MPI)
#include <mpi.h>
#endif
#include "SolvingAnalyse.h"
#include "SolvingOperations.h"
#if defined(HAVE_GSL)
#include <gsl/gsl_errno.h>
#include <gsl/gsl_spline.h>
#endif


void Pos_FemFormulation(struct Formulation *Formulation_P,
                        struct PostQuantity *PQ_P,
                        struct PostSubOperation *PostSubOperation_P)
{
  struct Element Element;
  struct DefineQuantity *DefineQuantity_P0;
  struct QuantityStorage *QuantityStorage_P0, QuantityStorage;

  List_T *QuantityStorage_L;
  int i;

  Get_InitDofOfElement(&Element);
  // (what is kept for the integral quantities: in this operation only)
  IntegralQuantitiesScope integralQuantities;

  DefineQuantity_P0 =
    (struct DefineQuantity *)List_Pointer(Formulation_P->DefineQuantity, 0);
  QuantityStorage_L = List_Create(List_Nbr(Formulation_P->DefineQuantity), 1,
                                  sizeof(struct QuantityStorage));

  for(i = 0; i < List_Nbr(Formulation_P->DefineQuantity); i++) {
    QuantityStorage.DefineQuantity = DefineQuantity_P0 + i;

    if(QuantityStorage.DefineQuantity->Type == INTEGRALQUANTITY &&
       QuantityStorage.DefineQuantity->IntegralQuantity.DefineQuantityIndexDof <
         0) {
      QuantityStorage.TypeQuantity = VECTOR; // (unknown at this point)
    }
    else {
      QuantityStorage.TypeQuantity =
        ((struct FunctionSpace *)List_Pointer(
           Problem_S.FunctionSpace,
           (DefineQuantity_P0 + i)->FunctionSpaceIndex))
          ->Type;
    }

    QuantityStorage.BasisFunctionsFor = 0;
    List_Add(QuantityStorage_L, &QuantityStorage);
  }

  QuantityStorage_P0 =
    (struct QuantityStorage *)List_Pointer(QuantityStorage_L, 0);

  switch(PostSubOperation_P->Type) {
  case POP_PRINT:
    switch(PostSubOperation_P->SubType) {
    case PRINT_ONREGION:
      Pos_PrintOnRegion(PQ_P, DefineQuantity_P0, QuantityStorage_P0,
                        PostSubOperation_P);
      break;
    case PRINT_ONELEMENTSOF:
    case PRINT_ONGRID:
      // (a table of one row per element: not with pieces of elements, which
      // have the number of their element)
      if(PostSubOperation_P->Format == FORMAT_ELEMENT_TABLE &&
         (PostSubOperation_P->Depth > 1 ||
          PostSubOperation_P->DecomposeInSimplex || PostSubOperation_P->Gauss)) {
        Message::Error("Format ElementTable cannot be used with Depth > 1, "
                       "DecomposeInSimplex or AtGaussPoints");
        break;
      }
      Pos_PrintOnElementsOf(PQ_P, DefineQuantity_P0, QuantityStorage_P0,
                            PostSubOperation_P);
      break;
    case PRINT_ONSECTION_2D:
      Pos_PrintOnSection(PQ_P, DefineQuantity_P0, QuantityStorage_P0,
                         PostSubOperation_P);
      break;
    case PRINT_ONGRID_0D:
    case PRINT_ONGRID_1D:
    case PRINT_ONGRID_2D:
    case PRINT_ONGRID_3D:
    case PRINT_ONGRID_PARAM:
      Pos_PrintOnGrid(PQ_P, DefineQuantity_P0, QuantityStorage_P0,
                      PostSubOperation_P);
      break;
    case PRINT_WITHARGUMENT:
      Pos_PrintWithArgument(PQ_P, DefineQuantity_P0, QuantityStorage_P0,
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

// Selects the solutions to print: TimeStep_L is the list of their positions in
// the list of solutions of the system (from 0), which are not their time steps
// if some steps are not stored. Returns their number (none if no solution has
// one of the values asked with TimeValue, TimeImagValue or TimeInterval).
int Pos_InitTimeSteps(struct PostSubOperation *PostSubOperation_P)
{
  int iTime, NbTimeStep;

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
      double time = Pos_StepValue(s), timeImag = Pos_StepValue(s, true);
      if(PostSubOperation_P->TimeInterval_Flag) {
        double t0 = PostSubOperation_P->TimeInterval[0];
        double t1 = PostSubOperation_P->TimeInterval[1];
        if(time >= t0 - Pos_TimeTolerance(t0) &&
           time <= t1 + Pos_TimeTolerance(t1)) {
          List_Insert(PostSubOperation_P->TimeStep_L, &i, fcmp_int);
        }
      }
      else {
        for(int j = 0; j < List_Nbr(PostSubOperation_P->TimeValue_L); j++) {
          double t;
          List_Read(PostSubOperation_P->TimeValue_L, j, &t);
          if(fabs(t - time) < Pos_TimeTolerance(t)) {
            List_Insert(PostSubOperation_P->TimeStep_L, &i, fcmp_int);
          }
        }
        for(int j = 0; j < List_Nbr(PostSubOperation_P->TimeImagValue_L); j++) {
          double t;
          List_Read(PostSubOperation_P->TimeImagValue_L, j, &t);
          if(fabs(t - timeImag) < Pos_TimeTolerance(t))
            List_Insert(PostSubOperation_P->TimeStep_L, &i, fcmp_int);
        }
      }
    }
    return List_Nbr(PostSubOperation_P->TimeStep_L);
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

static int Pos_TimeStepIndex = -1;
int Pos_GetTimeStepIndex() { return Pos_TimeStepIndex; }

// The position, in the solutions of a system, of the solution to use with that
// of the post-processed system at the position given: the same position if both
// solutions have the same time step (or the last one if there are less
// solutions, e.g. for a static system); otherwise (a system that is not solved
// at each time step, or that has no initial solution) the solution of the same
// time step, or the last one before it
static int Pos_SolutionOfSystem(struct DofData *DofData_P, int position)
{
  const int n = List_Nbr(DofData_P->Solutions);
  const int same = std::min(n - 1, position);
  if(same < 0 || DofData_P == Current.DofData || position < 0 ||
     position >= List_Nbr(Current.DofData->Solutions))
    return same;
  auto solution = [](struct DofData *D, int i) {
    return (struct Solution *)List_Pointer(D->Solutions, i);
  };
  const int step = solution(Current.DofData, position)->TimeStep;
  // (the solutions are in increasing time steps: walk from the same position)
  int i = same;
  while(i > 0 && solution(DofData_P, i)->TimeStep > step) i--;
  while(i + 1 < n && solution(DofData_P, i + 1)->TimeStep <= step) i++;
  if(solution(DofData_P, i)->TimeStep > step ||
     !solution(DofData_P, i)->SolutionExist)
    return same;
  return i;
}

void Pos_InitAllSolutions(List_T *TimeStep_L, int Index_TimeStep)
{
  int TimeStepIndex, k, Num_Solution;
  Pos_TimeStepIndex = Index_TimeStep;

  List_Read(TimeStep_L, Index_TimeStep, &TimeStepIndex);

  // (each system gets the pulsations of its solution)
  for(k = 0; k < Current.NbrSystem; k++)
    if((Num_Solution = Pos_SolutionOfSystem(Current.DofData_P0 + k,
                                            TimeStepIndex)) >= 0) {
      (Current.DofData_P0 + k)->CurrentSolution =
        (struct Solution *)List_Pointer((Current.DofData_P0 + k)->Solutions,
                                        Num_Solution);
      Dof_SetPulsationsOfCurrentSolution(Current.DofData_P0 + k);
    }

  Solution *Solution_P = NULL;
  if(TimeStepIndex >= 0 &&
     TimeStepIndex < List_Nbr(Current.DofData->Solutions)) {
    Solution_P = ((struct Solution *)List_Pointer(Current.DofData->Solutions,
                                                  TimeStepIndex));
    Current.TimeStep = Solution_P->TimeStep;
  }
  else { // Warning: this can be wrong
    Current.TimeStep = TimeStepIndex;
    Solution_P = Current.DofData->CurrentSolution;
  }
  if(Solution_P) {
    Current.Time = Solution_P->Time;
    Current.EigenvalueReal = Solution_P->EigenvalueReal;
    Current.EigenvalueImag = Solution_P->EigenvalueImag;
  }
}

// The value of a solution (by default, of the current step) in the outputs
// (the first column of the tables, the time of the steps of the views, the
// selection of the steps by TimeValue): its eigenvalue for an eigenvector, its
// time otherwise. The imaginary part (EigenvalueLegend, TimeImagValue) is that
// of the eigenvalue (0 for a solution that is not an eigenvector, except in a
// .res file of format 1.1, where it is the imaginary part of the time)
double Pos_StepValue(struct Solution *Solution_P, bool Imag)
{
  const bool step = !Solution_P;
  if(step)
    Solution_P = Current.DofData ? Current.DofData->CurrentSolution : NULL;
  if(Imag) return Solution_P ? Solution_P->EigenvalueImag : 0.;
  if(Solution_P && Solution_P->HasEigenvalue) return Solution_P->EigenvalueReal;
  return (step || !Solution_P) ? Current.Time : Solution_P->Time;
}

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
  int OriginalNbrOfSolutions, NewNbrOfSolutions;
  long long xLength;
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

  // (with a tolerance: 0.3 / 0.1 is smaller than 3)
  NewNbrOfSolutions =
    floor((ResampleTimeStop - ResampleTimeStart) / ResampleTimeStep + 1e-6) + 1;
  if(NewNbrOfSolutions < 1)
    Message::Error(
      "Invalid ResampleTime settings - t_start: %.6g  t_stop: %.6g  "
      "t_sample: %.6g",
      ResampleTimeStart, ResampleTimeStop, ResampleTimeStep);
  NewSolutions_L = List_Create(NewNbrOfSolutions, 1, sizeof(Solution));
  for(int i = 0; i < NewNbrOfSolutions; i++) {
    // Create new Solutions list
    Solution_S.TimeStep = i;
    // (not after the last time, where there is no interpolation)
    Solution_S.Time =
      std::min(ResampleTimeStart + i * ResampleTimeStep, ResampleTimeStop);
    Solution_S.SolutionExist = 1;
    LinAlg_CreateVector(&Solution_S.x, Current.DofData, xLength,
                        true); // sequential!
    List_Add(NewSolutions_L, &Solution_S);
  }

  for(long long i = 0; i < xLength; i++) {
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
    Solution_P->TimeFunctionValues = Get_TimeFunctionValues(Current.DofData);
  }
  Current.DofData->CurrentSolution = (struct Solution *)List_Pointer(
    NewSolutions_L, List_Nbr(NewSolutions_L) - 1);
  Current.Time = Current.DofData->CurrentSolution->Time;

  Free(OriginalTime_P);
  Free(OriginalValueR_P);
  Free(OriginalValueI_P);
}
#endif

// Pos_Formulation

// The order of the elements on which a Print with Order exports its field
// (ExportOrder): the one that is given or, with Auto, the highest order of the
// basis functions of the quantities of the Print and of the elements of its
// region. The field is then evaluated at the nodes of the Lagrange elements of
// that order, which are written as the mesh of the view or, with
// InterpolationScheme, given on the elements of the mesh with the shape
// functions of these Lagrange elements: this is only possible in a mesh-based
// Gmsh view of a quantity not integrated over a support. The other Prints on
// the elements of a region divide the elements instead (Depth), so that there
// are as many intervals along an edge.
static void Pos_SetExportOrder(struct Formulation *Formulation_P,
                               struct PostProcessing *PostProcessing_P,
                               struct PostSubOperation *PSO_P)
{
  PSO_P->ExportOrder = 0;
  // (an interpolation scheme without an order is of the order of the field)
  int order = PSO_P->RequestedExportOrder;
  if(!order && PSO_P->InterpolationScheme) order = -1;
  if(!order || PSO_P->Type != POP_PRINT ||
     PSO_P->SubType != PRINT_ONELEMENTSOF || PSO_P->Depth != 1 ||
     Formulation_P->Type != FEMEQUATION)
    return;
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
    if(PSO_P->PostQuantityIndex >= 0) {
      struct PostQuantity *PQ = (struct PostQuantity *)List_Pointer(
        PostProcessing_P->PostQuantity, PSO_P->PostQuantityIndex);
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
              double o = BF_GetLegendreOrder(BF, type);
              if(o < 0.) {
                if(BF->Legendre) continue;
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
    if(Pos_GetPrintMode(Formulation_P, PSO_P) == POS_MODE_ALL_RANKS_WRITE)
      MPI_Allreduce(MPI_IN_PLACE, &order, 1, MPI_INT, MPI_MAX, MPI_COMM_WORLD);
#endif
    order = std::min(order, 9);
  }
#if defined(HAVE_GMSH)
  if(PSO_P->Format == FORMAT_GMSH && Format_GmshMeshBased(PSO_P) &&
     PSO_P->StoreInMeshBasedField < 0 &&
     (!PSO_P->NoMesh || PSO_P->InterpolationScheme) && !PSO_P->Smoothing &&
     !PSO_P->Sort && PSO_P->PostQuantityIndex >= 0 &&
     PSO_P->PostQuantitySupport < 0 && !Pos_StoresMinMax(PSO_P)) {
    PSO_P->ExportOrder = order;
    return;
  }
#endif
  // (2^(Depth - 1) intervals along an edge)
  for(int n = 1; n < order; n *= 2) PSO_P->Depth++;
  Message::Info("Print with Order %d done with Depth %d (the Lagrange "
                "elements and the interpolation schemes are only available in "
                "mesh-based Gmsh views)",
                order, PSO_P->Depth);
}

// The post-operations on files (MergeFile, DeleteFile, CreateDir): returns
// whether the sub-operation is one of them. In parallel all the ranks do them,
// and wait for each other before going on: a rank late to delete a file would
// delete what the first rank has written in it since
static bool Pos_FileOperation(struct PostSubOperation *PostSubOperation_P)
{
  if(PostSubOperation_P->Type == POP_MERGE) {
    Message::SendMergeFileRequest(
      Fix_RelativePath(PostSubOperation_P->FileOut, Opt.Path.c_str()));
    return true;
  }

  if(PostSubOperation_P->Type == POP_DELETEFILE) {
    std::string name =
      Fix_RelativePath(PostSubOperation_P->FileOut, Opt.Path.c_str());
    Message::Info("DeleteFile[%s]", name.c_str());
    RemoveFile(name);
    Message::Barrier();
    return true;
  }

  if(PostSubOperation_P->Type == POP_CREATEDIR) {
    std::string name =
      Fix_RelativePath(PostSubOperation_P->FileOut, Opt.Path.c_str());
    Message::Info("CreateDir[%s]", name.c_str());
    CreateDirs(name);
    Message::Barrier();
    return true;
  }

  return false;
}

// The file of a Print (FileOut, with the expression, the time step or the
// string appended to its name): View.Stream, or NULL for a rank that does not
// write it
static void Pos_OpenFile(struct PostSubOperation *PostSubOperation_P)
{
  if(PostSubOperation_P->FileOut) {
    strcpy(
      View.FileName,
      Fix_RelativePath(PostSubOperation_P->FileOut, Opt.Path.c_str()).c_str());

    // the expression and the time step are those of the step that is printed
    // (the last one if there are several), not those left by a previous Print
    if(PostSubOperation_P->AppendExpressionToFileName >= 0 ||
       PostSubOperation_P->AppendTimeStepToFileName) {
      const int n = Pos_InitTimeSteps(PostSubOperation_P);
      if(n > 0) Pos_InitAllSolutions(PostSubOperation_P->TimeStep_L, n - 1);
    }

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
      strcat(View.FileName, AddExt);
    }

    if(PostSubOperation_P->AppendTimeStepToFileName) {
      char AddExt[100];
      sprintf(AddExt, "_%03d",
              (PostSubOperation_P->OverrideTimeStepValue >= 0) ?
                PostSubOperation_P->OverrideTimeStepValue :
                (int)Current.TimeStep);
      strcat(View.FileName, AddExt);
    }

    if(PostSubOperation_P->AppendStringToFileName) {
      strcat(View.FileName, PostSubOperation_P->AppendStringToFileName);
    }

    if(!strlen(View.FileName) ||
       (Message::GetIsCommWorld() && Message::GetCommRank() &&
        (!PostSubOperation_P->SingleProcess || Dof_UseLocalDofs())) ||
       View.GatherPhase == POS_EVALUATE) {
      // in parallel (SetCommWorld) only the first rank writes to the file,
      // unless the sub-operation is done by a single rank (SingleProcess); a
      // view computed by all the ranks is written by Format_PostFooter (see
      // Format_CanGmshParallel), and a Print evaluated now and written later
      // opens its file then
      View.Stream = NULL;
    }
    else if(!PostSubOperation_P->CatFile ||
            Format_IsVTU(PostSubOperation_P->Format)) {
      // (a VTU file holds a single grid: it is not appended to)
      if(PostSubOperation_P->CatFile)
        Message::Warning("A VTU file cannot be appended to: '%s' is "
                         "overwritten", View.FileName);
      if((View.Stream = FOpen(View.FileName, Opt.Binary ? "wb" : "w")))
        Message::Direct(4, "          > '%s'", View.FileName);
      else {
        Message::Error("Unable to open file '%s'", View.FileName);
        View.Stream = stdout;
      }
    }
    else {
      if((View.Stream = FOpen(
            View.FileName,
            Opt.Binary ?
              (PostSubOperation_P->Format == FORMAT_NXUNV ? "r+b" : "ab") :
              "a")))
        Message::Direct(4, "          >> '%s'", View.FileName);
      else {
        Message::Error("Unable to open file '%s'", View.FileName);
        View.Stream = stdout;
      }
    }
  }
  else {
    View.Stream = stdout;
  }
}

// The options of a Print that are not compatible
static void Pos_CheckOptions(struct PostSubOperation *PostSubOperation_P,
                             int mode)
{
  if(PostSubOperation_P->StoreInField >= 0 &&
     PostSubOperation_P->Format != FORMAT_GMSH)
    Message::Warning("StoreInField only available with Gmsh output format");

  if(PostSubOperation_P->StoreInMeshBasedField >= 0) {
    if(PostSubOperation_P->SubType != PRINT_ONELEMENTSOF ||
       PostSubOperation_P->Depth != 1)
      Message::Error(
        "StoreInMeshBasedField not compatible with selected options");
  }

  if(Dof_UseLocalDofs() && PostSubOperation_P->Type == POP_PRINT &&
     PostSubOperation_P->SubType != PRINT_ONREGION &&
     mode != POS_MODE_BY_PARTITION && View.StoreFields &&
     (PostSubOperation_P->StoreInField >= 0 ||
      PostSubOperation_P->StoreInMeshBasedField >= 0 ||
      (PostSubOperation_P->SubType != PRINT_ONGRID_0D &&
       (PostSubOperation_P->StoreInRegister >= 0 ||
        PostSubOperation_P->StoreInVariable))))
    Message::Error(
      "Rank-local Dofs (use -all-dofs) do not handle stored Print other than "
      "OnRegion or OnPoint yet");
}

// The evaluation of a Print (with the Dofs of all the ranks on the first one
// if it is done by the first rank alone)
static void Pos_Evaluate(struct Formulation *Formulation_P,
                         struct PostQuantity *PQ_P,
                         struct PostSubOperation *PostSubOperation_P,
                         bool rootOnly)
{
  Run.PostOnRootOnly = rootOnly;

  {
    // the messages of the evaluation are only reached by rank 0
    MessageLocalCpu localCpu(rootOnly);

    if(rootOnly && Message::GetCommRank()) {
      // nothing to evaluate
    }
    else switch(Formulation_P->Type) {
    case FEMEQUATION:
      Pos_FemFormulation(Formulation_P, PQ_P, PostSubOperation_P);
      break;

    case GLOBALEQUATION: break;

    default:
      Message::Error("Unknown Type for Formulation (%s)", Formulation_P->Name);
      break;
    }
  }
}

#if defined(HAVE_GMSH)
// The value of a vector view at a point, at a time step, if the view has one
static bool Pos_SearchVector(PViewData *data, int step, double x, double y,
                             double z, double *value)
{
  if(!data->hasTimeStep(step)) return false;
  PViewDataGModel *d = dynamic_cast<PViewDataGModel *>(data);
  if(!d) return data->searchVector(x, y, z, value, step);

  // the mesh of a mesh-based view can have elements without values, where
  // searchVector gives zero: use the elements with values only
  if(d->getNumComponents(step, 0, 0) != 3) return false;
  const bool nodeData = d->isNodeData();
  SPoint3 p(x, y, z);
  for(MElement *e : d->getModel(step)->getMeshElementsByCoord(p)) {
    const int n = e->getNumVertices();
    std::vector<double> v(3 * n);
    bool hasValues = true;
    for(int i = 0; i < n && hasValues; i++)
      for(int j = 0; j < 3 && hasValues; j++)
        hasValues = d->getValueByIndex(
          step, nodeData ? e->getVertex(i)->getNum() : e->getNum(), i, j,
          v[3 * i + j]);
    if(!hasValues) continue;
    double xyz[3] = {x, y, z}, uvw[3];
    e->xyz2uvw(xyz, uvw);
    for(int j = 0; j < 3; j++)
      value[j] = e->interpolate(&v[j], uvw[0], uvw[1], uvw[2], 3);
    return true;
  }
  return false;
}
#endif

// NewCoordinates: a new mesh, written in NewCoordinatesFile, with the
// coordinates of its nodes given by the vector view of the Print (the nodes
// where the view has no value are not moved)
static void Pos_WriteNewCoordinates(struct PostSubOperation *PostSubOperation_P)
{
  if(PostSubOperation_P->NewCoordinates) {
#if defined(HAVE_GMSH)

    GmshMergeFile(std::string(View.FileName));
    int iview = PView::list.size() - 1;
    PViewData *data = PView::list[iview]->getData();

    GModel *m = new GModel();
    m->readMSH(std::string(Current.GeoData->Name));

    std::vector<GEntity *> entities;
    m->getEntities(entities);
    std::map<MVertex *, std::vector<double>, MVertexPtrLessThan> newcoords;
    int numNotFound = 0;
    for(unsigned int i = 0; i < entities.size(); i++) {
      for(unsigned int j = 0; j < entities[i]->mesh_vertices.size(); j++) {
        MVertex *v = entities[i]->mesh_vertices[j];
        // the values of the last time step of the view (without a step, those
        // of all its time steps are returned)
        std::vector<double> xyz(3);
        bool found = false;
        for(int step = data->getNumTimeSteps() - 1; step >= 0 && !found; step--)
          found =
            Pos_SearchVector(data, step, v->x(), v->y(), v->z(), &xyz[0]);
        if(found)
          newcoords[v] = xyz;
        else
          numNotFound++;
      }
    }
    if(newcoords.empty())
      Message::Error("Did not find new coordinates (vector values) in file %s",
                     View.FileName);
    else if(numNotFound)
      Message::Info("%d nodes without new coordinates are not moved",
                    numNotFound);

    for(std::map<MVertex *, std::vector<double>, MVertexPtrLessThan>::iterator
          it = newcoords.begin();
        it != newcoords.end(); it++) {
      it->first->x() = it->second[0];
      it->first->y() = it->second[1];
      it->first->z() = it->second[2];
    }

    const std::string NewCoordsFileName = Fix_RelativePath(
      PostSubOperation_P->NewCoordinatesFile, Opt.Path.c_str());
    m->writeMSH(NewCoordsFileName);
    Message::Info("Wrote new coordinates in file %s",
                  NewCoordsFileName.c_str());
    delete m;
    // (the view removes itself from the list of views)
    delete PView::list[iview];

#else
    Message::Error(
      "You need to compile GetDP with Gmsh support to use 'NewCoordinates'");
#endif
  }
}

// The end of the file of a Print: it is closed, merged in Gmsh and given to
// ONELAB as an output file
static void Pos_CloseFile(struct PostSubOperation *PostSubOperation_P)
{
  if(View.Stream && PostSubOperation_P->FileOut) {
    fclose(View.Stream);

    if(PostSubOperation_P->SendToServer == NULL ||
       strcmp(PostSubOperation_P->SendToServer, "No")) {
      if(PostSubOperation_P->Format == FORMAT_GMSH_PARSED ||
         PostSubOperation_P->Format == FORMAT_GMSH) {
        // send merge request
        Message::SendMergeFileRequest(View.FileName);
      }
      // Add link to file
      Message::AddOnelabStringChoice(Message::GetOnelabClientName() +
                                       "/{Output files",
                                     "file", View.FileName, true, true);
    }

    // NewCoordinates: a new mesh, with the coordinates of the view
    if(PostSubOperation_P->NewCoordinates)
      Pos_WriteNewCoordinates(PostSubOperation_P);
  }
}

static void Pos_FormulationPrint(struct Formulation *Formulation_P,
                                 struct PostProcessing *PostProcessing_P,
                                 struct PostSubOperation *PostSubOperation_P);

// Whether a Print has something to print: not if it asks for time values that
// no solution has, or only for time steps that are not in the solutions. The
// time steps that are not in the solutions are left out, in InRange_L (a new
// list, NULL if they all are), with a warning.
static bool Pos_HasStepsToPrint(struct PostSubOperation *PostSubOperation_P,
                                List_T **InRange_L)
{
  *InRange_L = NULL;
  const int NbrSolutions = List_Nbr(Current.DofData->Solutions);
  // (without any solution, e.g. for a function, there is no step to select)
  if(!NbrSolutions || PostSubOperation_P->LastTimeStepOnly ||
     PostSubOperation_P->AppendTimeStepToFileName ||
     (PostSubOperation_P->Type != POP_PRINT &&
      PostSubOperation_P->Type != POP_EXPRESSION))
    return true;
  // (a Print written later is evaluated first: one warning)
  const bool warn = (View.GatherPhase != POS_WRITE);

  if(PostSubOperation_P->TimeInterval_Flag ||
     List_Nbr(PostSubOperation_P->TimeValue_L) ||
     List_Nbr(PostSubOperation_P->TimeImagValue_L)) {
    if(Pos_InitTimeSteps(PostSubOperation_P)) return true;
    if(warn)
      Message::Warning("No solution at the time values asked (TimeValue, "
                       "TimeImagValue or TimeInterval): nothing is printed");
    return false;
  }

  if(!PostSubOperation_P->FrozenTimeStepList) return true;
  List_T *Given_L = PostSubOperation_P->TimeStep_L;
  List_T *Kept_L = List_Create(10, 10, sizeof(int));
  for(int i = 0; i < List_Nbr(Given_L); i++) {
    int step;
    List_Read(Given_L, i, &step);
    if(step >= 0 && step < NbrSolutions)
      List_Add(Kept_L, &step);
    else if(warn)
      Message::Warning("TimeStep %d is not one of the %d solutions (numbered "
                       "from 0): it is not printed", step, NbrSolutions);
  }
  if(List_Nbr(Kept_L) == List_Nbr(Given_L)) {
    List_Delete(Kept_L);
    return true;
  }
  *InRange_L = Kept_L;
  return List_Nbr(Kept_L) > 0;
}

void Pos_Formulation(struct Formulation *Formulation_P,
                     struct PostProcessing *PostProcessing_P,
                     struct PostSubOperation *PostSubOperation_P)
{
  if(Pos_FileOperation(PostSubOperation_P)) return;

  if(PostSubOperation_P->NewCoordinates && !PostSubOperation_P->FileOut) {
    Message::Error("NewCoordinates needs a File, where the values are read");
    return;
  }

  // a real solution has no frequency, hence no instants: HarmonicToTime is
  // ignored, and the values are printed as they are
  const int harmonicToTime = PostSubOperation_P->HarmonicToTime;
  if(harmonicToTime > 1 && Current.NbrHar == 1) {
    Message::Warning("HarmonicToTime ignored: the solution is real");
    PostSubOperation_P->HarmonicToTime = 1;
  }
  // (the time steps given are kept: there can be more solutions when the
  // operation is done again)
  List_T *Given_L = PostSubOperation_P->TimeStep_L, *InRange_L;
  if(Pos_HasStepsToPrint(PostSubOperation_P, &InRange_L)) {
    if(InRange_L) PostSubOperation_P->TimeStep_L = InRange_L;
    Pos_FormulationPrint(Formulation_P, PostProcessing_P, PostSubOperation_P);
    PostSubOperation_P->TimeStep_L = Given_L;
  }
  if(InRange_L) List_Delete(InRange_L);
  PostSubOperation_P->HarmonicToTime = harmonicToTime;
}

static void Pos_FormulationPrint(struct Formulation *Formulation_P,
                                 struct PostProcessing *PostProcessing_P,
                                 struct PostSubOperation *PostSubOperation_P)
{
  // (before the mode of the Print, which depends on it: a Print with an Order
  // that is done with Depth is not written as a mesh-based view by all the
  // ranks)
  Pos_SetExportOrder(Formulation_P, PostProcessing_P, PostSubOperation_P);

  // a field stored by each rank for its partition, with a file: the field is
  // stored first (without the file), then the file is written as a gathered
  // Print (without storing the field), as without MPI
  const int mode = Pos_GetPrintMode(Formulation_P, PostSubOperation_P);
  if(mode == POS_MODE_BY_PARTITION && PostSubOperation_P->FileOut) {
    struct PostSubOperation field = *PostSubOperation_P;
    field.FileOut = NULL;
    Pos_FormulationPrint(Formulation_P, PostProcessing_P, &field);
    View.StoreFields = false;
    Pos_FormulationPrint(Formulation_P, PostProcessing_P, PostSubOperation_P);
    View.StoreFields = true;
    return;
  }

  View.PrintMode = mode;
  const bool rootOnly = (mode == POS_MODE_FIRST_RANK);
  if(rootOnly && !Run.AllDofsOnFirstRank) {
    Message::Error("This Print needs all the Dofs on the first rank (use "
                   "-all-dofs)");
    return;
  }
  if(rootOnly && Dof_UseLocalDofs()) Operation_GatherVariablesOnFirstRank();

  Pos_OpenFile(PostSubOperation_P);
  Pos_CheckOptions(PostSubOperation_P, mode);

  // two blank lines for -index in gnuplot (not in the Gmsh formats: a
  // mesh-based file must start with $MeshFormat)
  if(View.Stream && PostSubOperation_P->CatFile == 2 &&
     !Format_IsVTU(PostSubOperation_P->Format) &&
     PostSubOperation_P->Format != FORMAT_GMSH &&
     PostSubOperation_P->Format != FORMAT_GMSH_PARSED)
    fprintf(View.Stream, "\n\n");

  Format_PostFormat(PostSubOperation_P);

  // the quantity of the Print (integrated over a support, if
  // PostQuantitySupport is given)
  struct PostQuantity *PQ_P = NULL;
  if(PostSubOperation_P->PostQuantityIndex >= 0)
    PQ_P = (struct PostQuantity *)List_Pointer(
      PostProcessing_P->PostQuantity, PostSubOperation_P->PostQuantityIndex);

  Pos_Evaluate(Formulation_P, PQ_P, PostSubOperation_P, rootOnly);

  Pos_CloseFile(PostSubOperation_P);

  Format_ShareKeptValues(PostSubOperation_P);
}
