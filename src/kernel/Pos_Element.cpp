// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.
//
// Contributor(s):
//   Christophe Trophime
//

#include <math.h>
#include "GetDPConfig.h"
#include "Pos_Element.h"
#include "GeoData.h"
#include "Get_Geometry.h"
#include "Get_DofOfElement.h"
#include "Cal_Value.h"
#include "MallocUtils.h"
#include "Message.h"
#include "ProDefine.h"

#include <map>
#include <algorithm>

#if defined(HAVE_GMSH)
#include <gmsh/BasisFactory.h>
#include <gmsh/nodalBasis.h>
#include <gmsh/ElementType.h>
#endif

extern struct CurrentData Current;

/* ------------------------------------------------------------------------ */
/*  Create/Destroy/Compare                                                  */
/* ------------------------------------------------------------------------ */

void Alloc_PostElement(struct PostElement *PostElement)
{
  PostElement->NumNodes = (int *)Malloc(PostElement->NbrNodes * sizeof(int));
  /* allocate as much as possible in one step */
  PostElement->u = (double *)Malloc(6 * PostElement->NbrNodes * sizeof(double));
  PostElement->v = &PostElement->u[PostElement->NbrNodes];
  PostElement->w = &PostElement->u[2 * PostElement->NbrNodes];
  PostElement->x = &PostElement->u[3 * PostElement->NbrNodes];
  PostElement->y = &PostElement->u[4 * PostElement->NbrNodes];
  PostElement->z = &PostElement->u[5 * PostElement->NbrNodes];
  PostElement->Value =
    (struct Value *)Malloc(PostElement->NbrNodes * sizeof(struct Value));
}

struct PostElement *Create_PostElement(int Index, int Type, int NbrNodes,
                                       int Depth)
{
  struct PostElement *PostElement;

  PostElement = (struct PostElement *)Malloc(sizeof(struct PostElement));
  PostElement->Index = Index;
  PostElement->NumElement = 0;
  PostElement->Type = Type;
  PostElement->Depth = Depth;
  PostElement->NbrNodes = NbrNodes;
  if(NbrNodes > 0) Alloc_PostElement(PostElement);

  return PostElement;
}

void Destroy_PostElement(struct PostElement *PostElement)
{
  if(PostElement->NbrNodes > 0) {
    Free(PostElement->NumNodes);
    if(PostElement->u)
      Free(PostElement->u); /* normal case */
    else if(PostElement->x)
      Free(PostElement->x); /* partial copy */
    Free(PostElement->Value);
  }
  Free(PostElement);
}

struct PostElement *NodeCopy_PostElement(struct PostElement *PostElement)
{
  struct PostElement *Copy;
  int i;

  Copy = (struct PostElement *)Malloc(sizeof(struct PostElement));
  Copy->Index = PostElement->Index;
  Copy->NumElement = PostElement->NumElement;
  Copy->Type = PostElement->Type;
  Copy->Depth = PostElement->Depth;
  Copy->NbrNodes = PostElement->NbrNodes;
  if(Copy->NbrNodes > 0) {
    Alloc_PostElement(Copy);
    for(i = 0; i < Copy->NbrNodes; i++) {
      Copy->NumNodes[i] = PostElement->NumNodes[i];
      Copy->u[i] = PostElement->u[i];
      Copy->v[i] = PostElement->v[i];
      Copy->w[i] = PostElement->w[i];
      Copy->x[i] = PostElement->x[i];
      Copy->y[i] = PostElement->y[i];
      Copy->z[i] = PostElement->z[i];
    }
  }

  return Copy;
}

struct PostElement *PartialCopy_PostElement(struct PostElement *PostElement)
{
  struct PostElement *Copy;
  int i;

  Copy = (struct PostElement *)Malloc(sizeof(struct PostElement));
  Copy->Index = PostElement->Index;
  Copy->NumElement = PostElement->NumElement;
  Copy->Type = PostElement->Type;
  Copy->Depth = PostElement->Depth;
  Copy->NbrNodes = PostElement->NbrNodes;
  if(Copy->NbrNodes > 0) {
    Copy->NumNodes = NULL;
    Copy->u = Copy->v = Copy->w = NULL;
    /* allocate as much as possible in one step */
    Copy->x = (double *)Malloc(3 * Copy->NbrNodes * sizeof(double));
    Copy->y = &Copy->x[Copy->NbrNodes];
    Copy->z = &Copy->x[2 * Copy->NbrNodes];
    Copy->Value = (struct Value *)Malloc(Copy->NbrNodes * sizeof(struct Value));
    for(i = 0; i < Copy->NbrNodes; i++) {
      Copy->x[i] = PostElement->x[i];
      Copy->y[i] = PostElement->y[i];
      Copy->z[i] = PostElement->z[i];
      Cal_CopyValue(&PostElement->Value[i], &Copy->Value[i]);
    }
  }

  return Copy;
}

/* 2 PostElements never have the same barycenter unless they are identical */

