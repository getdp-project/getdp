// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.
//
// Contributor(s):
//   Jean-Francois Remacle
//

#include <math.h>
#include <algorithm>
#include <cstdint>
#include <map>
#include <unordered_set>
#include <vector>
#include "GetDPConfig.h"
#include "ProData.h"
#include "ProDefine.h"
#include "GeoData.h"
#include "Get_Geometry.h"
#include "Pos_Search.h"
#include "BoxTree.h"
#include "Get_DofOfElement.h"
#include "ExtendedGroup.h"
#include "DofData.h"
#include "Message.h"
#include "BF.h"

#if defined(HAVE_GMSH)
#include <gmsh/BasisFactory.h>
#include <gmsh/nodalBasis.h>
#include <gmsh/bezierBasis.h>
#include <gmsh/fullMatrix.h>
#endif

#define SQU(a) ((a) * (a))

// when all the ranks look for the same point, each one in the elements of its
// mesh partition
static bool InPartitionOfThisRank = false;
void Pos_SearchInPartitionOfThisRank(bool own) { InPartitionOfThisRank = own; }

// The Bezier control points of a curved element, which bound it (a curved
// face can bulge out of the box of the nodes), as a linear combination of its
// nodes: one row of NbrNodes coefficients per control point, the same for all
// the elements of a type (as in Gmsh, see MElementBB). Empty for a straight
// element, bounded by its nodes.
static const std::vector<double> &LagrangeToBezier(struct Element *Element)
{
  static std::map<int, std::vector<double> > cache;
  auto it = cache.find(Element->Type);
  if(it != cache.end()) return it->second;
  std::vector<double> &m = cache[Element->Type];
#if defined(HAVE_GMSH)
  const nodalBasis *nb = BasisFactory::getNodalBasis(GetDP2Gmsh(Element->Type));
  int n = Element->GeoElement->NbrNodes;
  if(!nb || nb->order < 2 || nb->getNumShapeFunctions() != n) return m;
  const bezierBasis *bb =
    BasisFactory::getBezierBasis(nb->parentType, nb->order);
  if(!bb) return m;
  // the values of the shape functions at the sampling points of the Bezier
  // basis, whose conversion to Bezier coefficients is linear, column by column
  const fullMatrix<double> &uvw = bb->getSamplingPointsToComputeBezierCoeff();
  fullMatrix<double> sf(uvw.size1(), n);
  for(int i = 0; i < uvw.size1(); i++) {
    double p[3] = {0., 0., 0.};
    for(int j = 0; j < uvw.size2() && j < 3; j++) p[j] = uvw(i, j);
    for(int j = 0; j < n; j++)
      BF_Node(Element, j + 1, p[0], p[1], p[2], &sf(i, j));
  }
  bezierCoeff b(FuncSpaceData(nb->parentType, nb->order, false), sf);
  if(b.getNumColumns() != n) return m;
  m.resize((std::size_t)b.getNumCoeff() * n);
  for(int i = 0; i < b.getNumCoeff(); i++)
    for(int j = 0; j < n; j++) m[(std::size_t)i * n + j] = b(i, j);
#endif
  return m;
}

