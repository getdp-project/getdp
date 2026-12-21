// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include <math.h>
#include "DofData.h"
#include "Cal_PostQuantity.h"
#include "Get_DofOfElement.h"
#include "Get_Geometry.h"
#include "Cal_Value.h"
#include "Pos_Formulation.h"
#include "Pos_Element.h"
#include "Pos_Search.h"
#include "Pos_Print.h"
#include "Pos_Parallel.h"
#include "Pos_Format.h"
#include "MallocUtils.h"
#include "Message.h"

#define SQU(a) ((a) * (a))

// Print OnSection: the quantity is evaluated on the intersection of the
// elements of the mesh with a plane (a "real" cut of the mesh)

struct CutEdge {
  double x[2], y[2], z[2];
  double xc, yc, zc;
  double uc, vc, wc;
};

static double Plane(double a, double b, double c, double d, double x, double y,
                    double z)
{ return (a * x + b * y + c * z + d); }

static double DIRX[3], DIRY[3], DIRZ[3], XCP, YCP;

static int fcmp_Angle(const void *a, const void *b)
{
  struct CutEdge *q, *w;
  double x1, y1, x2, y2, ang1, ang2;

  q = (struct CutEdge *)a;
  w = (struct CutEdge *)b;

  x1 = q->xc * DIRX[0] + q->yc * DIRX[1] + q->zc * DIRX[2];
  y1 = q->xc * DIRY[0] + q->yc * DIRY[1] + q->zc * DIRY[2];
  x2 = w->xc * DIRX[0] + w->yc * DIRX[1] + w->zc * DIRX[2];
  y2 = w->xc * DIRY[0] + w->yc * DIRY[1] + w->zc * DIRY[2];

  ang1 = atan2(y1 - YCP, x1 - XCP);
  ang2 = atan2(y2 - YCP, x2 - XCP);

  if(ang1 > ang2) return 1;
  return -1;
}

void prodvec(double *a, double *b, double *c)
{
  c[0] = a[1] * b[2] - a[2] * b[1];
  c[1] = a[2] * b[0] - a[0] * b[2];
  c[2] = a[0] * b[1] - a[1] * b[0];
}

void normvec(double *a)
{
  double mod;
  mod = sqrt(SQU(a[0]) + SQU(a[1]) + SQU(a[2]));
  a[0] /= mod;
  a[1] /= mod;
  a[2] /= mod;
}

#define NBR_MAX_CUT 12 // (the number of edges of a hexahedron)