int fcmp_PostElement(const void *a, const void *b)
{
  struct PostElement *PE1, *PE2;
  double s1, s2, TOL = Current.GeoData->CharacteristicLength * 1.e-12;
  int i;

  PE1 = *(struct PostElement **)a;
  PE2 = *(struct PostElement **)b;

  if(PE1->NbrNodes != PE2->NbrNodes) return PE1->NbrNodes - PE2->NbrNodes;

  s1 = s2 = 0.0;
  for(i = 0; i < PE1->NbrNodes; i++) {
    s1 += PE1->x[i];
    s2 += PE2->x[i];
  }
  if(s1 - s2 > TOL)
    return 1;
  else if(s1 - s2 < -TOL)
    return -1;

  s1 = s2 = 0.0;
  for(i = 0; i < PE1->NbrNodes; i++) {
    s1 += PE1->y[i];
    s2 += PE2->y[i];
  }
  if(s1 - s2 > TOL)
    return 1;
  else if(s1 - s2 < -TOL)
    return -1;

  s1 = s2 = 0.0;
  for(i = 0; i < PE1->NbrNodes; i++) {
    s1 += PE1->z[i];
    s2 += PE2->z[i];
  }
  if(s1 - s2 > TOL)
    return 1;
  else if(s1 - s2 < -TOL)
    return -1;

  return 0;
}

int fcmp_PostElement_v0(const void *a, const void *b)
{
  return (int)((*(struct PostElement **)a)->v[0] -
               (*(struct PostElement **)b)->v[0]);
}

int fcmp_PostElement_absu0(const void *a, const void *b)
{
  return (int)(fabs((*(struct PostElement **)b)->u[0]) -
               fabs((*(struct PostElement **)a)->u[0]));
}

/* ------------------------------------------------------------------------ */
/*  C u t _ P o s t E l e m e n t                                           */
/* ------------------------------------------------------------------------ */

// The division of an element into smaller ones (the subdivisions of a Print,
// Depth): the points of the division, each one the mean of some vertices of the
// element (a vertex, the middle of an edge, the center of a face or of the
// element), and the elements of the division, given by their points. An
// element is divided into elements of its shape (a pyramid into 6 pyramids and
// 4 tetrahedra).
struct Division {
  int NbrPoints;
  int Points[27][8]; // (the vertices of each point, -1 terminated)
  int NbrChildren;
  struct {
    int Type, NbrNodes, Nodes[8];
  } Children[10];
};