// Returns by how much the box of the element was made bigger in each
// direction.
static double ComputeElementBox(struct Element *Element,
                                struct ElementBox *ElementBox)
{
  int n = Element->GeoElement->NbrNodes;
  const std::vector<double> &m = LagrangeToBezier(Element);
  int np = m.empty() ? n : (int)m.size() / n; // the points of the box
  for(int i = 0; i < np; i++) {
    double p[3] = {0., 0., 0.};
    if(m.empty()) {
      p[0] = Element->x[i];
      p[1] = Element->y[i];
      p[2] = Element->z[i];
    }
    else {
      for(int j = 0; j < n; j++) {
        double c = m[(std::size_t)i * n + j];
        p[0] += c * Element->x[j];
        p[1] += c * Element->y[j];
        p[2] += c * Element->z[j];
      }
    }
    if(!i) {
      ElementBox->Xmin = ElementBox->Xmax = p[0];
      ElementBox->Ymin = ElementBox->Ymax = p[1];
      ElementBox->Zmin = ElementBox->Zmax = p[2];
      continue;
    }
    ElementBox->Xmin = std::min(ElementBox->Xmin, p[0]);
    ElementBox->Xmax = std::max(ElementBox->Xmax, p[0]);
    ElementBox->Ymin = std::min(ElementBox->Ymin, p[1]);
    ElementBox->Ymax = std::max(ElementBox->Ymax, p[1]);
    ElementBox->Zmin = std::min(ElementBox->Zmin, p[2]);
    ElementBox->Zmax = std::max(ElementBox->Zmax, p[2]);
  }
  double x = ElementBox->Xmax - ElementBox->Xmin;
  double y = ElementBox->Ymax - ElementBox->Ymin;
  double z = ElementBox->Zmax - ElementBox->Zmin;
  double diag = sqrt(x * x + y * y + z * z);
  // make box 1% bigger
  const double c = 0.01 * diag;
  ElementBox->Xmin -= c;
  ElementBox->Xmax += c;
  ElementBox->Ymin -= c;
  ElementBox->Ymax += c;
  ElementBox->Zmin -= c;
  ElementBox->Zmax += c;
  return c;
}

// PointInXXX
static int PointInElementBox(struct ElementBox ElementBox, double x, double y,
                             double z)
{
  if(x > ElementBox.Xmax || x < ElementBox.Xmin ||
     y > ElementBox.Ymax || y < ElementBox.Ymin ||
     z > ElementBox.Zmax || z < ElementBox.Zmin) {
    return (0);
  }
  else {
    return (1);
  }
}

// A point is in an element if it is not further than tol outside of it, in the
// coordinates of the reference element (with a negative tol: at least that far
// inside).
static int PointInRefElement(struct Element *Element, double u, double v,
                             double w, double tol = 1.e-6)
{
  double ONE = 1. + tol;
  double ZERO = tol;

  switch(Element->Type) {
  case LINE:
  case LINE_2:
  case LINE_3:
  case LINE_4:
    if(u < -ONE || u > ONE) { return (0); }
    return (1);
  case TRIANGLE:
  case TRIANGLE_2:
  case TRIANGLE_3:
  case TRIANGLE_4:
    if(u < -ZERO || v < -ZERO || u > (ONE - v)) { return (0); }
    return (1);
  case QUADRANGLE:
  case QUADRANGLE_2:
  case QUADRANGLE_2_8N:
  case QUADRANGLE_3:
  case QUADRANGLE_4:
    if(u < -ONE || v < -ONE || u > ONE || v > ONE) { return (0); }
    return (1);
  case TETRAHEDRON:
  case TETRAHEDRON_2:
  case TETRAHEDRON_3:
  case TETRAHEDRON_4:
    if(u < -ZERO || v < -ZERO || w < -ZERO || u > (ONE - v - w)) { return (0); }
    return (1);
  case HEXAHEDRON:
  case HEXAHEDRON_2:
  case HEXAHEDRON_2_20N:
  case HEXAHEDRON_3:
  case HEXAHEDRON_4:
    if(u < -ONE || v < -ONE || w < -ONE || u > ONE || v > ONE || w > ONE) {
      return (0);
    }
    return (1);
  case PRISM:
  case PRISM_2:
  case PRISM_2_15N:
  case PRISM_3:
  case PRISM_4:
    if(w > ONE || w < -ONE || u < -ZERO || v < -ZERO || u > (ONE - v)) {
      return (0);
    }
    return (1);
  case PYRAMID:
  case PYRAMID_2:
  case PYRAMID_2_13N:
  case PYRAMID_3:
    if(u < (w - ONE) || u > (ONE - w) || v < (w - ONE) || v > (ONE - w) ||
       w < -ZERO || w > ONE) {
      return (0);
    }
    return (1);
  default: return (0);
  }
}

