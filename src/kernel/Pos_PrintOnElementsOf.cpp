// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include <math.h>
#include <algorithm>
#include "DofData.h"
#include "Cal_PostQuantity.h"
#include "Get_Geometry.h"
#include "Get_DofOfElement.h"
#include "Get_FunctionValue.h"
#include "ExtendedGroup.h"
#include "Cal_Quantity.h"
#include "Cal_Value.h"
#include "Pos_Formulation.h"
#include "Pos_Element.h"
#include "Cal_GalerkinTermOfFemEquation.h"
#include "Pos_Search.h"
#include "Pos_Print.h"
#include "Pos_Parallel.h"
#include "Pos_Format.h"
#include "MallocUtils.h"
#include "Message.h"

#define SQU(a) ((a) * (a))

// Print OnElementsOf: the quantity is evaluated on the elements of the mesh
// (or of a group of elements), possibly divided (Depth), at their Gauss points,
// on their skin (Skin), smoothed (Smoothing), sorted (Sort) or as iso-values
// (Iso); OnGrid (in a region) evaluates it on a grid by interpolation.

// The minimum and the maximum of the values of a Print, with their
// coordinates (StoreMinInRegister, StoreMaxXinRegister, ...)
struct ValMinMax {
  struct Value Val, ValX, ValY, ValZ;
};

static int CompareValue(const Value *valA_P, const Value *valB_P)
{
  double cmp = 0, VecLengthSquA, VecLengthSquB;

  // with several harmonics, the real parts are compared

  switch(valA_P->Type) {
  case SCALAR: cmp = valA_P->Val[0] - valB_P->Val[0]; break;
  case VECTOR:
    VecLengthSquA = valA_P->Val[0] * valA_P->Val[0] +
                    valA_P->Val[1] * valA_P->Val[1] +
                    valA_P->Val[2] * valA_P->Val[2];
    VecLengthSquB = valB_P->Val[0] * valB_P->Val[0] +
                    valB_P->Val[1] * valB_P->Val[1] +
                    valB_P->Val[2] * valB_P->Val[2];
    cmp = VecLengthSquA - VecLengthSquB;
    break;
  default: Message::Error("Cannot compare values other than SCALAR and VECTOR");
  }
  // (no tolerance: the values can be of any size)
  if(cmp > 0.)
    return 1;
  else if(cmp < 0.)
    return -1;
  else
    return 0;
}

static void SetValMinMax(struct PostElement *PE_P, int iNode,
                         struct ValMinMax *ValueMinMax_P)
{
  Cal_CopyValue(&PE_P->Value[iNode], &ValueMinMax_P->Val);
  ValueMinMax_P->ValX.Val[0] = PE_P->x[iNode];
  ValueMinMax_P->ValY.Val[0] = PE_P->y[iNode];
  ValueMinMax_P->ValZ.Val[0] = PE_P->z[iNode];
}

static void InitValMinMax(struct ValMinMax *ValueMinMax_P)
{
  // (zero is what is stored if there is no element)
  for(struct Value *V : {&ValueMinMax_P->Val, &ValueMinMax_P->ValX,
                         &ValueMinMax_P->ValY, &ValueMinMax_P->ValZ}) {
    V->Type = SCALAR;
    Cal_ZeroValue(V);
  }
}

static void EvalMinMax(struct PostElement *PE_P, struct ValMinMax *ValueMin_P,
                       struct ValMinMax *ValueMax_P)
{
  for(int iNode = 0; iNode < PE_P->NbrNodes; iNode++) {
    if(CompareValue(&PE_P->Value[iNode], &ValueMin_P->Val) < 0)
      SetValMinMax(PE_P, iNode, ValueMin_P);
    if(CompareValue(&PE_P->Value[iNode], &ValueMax_P->Val) > 0)
      SetValMinMax(PE_P, iNode, ValueMax_P);
  }
}

// The smoothing (Smoothing): the values at a node are averaged over the
// elements that share it
struct xyzv {
  double x, y, z;
  struct Value v;
  int nboccurences;
};