static const struct Division *Get_Division(int Type)
{
  static const struct Division line = {3,
                                       {{0, -1, -1, -1, -1, -1, -1, -1},
                                        {1, -1, -1, -1, -1, -1, -1, -1},
                                        {0, 1, -1, -1, -1, -1, -1, -1}},
                                       2,
                                       {{LINE, 2, {0, 2}}, {LINE, 2, {2, 1}}}};
  static const struct Division triangle = {6,
                                           {{0, -1, -1, -1, -1, -1, -1, -1},
                                            {1, -1, -1, -1, -1, -1, -1, -1},
                                            {2, -1, -1, -1, -1, -1, -1, -1},
                                            {0, 1, -1, -1, -1, -1, -1, -1},
                                            {0, 2, -1, -1, -1, -1, -1, -1},
                                            {1, 2, -1, -1, -1, -1, -1, -1}},
                                           4,
                                           {{TRIANGLE, 3, {0, 3, 4}},
                                            {TRIANGLE, 3, {3, 1, 5}},
                                            {TRIANGLE, 3, {4, 5, 2}},
                                            {TRIANGLE, 3, {3, 5, 4}}}};
  static const struct Division quadrangle = {9,
                                             {{0, -1, -1, -1, -1, -1, -1, -1},
                                              {1, -1, -1, -1, -1, -1, -1, -1},
                                              {2, -1, -1, -1, -1, -1, -1, -1},
                                              {3, -1, -1, -1, -1, -1, -1, -1},
                                              {0, 1, -1, -1, -1, -1, -1, -1},
                                              {1, 2, -1, -1, -1, -1, -1, -1},
                                              {2, 3, -1, -1, -1, -1, -1, -1},
                                              {0, 3, -1, -1, -1, -1, -1, -1},
                                              {0, 2, -1, -1, -1, -1, -1, -1}},
                                             4,
                                             {{QUADRANGLE, 4, {0, 4, 8, 7}},
                                              {QUADRANGLE, 4, {4, 1, 5, 8}},
                                              {QUADRANGLE, 4, {8, 5, 2, 6}},
                                              {QUADRANGLE, 4, {7, 8, 6, 3}}}};
  static const struct Division tetrahedron = {10,
                                              {{0, -1, -1, -1, -1, -1, -1, -1},
                                               {1, -1, -1, -1, -1, -1, -1, -1},
                                               {2, -1, -1, -1, -1, -1, -1, -1},
                                               {3, -1, -1, -1, -1, -1, -1, -1},
                                               {0, 1, -1, -1, -1, -1, -1, -1},
                                               {0, 2, -1, -1, -1, -1, -1, -1},
                                               {0, 3, -1, -1, -1, -1, -1, -1},
                                               {1, 2, -1, -1, -1, -1, -1, -1},
                                               {1, 3, -1, -1, -1, -1, -1, -1},
                                               {2, 3, -1, -1, -1, -1, -1, -1}},
                                              8,
                                              {{TETRAHEDRON, 4, {0, 4, 5, 6}},
                                               {TETRAHEDRON, 4, {1, 4, 7, 8}},
                                               {TETRAHEDRON, 4, {2, 5, 7, 9}},
                                               {TETRAHEDRON, 4, {3, 6, 8, 9}},
                                               {TETRAHEDRON, 4, {4, 5, 6, 9}},
                                               {TETRAHEDRON, 4, {4, 5, 7, 9}},
                                               {TETRAHEDRON, 4, {4, 7, 8, 9}},
                                               {TETRAHEDRON, 4, {4, 6, 8, 9}}}};
  static const struct Division hexahedron = {
    27,
    {{0, -1, -1, -1, -1, -1, -1, -1}, {0, 4, -1, -1, -1, -1, -1, -1},
     {0, 3, -1, -1, -1, -1, -1, -1},  {0, 4, 3, 7, -1, -1, -1, -1},
     {0, 1, -1, -1, -1, -1, -1, -1},  {0, 4, 1, 5, -1, -1, -1, -1},
     {0, 3, 1, 2, -1, -1, -1, -1},    {0, 4, 3, 7, 1, 5, 2, 6},
     {4, -1, -1, -1, -1, -1, -1, -1}, {4, 7, -1, -1, -1, -1, -1, -1},
     {4, 5, -1, -1, -1, -1, -1, -1},  {4, 7, 5, 6, -1, -1, -1, -1},
     {3, -1, -1, -1, -1, -1, -1, -1}, {3, 7, -1, -1, -1, -1, -1, -1},
     {3, 2, -1, -1, -1, -1, -1, -1},  {3, 7, 2, 6, -1, -1, -1, -1},
     {7, -1, -1, -1, -1, -1, -1, -1}, {7, 6, -1, -1, -1, -1, -1, -1},
     {1, -1, -1, -1, -1, -1, -1, -1}, {1, 5, -1, -1, -1, -1, -1, -1},
     {1, 2, -1, -1, -1, -1, -1, -1},  {1, 5, 2, 6, -1, -1, -1, -1},
     {5, -1, -1, -1, -1, -1, -1, -1}, {5, 6, -1, -1, -1, -1, -1, -1},
     {2, -1, -1, -1, -1, -1, -1, -1}, {2, 6, -1, -1, -1, -1, -1, -1},
     {6, -1, -1, -1, -1, -1, -1, -1}},
    8,
    {{HEXAHEDRON, 8, {0, 4, 6, 2, 1, 5, 7, 3}},
     {HEXAHEDRON, 8, {1, 5, 7, 3, 8, 10, 11, 9}},
     {HEXAHEDRON, 8, {2, 6, 14, 12, 3, 7, 15, 13}},
     {HEXAHEDRON, 8, {3, 7, 15, 13, 9, 11, 17, 16}},
     {HEXAHEDRON, 8, {4, 18, 20, 6, 5, 19, 21, 7}},
     {HEXAHEDRON, 8, {5, 19, 21, 7, 10, 22, 23, 11}},
     {HEXAHEDRON, 8, {6, 20, 24, 14, 7, 21, 25, 15}},
     {HEXAHEDRON, 8, {7, 21, 25, 15, 11, 23, 26, 17}}}};
  static const struct Division prism = {18,
                                        {{0, -1, -1, -1, -1, -1, -1, -1},
                                         {1, -1, -1, -1, -1, -1, -1, -1},
                                         {2, -1, -1, -1, -1, -1, -1, -1},
                                         {3, -1, -1, -1, -1, -1, -1, -1},
                                         {4, -1, -1, -1, -1, -1, -1, -1},
                                         {5, -1, -1, -1, -1, -1, -1, -1},
                                         {0, 1, -1, -1, -1, -1, -1, -1},
                                         {1, 2, -1, -1, -1, -1, -1, -1},
                                         {0, 2, -1, -1, -1, -1, -1, -1},
                                         {3, 4, -1, -1, -1, -1, -1, -1},
                                         {4, 5, -1, -1, -1, -1, -1, -1},
                                         {3, 5, -1, -1, -1, -1, -1, -1},
                                         {0, 3, -1, -1, -1, -1, -1, -1},
                                         {1, 4, -1, -1, -1, -1, -1, -1},
                                         {2, 5, -1, -1, -1, -1, -1, -1},
                                         {0, 1, 3, 4, -1, -1, -1, -1},
                                         {1, 2, 4, 5, -1, -1, -1, -1},
                                         {0, 2, 3, 5, -1, -1, -1, -1}},
                                        8,
                                        {{PRISM, 6, {0, 6, 8, 12, 15, 17}},
                                         {PRISM, 6, {6, 1, 7, 15, 13, 16}},
                                         {PRISM, 6, {8, 7, 2, 17, 16, 14}},
                                         {PRISM, 6, {6, 7, 8, 15, 16, 17}},
                                         {PRISM, 6, {12, 15, 17, 3, 9, 11}},
                                         {PRISM, 6, {15, 13, 16, 9, 4, 10}},
                                         {PRISM, 6, {17, 16, 14, 11, 10, 5}},
                                         {PRISM, 6, {15, 16, 17, 9, 10, 11}}}};
  static const struct Division pyramid = {14,
                                          {{0, -1, -1, -1, -1, -1, -1, -1},
                                           {1, -1, -1, -1, -1, -1, -1, -1},
                                           {2, -1, -1, -1, -1, -1, -1, -1},
                                           {3, -1, -1, -1, -1, -1, -1, -1},
                                           {4, -1, -1, -1, -1, -1, -1, -1},
                                           {0, 1, -1, -1, -1, -1, -1, -1},
                                           {1, 2, -1, -1, -1, -1, -1, -1},
                                           {2, 3, -1, -1, -1, -1, -1, -1},
                                           {3, 0, -1, -1, -1, -1, -1, -1},
                                           {0, 1, 2, 3, -1, -1, -1, -1},
                                           {0, 4, -1, -1, -1, -1, -1, -1},
                                           {1, 4, -1, -1, -1, -1, -1, -1},
                                           {2, 4, -1, -1, -1, -1, -1, -1},
                                           {3, 4, -1, -1, -1, -1, -1, -1}},
                                          10,
                                          {{PYRAMID, 5, {0, 5, 9, 8, 10}},
                                           {PYRAMID, 5, {5, 1, 6, 9, 11}},
                                           {PYRAMID, 5, {9, 6, 2, 7, 12}},
                                           {PYRAMID, 5, {8, 9, 7, 3, 13}},
                                           {PYRAMID, 5, {10, 11, 12, 13, 4}},
                                           {PYRAMID, 5, {10, 13, 12, 11, 9}},
                                           {TETRAHEDRON, 4, {5, 10, 11, 9}},
                                           {TETRAHEDRON, 4, {6, 11, 12, 9}},
                                           {TETRAHEDRON, 4, {7, 12, 13, 9}},
                                           {TETRAHEDRON, 4, {8, 13, 10, 9}}}};

  switch(Geo_GetFirstOrderElementType(Type)) {
  case LINE: return &line;
  case TRIANGLE: return &triangle;
  case QUADRANGLE: return &quadrangle;
  case TETRAHEDRON: return &tetrahedron;
  case HEXAHEDRON: return &hexahedron;
  case PRISM: return &prism;
  case PYRAMID: return &pyramid;
  default: return NULL;
  }
}