// The dimension of the space a mesh needs, from its bounding box, as for
// Jacobian Auto (see Get_JacobianFunction): 1 for a mesh along x, 2 for a mesh
// in a plane z = constant, 3 otherwise. It is not the dimension of the mesh
// (GeoData::Dimension): the Jacobian Vol of the lines is singular if they are
// not along x, and that of the surfaces if they are not in a plane z =
// constant, where Sur or Lin are needed.
static int DimensionOfSpace(struct GeoData *GeoData)
{
  if(GeoData->Zmin != GeoData->Zmax) return DIM_3D;
  if(GeoData->Ymin != GeoData->Ymax) return DIM_2D;
  return DIM_1D;
}

int PointInElement(struct Element *Element, List_T *ExcludeRegion_L, double x,
                   double y, double z, double *u, double *v, double *w)
{
  struct ElementBox ElementBox;

  if(InPartitionOfThisRank &&
     !Dof_IsPartitionOfThisRank(Element->GeoElement->Partition))
    return (0);

  if(ExcludeRegion_L)
    if(List_Search(ExcludeRegion_L, &Element->GeoElement->Region, fcmp_int)) {
      return (0);
    }

  Element->Num = Element->GeoElement->Num;
  Element->Type = Element->GeoElement->Type;
  Element->Region = Element->GeoElement->Region;

  Get_NodesCoordinatesOfElement(Element);
  double c = ComputeElementBox(Element, &ElementBox);

  if(!PointInElementBox(ElementBox, x, y, z)) {
    return (0);
  }

  // (on a curved element, the Newton iterations do not converge for some
  // points outside of it, and stop at coordinates without meaning, which can
  // be in the reference element)
  if(!xyz2uvwInAnElement(Element, x, y, z, u, v, w)) return (0);

  if(!PointInRefElement(Element, *u, *v, *w)) {
    return (0);
  }

  // (u, v, w) is the point of a surface or of a curve that is the closest to
  // (x, y, z), which can be far from it: accept the same distance as the box
  // does for a surface or a curve along the axes
  if(DimensionOfElementType(Element->Type) + 1 <
     DimensionOfSpace(Current.GeoData)) {
    Get_BFGeoElement(Element, *u, *v, *w);
    double d[3] = {x, y, z};
    for(int i = 0; i < Element->GeoElement->NbrNodes; i++) {
      d[0] -= Element->x[i] * Element->n[i];
      d[1] -= Element->y[i] * Element->n[i];
      d[2] -= Element->z[i] * Element->n[i];
    }
    if(d[0] * d[0] + d[1] * d[1] + d[2] * d[2] > c * c) return (0);
  }

  return (1);
}

// ElementSearch

// The elements of a mesh and the tree of their bounding boxes. The boxes are
// numbered in the order the elements must be tested: the volumes, then the
// surfaces, then the curves, each in the order of the mesh.

struct ElementSearch {
  BoxTree Tree;
  std::vector<struct Geo_Element *> Elements;
  int NbrOfDim[3]; // number of curves, surfaces and volumes
  // whether an element is in several regions (e.g. of a surface in two
  // physical groups): it is then read once for each
  bool HasTwins = false;
  // the last element found (one for each mesh: the point search of a mesh
  // tries it first)
  struct Geo_Element *LastGeoElement = NULL;
};

// 0 for a curve, 1 for a surface, 2 for a volume, -1 otherwise
int DimensionOfElementType(int Type)
{
  switch(Type) {
  case LINE:
  case LINE_2:
  case LINE_3:
  case LINE_4: return 0;
  case TRIANGLE:
  case TRIANGLE_2:
  case TRIANGLE_3:
  case TRIANGLE_4:
  case QUADRANGLE:
  case QUADRANGLE_2:
  case QUADRANGLE_2_8N:
  case QUADRANGLE_3:
  case QUADRANGLE_4: return 1;
  case TETRAHEDRON:
  case TETRAHEDRON_2:
  case TETRAHEDRON_3:
  case TETRAHEDRON_4:
  case HEXAHEDRON:
  case HEXAHEDRON_2:
  case HEXAHEDRON_2_20N:
  case HEXAHEDRON_3:
  case HEXAHEDRON_4:
  case PRISM:
  case PRISM_2:
  case PRISM_2_15N:
  case PRISM_3:
  case PRISM_4:
  case PYRAMID:
  case PYRAMID_2:
  case PYRAMID_2_13N:
  case PYRAMID_3:
    return 2;
  default: return -1;
  }
}