static int fcmp_xyzv(const void *a, const void *b)
{
  struct xyzv *p1, *p2;
  double TOL = Current.GeoData->CharacteristicLength * 1.e-8;
  p1 = (struct xyzv *)a;
  p2 = (struct xyzv *)b;
  if(p1->x - p2->x > TOL) return 1;
  if(p1->x - p2->x < -TOL) return -1;
  if(p1->y - p2->y > TOL) return 1;
  if(p1->y - p2->y < -TOL) return -1;
  if(p1->z - p2->z > TOL) return 1;
  if(p1->z - p2->z < -TOL) return -1;
  return 0;
}

// The skin (Skin): the facets of the elements that are not shared by two of
// them
static List_T *SkinPostElement_L;
static int SkinDepth;

static void Cut_SkinPostElement(void *a, void *b)
{
  struct PostElement *PE;

  PE = *(struct PostElement **)a;

  Cut_PostElement(PE, Geo_GetGeoElement(PE->Index), SkinPostElement_L,
                  PE->Index, SkinDepth, 0, 1);
}

static void Decompose_SkinPostElement(void *a, void *b)
{
  struct PostElement *PE, *PE2;

  PE = *(struct PostElement **)a;

  if(PE->Type != QUADRANGLE) return;
  // change the quad to a tri
  PE->Type = TRIANGLE;
  PE->NbrNodes = 3;
  // create a second tri
  PE2 = NodeCopy_PostElement(PE);
  PE2->NumNodes[1] = PE->NumNodes[2];
  PE2->u[1] = PE->u[2];
  PE2->x[1] = PE->x[2];
  PE2->v[1] = PE->v[2];
  PE2->y[1] = PE->y[2];
  PE2->w[1] = PE->w[2];
  PE2->z[1] = PE->z[2];
  PE2->NumNodes[2] = PE->NumNodes[3];
  PE2->u[2] = PE->u[3];
  PE2->x[2] = PE->x[3];
  PE2->v[2] = PE->v[3];
  PE2->y[2] = PE->y[3];
  PE2->w[2] = PE->w[3];
  PE2->z[2] = PE->z[3];
  List_Add(SkinPostElement_L, &PE2);
}

// The skin of the post elements of PostElement_L (those given by
// Fill_PostElement with Skin that are not shared by two elements), decomposed
// into triangles (DecomposeInSimplex) and divided to the Depth of the Print:
// returns its list, which is PostElement_L or replaces it
static List_T *Pos_Skin(struct PostSubOperation *PSO_P, List_T *PostElement_L)
{
  Tree_T *PostElement_T;
  struct PostElement *PE, **PE2;
  int iPost;

  PostElement_T = Tree_Create(sizeof(struct PostElement *), fcmp_PostElement);

  Message::ResetProgressMeter();
  for(iPost = 0; iPost < List_Nbr(PostElement_L); iPost++) {
    PE = *(struct PostElement **)List_Pointer(PostElement_L, iPost);
    if((PE2 = (struct PostElement **)Tree_PQuery(PostElement_T, &PE))) {
      struct PostElement *Other = *PE2;
      Tree_Suppress(PostElement_T, &PE);
      Destroy_PostElement(Other);
      Destroy_PostElement(PE);
    }
    else
      Tree_Add(PostElement_T, &PE);
    Message::ProgressMeter(iPost + 1, List_Nbr(PostElement_L),
                           "Post-processing (Skin)");
    if(Message::GetErrorCount()) break;
  }

  // only decompose in simplices (triangles!) now
  if(PSO_P->DecomposeInSimplex) {
    List_Reset(PostElement_L);
    SkinPostElement_L = PostElement_L;
    Tree_Action(PostElement_T, Decompose_SkinPostElement);
    for(iPost = 0; iPost < List_Nbr(SkinPostElement_L); iPost++)
      Tree_Add(PostElement_T,
               (struct PostElement **)List_Pointer(SkinPostElement_L, iPost));
  }

  if(PSO_P->Depth > 1) {
    List_Reset(PostElement_L);
    SkinPostElement_L = PostElement_L;
    SkinDepth = PSO_P->Depth;
    Tree_Action(PostElement_T, Cut_SkinPostElement);
  }
  else {
    List_Delete(PostElement_L);
    PostElement_L = Tree2List(PostElement_T);
  }

  Tree_Delete(PostElement_T);
  return PostElement_L;
}

