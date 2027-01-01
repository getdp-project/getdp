// GetDP - Copyright (C) 1997-2027 P. Dular and C. Geuzaine, University of Liège
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include <math.h>
#include <cmath>
#include <algorithm>
#include <vector>
#include <map>
#include "GetDPConfig.h"
#include "ProData.h"
#include "ProDefine.h"
#include "F.h"
#include "Cal_Value.h"
#include "MallocUtils.h"
#include "Message.h"

#if defined(HAVE_KERNEL)
#include "GeoData.h"
#include "GeoDistance.h"
#include "DofData.h"
#include "Get_Geometry.h"
#include "Get_FunctionValue.h"
#include "Gauss.h"
#endif

#define SQU(a) ((a) * (a))

void F_Normal(F_ARG)
{
#if !defined(HAVE_KERNEL)
  Message::Error("F_Normal requires Kernel");
#else
  if(!Current.Element || Current.Element->Num == NO_ELEMENT)
    Message::Error("No element on which to compute 'F_Normal'");

  Geo_CreateNormal(Current.Element->Type, Current.Element->x,
                   Current.Element->y, Current.Element->z, V->Val);

  V->Type = VECTOR;
  if(Current.NbrHar > 1) Cal_SetHarmonicValue(V);
#endif
}

void F_NormalG(F_ARG)
{
#if !defined(HAVE_KERNEL)
  Message::Error("F_NormalG requires Kernel");
#else
  int k;

  if(!Current.Element || Current.Element->Num == NO_ELEMENT)
    Message::Error("No element on which to compute 'F_NormalG'");

  if(Current.Element->Type == QUADRANGLE) {
    // normal of the surface Jacobian at the current Gauss point: x_u ^ x_v.
    // Normal[] is the constant normal of the triangle through the first three
    // nodes, which is not the normal {d f} is tangent to on a warped quad
    double *x = Current.Element->x, *y = Current.Element->y,
           *z = Current.Element->z;
    double u = Current.u, v = Current.v;
    double dNu[4] = {-(1. - v) / 4., (1. - v) / 4., (1. + v) / 4.,
                     -(1. + v) / 4.};
    double dNv[4] = {-(1. - u) / 4., -(1. + u) / 4., (1. + u) / 4.,
                     (1. - u) / 4.};
    double xu[3] = {0., 0., 0.}, xv[3] = {0., 0., 0.};
    for(k = 0; k < 4; k++) {
      xu[0] += dNu[k] * x[k]; xu[1] += dNu[k] * y[k]; xu[2] += dNu[k] * z[k];
      xv[0] += dNv[k] * x[k]; xv[1] += dNv[k] * y[k]; xv[2] += dNv[k] * z[k];
    }
    V->Val[0] = xu[1] * xv[2] - xu[2] * xv[1];
    V->Val[1] = xu[2] * xv[0] - xu[0] * xv[2];
    V->Val[2] = xu[0] * xv[1] - xu[1] * xv[0];
    double norm = sqrt(SQU(V->Val[0]) + SQU(V->Val[1]) + SQU(V->Val[2]));
    V->Val[0] /= norm;
    V->Val[1] /= norm;
    V->Val[2] /= norm;
  }
  else
    Geo_CreateNormal(Current.Element->Type, Current.Element->x,
                     Current.Element->y, Current.Element->z, V->Val);

  V->Type = VECTOR;
  if(Current.NbrHar > 1) Cal_SetHarmonicValue(V);
#endif
}

void F_NormalSource(F_ARG)
{
#if !defined(HAVE_KERNEL)
  Message::Error("F_NormalSource requires Kernel");
#else
  if(!Current.ElementSource || Current.ElementSource->Num == NO_ELEMENT)
    Message::Error("No element on which to compute 'F_NormalSource'");

  Geo_CreateNormal(Current.ElementSource->Type, Current.ElementSource->x,
                   Current.ElementSource->y, Current.ElementSource->z, V->Val);

  V->Type = VECTOR;
  if(Current.NbrHar > 1) Cal_SetHarmonicValue(V);
#endif
}