// Adds to PE_L the post elements of PE (a part of the element GE, with its
// points in the reference element of GE), divided until their depth is Depth,
// with the coordinates of their points
void Cut_PostElement(struct PostElement *PE, struct Geo_Element *GE,
                     List_T *PE_L, int Index, int Depth, int Skin,
                     int DecomposeInSimplex)
{
  // the tetrahedra of the divisions (of a tetrahedron or of a pyramid, or of
  // an element decomposed in simplices) get the orientation of the element
  if(PE->Type == TETRAHEDRON && PE->NbrNodes == 4) {
    const double a[3] = {PE->u[1] - PE->u[0], PE->v[1] - PE->v[0],
                         PE->w[1] - PE->w[0]};
    const double b[3] = {PE->u[2] - PE->u[0], PE->v[2] - PE->v[0],
                         PE->w[2] - PE->w[0]};
    const double c[3] = {PE->u[3] - PE->u[0], PE->v[3] - PE->v[0],
                         PE->w[3] - PE->w[0]};
    if(a[0] * (b[1] * c[2] - b[2] * c[1]) - a[1] * (b[0] * c[2] - b[2] * c[0]) +
         a[2] * (b[0] * c[1] - b[1] * c[0]) <
       0.) {
      std::swap(PE->NumNodes[0], PE->NumNodes[1]);
      std::swap(PE->u[0], PE->u[1]);
      std::swap(PE->v[0], PE->v[1]);
      std::swap(PE->w[0], PE->w[1]);
    }
  }

  if(PE->Depth < Depth) {
    const struct Division *D = Get_Division(PE->Type);
    if(!D) {
      if(PE->Type == POINT_ELEMENT)
        Message::Error("Impossible to divide a Point recursively");
      else
        Message::Error("Recursive division not implemented for elements of "
                       "type %s",
                       Get_StringForDefine(Element_Type, PE->Type));
      return;
    }
    // the points of the division
    double P[27][3];
    for(int i = 0; i < D->NbrPoints; i++) {
      int num = 0;
      P[i][0] = P[i][1] = P[i][2] = 0.;
      for(int j = 0; j < 8 && D->Points[i][j] >= 0; j++, num++) {
        P[i][0] += PE->u[D->Points[i][j]];
        P[i][1] += PE->v[D->Points[i][j]];
        P[i][2] += PE->w[D->Points[i][j]];
      }
      for(int j = 0; j < 3; j++) P[i][j] /= num;
    }
    // the elements of the division, divided in turn
    const int ChildDepth = PE->Depth + 1;
    Destroy_PostElement(PE);
    for(int k = 0; k < D->NbrChildren; k++) {
      const int n = D->Children[k].NbrNodes;
      struct PostElement *C =
        Create_PostElement(Index, D->Children[k].Type, n, ChildDepth);
      for(int i = 0; i < n; i++) {
        C->NumNodes[i] = -1;
        C->u[i] = P[D->Children[k].Nodes[i]][0];
        C->v[i] = P[D->Children[k].Nodes[i]][1];
        C->w[i] = P[D->Children[k].Nodes[i]][2];
      }
      Cut_PostElement(C, GE, PE_L, Index, Depth, Skin, DecomposeInSimplex);
    }
    return;
  }

  // the coordinates of the points: those of the nodes of the element if the
  // post element is the element itself, otherwise by interpolation
  struct Element E;
  Get_InitDofOfElement(&E);
  E.GeoElement = GE;
  E.Num = E.GeoElement->Num;
  E.Type = E.GeoElement->Type;
  E.Region = E.GeoElement->Region;
  Get_NodesCoordinatesOfElement(&E);

  for(int i = 0; i < PE->NbrNodes; i++) {
    if(Skin == 0 && PE->Depth == 1 &&
       (DecomposeInSimplex == 0 || E.GeoElement->Type == LINE ||
        E.GeoElement->Type == TRIANGLE || E.GeoElement->Type == TETRAHEDRON)) {
      PE->x[i] = E.x[i];
      PE->y[i] = E.y[i];
      PE->z[i] = E.z[i];
    }
    else {
      Get_BFGeoElement(&E, PE->u[i], PE->v[i], PE->w[i]);
      PE->x[i] = PE->y[i] = PE->z[i] = 0.;
      for(int j = 0; j < E.GeoElement->NbrNodes; j++) {
        PE->x[i] += E.x[j] * E.n[j];
        PE->y[i] += E.y[j] * E.n[j];
        PE->z[i] += E.z[j] * E.n[j];
      }
    }
  }

  List_Add(PE_L, &PE);
}