// The points where the edges of an element cross the plane Ax+By+Cz+D=0, in e
// (at most NBR_MAX_CUT), with their coordinates in the reference element if
// uvw, sorted by angle around their center if there are more than 3: returns
// their number
static int Pos_CutElement(struct Element *Element, double A, double B, double C,
                          double D, bool uvw, struct CutEdge *e)
{
  int NbCut, iCut, iEdge;
  const int *NumNodes;
  double d1, d2, u, xcg, ycg, zcg;

  Get_NodesCoordinatesOfElement(Element);

  if(Element->GeoElement->NbrEdges == 0)
    Geo_CreateEdgesOfElement(Element->GeoElement);

  NbCut = 0;

  for(iEdge = 0; iEdge < Element->GeoElement->NbrEdges; iEdge++) {
    NumNodes = Geo_GetNodesOfEdgeInElement(Element->GeoElement, iEdge);
    e[NbCut].x[0] = Element->x[abs(NumNodes[0]) - 1];
    e[NbCut].y[0] = Element->y[abs(NumNodes[0]) - 1];
    e[NbCut].z[0] = Element->z[abs(NumNodes[0]) - 1];
    e[NbCut].x[1] = Element->x[abs(NumNodes[1]) - 1];
    e[NbCut].y[1] = Element->y[abs(NumNodes[1]) - 1];
    e[NbCut].z[1] = Element->z[abs(NumNodes[1]) - 1];
    d1 = Plane(A, B, C, D, e[NbCut].x[0], e[NbCut].y[0], e[NbCut].z[0]);
    d2 = Plane(A, B, C, D, e[NbCut].x[1], e[NbCut].y[1], e[NbCut].z[1]);

    if(d1 * d2 <= 0) {
      if(d1 * d2 < 0.)
        u = -d2 / (d1 - d2);
      else if(d1 == 0.)
        u = 1.;
      else
        u = 0.;
      e[NbCut].xc = u * e[NbCut].x[0] + (1. - u) * e[NbCut].x[1];
      e[NbCut].yc = u * e[NbCut].y[0] + (1. - u) * e[NbCut].y[1];
      e[NbCut].zc = u * e[NbCut].z[0] + (1. - u) * e[NbCut].z[1];

      if(uvw &&
         !xyz2uvwInAnElement(Element, e[NbCut].xc, e[NbCut].yc, e[NbCut].zc,
                             &e[NbCut].uc, &e[NbCut].vc, &e[NbCut].wc))
        Message::Warning("Maximum number of iterations exceeded in "
                         "xyz2uvwInAnElement");
      NbCut++;
    }
  }

  if(NbCut > 3) {
    xcg = ycg = zcg = 0.;
    for(iCut = 0; iCut < NbCut; iCut++) {
      xcg += e[iCut].xc;
      ycg += e[iCut].yc;
      zcg += e[iCut].zc;
    }
    xcg /= (double)NbCut;
    ycg /= (double)NbCut;
    zcg /= (double)NbCut;
    DIRZ[0] = A;
    DIRY[0] = xcg - e[0].xc;
    DIRZ[1] = B;
    DIRY[1] = ycg - e[0].yc;
    DIRZ[2] = C;
    DIRY[2] = zcg - e[0].zc;
    normvec(DIRZ);
    normvec(DIRY);
    prodvec(DIRY, DIRZ, DIRX);
    normvec(DIRX);
    XCP = xcg * DIRX[0] + ycg * DIRX[1] + zcg * DIRX[2];
    YCP = xcg * DIRY[0] + ycg * DIRY[1] + zcg * DIRY[2];
    qsort(e, NbCut, sizeof(struct CutEdge), fcmp_Angle);
  }

  return NbCut;
}

// The post element of the cut of the element iGeo through the n (2 or 3) points
// c: a line or a triangle, or, with a Depth < 1, the point at their center
static struct PostElement *Pos_CutPostElement(int iGeo, int Depth, int n,
                                              struct CutEdge *c[])
{
  struct PostElement *PE;
  if(Depth > 0) {
    PE = Create_PostElement(iGeo, (n == 3) ? TRIANGLE : LINE, n, 1);
    for(int i = 0; i < n; i++) {
      PE->x[i] = c[i]->xc;
      PE->y[i] = c[i]->yc;
      PE->z[i] = c[i]->zc;
      PE->u[i] = c[i]->uc;
      PE->v[i] = c[i]->vc;
      PE->w[i] = c[i]->wc;
    }
  }
  else {
    PE = Create_PostElement(iGeo, POINT_ELEMENT, 1, 0);
    PE->x[0] = c[0]->xc;
    PE->y[0] = c[0]->yc;
    PE->z[0] = c[0]->zc;
    PE->u[0] = c[0]->uc;
    PE->v[0] = c[0]->vc;
    PE->w[0] = c[0]->wc;
    for(int i = 1; i < n; i++) {
      PE->x[0] += c[i]->xc;
      PE->y[0] += c[i]->yc;
      PE->z[0] += c[i]->zc;
      PE->u[0] += c[i]->uc;
      PE->v[0] += c[i]->vc;
      PE->w[0] += c[i]->wc;
    }
    PE->x[0] /= n;
    PE->y[0] /= n;
    PE->z[0] /= n;
    PE->u[0] /= n;
    PE->v[0] /= n;
    PE->w[0] /= n;
  }
  return PE;
}