// Stores the minimum and the maximum of the values, and their coordinates, in
// the registers of the Print (StoreMinInRegister, StoreMaxXinRegister, ...) if
// store, and sends them from the first rank to the others if broadcast
static void Pos_StoreMinMaxInRegisters(struct PostSubOperation *PSO_P,
                                       struct ValMinMax *ValueMin,
                                       struct ValMinMax *ValueMax, bool store,
                                       bool broadcast)
{
  const int registers[8] = {
    PSO_P->StoreMinInRegister,  PSO_P->StoreMinXinRegister,
    PSO_P->StoreMinYinRegister, PSO_P->StoreMinZinRegister,
    PSO_P->StoreMaxInRegister,  PSO_P->StoreMaxXinRegister,
    PSO_P->StoreMaxYinRegister, PSO_P->StoreMaxZinRegister};
  struct Value *values[8] = {&ValueMin->Val,  &ValueMin->ValX, &ValueMin->ValY,
                             &ValueMin->ValZ, &ValueMax->Val,  &ValueMax->ValX,
                             &ValueMax->ValY, &ValueMax->ValZ};
  for(int i = 0; i < 8; i++) {
    if(registers[i] < 0) continue;
    if(store) Cal_StoreInRegister(values[i], registers[i]);
    // (from the first rank, which evaluated them with the gathered elements)
    if(broadcast) Cal_BroadcastValueInRegister(registers[i], 0);
  }
}

// Smoothing: the value at each node of the post elements is replaced by the
// mean of the values at the nodes at the same position (see fcmp_xyzv)
static void Pos_Smooth(List_T *PostElement_L, int NbrPost)
{
  struct PostElement *PE;
  struct xyzv xyzv, *xyzv_P;
  Tree_T *xyzv_T;
  double x1, x2;
  int iPost, iNode;

  Message::Info("Smoothing (phase 1)");

  xyzv_T = Tree_Create(sizeof(struct xyzv), fcmp_xyzv);

  for(iPost = 0; iPost < NbrPost; iPost++) {
    PE = *(struct PostElement **)List_Pointer(PostElement_L, iPost);
    for(iNode = 0; iNode < PE->NbrNodes; iNode++) {
      xyzv.x = PE->x[iNode];
      xyzv.y = PE->y[iNode];
      xyzv.z = PE->z[iNode];
      if((xyzv_P = (struct xyzv *)Tree_PQuery(xyzv_T, &xyzv))) {
        x1 =
          (double)(xyzv_P->nboccurences) / (double)(xyzv_P->nboccurences + 1.);
        x2 = 1. / (double)(xyzv_P->nboccurences + 1);
        Cal_AddMultValue2(&xyzv_P->v, x1, &PE->Value[iNode], x2);
        xyzv_P->nboccurences++;
      }
      else {
        Cal_CopyValue(&PE->Value[iNode], &xyzv.v);
        xyzv.nboccurences = 1;
        Tree_Add(xyzv_T, &xyzv);
      }
    }
  }

  Message::Info("Smoothing (phase 2)");

  for(iPost = 0; iPost < NbrPost; iPost++) {
    PE = *(struct PostElement **)List_Pointer(PostElement_L, iPost);
    for(iNode = 0; iNode < PE->NbrNodes; iNode++) {
      xyzv.x = PE->x[iNode];
      xyzv.y = PE->y[iNode];
      xyzv.z = PE->z[iNode];
      if((xyzv_P = (struct xyzv *)Tree_PQuery(xyzv_T, &xyzv))) {
        Cal_CopyValue(&xyzv_P->v, &PE->Value[iNode]);
      }
      else
        Message::Warning("Node (%g,%g,%g) not found", xyzv.x, xyzv.y, xyzv.z);
    }
  }

  Tree_Delete(xyzv_T);
}