/* ------------------------------------------------------------------------ */
/*  F i l l _ P o s t E l e m e n t                                         */
/* ------------------------------------------------------------------------ */

// The post element of a high order (curved) element, with all its nodes
static struct PostElement *Create_CurvedPostElement(struct Geo_Element *GE,
                                                    int Index)
{
  struct PostElement *PE = NULL;
#if defined(HAVE_GMSH)
  const nodalBasis *basis = BasisFactory::getNodalBasis(GetDP2Gmsh(GE->Type));
  if(basis) {
    int NbrNodes = basis->points.size1();
    PE = Create_PostElement(Index, GE->Type, NbrNodes, 1);
    for(int i = 0; i < NbrNodes; i++) {
      PE->NumNodes[i] = GE->NumNodes[i];
      int dim = basis->points.size2();
      PE->u[i] = (dim >= 1) ? basis->points(i, 0) : 0;
      PE->v[i] = (dim >= 2) ? basis->points(i, 1) : 0;
      PE->w[i] = (dim >= 3) ? basis->points(i, 2) : 0;
    }
  }
#endif
  return PE;
}

static const struct LagrangePostElement *LagrangePostPoints = NULL;

static void Get_LagrangePostPoint(int Nbr_Points, int Num, double *u, double *v,
                                  double *w, double *wght)
{
  *u = LagrangePostPoints->u[Num];
  *v = LagrangePostPoints->v[Num];
  *w = LagrangePostPoints->w[Num];
  *wght = 0.;
}

struct Quadrature *Get_LagrangePostPoints(const struct LagrangePostElement *L)
{
  LagrangePostPoints = L;
  return const_cast<struct Quadrature *>(&L->Points);
}

const struct LagrangePostElement *
Get_LagrangePostElement(struct Geo_Element *GE, int Order)
{
#if defined(HAVE_GMSH)
  // (the highest order of all the shapes in Gmsh)
  if(Order < 1 || Order > 9) return NULL;
  static std::map<std::pair<int, int>, struct LagrangePostElement> elements;
  auto it = elements.find({GE->Type, Order});
  if(it != elements.end()) return it->second.GmshType ? &it->second : NULL;
  struct LagrangePostElement &L = elements[{GE->Type, Order}];
  L.GmshType = 0;
  const int type = GetDP2Gmsh(GE->Type);
  if(GE->Type == POINT_ELEMENT)
    L.GmshType = type;
  else if(type > 0)
    L.GmshType = ElementType::getType(ElementType::getParentType(type), Order);
  const nodalBasis *basis =
    L.GmshType ? BasisFactory::getNodalBasis(L.GmshType) : NULL;
  const nodalBasis *primary =
    L.GmshType ?
      BasisFactory::getNodalBasis(ElementType::getPrimaryType(type)) :
      NULL;
  if(!basis || !primary) {
    L.GmshType = 0;
    return NULL;
  }
  L.Points.ElementType = GE->Type;
  L.Points.NumberOfPoints = L.Points.MaxNumberOfPoints = basis->points.size1();
  L.Points.NumberOfDivisions = L.Points.MaxNumberOfDivisions = 1;
  L.Points.StoppingCriterion = 0.;
  L.Points.Function = (void (*)())Get_LagrangePostPoint;
  L.Dimension = basis->dimension;
  L.NbrNodes = basis->points.size1();
  L.NbrVertices = primary->points.size1();
  struct Element E;
  Get_InitDofOfElement(&E);
  E.GeoElement = GE;
  E.Type = GE->Type;
  std::vector<double> sf(L.NbrVertices);
  const double scale = (double)Order * Order * Order;
  for(int i = 0; i < L.NbrNodes; i++) {
    const int dim = basis->points.size2();
    L.u.push_back((dim >= 1) ? basis->points(i, 0) : 0.);
    L.v.push_back((dim >= 2) ? basis->points(i, 1) : 0.);
    L.w.push_back((dim >= 3) ? basis->points(i, 2) : 0.);
    Get_BFGeoElement(&E, L.u[i], L.v[i], L.w[i]);
    L.n.insert(L.n.end(), E.n, E.n + GE->NbrNodes);
    // the shape functions of the vertices are multiples of 1 / Order^3 at the
    // nodes of the boundary of the element
    primary->f(L.u[i], L.v[i], L.w[i], sf.data());
    std::vector<std::pair<int, int> > vertices;
    for(int j = 0; j < L.NbrVertices; j++)
      if(fabs(sf[j]) > 1.e-8)
        vertices.push_back({j, (int)floor(sf[j] * scale + 0.5)});
    L.Vertices.push_back(vertices);
  }
  return &L;
#else
  return NULL;
#endif
}