void F_Tangent(F_ARG)
{
  double tx, ty, tz, norm;

  if(!Current.Element || Current.Element->Num == NO_ELEMENT)
    Message::Error("No element on which to compute 'F_Tangent'");

  switch(Current.Element->Type) {
  case LINE:
    tx = Current.Element->x[1] - Current.Element->x[0];
    ty = Current.Element->y[1] - Current.Element->y[0];
    tz = Current.Element->z[1] - Current.Element->z[0];
    norm = sqrt(SQU(tx) + SQU(ty) + SQU(tz));
    V->Val[0] = tx / norm;
    V->Val[1] = ty / norm;
    V->Val[2] = tz / norm;
    break;

  default: Message::Error("Function 'Tangent' only valid for Line Elements");
  }

  V->Type = VECTOR;
  if(Current.NbrHar > 1) Cal_SetHarmonicValue(V);
}

void F_TangentSource(F_ARG)
{
  double tx, ty, tz, norm;

  if(!Current.ElementSource || Current.ElementSource->Num == NO_ELEMENT)
    Message::Error("No element on which to compute 'F_TangentSource'");

  switch(Current.ElementSource->Type) {
  case LINE:
    tx = Current.ElementSource->x[1] - Current.ElementSource->x[0];
    ty = Current.ElementSource->y[1] - Current.ElementSource->y[0];
    tz = Current.ElementSource->z[1] - Current.ElementSource->z[0];
    norm = sqrt(SQU(tx) + SQU(ty) + SQU(tz));
    V->Val[0] = tx / norm;
    V->Val[1] = ty / norm;
    V->Val[2] = tz / norm;
    break;

  default:
    Message::Error("Function 'TangentSource' only valid for Line Elements");
  }

  V->Type = VECTOR;
  if(Current.NbrHar > 1) Cal_SetHarmonicValue(V);
}

#if defined(HAVE_KERNEL)
static double Get_MeasureOfElement(struct Element &Element, int dim);
#endif

void F_ElementVol(F_ARG)
{
#if !defined(HAVE_KERNEL)
  Message::Error("F_ElementVol requires Kernel");
#else
  double Vol = 0.;
  MATRIX3x3 Jac;

  if(!Current.Element || Current.Element->Num == NO_ELEMENT)
    Message::Error("No element on which to compute 'F_ElementVol'");

  Get_NodesCoordinatesOfElement(Current.Element);
  Get_BFGeoElement(Current.Element, Current.u, Current.v, Current.w);

  // we use the most general case (3D embedding)

  switch(Current.Element->Type) {
  // the determinant of the Jacobian is constant on the straight simplices
  case LINE: Vol = 2. * JacobianLin3D(Current.Element, &Jac); break;
  case TRIANGLE: Vol = 0.5 * JacobianSur3D(Current.Element, &Jac); break;
  case TETRAHEDRON: Vol = 1. / 6. * JacobianVol3D(Current.Element, &Jac); break;
  case POINT_ELEMENT:
    Message::Error("F_ElementVol not implemented for %s",
                   Get_StringForDefine(Element_Type, Current.Element->Type));
    break;
  default:
    // but not on the other elements (it is only on the parallelograms and the
    // parallelepipeds), nor on the curved ones: it is integrated
    Vol = Get_MeasureOfElement(*Current.Element,
                               Geo_GetDimOfElement(Current.Element->Type));
    if(Vol < 0.)
      Message::Error("F_ElementVol not implemented for %s",
                     Get_StringForDefine(Element_Type, Current.Element->Type));
    // (the shape functions are those of the last integration point)
    Get_BFGeoElement(Current.Element, Current.u, Current.v, Current.w);
    break;
  }

  V->Type = SCALAR;
  V->Val[0] = fabs(Vol);
  Cal_SetHarmonicValue(V);
#endif
}