// Prints the stored post elements, sorted (Sort), with their curvilinear
// coordinate (Sort by connectivity) in the extra columns of the Gnuplot and
// Table formats (see Gnuplot_PrintElement)
static void Pos_PrintStoredPostElements(struct PostSubOperation *PSO_P,
                                        List_T *PostElement_L, int NbrPost)
{
  struct PostElement *PE;
  double ExtraColumns[4];
  int iPost;

  // Sort the elements

  switch(PSO_P->Sort) {
  case SORT_BY_POSITION: List_Sort(PostElement_L, fcmp_PostElement); break;
  case SORT_BY_CONNECTIVITY:
    Sort_PostElement_Connectivity(PostElement_L);
    break;
  }

  ExtraColumns[0] = ExtraColumns[1] = ExtraColumns[2] = ExtraColumns[3] = 0.;

  for(iPost = 0; iPost < NbrPost; iPost++) {
    PE = *(struct PostElement **)List_Pointer(PostElement_L, iPost);

    // the curvilinear coordinates of the two ends of the segment, and the
    // parametric coordinate
    if(PSO_P->Sort == SORT_BY_CONNECTIVITY) {
      if(PE->u[0] < 0.) {
        // (a segment of opposite orientation: from its second node to its first
        // one)
        std::swap(PE->NumNodes[0], PE->NumNodes[1]);
        std::swap(PE->x[0], PE->x[1]);
        std::swap(PE->y[0], PE->y[1]);
        std::swap(PE->z[0], PE->z[1]);
        std::swap(PE->Value[0], PE->Value[1]);
      }
      ExtraColumns[0] = ExtraColumns[1];
      ExtraColumns[1] = ExtraColumns[0] + sqrt(SQU(PE->x[1] - PE->x[0]) +
                                               SQU(PE->y[1] - PE->y[0]) +
                                               SQU(PE->z[1] - PE->z[0]));
      ExtraColumns[2] = PE->v[0];
      ExtraColumns[3] = -1.;
    }

    Format_PostElement(PSO_P, PSO_P->Iso, 1, Pos_StepValue(), 0, 1, Current.NbrHar,
                       PSO_P->HarmonicToTime, ExtraColumns, PE);
  }
}

void Pos_PrintOnElementsOf(struct PostQuantity *PQ_P,
                           struct DefineQuantity *DefineQuantity_P0,
                           struct QuantityStorage *QuantityStorage_P0,
                           struct PostSubOperation *PSO_P)
{
  // (the quantity is integrated over a support)
  const bool Integrated = (PSO_P->PostQuantitySupport >= 0);
  List_T *PostElement_L, *Region_L;
  struct Group *Group_P;

  struct Element Element;
  struct PostElement *PE;
  struct Value *IntegratedValues;
  struct ValMinMax ValueMin, ValueMax;
  int NbrGeo, iGeo, incGeo, NbrPost = 0, iPost;
  int NbrTimeStep, iTime, iNode;
  int Store = 0, DecomposeInSimplex = 0, Depth;
  bool StoreMinMax;
  const int mode = View.PrintMode;
  const bool gather = (mode == POS_MODE_GATHERED);
  const int phase = gather ? View.GatherPhase : POS_EVALUATE_AND_WRITE;
  const bool evaluate = (phase != POS_WRITE), write = (phase != POS_EVALUATE);
  const bool printHere = write && (!gather || !Message::GetCommRank());
  const bool byPartition = (mode == POS_MODE_BY_PARTITION);
  EvaluatedPostElements evaluated;

  // Do we have to store min. and max. values?
  StoreMinMax = Pos_StoresMinMax(PSO_P);
  InitValMinMax(&ValueMin);
  InitValMinMax(&ValueMax);

  // Select the TimeSteps

  NbrTimeStep = Pos_InitTimeSteps(PSO_P);

  // (the Integrals of Type Global of the quantity, by all the ranks at once)
  Cal_PrepareGlobalIntegrals(PQ_P, DefineQuantity_P0, QuantityStorage_P0,
                             PSO_P->SingleProcess, PSO_P->TimeStep_L);