// The post element of the Lagrange element of a given order on GE
static struct PostElement *Create_LagrangePostElement(struct Geo_Element *GE,
                                                      int Index, int Order)
{
  const struct LagrangePostElement *L = Get_LagrangePostElement(GE, Order);
  if(!L) return NULL;
  struct PostElement *PE = Create_PostElement(Index, GE->Type, L->NbrNodes, 1);
  struct Element E;
  Get_InitDofOfElement(&E);
  E.GeoElement = GE;
  E.Num = GE->Num;
  E.Type = GE->Type;
  Get_NodesCoordinatesOfElement(&E);
  const double *n = L->n.data();
  for(int i = 0; i < L->NbrNodes; i++) {
    PE->NumNodes[i] = -1;
    PE->u[i] = L->u[i];
    PE->v[i] = L->v[i];
    PE->w[i] = L->w[i];
    PE->x[i] = PE->y[i] = PE->z[i] = 0.;
    for(int j = 0; j < GE->NbrNodes; j++, n++) {
      PE->x[i] += E.x[j] * *n;
      PE->y[i] += E.y[j] * *n;
      PE->z[i] += E.z[j] * *n;
    }
  }
  return PE;
}

// The reference element of each first order shape: its vertices, its center,
// and the pieces (each given by its type and its vertices) in which it is
// divided to be printed: the element itself, its division in simplices, its
// facets (oriented with normals pointing outwards), and the division of these
// facets in simplices.

struct ReferencePiece {
  int Type, NbrNodes, Nodes[8];
};

struct ReferenceElement {
  int Type, NbrNodes;
  double Vertices[8][3], Center[3];
  std::vector<ReferencePiece> Simplices, Facets, SimplexFacets;
};

static const struct ReferenceElement *Get_ReferenceElement(int Type)
{
  static const struct ReferenceElement point = {
    POINT_ELEMENT, 1, {{0., 0., 0.}}, {0., 0., 0.}, {}, {}, {}};

  static const struct ReferenceElement line = {
    LINE, 2, {{-1., 0., 0.}, {1., 0., 0.}}, {0., 0., 0.}, {}, {}, {}};

  static const struct ReferenceElement triangle = {
    TRIANGLE,
    3,
    {{0., 0., 0.}, {1., 0., 0.}, {0., 1., 0.}},
    {1. / 3., 1. / 3., 0.},
    {},
    {{LINE, 2, {0, 1}}, {LINE, 2, {1, 2}}, {LINE, 2, {2, 0}}},
    {}};

  static const struct ReferenceElement quadrangle = {
    QUADRANGLE,
    4,
    {{-1., -1., 0.}, {1., -1., 0.}, {1., 1., 0.}, {-1., 1., 0.}},
    {0., 0., 0.},
    {{TRIANGLE, 3, {0, 1, 3}}, {TRIANGLE, 3, {1, 2, 3}}},
    {{LINE, 2, {0, 1}},
     {LINE, 2, {1, 2}},
     {LINE, 2, {2, 3}},
     {LINE, 2, {3, 0}}},
    {}};

  static const struct ReferenceElement tetrahedron = {
    TETRAHEDRON,
    4,
    {{0., 0., 0.}, {1., 0., 0.}, {0., 1., 0.}, {0., 0., 1.}},
    {0.25, 0.25, 0.25},
    {},
    {{TRIANGLE, 3, {0, 1, 3}},
     {TRIANGLE, 3, {0, 2, 1}},
     {TRIANGLE, 3, {0, 3, 2}},
     {TRIANGLE, 3, {1, 2, 3}}},
    {}};

  static const struct ReferenceElement hexahedron = {
    HEXAHEDRON,
    8,
    {{-1., -1., -1.},
     {1., -1., -1.},
     {1., 1., -1.},
     {-1., 1., -1.},
     {-1., -1., 1.},
     {1., -1., 1.},
     {1., 1., 1.},
     {-1., 1., 1.}},
    {0., 0., 0.},
    {{TETRAHEDRON, 4, {0, 1, 2, 5}},
     {TETRAHEDRON, 4, {0, 2, 5, 6}},
     {TETRAHEDRON, 4, {0, 4, 5, 6}},
     {TETRAHEDRON, 4, {0, 2, 3, 6}},
     {TETRAHEDRON, 4, {0, 4, 6, 7}},
     {TETRAHEDRON, 4, {0, 3, 6, 7}}},
    {{QUADRANGLE, 4, {0, 1, 5, 4}},
     {QUADRANGLE, 4, {0, 3, 2, 1}},
     {QUADRANGLE, 4, {0, 4, 7, 3}},
     {QUADRANGLE, 4, {1, 2, 6, 5}},
     {QUADRANGLE, 4, {2, 3, 7, 6}},
     {QUADRANGLE, 4, {4, 5, 6, 7}}},
    {{TRIANGLE, 3, {0, 3, 1}},
     {TRIANGLE, 3, {1, 3, 2}},
     {TRIANGLE, 3, {4, 5, 7}},
     {TRIANGLE, 3, {5, 6, 7}},
     {TRIANGLE, 3, {0, 4, 3}},
     {TRIANGLE, 3, {4, 7, 3}},
     {TRIANGLE, 3, {1, 2, 5}},
     {TRIANGLE, 3, {5, 2, 6}},
     {TRIANGLE, 3, {4, 0, 5}},
     {TRIANGLE, 3, {5, 0, 1}},
     {TRIANGLE, 3, {7, 6, 3}},
     {TRIANGLE, 3, {6, 2, 3}}}};

  static const struct ReferenceElement prism = {
    PRISM,
    6,
    {{0., 0., -1.},
     {1., 0., -1.},
     {0., 1., -1.},
     {0., 0., 1.},
     {1., 0., 1.},
     {0., 1., 1.}},
    {1. / 3., 1. / 3., 0.},
    {{TETRAHEDRON, 4, {0, 1, 2, 4}},
     {TETRAHEDRON, 4, {0, 2, 4, 5}},
     {TETRAHEDRON, 4, {0, 3, 4, 5}}},
    {{TRIANGLE, 3, {0, 2, 1}},
     {TRIANGLE, 3, {3, 4, 5}},
     {QUADRANGLE, 4, {0, 1, 4, 3}},
     {QUADRANGLE, 4, {0, 3, 5, 2}},
     {QUADRANGLE, 4, {1, 2, 5, 4}}},
    {{TRIANGLE, 3, {0, 2, 1}},
     {TRIANGLE, 3, {3, 4, 5}},
     {TRIANGLE, 3, {0, 1, 4}},
     {TRIANGLE, 3, {0, 4, 3}},
     {TRIANGLE, 3, {0, 5, 2}},
     {TRIANGLE, 3, {0, 3, 5}},
     {TRIANGLE, 3, {1, 2, 4}},
     {TRIANGLE, 3, {2, 5, 4}}}};

  static const struct ReferenceElement pyramid = {
    PYRAMID,
    5,
    {{-1., -1., 0.}, {1., -1., 0.}, {1., 1., 0.}, {-1., 1., 0.}, {0., 0., 1.}},
    {0., 0., 1. / 3.},
    {{TETRAHEDRON, 4, {0, 1, 3, 4}}, {TETRAHEDRON, 4, {1, 2, 3, 4}}},
    {{TRIANGLE, 3, {0, 1, 4}},
     {TRIANGLE, 3, {1, 2, 4}},
     {TRIANGLE, 3, {2, 3, 4}},
     {TRIANGLE, 3, {3, 0, 4}},
     {QUADRANGLE, 4, {0, 3, 2, 1}}},
    {{TRIANGLE, 3, {0, 1, 4}},
     {TRIANGLE, 3, {1, 2, 4}},
     {TRIANGLE, 3, {2, 3, 4}},
     {TRIANGLE, 3, {3, 0, 4}},
     {TRIANGLE, 3, {0, 2, 1}},
     {TRIANGLE, 3, {0, 3, 2}}}};

  switch(Geo_GetFirstOrderElementType(Type)) {
  case POINT_ELEMENT: return &point;
  case LINE: return &line;
  case TRIANGLE: return &triangle;
  case QUADRANGLE: return &quadrangle;
  case TETRAHEDRON: return &tetrahedron;
  case HEXAHEDRON: return &hexahedron;
  case PRISM: return &prism;
  case PYRAMID: return &pyramid;
  default: return NULL;
  }
}