void Pos_PrintOnSection(struct PostQuantity *PQ_P,
                        struct DefineQuantity *DefineQuantity_P0,
                        struct QuantityStorage *QuantityStorage_P0,
                        struct PostSubOperation *PSO_P)
{
  // (the quantity is integrated over a support)
  const bool Integrated = (PSO_P->PostQuantitySupport >= 0);
  struct CutEdge e[NBR_MAX_CUT];
  struct Element Element;
  struct Value *IntegratedValues;
  List_T *PE_L;

  int NbGeoElement, NbTimeStep, NbCut;
  int iGeo, iCut;
  double A, B, C, D;
  double x[3], y[3], z[3];

  Get_InitDofOfElement(&Element);

  NbTimeStep = Pos_InitTimeSteps(PSO_P);

  // (the Integrals of Type Global of the quantity, by all the ranks at once)
  Cal_PrepareGlobalIntegrals(PQ_P, DefineQuantity_P0, QuantityStorage_P0,
                             PSO_P->SingleProcess, PSO_P->TimeStep_L);

  // (see Pos_Parallel.cpp)
  const bool gather = (View.PrintMode == POS_MODE_GATHERED);
  const int phase = gather ? View.GatherPhase : POS_EVALUATE_AND_WRITE;
  const bool evaluate = (phase != POS_WRITE), write = (phase != POS_EVALUATE);
  const bool printHere = write && (!gather || !Message::GetCommRank());
  EvaluatedPostElements evaluated;

  PE_L = List_Create(10, 10, sizeof(struct PostElement *));

  if(printHere)
    Format_PostHeader(PSO_P, NbTimeStep,
                      PSO_P->Label ? PSO_P->Label : PQ_P->Name);

  if(Integrated) {
    Cal_PostIntegratedQuantity(NULL, PSO_P->PostQuantitySupport,
                               PSO_P->TimeStep_L, PQ_P, DefineQuantity_P0,
                               QuantityStorage_P0, PSO_P->SingleProcess,
                               &IntegratedValues);
  }

  // evaluates the quantity on PE, the post element of a cut of Element (or on
  // its subdivisions, with a Depth > 1), and prints it, or keeps it to be
  // gathered; the post elements are then destroyed
  auto printCut = [&](struct PostElement *PE) {
    List_Reset(PE_L);
    if(PSO_P->Depth < 2)
      List_Add(PE_L, &PE);
    else
      Cut_PostElement(PE, Element.GeoElement, PE_L, PE->Index, PSO_P->Depth, 0,
                      1);
    for(int iPost = 0; iPost < List_Nbr(PE_L); iPost++) {
      PE = *(struct PostElement **)List_Pointer(PE_L, iPost);
      if(gather) evaluated.addElement(PE, Element.Num);
      for(int iTime = 0; iTime < NbTimeStep; iTime++) {
        Pos_InitAllSolutions(PSO_P->TimeStep_L, iTime);
        for(int iNode = 0; iNode < PE->NbrNodes; iNode++) {
          if(!Integrated) {
            Current.x = PE->x[iNode];
            Current.y = PE->y[iNode];
            Current.z = PE->z[iNode];
            Cal_PostQuantity(PQ_P, DefineQuantity_P0, QuantityStorage_P0,
                             PSO_P->SingleProcess, NULL, &Element, PE->u[iNode],
                             PE->v[iNode], PE->w[iNode], &PE->Value[iNode]);
          }
          else
            Cal_CopyValue(&IntegratedValues[iTime], &PE->Value[iNode]);
        }
        if(gather)
          evaluated.addValues(PE);
        else
          Format_PostElement(PSO_P, PSO_P->Iso, 0, Pos_StepValue(), iTime,
                             NbTimeStep, Current.NbrHar, PSO_P->HarmonicToTime,
                             NULL, PE);
      }
    }
    for(int iPost = 0; iPost < List_Nbr(PE_L); iPost++)
      Destroy_PostElement(*(struct PostElement **)List_Pointer(PE_L, iPost));
  };