#if defined(HAVE_KERNEL)
// The measure of an element of dimension dim (its length, area or volume),
// the integral of the determinant of its Jacobian, or -1 if the element is of
// another dimension. The determinant is constant on the straight simplices,
// but not on the other elements, nor on the curved ones (e.g. the six-node
// triangles, where its value at a vertex was taken): the quadrature is exact
// for the determinant of the volumes and of the plane surfaces (whose degree,
// on the reference element, is at most dim times the order of the geometry),
// with two more degrees per order beyond the first for the square root in
// that of the lines and of the surfaces in 3D (a rule of thumb).
static double Get_MeasureOfElement(struct Element &Element, int dim)
{
  if(Geo_GetDimOfElement(Element.Type) != dim) return -1.;
  bool simplex;
  const int order = Get_GeometricOrder(Element.Type, &simplex);
  const int degree = dim * order + 2 * (order - 1);
  struct Quadrature *Quadrature_P =
    Get_AutomaticQuadrature(Element.Type, degree);
  if(!Quadrature_P) return -1.;
  void (*Get_IntPoint)(int, int, double *, double *, double *, double *) =
    (void (*)(int, int, double *, double *, double *, double *))
      Quadrature_P->Function;
  Get_NodesCoordinatesOfElement(&Element);
  double measure = 0.;
  for(int i = 0; i < Quadrature_P->NumberOfPoints; i++) {
    double u, v, w, weight;
    Get_IntPoint(Quadrature_P->NumberOfPoints, i, &u, &v, &w, &weight);
    Get_BFGeoElement(&Element, u, v, w);
    MATRIX3x3 Jac;
    const double DetJac = (dim == 3) ? JacobianVol3D(&Element, &Jac) :
                          (dim == 2) ? JacobianSur3D(&Element, &Jac) :
                                       JacobianLin3D(&Element, &Jac);
    measure += weight * fabs(DetJac);
  }
  return measure;
}

// the area of a surface element (or the length of a line element, i.e. its
// area for a thickness of 1 m), or -1
static double Get_SurfaceAreaOfElement(struct Element &Element)
{
  const double area = Get_MeasureOfElement(Element, 2);
  return (area >= 0.) ? area : Get_MeasureOfElement(Element, 1);
}

// the volume of a volume element, or -1
static double Get_VolumeOfElement(struct Element &Element)
{
  return Get_MeasureOfElement(Element, 3);
}

// SurfaceArea[], GetVolume[] and GetNumElements[] sum over all the elements of
// some regions. When the ranks only have a part of the mesh
// (Geo_IsDistributed) they cannot do it alone: before the pre-processing each
// rank computes the area, the volume and the number of elements of each region
// in its own mesh partition, and these are summed over the ranks.
struct RegionMeasure {
  double area, volume, count;
  // the type of an element that has no area or no volume (0 if none)
  double noArea, noVolume;
};
static std::map<int, RegionMeasure> RegionMeasures;
static double NumNodesOfAllRanks = 0.;

void F_ComputeRegionMeasures()
{
#if defined(HAVE_MPI)
  std::map<int, RegionMeasure> mine;
  struct Element Element;
  for(int i = 0; i < Geo_GetNbrGeoElements(); i++) {
    Element.GeoElement = Geo_GetGeoElement(i);
    if(!Dof_IsPartitionOfThisRank(Element.GeoElement->Partition)) continue;
    Element.Num = Element.GeoElement->Num;
    Element.Type = Element.GeoElement->Type;
    RegionMeasure &m = mine[Element.GeoElement->Region];
    const double area = Get_SurfaceAreaOfElement(Element);
    const double volume = Get_VolumeOfElement(Element);
    if(area >= 0.)
      m.area += area;
    else
      m.noArea = Element.Type;
    if(volume >= 0.)
      m.volume += volume;
    else
      m.noVolume = Element.Type;
    m.count += 1.;
  }
  std::vector<double> all;
  for(auto &m : mine) {
    double v[6] = {(double)m.first, m.second.area,   m.second.volume,
                   m.second.count,  m.second.noArea, m.second.noVolume};
    all.insert(all.end(), v, v + 6);
  }
  Message::Gather(all, true);
  RegionMeasures.clear();
  for(std::size_t i = 0; i < all.size(); i += 6) {
    RegionMeasure &m = RegionMeasures[(int)all[i]];
    m.area += all[i + 1];
    m.volume += all[i + 2];
    m.count += all[i + 3];
    if(all[i + 4]) m.noArea = all[i + 4];
    if(all[i + 5]) m.noVolume = all[i + 5];
  }

  // the number of nodes of the whole mesh (a node between partitions is on
  // several ranks)
  NumNodesOfAllRanks = Geo_CountNodesOverRanks(Current.GeoData);
#endif
}