// The post element of a piece of an element
static struct PostElement *
Create_PiecePostElement(struct Geo_Element *GE, int Index,
                        const struct ReferenceElement *R,
                        const struct ReferencePiece &P)
{
  struct PostElement *PE = Create_PostElement(Index, P.Type, P.NbrNodes, 1);
  for(int i = 0; i < P.NbrNodes; i++) {
    const int n = P.Nodes[i];
    PE->NumNodes[i] = GE->NumNodes[n];
    PE->u[i] = R->Vertices[n][0];
    PE->v[i] = R->Vertices[n][1];
    PE->w[i] = R->Vertices[n][2];
  }
  return PE;
}

// Fills the list with the post elements of an element: one Lagrange element
// of the given order (ExportOrder), points (the Gauss points, or the center
// of the element if Depth is 0) or pieces (the facets of the element with
// Skin, the element itself otherwise), further divided up to Depth. With
// KeepCurvedElements a high order element is kept as such, with all its nodes
// (otherwise only its vertices are used).
void Fill_PostElement(struct Geo_Element *GE, List_T *PE_L, int Index,
                      int Depth, int Skin, int DecomposeInSimplex,
                      int KeepCurvedElements, int Gauss, int ExportOrder)
{
  struct PostElement *PE;

  if(ExportOrder > 0) {
    if((PE = Create_LagrangePostElement(GE, Index, ExportOrder)))
      List_Add(PE_L, &PE);
    else
      Message::Error("No element of order %d for elements of type %s",
                     ExportOrder, Get_StringForDefine(Element_Type, GE->Type));
    return;
  }

  const struct ReferenceElement *R = Get_ReferenceElement(GE->Type);

  if(Gauss > 0) {
    int error;
    void (*f)(int, int, double *, double *, double *, double *);
    Get_FunctionForDefine(FunctionForGauss, GE->Type, &error, (void (**)())&f);
    if(!error) {
      double dummy;
      for(int i = 0; i < Gauss; i++) {
        PE = Create_PostElement(Index, POINT_ELEMENT, 1, 0);
        f(Gauss, i, &PE->u[0], &PE->v[0], &PE->w[0], &dummy);
        Cut_PostElement(PE, GE, PE_L, Index, 0, 0, DecomposeInSimplex);
      }
    }
  }
  else if(!Depth) {
    PE = Create_PostElement(Index, POINT_ELEMENT, 1, 0);
    PE->u[0] = R ? R->Center[0] : 0.;
    PE->v[0] = R ? R->Center[1] : 0.;
    PE->w[0] = R ? R->Center[2] : 0.;
    Cut_PostElement(PE, GE, PE_L, Index, Depth, 0, DecomposeInSimplex);
  }
  else if(!R) {
    return;
  }
  else if(Skin) {
    for(auto &P : (DecomposeInSimplex && !R->SimplexFacets.empty()) ?
                    R->SimplexFacets :
                    R->Facets) {
      PE = Create_PiecePostElement(GE, Index, R, P);
      Cut_PostElement(PE, GE, PE_L, Index, Depth, 1, DecomposeInSimplex);
    }
  }
  else {
    // an element of higher order is kept as such if it can be
    PE = (KeepCurvedElements && GE->Type != R->Type) ?
           Create_CurvedPostElement(GE, Index) :
           NULL;
    if(PE) {
      Cut_PostElement(PE, GE, PE_L, Index, Depth, 0, DecomposeInSimplex);
    }
    else if(DecomposeInSimplex && !R->Simplices.empty()) {
      for(auto &P : R->Simplices) {
        PE = Create_PiecePostElement(GE, Index, R, P);
        Cut_PostElement(PE, GE, PE_L, Index, Depth, 0, DecomposeInSimplex);
      }
    }
    else {
      struct ReferencePiece P = {
        R->Type, R->NbrNodes, {0, 1, 2, 3, 4, 5, 6, 7}};
      PE = Create_PiecePostElement(GE, Index, R, P);
      Cut_PostElement(PE, GE, PE_L, Index, Depth, 0, DecomposeInSimplex);
    }
  }
}