  // Print the header

  NbrGeo = Geo_GetNbrGeoElements();

  if(printHere)
    Format_PostHeader(PSO_P, NbrTimeStep,
                      PSO_P->Label ? PSO_P->Label : PQ_P->Name);

  // Get the region

  Group_P = (struct Group *)List_Pointer(Problem_S.Group,
                                         PSO_P->Case.OnRegion.RegionIndex);
  Region_L = Group_P->InitialList;
  Get_InitDofOfElement(&Element);

  // the groups where the quantity has a value: a node of a grid between several
  // regions is taken in one of them
  std::vector<struct Group *> InGroups;
  if(!Integrated && PSO_P->SubType == PRINT_ONGRID)
    InGroups = Cal_GroupsOfPostQuantity(PQ_P);

  // Compute the quantity integrated over a support (q[Support]), if any

  if(Integrated) {
    Cal_PostIntegratedQuantity(Region_L, PSO_P->PostQuantitySupport,
                               PSO_P->TimeStep_L, PQ_P, DefineQuantity_P0,
                               QuantityStorage_P0, PSO_P->SingleProcess,
                               &IntegratedValues);
  }

  // If we compute a skin, apply smoothing or sort the results, we'll need to
  // store all the PostElements

  if(PSO_P->Smoothing || PSO_P->Skin || PSO_P->Sort) Store = 1;
  // (the gathered elements are stored by the first rank, see below)
  if(gather) Store = 0;

  // Check if we should decompose all PostElements to simplices

  if(!PSO_P->Skin && PSO_P->DecomposeInSimplex) DecomposeInSimplex = 1;

  // Check for de-refinement

  // (one element out of -Depth, by its index in the mesh. When each rank only
  // has a part of the mesh the indices depend on the rank: the element number
  // is used instead, which selects the same elements as without MPI if the
  // elements are numbered from 1, without holes, as in the mesh file)
  const int derefine = (PSO_P->Depth < 0) ? -PSO_P->Depth : 1;
  const bool byNumber = derefine > 1 && Geo_IsDistributed(Current.GeoData);
  incGeo = byNumber ? 1 : derefine;
  auto derefined = [&](struct Geo_Element *GeoElement) {
    return byNumber && (GeoElement->Num - 1) % derefine;
  };

  // Create the list of PostElements

  PostElement_L =
    List_Create(Store ? NbrGeo / 10 : 10, Store ? NbrGeo / 10 : 10,
                sizeof(struct PostElement *));

  if(Store) {
    // If we have a Skin, we will divide after the skin extraction

    if(PSO_P->Skin && PSO_P->Depth > 1)
      Depth = 1;
    else
      Depth = PSO_P->Depth;

    // Generate all PostElements

    Message::ResetProgressMeter();
    for(iGeo = 0; iGeo < NbrGeo; iGeo += incGeo) {
      Element.GeoElement = Geo_GetGeoElement(iGeo);
      if(!derefined(Element.GeoElement) &&
         Pos_IsInGroup(Group_P, Element.GeoElement)) {
        Fill_PostElement(Element.GeoElement, PostElement_L, iGeo, Depth,
                         PSO_P->Skin, DecomposeInSimplex, 0, PSO_P->Gauss);
      }
      Message::ProgressMeter(iGeo + 1, NbrGeo, "Post-processing (Generate)");
      if(Message::GetErrorCount()) break;
    }

    // Compute the skin

    if(PSO_P->Skin) PostElement_L = Pos_Skin(PSO_P, PostElement_L);
  } // if Store

  // with the values of an evaluated element at a time step: the minimum and
  // the maximum are updated (if stored) and the element is printed (unless
  // stored)
  bool ValueMinMaxInitialized = false;
  auto minMaxAndFormat = [&](struct PostElement *PE, int iTime) {
    if(StoreMinMax) {
      if(!ValueMinMaxInitialized) {
        SetValMinMax(PE, 0, &ValueMin);
        SetValMinMax(PE, 0, &ValueMax);
        ValueMinMaxInitialized = true;
      }
      EvalMinMax(PE, &ValueMin, &ValueMax);
    }
    if(!Store)
      Format_PostElement(PSO_P, PSO_P->Iso, 0, Pos_StepValue(), iTime, NbrTimeStep,
                         Current.NbrHar, PSO_P->HarmonicToTime, NULL, PE);
  };