// the sum over the regions of the list (or over the current region) of the
// area (what = 0), volume (1) or number of elements (2); all the regions for
// the number of elements without list
static double Get_MeasureOfRegions(List_T *Regions, int what, bool all = false)
{
  double sum = 0.;
  for(auto &m : RegionMeasures) {
    if(!all &&
       !(Regions ? List_Search(Regions, (void *)&m.first, fcmp_int) != 0 :
                   m.first == Current.Region))
      continue;
    const double none =
      (what == 0) ? m.second.noArea : (what == 1) ? m.second.noVolume : 0.;
    if(none)
      Message::Error("Function '%s' not valid for %s",
                     what ? "GetVolume" : "SurfaceArea",
                     Get_StringForDefine(Element_Type, (int)none));
    sum += (what == 0) ? m.second.area :
           (what == 1) ? m.second.volume : m.second.count;
  }
  return sum;
}
#endif

#if defined(HAVE_KERNEL)
// The area (what = 0, SurfaceArea[]) or the volume (what = 1, GetVolume[]) of
// the regions given as parameters, computed once, or of the current region,
// computed again when the region changes (and always outside of a region, e.g.
// with Print OnGlobal)
static double Get_MeasureOfFunction(struct Function *Fct, int what)
{
  const char *name = what ? "GetVolume" : "SurfaceArea";
  if(Fct->Active && !Fct->NbrParameters &&
     (Current.Region == -1 ||
      Current.Region != Fct->Active->Case.Measure.RegionCurrent)) {
    Free(Fct->Active);
    Fct->Active = NULL;
  }
  if(Fct->Active) return Fct->Active->Case.Measure.Value;

  // (the regions are sorted by List_Search)
  List_T *Regions = NULL;
  if(Fct->NbrParameters) {
    Regions = List_Create(Fct->NbrParameters, 1, sizeof(int));
    for(int i = 0; i < Fct->NbrParameters; i++) {
      int num = (int)Fct->Para[i];
      List_Add(Regions, &num);
    }
  }

  double value = 0.;
  int found = 0;
  if(Current.GeoData->IsPart) { // only a part of the mesh is here
    value = Get_MeasureOfRegions(Regions, what);
    found = 1;
  }
  else {
    for(int i = 0; i < Geo_GetNbrGeoElements(); i++) {
      struct Element Element;
      Element.GeoElement = Geo_GetGeoElement(i);
      if(Regions ? !List_Search(Regions, &Element.GeoElement->Region,
                                fcmp_int) :
                   Element.GeoElement->Region != Current.Region)
        continue;
      found++;
      Element.Num = Element.GeoElement->Num;
      Element.Type = Element.GeoElement->Type;
      double measure = what ? Get_VolumeOfElement(Element) :
                              Get_SurfaceAreaOfElement(Element);
      if(measure >= 0.)
        value += measure;
      else
        Message::Error("Function '%s' not valid for %s", name,
                       Get_StringForDefine(Element_Type, Element.Type));
    }
  }
  List_Delete(Regions);
  if(!found) Message::Info("No element found in %s[]", name);

  Fct->Active = (struct FunctionActive *)Malloc(sizeof(struct FunctionActive));
  Fct->Active->Case.Measure.RegionCurrent = Current.Region;
  Fct->Active->Case.Measure.Value = value;
  return value;
}
#endif

void F_SurfaceArea(F_ARG)
{
#if !defined(HAVE_KERNEL)
  Message::Error("F_SurfaceArea requires Kernel");
#else
  V->Val[0] = Get_MeasureOfFunction(Fct, 0);
  V->Type = SCALAR;
  Cal_SetHarmonicValue(V);
#endif
}