static void Init_ElementSearch(struct GeoData *GeoData)
{

  Message::Info("Building the search tree of the elements...");

  struct ElementSearch *S = GeoData->ElementSearch = new ElementSearch;
  struct Element Element;
  Get_InitDofOfElement(&Element);
  int NbrGeoElements = Geo_GetNbrGeoElements();
  int Region = Current.Region;
  // the hashes of the sorted nodes of the elements (two equal hashes are taken
  // for twins: the search is then only slower)
  std::unordered_set<std::uint64_t> hashes;
  hashes.reserve(NbrGeoElements);
  std::vector<int> nodes;

  for(int dim = 2; dim >= 0; dim--) {
    S->NbrOfDim[dim] = 0;
    for(int iElm = 0; iElm < NbrGeoElements; iElm++) {
      Element.GeoElement = Geo_GetGeoElement(iElm);
      Element.Num = Element.GeoElement->Num;
      Element.Type = Element.GeoElement->Type;
      Current.Region = Element.Region = Element.GeoElement->Region;
      if(!Element.Region || DimensionOfElementType(Element.Type) != dim)
        continue;
      struct ElementBox Box;
      Get_NodesCoordinatesOfElement(&Element);
      ComputeElementBox(&Element, &Box);
      double min[3] = {Box.Xmin, Box.Ymin, Box.Zmin};
      double max[3] = {Box.Xmax, Box.Ymax, Box.Zmax};
      S->Tree.add(min, max);
      S->Elements.push_back(Element.GeoElement);
      S->NbrOfDim[dim]++;
      if(!S->HasTwins) {
        struct Geo_Element *ge = Element.GeoElement;
        nodes.assign(ge->NumNodes, ge->NumNodes + ge->NbrNodes);
        std::sort(nodes.begin(), nodes.end());
        std::uint64_t h = 14695981039346656037ull ^ (std::uint64_t)ge->Type;
        for(int n : nodes)
          h = (h ^ (std::uint64_t)(unsigned)n) * 1099511628211ull;
        if(!hashes.insert(h).second) S->HasTwins = true;
      }
    }
  }
  S->Tree.build();
  Current.Region = Region;

  Message::Info("...done: %d elements", S->Tree.size());
}

void Free_ElementSearch(struct GeoData *GeoData)
{
  // (called when the geometry of the mesh changes)
  Geo_GeometryChanged(GeoData);
  if(!GeoData->ElementSearch) return;
  delete GeoData->ElementSearch;
  GeoData->ElementSearch = NULL;
}

// Whether an element is in a group: in its regions, or in its list of elements
// (ElementsOf)
bool Pos_IsInGroup(struct Group *Group_P, struct Geo_Element *GE)
{
  if(Group_P->Type != ELEMENTLIST)
    return List_Search(Group_P->InitialList, &GE->Region, fcmp_int);
  return Check_IsEntityInExtendedGroup(Group_P, GE->Num, 0);
}

bool Pos_IsInGroups(const std::vector<struct Group *> &Groups,
                    struct Geo_Element *GE)
{
  for(struct Group *Group_P : Groups)
    if(Pos_IsInGroup(Group_P, GE)) return true;
  return false;
}