  // Loop on GeoElements

  Message::ResetProgressMeter();
  for(iGeo = 0; evaluate && iGeo < NbrGeo; iGeo += incGeo) {
    if(Store) {
      if(iGeo) break;
    }
    else {
      List_Reset(PostElement_L);
      Element.GeoElement = Geo_GetGeoElement(iGeo);
      // a view evaluated by all the ranks, gathered on the first rank or
      // stored by each rank: each rank evaluates its mesh partition
      if((mode == POS_MODE_ALL_RANKS_WRITE || gather || byPartition) &&
         !Dof_IsPartitionOfThisRank(Element.GeoElement->Partition))
        continue;
      if(derefined(Element.GeoElement)) continue;
      if(Pos_IsInGroup(Group_P, Element.GeoElement)) {
        // (the Gmsh views can have curved elements)
        int KeepCurvedElements =
          (PSO_P->Format == FORMAT_GMSH &&
           (PSO_P->StoreInField >= 0 || Format_GmshMeshBased(PSO_P))) ?
            1 :
            0;
        Fill_PostElement(Element.GeoElement, PostElement_L, iGeo, PSO_P->Depth,
                         PSO_P->Skin, DecomposeInSimplex, KeepCurvedElements,
                         PSO_P->Gauss, PSO_P->ExportOrder);
      }
    }

    NbrPost = List_Nbr(PostElement_L);

    // Loop on PostElements

    for(iPost = 0; iPost < NbrPost; iPost++) {
      PE = *(struct PostElement **)List_Pointer(PostElement_L, iPost);

      if(Integrated) { // a value integrated over a support
        for(iTime = 0; iTime < NbrTimeStep; iTime++) {
          // (the time of the step, for the format)
          Pos_InitAllSolutions(PSO_P->TimeStep_L, iTime);
          for(iNode = 0; iNode < PE->NbrNodes; iNode++)
            Cal_CopyValue(&IntegratedValues[iTime], &PE->Value[iNode]);
          // (also for the minimum and the maximum, if stored)
          minMaxAndFormat(PE, iTime);
        }
      }
      else { // a local value

        if(PSO_P->SubType == PRINT_ONGRID) { // We re-interpolate
          for(iTime = 0; iTime < NbrTimeStep; iTime++) {
            Pos_InitAllSolutions(PSO_P->TimeStep_L, iTime);
            for(iNode = 0; iNode < PE->NbrNodes; iNode++) {
              InWhichElement(Current.GeoData, Region_L, &Element,
                             PSO_P->Dimension, PE->x[iNode], PE->y[iNode],
                             PE->z[iNode], &PE->u[iNode], &PE->v[iNode],
                             &PE->w[iNode], InGroups);
              Current.Region = Element.Region;
              Current.x = PE->x[iNode];
              Current.y = PE->y[iNode];
              Current.z = PE->z[iNode];
              Cal_PostQuantity(PQ_P, DefineQuantity_P0, QuantityStorage_P0,
                               PSO_P->SingleProcess, NULL, &Element,
                               PE->u[iNode], PE->v[iNode], PE->w[iNode],
                               &PE->Value[iNode]);
            }
            minMaxAndFormat(PE, iTime);
          }
        }
        else { // PRINT_ONELEMENTSOF: we work on the real mesh
          Element.GeoElement = Geo_GetGeoElement(PE->Index);
          Element.Num = Element.GeoElement->Num;
          Element.Type = Element.GeoElement->Type;
          Current.Region = Element.Region = Element.GeoElement->Region;
          Get_NodesCoordinatesOfElement(&Element);
          if(gather) evaluated.addElement(PE, Element.Num);
          // the nodes of the Lagrange elements are the same points for all
          // the elements of a type
          const struct LagrangePostElement *Lagrange = NULL;
          if(PSO_P->ExportOrder)
            Lagrange =
              Get_LagrangePostElement(Element.GeoElement, PSO_P->ExportOrder);
          else if(PE->Depth == 1 && PE->NbrNodes > 1) {
            // (so are the nodes of the elements of the mesh, when the post
            // element is the element itself)
            bool simplex;
            Lagrange = Get_LagrangePostElement(
              Element.GeoElement, Get_GeometricOrder(Element.Type, &simplex));
            if(Lagrange && Lagrange->NbrNodes != PE->NbrNodes) Lagrange = NULL;
            for(int i = 0; Lagrange && i < PE->NbrNodes; i++)
              if(PE->u[i] != Lagrange->u[i] || PE->v[i] != Lagrange->v[i] ||
                 PE->w[i] != Lagrange->w[i])
                Lagrange = NULL;
          }
          struct Quadrature *Points =
            Lagrange ? Get_LagrangePostPoints(Lagrange) : NULL;

          for(iTime = 0; iTime < NbrTimeStep; iTime++) {
            Pos_InitAllSolutions(PSO_P->TimeStep_L, iTime);

            for(iNode = 0; iNode < PE->NbrNodes; iNode++) {
              Current.x = PE->x[iNode];
              Current.y = PE->y[iNode];
              Current.z = PE->z[iNode];
              if(Points) {
                Cal_SetReferencePoint(&Element, Points, iNode, PE->u[iNode],
                                      PE->v[iNode], PE->w[iNode]);
                Cal_SetReferencePointCoordinates(PE->x[iNode], PE->y[iNode],
                                                 PE->z[iNode]);
              }
              Cal_PostQuantity(PQ_P, DefineQuantity_P0, QuantityStorage_P0,
                               PSO_P->SingleProcess, NULL, &Element,
                               PE->u[iNode], PE->v[iNode], PE->w[iNode],
                               &PE->Value[iNode]);
            }
            if(gather)
              evaluated.addValues(PE);
            else
              minMaxAndFormat(PE, iTime);
          }
          if(Points) Cal_SetReferencePoint(NULL, NULL, 0, 0., 0., 0.);
        }
      }

      if(!Store) Destroy_PostElement(PE);
    }
    Message::ProgressMeter(iGeo + 1, NbrGeo, "Post-processing (Compute)");
    if(Message::GetErrorCount()) break;
  } // for iGeo