void F_GetVolume(F_ARG)
{
#if !defined(HAVE_KERNEL)
  Message::Error("F_GetVolume requires Kernel");
#else
  V->Val[0] = Get_MeasureOfFunction(Fct, 1);
  V->Type = SCALAR;
  Cal_SetHarmonicValue(V);
#endif
}

void F_GetNumElements(F_ARG)
{
#if !defined(HAVE_KERNEL)
  Message::Error("F_GetNumElements requires Kernel");
#else
  if(!Fct->Active) {
    Fct->Active =
      (struct FunctionActive *)Malloc(sizeof(struct FunctionActive));
    // (the regions are sorted by List_Search)
    List_T *Regions = NULL;
    if(Fct->NbrParameters) {
      Regions = List_Create(Fct->NbrParameters, 1, sizeof(int));
      for(int i = 0; i < Fct->NbrParameters; i++) {
        int num = (int)Fct->Para[i];
        List_Add(Regions, &num);
      }
    }

    int Count = 0;
    if(Current.GeoData->IsPart) // only a part of the mesh is here
      Count = (int)Get_MeasureOfRegions(Regions, 2, !Regions);
    else if(!Regions)
      Count = Geo_GetNbrGeoElements();
    else {
      for(int i = 0; i < Geo_GetNbrGeoElements(); i++)
        if(List_Search(Regions, &Geo_GetGeoElement(i)->Region, fcmp_int))
          Count++;
    }
    List_Delete(Regions);
    Fct->Active->Case.GetNumElements.Value = Count;
  }

  V->Type = SCALAR;
  V->Val[0] = Fct->Active->Case.GetNumElements.Value;
  Cal_SetHarmonicValue(V);
#endif
}

// The vectors that give the position in the overlap of the subdomain of this
// rank, e.g. for the profile of a PML there
void F_VectorFromPartition(F_ARG)
{
#if !defined(HAVE_KERNEL)
  Message::Error("F_VectorFromPartition requires Kernel");
#else
  Geo_VectorFromPartition(Current.x, Current.y, Current.z, V->Val);
  V->Type = VECTOR;
  Cal_SetHarmonicValue(V);
#endif
}

void F_VectorToSubdomainBoundary(F_ARG)
{
#if !defined(HAVE_KERNEL)
  Message::Error("F_VectorToSubdomainBoundary requires Kernel");
#else
  Geo_VectorToSubdomainBoundary(Current.x, Current.y, Current.z, V->Val);
  V->Type = VECTOR;
  Cal_SetHarmonicValue(V);
#endif
}

void F_GetNumNodes(F_ARG)
{
#if !defined(HAVE_KERNEL)
  Message::Error("F_GetNumNodes requires Kernel");
#else
  // TODO: accept arguments to limit to some regions
  V->Type = SCALAR;
  V->Val[0] = Current.GeoData->IsPart ? NumNodesOfAllRanks :
                                        Geo_GetNbrGeoNodes();
  Cal_SetHarmonicValue(V);
#endif
}