// Find the element of the mesh that contains the point (x, y, z), among the
// elements of dimension Dim (DIM_1D, DIM_2D, DIM_3D, or DIM_ALL: a volume if
// there is one, otherwise a surface, otherwise a curve) that are not in
// ExcludeRegion_L. A point on the boundary of several elements of the same
// dimension is taken in the first one that is in one of the PreferredGroups (if
// any), otherwise in the first one. On return the element and the coordinates
// (u, v, w) of the point in it are set, or Element->Num is NO_ELEMENT if there
// is none.
void InWhichElement(struct GeoData *GeoData, List_T *ExcludeRegion_L,
                    struct Element *Element, int Dim, double x, double y,
                    double z, double *u, double *v, double *w,
                    const std::vector<struct Group *> &PreferredGroups)
{
  // Note: on return, the geometric shape functions are guaranteed to be
  // initialized at u,v,w

  if(!GeoData->ElementSearch) Init_ElementSearch(GeoData);
  struct ElementSearch *S = GeoData->ElementSearch;
  struct Geo_Element *&LastGeoElement = S->LastGeoElement;

  // the boxes are numbered by decreasing dimension: those of the dimension
  // we look for have the numbers first, ..., last - 1; top is the dimension
  // of the elements that are tested first
  int first = 0, last = S->Tree.size();
  int top = S->NbrOfDim[2] ? 2 : S->NbrOfDim[1] ? 1 : 0;
  switch(Dim) {
  case DIM_3D:
    last = S->NbrOfDim[2];
    top = 2;
    break;
  case DIM_2D:
    first = S->NbrOfDim[2];
    last = first + S->NbrOfDim[1];
    top = 1;
    break;
  case DIM_1D:
    first = S->NbrOfDim[2] + S->NbrOfDim[1];
    top = 0;
    break;
  default: break;
  }

  // Successive points are often in the same element. A surface is not tried
  // first if there are volumes, since it would hide the volume of the point.
  // A point close to the boundary of the element is also within the tolerance
  // of its neighbours: the search below then gives the one with the lowest
  // number, whatever the previous point and the mesh partition were. If an
  // element can be in several regions, one that is not preferred is not tried
  // first.
  if(LastGeoElement && DimensionOfElementType(LastGeoElement->Type) == top &&
     (!S->HasTwins || PreferredGroups.empty() ||
      Pos_IsInGroups(PreferredGroups, LastGeoElement))) {
    Element->GeoElement = LastGeoElement;
    if(PointInElement(Element, ExcludeRegion_L, x, y, z, u, v, w) &&
       PointInRefElement(Element, *u, *v, *w, -1.e-3)) {
      return;
    }
  }

  // (the boxes are found in increasing order of their numbers, i.e. of the
  // numbers of the elements of each dimension)
  static std::vector<int> found;
  S->Tree.search(x, y, z, found);
  // the first element that contains the point, if it is not in a preferred
  // group: the elements of the same dimension that follow are tested for one
  // of a preferred group, which can contain the point on the boundary of the
  // other one, or also inside if the element is in several regions
  struct Geo_Element *other = NULL;
  for(std::size_t i = 0; i < found.size(); i++) {
    if(found[i] < first || found[i] >= last) continue;
    Element->GeoElement = S->Elements[found[i]];
    const bool preferred =
      PreferredGroups.empty() ||
      Pos_IsInGroups(PreferredGroups, Element->GeoElement);
    if(other) {
      if(DimensionOfElementType(Element->GeoElement->Type) !=
         DimensionOfElementType(other->Type))
        break;
      if(!preferred) continue;
    }
    if(PointInElement(Element, ExcludeRegion_L, x, y, z, u, v, w)) {
      if(preferred || (!S->HasTwins &&
                       PointInRefElement(Element, *u, *v, *w, -1.e-3))) {
        LastGeoElement = Element->GeoElement;
        return;
      }
      other = Element->GeoElement;
    }
  }
  if(other) {
    Element->GeoElement = LastGeoElement = other;
    PointInElement(Element, ExcludeRegion_L, x, y, z, u, v, w);
    return;
  }

  Element->Num = NO_ELEMENT;
  Element->Region = NO_REGION;
}

#define NR_PRECISION 1.e-6 // to be compared with the range of variation of uvw
#define NR_MAX_ITER 50