/* ------------------------------------------------------------------------ */
/*  S o r t B y C o n n e c t i v i t y                                     */
/* ------------------------------------------------------------------------ */

int Compare_PostElement_Node(struct PostElement *PE1, int n1,
                             struct PostElement *PE2, int n2)
{
  double TOL = Current.GeoData->CharacteristicLength * 1.e-8;
  if((fabs(PE1->x[n1] - PE2->x[n2]) < TOL) &&
     (fabs(PE1->y[n1] - PE2->y[n2]) < TOL) &&
     (fabs(PE1->z[n1] - PE2->z[n2]) < TOL))
    return 1;
  return 0;
}

void Sort_PostElement_Connectivity(List_T *PostElement_L)
{
  int ii, jj, start, end, iPost, NbrPost;
  struct PostElement *PE, *PE2;

  NbrPost = List_Nbr(PostElement_L);
  if(!NbrPost) return;

  /*
     u[0] = 1 if the element is in the ordered list, with natural orientation
           -1 if the element is in the ordered list, but with opposite
     orientation 0 if the element is not in the list v[0] = relative index (to
     the first element) in the ordered list
  */

  for(ii = 0; ii < NbrPost; ii++) {
    PE = *(struct PostElement **)List_Pointer(PostElement_L, ii);
    if(PE->NbrNodes != 2) {
      Message::Error("Connectivity sorting impossible for %d-noded elements",
                     PE->NbrNodes);
      return;
    }
    PE->u[0] = 0.;
  }

  PE = *(struct PostElement **)List_Pointer(PostElement_L, 0);
  PE->u[0] = 1.;
  PE->v[0] = 0.;

  iPost = 1;
  while(iPost < NbrPost) {
    const int iPostBefore = iPost;
    for(ii = 0; ii < NbrPost; ii++) {
      PE = *(struct PostElement **)List_Pointer(PostElement_L, ii);
      if(PE->u[0]) {
        if(PE->u[0] > 0) {
          start = 0;
          end = 1;
        }
        else {
          start = 1;
          end = 0;
        }
        for(jj = 0; jj < NbrPost; jj++) {
          if(jj != ii) {
            PE2 = *(struct PostElement **)List_Pointer(PostElement_L, jj);
            if(!PE2->u[0]) {
              if(Compare_PostElement_Node(PE, end, PE2, 0)) {
                PE2->u[0] = 1.;
                PE2->v[0] = PE->v[0] + 1.;
                iPost++;
              }
              else if(Compare_PostElement_Node(PE, start, PE2, 0)) {
                PE2->u[0] = -1.;
                PE2->v[0] = PE->v[0] - 1.;
                iPost++;
              }
              else if(Compare_PostElement_Node(PE, start, PE2, 1)) {
                PE2->u[0] = 1.;
                PE2->v[0] = PE->v[0] - 1.;
                iPost++;
              }
              else if(Compare_PostElement_Node(PE, end, PE2, 1)) {
                PE2->u[0] = -1.;
                PE2->v[0] = PE->v[0] + 1.;
                iPost++;
              }
            }
          }
        }
      }
    }
    List_Sort(PostElement_L, fcmp_PostElement_absu0);
    if(iPost == iPostBefore) {
      // (no element is connected to those already sorted)
      Message::Error("Connectivity sorting impossible: the elements are not "
                     "all connected");
      break;
    }
  }
  List_Sort(PostElement_L, fcmp_PostElement_v0);
}