void F_CellSize(F_ARG)
{
#if !defined(HAVE_KERNEL)
  Message::Error("F_CellSize requires Kernel");
#else
  double cellSize, Vol;
  MATRIX3x3 Jac;
  double c11, c21, c12, c22, DetJac;
  int i;

  if(!Current.Element || Current.Element->Num == NO_ELEMENT)
    Message::Error("No element on which to compute 'CellSize'");

  Get_NodesCoordinatesOfElement(Current.Element);
  Get_BFGeoElement(Current.Element, 0., 0., 0.);

  switch(Current.Element->Type) {
  case LINE: cellSize = 2. * JacobianLin3D(Current.Element, &Jac); break;
  case TRIANGLE:
    c11 = c21 = c12 = c22 = 0.;

    for(i = 0; i < Current.Element->GeoElement->NbrNodes; i++) {
      c11 += Current.Element->x[i] * Current.Element->dndu[i][0];
      c21 += Current.Element->x[i] * Current.Element->dndu[i][1];
      c12 += Current.Element->y[i] * Current.Element->dndu[i][0];
      c22 += Current.Element->y[i] * Current.Element->dndu[i][1];
    }
    DetJac = c11 * c22 - c12 * c21;
    cellSize = sqrt(SQU(Current.Element->x[1] - Current.Element->x[0]) +
                    SQU(Current.Element->y[1] - Current.Element->y[0]) +
                    SQU(Current.Element->z[1] - Current.Element->z[0])) *
               sqrt(SQU(Current.Element->x[2] - Current.Element->x[1]) +
                    SQU(Current.Element->y[2] - Current.Element->y[1]) +
                    SQU(Current.Element->z[2] - Current.Element->z[1])) *
               sqrt(SQU(Current.Element->x[0] - Current.Element->x[2]) +
                    SQU(Current.Element->y[0] - Current.Element->y[2]) +
                    SQU(Current.Element->z[0] - Current.Element->z[2])) /
               fabs(DetJac);
    break;
  case QUADRANGLE:
    Vol = 4. * JacobianSur3D(Current.Element, &Jac);
    cellSize = sqrt(Vol);
    break;
  case TETRAHEDRON:
    cellSize = 0.;
    Message::Warning("Function CellSize not ready for TETRAHEDRON");
    break;
  case HEXAHEDRON:
    cellSize = 0.;
    Message::Warning("Function CellSize not ready for HEXAHEDRON");
    break;
  case PRISM:
    cellSize = 0.;
    Message::Warning("Function CellSize not ready for PRISM");
    break;
  default:
    cellSize = 0.;
    Message::Error("Function 'CellSize' not valid for %s",
                   Get_StringForDefine(Element_Type, Current.Element->Type));
  }

  V->Type = SCALAR;
  V->Val[0] = cellSize;
  Cal_SetHarmonicValue(V);
#endif
}

void F_SquNormEdgeValues(F_ARG)
{
#if !defined(HAVE_KERNEL)
  Message::Error("F_SquNormEdgeValues requires Kernel");
#else
  struct Geo_Element *GeoElement;
  int i;
  const int *NumNodes;
  double x[NBR_MAX_NODES_IN_ELEMENT];
  double y[NBR_MAX_NODES_IN_ELEMENT];
  double z[NBR_MAX_NODES_IN_ELEMENT];
  double xe[2], ye[2], ze[2];

  int numDofData, Code_BasisFunction, CodeExist = 0;
  struct Dof *Dof_P = NULL;
  double Val_Dof, Val_Dof_i, valSum, sizeEdge;
  int k;

  if(!Current.Element || Current.Element->Num == NO_ELEMENT)
    Message::Error("No element on which to compute 'SquNormEdgeValues'");

  numDofData = (int)Fct->Para[0];
  Code_BasisFunction = (int)Fct->Para[1];

  GeoElement = Current.Element->GeoElement;
  Geo_GetNodesCoordinates(GeoElement->NbrNodes, GeoElement->NumNodes, x, y, z);

  valSum = 0.;

  if(!GeoElement->NbrEdges) Geo_CreateEdgesOfElement(GeoElement);
  for(i = 0; i < GeoElement->NbrEdges; i++) {
    NumNodes = Geo_GetNodesOfEdgeInElement(GeoElement, i);
    xe[0] = x[abs(NumNodes[0]) - 1];
    xe[1] = x[abs(NumNodes[1]) - 1];
    ye[0] = y[abs(NumNodes[0]) - 1];
    ye[1] = y[abs(NumNodes[1]) - 1];
    ze[0] = z[abs(NumNodes[0]) - 1];
    ze[1] = z[abs(NumNodes[1]) - 1];

    CodeExist = ((Dof_P = Dof_GetDofStruct(
                    Current.DofData_P0 + numDofData, Code_BasisFunction,
                    llabs(GeoElement->NumEdges[i]), 0)) != NULL);

    if(CodeExist) {
      sizeEdge =
        sqrt(SQU(xe[1] - xe[0]) + SQU(ye[1] - ye[0]) + SQU(ze[1] - ze[0]));

      if(Current.NbrHar == 1) {
        Dof_GetRealDofValue(Current.DofData_P0 + numDofData, Dof_P, &Val_Dof);
        Val_Dof = Val_Dof / sizeEdge;
        valSum += SQU(Val_Dof) * sizeEdge;
      }
      else {
        for(k = 0; k < Current.NbrHar; k += 2) {
          Dof_GetComplexDofValue(Current.DofData_P0 + numDofData,
                                 Dof_P + k / 2 * gCOMPLEX_INCREMENT, &Val_Dof,
                                 &Val_Dof_i);
          Val_Dof = Val_Dof / sizeEdge;
          Val_Dof_i = Val_Dof_i / sizeEdge;
          valSum += (SQU(Val_Dof) + SQU(Val_Dof_i)) * sizeEdge;
        }
      }
    }
  }

  V->Type = SCALAR;
  V->Val[0] = valSum;
  Cal_SetHarmonicValue(V);
#endif
}