  switch(PSO_P->SubType) {
  case PRINT_ONSECTION_2D:

    // Ax+By+Cz+D=0  from  (x0,y0,z0),(x1,y1,z1),(x2,y2,z2)

    x[0] = PSO_P->Case.OnSection.x[0];
    y[0] = PSO_P->Case.OnSection.y[0];
    z[0] = PSO_P->Case.OnSection.z[0];
    x[1] = PSO_P->Case.OnSection.x[1];
    y[1] = PSO_P->Case.OnSection.y[1];
    z[1] = PSO_P->Case.OnSection.z[1];
    x[2] = PSO_P->Case.OnSection.x[2];
    y[2] = PSO_P->Case.OnSection.y[2];
    z[2] = PSO_P->Case.OnSection.z[2];
    A = (y[1] - y[0]) * (z[2] - z[0]) - (z[1] - z[0]) * (y[2] - y[0]);
    B = -(x[1] - x[0]) * (z[2] - z[0]) + (z[1] - z[0]) * (x[2] - x[0]);
    C = (x[1] - x[0]) * (y[2] - y[0]) - (y[1] - y[0]) * (x[2] - x[0]);
    D = -A * x[0] - B * y[0] - C * z[0];

    // Cut each element

    NbGeoElement = Geo_GetNbrGeoElements();

    Message::ResetProgressMeter();
    for(iGeo = 0; evaluate && iGeo < NbGeoElement; iGeo++) {
      Element.GeoElement = Geo_GetGeoElement(iGeo);
      if(gather && !Dof_IsPartitionOfThisRank(Element.GeoElement->Partition))
        continue;
      Element.Num = Element.GeoElement->Num;
      Element.Type = Element.GeoElement->Type;
      Current.Region = Element.Region = Element.GeoElement->Region;

      // (the dimension of the element, of any order)
      const int dimElement = Geo_GetDimOfElement(Element.GeoElement->Type);
      if((PSO_P->Dimension == DIM_ALL && dimElement > 0) ||
         (PSO_P->Dimension == DIM_3D && dimElement == 3) ||
         (PSO_P->Dimension == DIM_2D && dimElement == 2) ||
         (PSO_P->Dimension == DIM_1D && dimElement == 1)) {
        NbCut = Pos_CutElement(&Element, A, B, C, D, !Integrated, e);

        // the cut: a polygon, divided into triangles from its first point, or
        // a segment (or their centers, with a Depth < 1)
        for(iCut = 2; iCut < NbCut; iCut++) {
          struct CutEdge *c[3] = {&e[0], &e[iCut - 1], &e[iCut]};
          printCut(Pos_CutPostElement(iGeo, PSO_P->Depth, 3, c));
        }

        if(NbCut == 2) {
          struct CutEdge *c[2] = {&e[0], &e[1]};
          printCut(Pos_CutPostElement(iGeo, PSO_P->Depth, 2, c));
        }
      }
      Message::ProgressMeter(iGeo + 1, NbGeoElement, "Post-processing (Cut)");
      if(Message::GetErrorCount()) break;
    }
    if(gather && !write) { // written later, see Treatment_PostOperation
      Pos_KeepEvaluated(PSO_P, evaluated);
      break;
    }
    if(gather && !evaluate) evaluated = Pos_TakeEvaluated(PSO_P);
    if(gather)
      evaluated.gatherAndFormat(
        NbTimeStep, PSO_P->TimeStep_L,
        [&](struct PostElement *PE, int iTime) {
          Format_PostElement(PSO_P, PSO_P->Iso, 0, Pos_StepValue(), iTime,
                             NbTimeStep, Current.NbrHar, PSO_P->HarmonicToTime,
                             NULL, PE);
        },
        [](struct PostElement *) { return false; });
    if(printHere) Format_PostFooter(PSO_P, 0);
    break;

  default: Message::Error("Unknown operation in Print OnSection"); break;
  }

  List_Delete(PE_L);
  if(Integrated) Free(IntegratedValues);
}

#undef NBR_MAX_CUT