// Computes the coordinates (u, v, w) of the point (x, y, z) in the reference
// element by Newton iterations, and returns whether they converged
bool xyz2uvwInAnElement(struct Element *Element, double x, double y, double z,
                        double *u, double *v, double *w)
{
  double x_est, y_est, z_est;
  double u_new, v_new, w_new;
  double Error = 1.0;
  int i, iter = 1;
  int ChainDim = DIM_3D, Type_Dimension, Type_Jacobian;
  double (*Get_Jacobian)(struct Element *, MATRIX3x3 *);

  *u = *v = *w = 0.0;

  if(Element->Type &
     (TETRAHEDRON | TETRAHEDRON_2 | TETRAHEDRON_3 | TETRAHEDRON_4 | HEXAHEDRON |
      HEXAHEDRON_2 | HEXAHEDRON_2_20N | HEXAHEDRON_3 | HEXAHEDRON_4 | PRISM |
      PRISM_2 | PRISM_2_15N | PRISM_3 | PRISM_4 | PYRAMID | PYRAMID_2 |
      PYRAMID_2_13N | PYRAMID_3 ))
    ChainDim = DIM_3D;
  else if(Element->Type &
          (TRIANGLE | TRIANGLE_2 | TRIANGLE_3 | TRIANGLE_4 | QUADRANGLE |
           QUADRANGLE_2 | QUADRANGLE_2_8N | QUADRANGLE_3 | QUADRANGLE_4))
    ChainDim = DIM_2D;
  else if(Element->Type & (LINE | LINE_2 | LINE_3 | LINE_4))
    ChainDim = DIM_1D;
  else if(Element->Type & POINT_ELEMENT)
    ChainDim = DIM_0D;
  else {
    Message::Error("Unknown type of element in xyz2uvwInAnElement");
    return false;
  }

  const int SpaceDim = DimensionOfSpace(Current.GeoData);
  if(ChainDim == DIM_1D && SpaceDim == DIM_3D)
    Type_Jacobian = JACOBIAN_LIN;
  else if((ChainDim == DIM_1D && SpaceDim == DIM_2D) ||
          (ChainDim == DIM_2D && SpaceDim == DIM_3D))
    Type_Jacobian = JACOBIAN_SUR;
  else
    Type_Jacobian = JACOBIAN_VOL;

  while(Error > NR_PRECISION && iter < NR_MAX_ITER) {
    iter++;

    Get_BFGeoElement(Element, *u, *v, *w);
    Get_Jacobian =
      (double (*)(struct Element *, MATRIX3x3 *))Get_JacobianFunction(
        Type_Jacobian, Element->Type, &Type_Dimension);

    Element->DetJac = Get_Jacobian(Element, &Element->Jac);

    if(Element->DetJac != 0) {
      Get_InverseMatrix(Type_Dimension, Element->Type, Element->DetJac,
                        &Element->Jac, &Element->InvJac);

      x_est = y_est = z_est = 0.;
      for(i = 0; i < Element->GeoElement->NbrNodes; i++) {
        x_est += Element->x[i] * Element->n[i];
        y_est += Element->y[i] * Element->n[i];
        z_est += Element->z[i] * Element->n[i];
      }

      u_new = *u + Element->InvJac.c11 * (x - x_est) +
              Element->InvJac.c21 * (y - y_est) +
              Element->InvJac.c31 * (z - z_est);
      v_new = *v + Element->InvJac.c12 * (x - x_est) +
              Element->InvJac.c22 * (y - y_est) +
              Element->InvJac.c32 * (z - z_est);
      w_new = *w + Element->InvJac.c13 * (x - x_est) +
              Element->InvJac.c23 * (y - y_est) +
              Element->InvJac.c33 * (z - z_est);

      // a surface or a curve only has the coordinates u, v or u: what the
      // others get is the distance to the element, which does not converge
      if(Type_Jacobian != JACOBIAN_VOL) {
        w_new = 0.;
        if(ChainDim == DIM_1D) v_new = 0.;
      }

      Error = SQU(u_new - *u) + SQU(v_new - *v) + SQU(w_new - *w);

      *u = u_new;
      *v = v_new;
      *w = w_new;
    }
    else {
      Message::Warning("Zero determinant in 'xyz2uvwInAnElement'");
      return false;
    }
  }

  return Error <= NR_PRECISION;
}