// The point of the ellipse x^2 / a^2 + y^2 / b^2 = 1 closest to the point
// (px, py), with a >= b > 0 and px, py >= 0 (D. Eberly, "Distance from a point
// to an ellipse, an ellipsoid, or a hyperellipsoid", Geometric Tools, 2013).
// The closest point (x, y) satisfies x = a^2 px / (t + a^2) and y = b^2 py /
// (t + b^2) for the root t of (a px / (t + a^2))^2 + (b py / (t + b^2))^2 = 1
// with t > -b^2, which is unique; with s = t / b^2, the root is found by
// bisection, down to the resolution of the doubles.
static void ClosestPointOnEllipse(double a, double b, double px, double py,
                                  double *x, double *y)
{
  if(py > 0.) {
    if(px > 0.) {
      const double z0 = px / a, z1 = py / b;
      const double g = z0 * z0 + z1 * z1 - 1.;
      if(g == 0.) { // on the ellipse
        *x = px;
        *y = py;
        return;
      }
      const double r0 = (a / b) * (a / b), n0 = r0 * z0;
      // the root s is between z1 - 1 and 0 inside, between 0 and |(n0,
      // z1)| - 1 outside
      double s0 = z1 - 1., s1 = (g < 0.) ? 0. : std::hypot(n0, z1) - 1.;
      double s = 0.;
      for(int iter = 0; iter < 2000; iter++) {
        s = 0.5 * (s0 + s1);
        if(s == s0 || s == s1) break;
        const double ratio0 = n0 / (s + r0), ratio1 = z1 / (s + 1.);
        const double gs = ratio0 * ratio0 + ratio1 * ratio1 - 1.;
        if(gs > 0.)
          s0 = s;
        else if(gs < 0.)
          s1 = s;
        else
          break;
      }
      *x = r0 * px / (s + r0);
      *y = py / (s + 1.);
    }
    else { // on the minor axis: its end
      *x = 0.;
      *y = b;
    }
  }
  else { // on the major axis: its end, or a point of the arc near it
    const double num = a * px, den = a * a - b * b;
    if(num < den) {
      const double xa = num / den;
      *x = a * xa;
      *y = b * std::sqrt(1. - xa * xa);
    }
    else {
      *x = a;
      *y = 0.;
    }
  }
}

void F_ProjectPointOnEllipse(F_ARG)
{
  // the semi-axes along x and y, and the point in the z = 0 plane
  double a = Fct->Para[0], b = Fct->Para[1];
  double px = A->Val[0], py = A->Val[1];

  // the closest point in the first quadrant, with the major axis along x,
  // then with the signs of the point (and the axes swapped back)
  const bool swap = (b > a);
  if(swap) {
    std::swap(a, b);
    std::swap(px, py);
  }
  double x, y;
  ClosestPointOnEllipse(a, b, std::fabs(px), std::fabs(py), &x, &y);
  if(px < 0.) x = -x;
  if(py < 0.) y = -y;
  if(swap) std::swap(x, y);

  for(int k = 0; k < Current.NbrHar; k++) {
    V->Val[MAX_DIM * k] = 0.;
    V->Val[MAX_DIM * k + 1] = 0.;
    V->Val[MAX_DIM * k + 2] = 0.;
  }
  V->Val[0] = x;
  V->Val[1] = y;
  V->Type = VECTOR;
}