  if(gather) {
    List_Reset(PostElement_L); // (the elements of the loop are destroyed)
    if(!write) { // written later, see Treatment_PostOperation
      Pos_KeepEvaluated(PSO_P, evaluated);
      List_Delete(PostElement_L);
      return;
    }
    if(!evaluate) evaluated = Pos_TakeEvaluated(PSO_P);
    // the elements of all the ranks are stored (with their values at the
    // last time step) for the Smoothing or the Sort, as without MPI
    if(printHere) Store = (PSO_P->Smoothing || PSO_P->Sort) ? 1 : 0;
    evaluated.gatherAndFormat(NbrTimeStep, PSO_P->TimeStep_L, minMaxAndFormat,
                              [&](struct PostElement *PE) {
                                if(Store) List_Add(PostElement_L, &PE);
                                return Store != 0;
                              });
    NbrPost = List_Nbr(PostElement_L);
  }

  // Store minimum or maximum value in register
  if(StoreMinMax)
    Pos_StoreMinMaxInRegisters(PSO_P, &ValueMin, &ValueMax, printHere, gather);

  // Perform Smoothing
  if(PSO_P->Smoothing) Pos_Smooth(PostElement_L, NbrPost);

  // Print everything if we are in Store mode
  if(Store) Pos_PrintStoredPostElements(PSO_P, PostElement_L, NbrPost);

  if(printHere) Format_PostFooter(PSO_P, Store);

  if(Store)
    for(iPost = 0; iPost < NbrPost; iPost++) {
      PE = *(struct PostElement **)List_Pointer(PostElement_L, iPost);
      Destroy_PostElement(PE);
    }

  List_Delete(PostElement_L);

  if(Integrated) Free(IntegratedValues);
}
