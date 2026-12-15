// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

// Legendre basis functions: hierarchical functions of arbitrary order of H1,
// H(curl), H(div) and L2, computed by Gmsh (the "H1Legendre", "HcurlLegendre",
// "HdivLegendre" and "L2Legendre" function spaces of its HierarchicalBasis
// module), on lines, triangles, quadrangles, tetrahedra, hexahedra and prisms.
//
// The functions of a space of order p are given by the name of the space and
// its order, on the entities of one type, or on all of them with Entity Auto:
//
//   { Name s; NameOfCoef u; Function BF_HcurlLegendre; Order p;
//     Support Omega; Entity Auto; }
//
// with BF_H1Legendre (p >= 1), BF_HcurlLegendre, BF_HdivLegendre and
// BF_L2Legendre (p >= 0), and their exterior derivatives BF_GradH1Legendre,
// BF_CurlHcurlLegendre and BF_DivHdivLegendre. Entity NodesOf[...],
// EdgesOf[...], FacetsOf[...] or VolumesOf[...] gives the functions of the
// space borne by these entities only, so that the order can differ from one
// type of entity or from one region to the other. A constraint on the
// coefficient (NameOfCoef u) applies to all the functions, each on its type
// of entity; the value of an Assign or Init constraint is given to the
// functions of lowest order (the nodal functions of H1, the Whitney functions
// of H(curl) and H(div)) and the other functions are set to zero. A tree gauge
// (EntityType EdgesOfTreeIn or FacetsOfTreeIn) applies to the Whitney
// functions only (see ConstraintInFSs in ProParser.y).
//
// BF_PerpendicularHcurlLegendre (p >= 1) gives the functions (0, 0, N) of
// H(curl) of a 2D problem (Form1P), with N the functions of H1 of order p,
// as BF_PerpendicularEdge from BF_Node, and BF_CurlPerpendicularHcurlLegendre
// their curl, grad N /\ z (Form2P); they are borne by the nodes, edges and
// facets, as the functions of H1, and have their order.
//
// A basis function of GetDP is one function per entity (node, edge, facet or
// volume), whereas the number of functions per entity grows with the order:
// such a basis function stands for one basis function per function of an
// entity, named s, s_E1, s_F0, ..., with the coefficients u, u_E1, u_F0, ...
// (the first one keeps the given names). These functions can also be given one
// by one, by the type of their entity and their position among the functions
// of that entity in Gmsh, which does not depend on the order of the space:
//
//   BF_H1Legendre_N0       function of a node          (Entity NodesOf)
//   BF_H1Legendre_E<k>     k-th function of an edge    (Entity EdgesOf)
//   BF_H1Legendre_F<k>     k-th function of a facet    (Entity FacetsOf)
//   BF_H1Legendre_V<k>     k-th function of a volume   (Entity VolumesOf)
//   BF_HcurlLegendre_E<k>, BF_HcurlLegendre_F<k>, BF_HcurlLegendre_V<k>
//   BF_HdivLegendre_F<k>, BF_HdivLegendre_V<k>
//   BF_L2Legendre_V<k>     k-th function of an element (Entity VolumesOf)
//   BF_PerpendicularHcurlLegendre_N0, _E<k>, _F<k>
//
// (or BF_H1Legendre_E_<k>, etc., as given by BF_H1Legendre_E~{k} in a loop).
//
// The functions of H(curl) are either gradients (the gradients of the
// functions of H1 of order p + 1, but the nodal ones) or not, in Gmsh as
// here: BF_HcurlLegendreGrad and BF_HcurlLegendreNoGrad (and their curls,
// BF_CurlHcurlLegendreGrad and BF_CurlHcurlLegendreNoGrad) give the functions
// of each part, as a space of order p or one by one (BF_HcurlLegendreNoGrad_E0,
// ...: the k-th function of an entity in the part, whose position in the whole
// space depends on the shape of the entity), so that a vector potential can be
// gauged by leaving the gradients out, with a tree gauge on the Whitney
// functions (which are not gradients).
// The triangular and quadrangular facets do not bear the same number of
// functions for a given order, and neither do the elements of different
// shapes: in a space of a given order, the function at a given position is
// only borne by the entities that have it at that order. Given one by one,
// the functions can be restricted to the entities of one shape, with FTri<k>
// and FQua<k> for the facets, and VTet<k>, VHex<k> and VPri<k> for the volumes
// (and VLin<k>, VTri<k> and VQua<k> for the elements of L2), e.g.
// BF_L2Legendre_VTet<k>: this is only needed for a space whose order differs
// from one shape to the other (e.g. the divergence of the functions of H(div)
// of order p, of order p - 1 on the tetrahedra and p on the other shapes).
//
// The functions of an entity are sorted by increasing order: the space of
// order p is made of the n first functions of each entity, with n given by
//
//                  H1                    H(curl)              H(div)
//   edge           p - 1                 p + 1                -
//   triangle       (p-2)(p-1)/2          (p-1)(p+1)           (p+1)(p+2)/2
//   quadrangle     (p-1)^2               2p(p+1)              (p+1)^2
//   tetrahedron    (p-3)(p-2)(p-1)/6     (p-2)(p-1)(p+1)/2    (p-1)(p+1)(p+2)/2
//   hexahedron     (p-1)^3               3p^2(p+1)            3p(p+1)^2
//   prism          (p-2)(p-1)^2/2        3(p-1)p(p+1)/2       p(p+1)(3p+4)/2
//
// with one function per node in H1, and for
// L2 p+1, (p+1)(p+2)/2, (p+1)^2, (p+1)(p+2)(p+3)/6, (p+1)^3 and (p+1)^2(p+2)/2
// functions on a line, a triangle, a quadrangle, a tetrahedron, a hexahedron
// and a prism. In H(curl), E0 is the Whitney function (BF_Edge) and on the
// simplices Ek, k > 0, is the gradient of order k; in H(div), F0 is the Whitney
// function (BF_Facet, up to the orientation of the facet); in L2, V0 is 1 (and
// not 1 over the measure of the reference element, as BF_Volume).
//
// The interior functions of a triangle or a quadrangle are facet functions,
// and those of a line edge functions, so that the functions of H1 and H(curl)
// on the lines, triangles and quadrangles are the traces of the functions of
// the elements they bound. The functions of H(div) are those of the volumes,
// and their normal traces on the triangles and quadrangles (a normal vector in
// the reference element, as BF_Facet): there are no functions of H(div) in the
// plane.
//
// Gmsh gives the functions on the reference element, and those of the facets
// for each orientation of a facet; the orientation of the edges and facets of
// an element is applied here, as in Gmsh, from the tags of the nodes.

#include <string>
#include <algorithm>
#include <array>
#include <map>
#include <unordered_set>
#include <utility>
#include <vector>
#include <stdlib.h>
#include <string.h>
#include "GetDPConfig.h"
#include "ProData.h"
#include "BF.h"
#include "Message.h"

#if defined(HAVE_KERNEL)
#include "GeoData.h"
#endif

#if defined(HAVE_GMSH_HIERARCHICAL) && defined(HAVE_KERNEL)

#define BF_ARG                                                                 \
  struct Element *Element, int NumEntity, double u, double v, double w,        \
    double Value[]

#include <gmsh/GmshDefines.h>
#include "HierarchicalBasis.h"

// the number of different functions that can be borne by the elements of a
// problem (a function and its derivative count for two)
#define MAX_FUNCTIONS 16384

// the highest order of the function spaces of Gmsh
#define MAX_ORDER 40

// the points kept in the cache of each family of elements (the integration
// points; many more points in the post-processing)
#define MAX_CACHE 2048

namespace {
  enum Space { H1 = 0, HCURL = 1, HDIV = 2, L2 = 3 };

  // The parts of a space: all its functions, those in the kernel of the
  // exterior derivative (the gradients in H(curl)), or the others
  enum Part { ALL = 0, KERNEL = 1, COMPLEMENT = 2 };

  // the names of a space and of its parts in Gmsh (the parts of H(div), the
  // curls, are not available on prisms: only their kernel is used here, for
  // the orders)
  const char *spaceName[4][3] = {
    {"H1Legendre", nullptr, nullptr},
    {"HcurlLegendre", "HcurlLegendreGrad", "HcurlLegendreNoGrad"},
    {"HdivLegendre", "HdivLegendreCurl", nullptr},
    {"L2Legendre", nullptr, nullptr}};

  // number of components of the functions of a space (0) and of their
  // derivatives (1)
  const int numComponents[4][2] = {{1, 3}, {3, 3}, {3, 1}, {1, 1}};

  // The shapes of the elements: the nodes of their edges and facets, as
  // numbered and ordered by the basis functions of Gmsh (see getEdgeSolin() and
  // getFaceSolin() in Gmsh), the quadrangular facets coming first
  enum { PNT = 0, LIN, TRI, QUA, TET, HEX, PRI, NUM_SHAPES };

  struct Shape {
    int type; // in Gmsh
    int dim, numVertices, numEdges, numFacets;
    int edges[12][2];
    int facets[6][4]; // -1 for the fourth node of a triangle
    bool simplex;
  };

  const Shape shapes[NUM_SHAPES] = {
    {TYPE_PNT, 0, 1, 0, 0, {}, {}, true},
    {TYPE_LIN, 1, 2, 1, 0, {{0, 1}}, {}, true},
    {TYPE_TRI, 2, 3, 3, 1, {{0, 1}, {1, 2}, {2, 0}}, {{0, 1, 2, -1}}, true},
    {TYPE_QUA,
     2,
     4,
     4,
     1,
     {{0, 1}, {1, 2}, {3, 2}, {0, 3}},
     {{0, 1, 3, 2}},
     false},
    {TYPE_TET,
     3,
     4,
     6,
     4,
     {{0, 1}, {1, 2}, {2, 0}, {0, 3}, {2, 3}, {1, 3}},
     {{0, 1, 2, -1}, {0, 1, 3, -1}, {0, 2, 3, -1}, {1, 2, 3, -1}},
     true},
    {TYPE_HEX,
     3,
     8,
     12,
     6,
     {{0, 1},
      {0, 3},
      {0, 4},
      {1, 2},
      {1, 5},
      {3, 2},
      {2, 6},
      {3, 7},
      {4, 5},
      {4, 7},
      {5, 6},
      {7, 6}},
     {{0, 1, 3, 2},
      {0, 1, 4, 5},
      {0, 3, 4, 7},
      {1, 2, 5, 6},
      {3, 2, 7, 6},
      {4, 5, 7, 6}},
     false},
    {TYPE_PRI,
     3,
     6,
     9,
     5,
     {{0, 1}, {0, 2}, {0, 3}, {1, 2}, {1, 4}, {2, 5}, {3, 4}, {3, 5}, {4, 5}},
     {{0, 1, 3, 4}, {0, 2, 3, 5}, {1, 2, 4, 5}, {0, 1, 2, -1}, {3, 4, 5, -1}},
     false}};

  int getShape(int elementType)
  {
    switch(elementType) {
    case POINT_ELEMENT: return PNT;
    case LINE:
    case LINE_2:
    case LINE_3:
    case LINE_4: return LIN;
    case TRIANGLE:
    case TRIANGLE_2:
    case TRIANGLE_3:
    case TRIANGLE_4: return TRI;
    case QUADRANGLE:
    case QUADRANGLE_2:
    case QUADRANGLE_2_8N:
    case QUADRANGLE_3:
    case QUADRANGLE_4: return QUA;
    case TETRAHEDRON:
    case TETRAHEDRON_2:
    case TETRAHEDRON_3:
    case TETRAHEDRON_4: return TET;
    case HEXAHEDRON:
    case HEXAHEDRON_2:
    case HEXAHEDRON_2_20N:
    case HEXAHEDRON_3:
    case HEXAHEDRON_4: return HEX;
    case PRISM:
    case PRISM_2:
    case PRISM_2_15N:
    case PRISM_3:
    case PRISM_4: return PRI;
    }
    return -1;
  }

  // the types of elements of each shape, in GetDP
  const int elementTypes[NUM_SHAPES] = {
    POINT_ELEMENT,
    LINE | LINE_2 | LINE_3 | LINE_4,
    TRIANGLE | TRIANGLE_2 | TRIANGLE_3 | TRIANGLE_4,
    QUADRANGLE | QUADRANGLE_2 | QUADRANGLE_2_8N | QUADRANGLE_3 | QUADRANGLE_4,
    TETRAHEDRON | TETRAHEDRON_2 | TETRAHEDRON_3 | TETRAHEDRON_4,
    HEXAHEDRON | HEXAHEDRON_2 | HEXAHEDRON_2_20N | HEXAHEDRON_3 | HEXAHEDRON_4,
    PRISM | PRISM_2 | PRISM_2_15N | PRISM_3 | PRISM_4};

  // The orientation of a facet for the basis functions of Gmsh, from the tags
  // of its nodes (see MFace::getOrientationFlagForFace() in Gmsh)
  void facetFlags(const long long *t, int n, int flags[3])
  {
    long long s[4]; // the sorted tags
    for(int i = 0; i < n; i++) s[i] = t[i];
    std::sort(s, s + n);
    flags[2] = 1;
    if(n == 3) {
      if(s[0] == t[0]) {
        flags[0] = 0;
        flags[1] = (s[1] == t[1]) ? 1 : -1;
      }
      else if(t[1] == s[0]) {
        flags[0] = 1;
        flags[1] = (t[0] == s[2]) ? 1 : -1;
      }
      else {
        flags[0] = 2;
        flags[1] = (t[1] == s[2]) ? 1 : -1;
      }
      return;
    }
    int c = 0;
    for(int i = 0; i < 4; i++)
      if(s[0] == t[i]) c = i;
    long long opposed = t[3 - c];
    long long a = s[0], b = (s[1] == opposed) ? s[2] : s[1];
    if(a == t[0]) {
      flags[0] = 1;
      flags[1] = 1;
      flags[2] = (b == t[1]) ? 1 : -1;
    }
    else if(a == t[1]) {
      flags[0] = -1;
      flags[1] = 1;
      flags[2] = (b == t[0]) ? 1 : -1;
    }
    else if(a == t[2]) {
      flags[0] = 1;
      flags[1] = -1;
      flags[2] = (b == t[3]) ? 1 : -1;
    }
    else {
      flags[0] = -1;
      flags[1] = -1;
      flags[2] = (b == t[2]) ? 1 : -1;
    }
  }

  // an index for the orientation of a facet
  int facetIndex(const int flags[3], bool triangle)
  {
    if(triangle) return flags[0] + (flags[1] == -1 ? 3 : 0);
    return (flags[0] == -1 ? 1 : 0) | (flags[1] == -1 ? 2 : 0) |
           (flags[2] == -1 ? 4 : 0);
  }

  // the value or the derivative of a function
  void store(Space space, int derivative, const Dual &f, double s[])
  {
    if(derivative && space == H1)
      for(int i = 0; i < 3; i++) s[i] = f.d[i];
    else
      s[0] = f.v;
  }
  void store(Space space, int derivative, const DualVector &f, double s[])
  {
    if(!derivative)
      for(int i = 0; i < 3; i++) s[i] = f.c[i].v;
    else if(space == HCURL)
      for(int i = 0; i < 3; i++) s[i] = f.curl(i);
    else
      s[0] = f.div();
  }
  // the component along w, for the normal traces
  double normal(const Dual &) { return 0.; }
  double normal(const DualVector &f) { return f.c[2].v; }
  Dual scale(double a, const Dual &f) { return a * f; }
  DualVector scale(double a, const DualVector &f) { return a * f; }

  // The basis functions of a space on a family of elements (points, lines,
  // triangles, ...), up to the highest order asked for so far
  class Family {
  public:
    virtual ~Family() {}
    // the function at the given position in the given part of the space on
    // the node, edge, facet or volume (type 0, 1, 2 or 3) number numEntity of
    // the element (starting at 1, in the numbering of GetDP), or its
    // derivative, in the reference element
    virtual void evaluate(struct Element *Element, int type, int part,
                          int position, int numEntity, double u, double v,
                          double w, int derivative, double s[]) = 0;
    // the order in Gmsh of the function at the given position on an entity of
    // the given type with the given number of nodes if it is a facet (-1 if
    // there is none), and whether it is known to be in the kernel of the
    // derivative
    virtual int order(int type, int numNodes, int position, bool &kernel) = 0;
    // the number of functions, in the given part of the space of the given
    // order, of an entity of the given type, with the given number of nodes if
    // it is a facet
    virtual int count(int type, int numNodes, int order, int part) = 0;
    // the position in the whole space of the function at the given position
    // in a part of the space, on an entity of the given type, with the given
    // number of nodes if it is a facet (-1 if there is none)
    virtual int position(int type, int numNodes, int part, int position) = 0;
  };

  // E is the type of the functions: Dual for the scalar functions of H1 and
  // L2, DualVector for the vector functions of H(curl) and H(div)
  template <class E> class FamilyOf : public Family {
  public:
    // the functions of the given space on the elements of the given shape; if
    // volume is not negative, the functions are the normal traces of the
    // functions of the first facet of the elements of that shape
    FamilyOf(Space space, int shape, int volume = -1)
      : _space(space), _element(&shapes[shape]),
        _shape(&shapes[(volume < 0) ? shape : volume]), _trace(volume >= 0)
    {
    }

    void evaluate(struct Element *Element, int type, int part, int position,
                  int numEntity, double u, double v, double w, int derivative,
                  double s[])
    {
      const int nc = numComponents[_space][derivative];
      for(int i = 0; i < nc; i++) s[i] = 0.;
      int entity = 0;
      if(_trace) {
        // the normal trace of the functions of the first facet (w = 0 in a
        // tetrahedron, w = -1 in a hexahedron) of a volume whose other nodes
        // have the largest tags: it only depends on the orientation of the
        // facet; the derivative has no trace
        if(derivative) return;
        type = 2;
        w = (_shape->type == TYPE_TET) ? 0. : -1.;
      }
      else {
        // the functions of L2 are those of the element, whatever its dimension
        if(_space == L2) type = _element->dim;
        entity = _entity(Element, type, numEntity);
        if(entity < 0) return;
      }
      // the position in the whole space, which depends on the shape of the
      // facet for a part of the space
      if(part != ALL) {
        int numNodes = (type == 2) ? (_triangle(entity) ? 3 : 4) : 0;
        position = this->position(type, numNodes, part, position);
        if(position < 0) return;
      }
      int index = _index(type, entity, position);
      if(index < 0) return;
      _orient(Element);
      Point &p = _point(u, v, w);
      if(type == 0)
        store(_space, derivative, p.vertex[index], s);
      else if(type == 1) {
        if(_reversed[entity] &&
           _basis->getEdgeFunctionSignForReversedEdge(position) < 0)
          store(_space, derivative, scale(-1., p.edge[index]), s);
        else
          store(_space, derivative, p.edge[index], s);
      }
      else if(type == 2) {
        const E &f = _facet(p, entity)[index];
        if(_trace)
          s[2] = normal(f);
        else
          store(_space, derivative, f, s);
      }
      else
        store(_space, derivative, p.bubble[index], s);
      // the Whitney functions of Gmsh (the first function of an edge in
      // H(curl), and of a quadrangular facet in H(div)) have a circulation
      // along their edge of 2, or a flux through their facet of 4: they are
      // scaled to be those of GetDP (BF_Edge, BF_Facet), of circulation or flux
      // 1, to which the values of the constraints are given
      if(position == 0 && _space == HCURL && type == 1)
        for(int i = 0; i < nc; i++) s[i] *= 0.5;
      if(position == 0 && _space == HDIV && type == 2 && !_triangle(entity))
        for(int i = 0; i < nc; i++) s[i] *= 0.25;
    }

    int order(int type, int numNodes, int position, bool &kernel)
    {
      kernel = false;
      if(_space == L2) type = _shape->dim;
      for(int p = (_space == H1) ? 1 : 0; p <= MAX_ORDER; p++) {
        if(!_has(ALL, p, type, numNodes, position)) continue;
        // only the simplices give the kernel of the derivative for all spaces
        if(p > 0 && _shape->simplex)
          kernel = _has(KERNEL, p, type, numNodes, position);
        return p;
      }
      return -1;
    }

    int count(int type, int numNodes, int order, int part)
    {
      if(_space == L2) type = _shape->dim;
      const std::vector<unsigned int> *l = _functions(part, order);
      if(!l) return 0;
      auto r = _range(*l, type, numNodes);
      return r.second - r.first;
    }

    int position(int type, int numNodes, int part, int position)
    {
      if(part == ALL) return position;
      if(!spaceName[_space][part]) return -1;
      // the functions of an entity in a part of the space are those of the
      // whole space at some of its positions, which do not depend on the
      // order: they are found in the part of the lowest order that has enough
      // of them, and kept
      const std::array<int, 4> key = {type, numNodes, part, position};
      auto it = _positions.find(key);
      if(it != _positions.end()) return it->second;
      int found = -1;
      for(int p = 0; p <= MAX_ORDER && found < 0; p++) {
        const std::vector<unsigned int> *l = _functions(part, p);
        if(!l) break;
        auto r = _range(*l, type, numNodes);
        if(r.second - r.first > position)
          found = *(r.first + position) & 0xffffff;
      }
      _positions[key] = found;
      return found;
    }

  private:
    // the positions in the whole space of the functions of its parts (see
    // position)
    std::map<std::array<int, 4>, int> _positions;
    Space _space;
    // the shape of the elements, and of the elements of the functions (a
    // volume for the traces)
    const Shape *_element, *_shape;
    bool _trace;
    // the functions at the current order: the numbers of functions per vertex,
    // edge, quadrangular and triangular facet, and in the volume
    int _order = -1;
    HierarchicalBasis *_basis = nullptr;
    int _perVertex = 0, _perEdge = 0, _perQuad = 0, _perTri = 0, _perBubble = 0;
    // the edges and facets in the numbering of Gmsh, by their number in GetDP
    std::vector<int> _edges, _facets;
    // the orientation of the edges and facets of the last element
    struct Geo_Element *_oriented = nullptr;
    bool _reversed[12];
    int _flags[6][3], _flagsIndex[6];
    // the functions at a point of the reference element, and those of each
    // facet for the orientations of the facet met so far
    struct Point {
      std::vector<E> vertex, edge, facet, bubble;
      std::vector<E> oriented[6][8];
    };
    typedef std::array<double, 3> Key;
    std::map<Key, Point> _cache;
    Point *_last = nullptr;
    Key _lastKey;

    // The functions of a part of the space at a given order (nullptr if there
    // is no such basis), on the first entity of each type and on the first
    // triangular facet: sorted keys, made of the type of the entity, of
    // whether it is the first triangular facet, and of the position of the
    // function. They are kept: creating a basis of Gmsh for each function of
    // a space would take too long at high order.
    std::map<std::pair<int, int>, std::pair<bool, std::vector<unsigned int> > >
      _functionLists;

    static unsigned int _key(int type, int numNodes, int position)
    {
      // the first entity, or the first facet with that number of nodes
      return ((2 * type + ((type == 2 && numNodes == 3) ? 1 : 0)) << 24) |
             position;
    }

    const std::vector<unsigned int> *_functions(int part, int order)
    {
      const std::pair<int, int> key(part, order);
      auto it = _functionLists.find(key);
      if(it == _functionLists.end()) {
        std::pair<bool, std::vector<unsigned int> > l;
        HierarchicalBasis *b =
          spaceName[_space][part] ?
            HierarchicalBasis::create(spaceName[_space][part], _shape->type,
                                      order) :
            nullptr;
        l.first = (b != nullptr);
        if(b) {
          const int nq = b->getNumQuadFace();
          for(auto &f : b->getFunctions()) {
            if(f.entity == 0) l.second.push_back(_key(f.type, 0, f.position));
            if(f.type == 2 && f.entity == nq)
              l.second.push_back(_key(2, 3, f.position));
          }
          delete b;
          std::sort(l.second.begin(), l.second.end());
        }
        it = _functionLists.emplace(key, std::move(l)).first;
      }
      return it->second.first ? &it->second.second : nullptr;
    }

    // the functions of the entities of a type (of the facets with that number
    // of nodes) in a list, sorted by position
    std::pair<std::vector<unsigned int>::const_iterator,
              std::vector<unsigned int>::const_iterator>
    _range(const std::vector<unsigned int> &l, int type, int numNodes) const
    {
      const unsigned int k = _key(type, numNodes, 0);
      return {std::lower_bound(l.begin(), l.end(), k),
              std::lower_bound(l.begin(), l.end(), k + (1 << 24))};
    }

    bool _has(int part, int order, int type, int numNodes, int position)
    {
      const std::vector<unsigned int> *l = _functions(part, order);
      return l && std::binary_search(l->begin(), l->end(),
                                     _key(type, numNodes, position));
    }

    bool _setOrder(int order)
    {
      if(_basis) delete _basis;
      _cache.clear();
      _last = nullptr;
      _order = -1;
      _basis =
        HierarchicalBasis::create(spaceName[_space][0], _shape->type, order);
      if(!_basis) return false;
      const int ne = _basis->getNumEdge(), nq = _basis->getNumQuadFace(),
                nt = _basis->getNumTriFace();
      _perVertex = _basis->getNumVertexFunction() ? 1 : 0;
      _perEdge = ne ? _basis->getNumEdgeFunction() / ne : 0;
      _perQuad = nq ? _basis->getNumQuadFaceFunction() / nq : 0;
      _perTri = nt ? _basis->getNumTriFaceFunction() / nt : 0;
      _perBubble = _basis->getNumBubbleFunction();
      _order = order;
      return true;
    }

    // whether the facet is a triangle
    bool _triangle(int facet) const { return _shape->facets[facet][3] < 0; }

    // the index of a function among those of the entities of its type (-1 if
    // there is none at the current order)
    int _indexAtOrder(int type, int entity, int position) const
    {
      if(_order < 0) return -1;
      switch(type) {
      case 0: return (position < _perVertex) ? entity : -1;
      case 1: return (position < _perEdge) ? entity * _perEdge + position : -1;
      case 2:
        // the functions of the quadrangular facets come first
        if(_triangle(entity)) {
          int nq = _basis->getNumQuadFace();
          return (position < _perTri) ?
                   nq * _perQuad + (entity - nq) * _perTri + position :
                   -1;
        }
        return (position < _perQuad) ? entity * _perQuad + position : -1;
      default: return (position < _perBubble) ? position : -1;
      }
    }

    int _index(int type, int entity, int position)
    {
      int index = _indexAtOrder(type, entity, position);
      if(index >= 0) return index;
      // not in the space of the current order: raise the order
      int old = _order;
      for(int p = std::max(old + 1, (_space == H1) ? 1 : 0); p <= MAX_ORDER;
          p++) {
        if(!_setOrder(p)) break;
        index = _indexAtOrder(type, entity, position);
        if(index >= 0) return index;
      }
      static const char *names[4] = {"nodes", "edges", "facets", "volume"};
      Message::Error("No function at position %d on the %s of this type of "
                     "element in the basis of %s",
                     position, names[type], spaceName[_space][0]);
      if(old >= 0) _setOrder(old);
      return -1;
    }

    // the edges and facets of an element are not numbered in the same way in
    // GetDP and in Gmsh: match them through their nodes
    void _numberEntities(struct Element *Element)
    {
      struct Geo_Element *ge = Element->GeoElement;
      _edges = {0};
      _facets = {0};
      if(_shape->dim < 2) return;
      if(ge->NbrEdges == 0) Geo_CreateEdgesOfElement(ge);
      _edges.assign(ge->NbrEdges, -1);
      for(int i = 0; i < ge->NbrEdges; i++) {
        const int *n = Geo_GetNodesOfEdgeInElement(ge, i);
        int mask = (1 << (abs(n[0]) - 1)) | (1 << (abs(n[1]) - 1));
        for(int j = 0; j < _shape->numEdges; j++)
          if(mask ==
             ((1 << _shape->edges[j][0]) | (1 << _shape->edges[j][1])))
            _edges[i] = j;
      }
      if(_shape->dim < 3) return;
      if(ge->NbrFacets == 0) Geo_CreateFacetsOfElement(ge);
      _facets.assign(ge->NbrFacets, -1);
      for(int i = 0; i < ge->NbrFacets; i++) {
        const int *n = Geo_GetNodesOfFacetInElement(ge, i);
        int mask = 0;
        for(int k = 0; k < 4 && n[k]; k++) mask |= (1 << (abs(n[k]) - 1));
        for(int j = 0; j < _shape->numFacets; j++) {
          int m = 0;
          for(int k = 0; k < 4; k++)
            if(_shape->facets[j][k] >= 0) m |= (1 << _shape->facets[j][k]);
          if(mask == m) _facets[i] = j;
        }
      }
    }

    int _entity(struct Element *Element, int type, int numEntity)
    {
      if(type == 3) return 0;
      if(type == 0) { // the nodes have the same numbers
        if(numEntity >= 1 && numEntity <= _shape->numVertices)
          return numEntity - 1;
        // no function on the nodes of the high order elements
        return -1;
      }
      if(_edges.empty()) _numberEntities(Element);
      const std::vector<int> &e = (type == 1) ? _edges : _facets;
      if(numEntity < 1 || numEntity > (int)e.size() || e[numEntity - 1] < 0) {
        Message::Error("Wrong %s number %d in the basis of %s",
                       (type == 1) ? "edge" : "facet", numEntity,
                       spaceName[_space][0]);
        return -1;
      }
      return e[numEntity - 1];
    }

    // The orientation of the edges and facets of the element, from the order
    // of their nodes (see Geo_NodeKey: the order of the tags of the nodes, or
    // of their master nodes on periodic meshes, so that an entity and its
    // periodic counterpart bear the same functions): an edge is reversed if
    // its first node is not the first one in that order
    void _orient(struct Element *Element)
    {
      struct Geo_Element *ge = Element->GeoElement;
      if(ge == _oriented) return;
      _oriented = ge;
      // the rank of the nodes of the element in the order of their keys (the
      // tags of their master nodes on periodic meshes), then the other nodes
      // of the volume of a trace
      long long t[8];
      const int n = _element->numVertices;
      struct Geo_NodeKey key[8];
      for(int i = 0; i < n; i++) Geo_GetNodeKey(ge->NumNodes[i], key[i]);
      for(int i = 0; i < n; i++) {
        t[i] = 0;
        for(int j = 0; j < n; j++)
          if(Geo_IsNodeKeyBefore(key[j], key[i])) t[i]++;
      }
      for(int i = n; i < _shape->numVertices; i++) t[i] = i;
      for(int i = 0; i < _shape->numEdges; i++)
        _reversed[i] = (t[_shape->edges[i][0]] > t[_shape->edges[i][1]]);
      for(int i = 0; i < _shape->numFacets; i++) {
        long long f[4];
        int n = _triangle(i) ? 3 : 4;
        for(int k = 0; k < n; k++) f[k] = t[_shape->facets[i][k]];
        facetFlags(f, n, _flags[i]);
        _flagsIndex[i] = facetIndex(_flags[i], n == 3);
      }
    }

    // the functions at a point of the reference element
    Point &_point(double u, double v, double w)
    {
      Key key = {u, v, w};
      if(_last && key == _lastKey) return *_last;
      auto it = _cache.find(key);
      if(it == _cache.end()) {
        if(_cache.size() >= MAX_CACHE) _cache.clear();
        it = _cache.insert({key, Point()}).first;
        Point &p = it->second;
        p.vertex.resize(_basis->getNumVertexFunction());
        p.edge.resize(_basis->getNumEdgeFunction());
        p.facet.resize(_basis->getNumQuadFaceFunction() +
                       _basis->getNumTriFaceFunction());
        p.bubble.resize(_basis->getNumBubbleFunction());
        const Dual x[3] = {Dual::coordinate(0, u), Dual::coordinate(1, v),
                           Dual::coordinate(2, w)};
        _basis->functions(x, p.vertex, p.edge, p.facet, p.bubble);
      }
      _last = &it->second;
      _lastKey = key;
      return it->second;
    }

    // the functions of the facets at a point, with those of the given facet
    // oriented as in the current element
    const std::vector<E> &_facet(Point &p, int facet)
    {
      std::vector<E> &f = p.oriented[facet][_flagsIndex[facet]];
      if(f.empty()) {
        f = p.facet;
        const Dual x[3] = {Dual::coordinate(0, _lastKey[0]),
                           Dual::coordinate(1, _lastKey[1]),
                           Dual::coordinate(2, _lastKey[2])};
        _basis->faceFunctions(x, _flags[facet][0], _flags[facet][1],
                              _flags[facet][2], facet, f);
      }
      return f;
    }
  };

  // the functions of a space on the elements of the given type in GetDP, if
  // any
  Family *getFamily(Space space, int shape)
  {
    static Family *families[4][NUM_SHAPES];
    static bool init = false;
    if(!init) {
      init = true;
      for(int s = 0; s < NUM_SHAPES; s++) {
        families[H1][s] = new FamilyOf<Dual>(H1, s);
        families[HCURL][s] = (s == PNT) ? nullptr :
                                          new FamilyOf<DualVector>(HCURL, s);
        families[HDIV][s] =
          (s < TET) ? nullptr : new FamilyOf<DualVector>(HDIV, s);
        families[L2][s] = (s == PNT) ? nullptr : new FamilyOf<Dual>(L2, s);
      }
      // the normal traces of the functions of H(div)
      families[HDIV][TRI] = new FamilyOf<DualVector>(HDIV, TRI, TET);
      families[HDIV][QUA] = new FamilyOf<DualVector>(HDIV, QUA, HEX);
    }
    return (shape >= 0) ? families[space][shape] : nullptr;
  }

  // A basis function does not know which function it is: each function used
  // in the problem (a space or its derivative, a type of entity, a part of the
  // space and a position in that part, and whether it is a perpendicular
  // function) is given one of a set of functions with the signature of the
  // basis functions. This is only done when the function is first borne by an
  // element (BF_SetLegendreFunction): the functions that the mesh does not need
  // (those of the volumes in 2D, of the shapes that it does not have, of the
  // spaces that are not used) take none.
  struct Slot {
    Space space;
    int derivative, type, part, position;
    // the perpendicular functions of H(curl), (0, 0, N), with N a function of
    // H1 (space is then H1)
    bool perpendicular;
  };
  std::vector<Slot> slots;
  std::unordered_set<void (*)()> usedFunctions;

  void evaluate(const Slot &s, BF_ARG)
  {
    const int nc = s.perpendicular ? 3 : numComponents[s.space][s.derivative];
    Family *family = getFamily(s.space, getShape(Element->Type));
    if(!family) {
      for(int i = 0; i < nc; i++) Value[i] = 0.;
      Message::Error("Unknown type of Element in the basis of %s",
                     spaceName[s.space][0]);
      return;
    }
    if(!s.perpendicular) {
      family->evaluate(Element, s.type, s.part, s.position, NumEntity, u, v,
                       w, s.derivative, Value);
      return;
    }
    // as BF_PerpendicularEdge and BF_CurlPerpendicularEdge: the function N of
    // H1 along z, (0, 0, N), and its curl, grad N /\ z = (dN/dv, -dN/du, 0)
    double f[3] = {0., 0., 0.};
    family->evaluate(Element, s.type, ALL, s.position, NumEntity, u, v, w,
                     s.derivative, f);
    if(s.derivative) {
      Value[0] = f[1];
      Value[1] = -f[0];
      Value[2] = 0.;
    }
    else {
      Value[0] = Value[1] = 0.;
      Value[2] = f[0];
    }
  }

  template <int I> void BF(BF_ARG)
  {
    evaluate(slots[I], Element, NumEntity, u, v, w, Value);
  }

  typedef void (*BF_Pointer)(BF_ARG);

  template <std::size_t... I>
  const BF_Pointer *getTable(std::index_sequence<I...>)
  {
    static const BF_Pointer table[] = {BF<I>...};
    return table;
  }

  void (*getFunction(Space space, int derivative, int type, int part,
                     int position, bool perpendicular))()
  {
    std::size_t i = 0;
    for(; i < slots.size(); i++)
      if(slots[i].space == space && slots[i].derivative == derivative &&
         slots[i].type == type && slots[i].part == part &&
         slots[i].position == position &&
         slots[i].perpendicular == perpendicular)
        break;
    if(i == slots.size()) {
      if(i == MAX_FUNCTIONS) {
        static bool first = true;
        if(first)
          Message::Error("Too many different Legendre basis functions on the "
                         "elements (maximum %d)", MAX_FUNCTIONS);
        first = false;
        return nullptr;
      }
      slots.push_back(
        {space, derivative, type, part, position, perpendicular});
    }
    void (*f)() =
      (void (*)())getTable(std::make_index_sequence<MAX_FUNCTIONS>())[i];
    usedFunctions.insert(f);
    return f;
  }

  // the Legendre functions of the basis functions (BasisFunction.Legendre is
  // the index of the function, plus one)
  typedef std::array<int, 5> Descriptor; // space, type, part, position,
                                         // perpendicular
  std::vector<Descriptor> descriptors;
  std::map<Descriptor, int> descriptorIndex;

  int getDescriptor(Space space, int type, int part, int position,
                    bool perpendicular)
  {
    const Descriptor d = {(int)space, type, part, position, perpendicular};
    auto it = descriptorIndex.find(d);
    if(it != descriptorIndex.end()) return it->second;
    descriptors.push_back(d);
    descriptorIndex[d] = descriptors.size();
    return descriptors.size();
  }
} // namespace

#endif

#if defined(HAVE_GMSH_HIERARCHICAL) && defined(HAVE_KERNEL)

namespace {
  // the first type of entity bearing functions: the nodes for H1, the edges
  // for H(curl), the facets for H(div) and the elements for L2
  int firstType(Space space) { return (space == L2) ? 3 : (int)space; }

  // the shape giving the functions of the triangular (numNodes = 3) or
  // quadrangular facets: H(div) has no functions in the plane
  int facetShape(Space space, int numNodes)
  {
    if(space == HDIV) return (numNodes == 4) ? HEX : TET;
    return (numNodes == 4) ? QUA : TRI;
  }

  // The order in GetDP of a function (or of its derivative) of order p in
  // Gmsh on a shape: for H1 and L2, p; for H(curl) and H(div) on the
  // simplices, 0.5 for the Whitney functions, p for the functions of order p
  // in the kernel of the derivative (the gradients and the curls), which
  // complete the polynomials of degree p, and p - 0.5 for the other functions
  // of order p (see the function space types in Gmsh); on the other shapes,
  // where the orders of GetDP do not match those of Gmsh, p + 0.5. One order
  // less for the derivatives.
  double getOrder(Space space, int derivative, int shape, int order,
                  bool kernel)
  {
    double o;
    if(space == H1 || space == L2)
      o = order;
    else if(shapes[shape].simplex)
      o = kernel ? order : (order > 0) ? order - 0.5 : 0.5;
    else
      o = order + 0.5;
    if(derivative) o = (o >= 1.) ? o - 1. : 0.;
    return o;
  }

  // Set the function at the given position in the given part of the space on
  // the entities of the given type, borne by the elements of the given types
  // (the order of the function is that on the given shape, with numNodes
  // nodes per facet); a perpendicular function (of H1, along z) has the order
  // of the function of H1
  bool setFunction(Space space, int derivative, int type, int part,
                   int position, int elementType, int entityFilter, int shape,
                   int numNodes, bool perpendicular, struct BasisFunction *bf)
  {
    Family *family = getFamily(space, shape);
    // the position in the whole space
    int p = family ? family->position(type, numNodes, part, position) : -1;
    bool kernel = false;
    int order = (p >= 0) ? family->order(type, numNodes, p, kernel) : -1;
    if(order < 0) return false;
    // (Function, dFunction and dInvFunction are set when the function is first
    // borne by an element, see BF_SetLegendreFunction)
    bf->Function = bf->dFunction = bf->dInvFunction = nullptr;
    bf->Legendre = getDescriptor(space, type, part, position, perpendicular);
    bf->LegendreDerivative = derivative;
    bf->Order = getOrder(space, derivative, shape, order, kernel);
    bf->ElementType = elementType;
    // the functions are oriented here, from the tags of the nodes
    bf->Orient = 0;
    bf->EntityFilter = entityFilter;
    // (the Whitney functions are the only functions of lowest order)
    bf->HigherOrder = (type != firstType(space) || p > 0);
    return true;
  }
} // namespace

#endif

bool BF_IsLegendre(void (*Function)())
{
#if defined(HAVE_GMSH_HIERARCHICAL) && defined(HAVE_KERNEL)
  return usedFunctions.count(Function) != 0;
#else
  return false;
#endif
}

void BF_SetLegendreFunction(struct BasisFunction *Function)
{
#if defined(HAVE_GMSH_HIERARCHICAL) && defined(HAVE_KERNEL)
  if(Function->Legendre <= 0 || Function->Function) return;
  const Descriptor &d = descriptors[Function->Legendre - 1];
  const Space space = (Space)d[0];
  const int derivative = Function->LegendreDerivative;
  void (*f)() = getFunction(space, 0, d[1], d[2], d[3], d[4]);
  // L2 has no derivative: the function itself, as BF_Volume
  void (*df)() =
    (space == L2) ? f : getFunction(space, 1, d[1], d[2], d[3], d[4]);
  // (too many functions: an error, and no function to call)
  if(!f || !df) f = df = (void (*)())BF_Zero;
  Function->Function = derivative ? df : f;
  Function->dFunction =
    (space == L2) ? f : derivative ? (void (*)())BF_Zero : df;
  Function->dInvFunction = derivative ? f : (void (*)())BF_Zero;
#else
  (void)Function;
#endif
}

double BF_GetLegendreOrder(const struct BasisFunction *Function,
                           int ElementType)
{
#if defined(HAVE_GMSH_HIERARCHICAL) && defined(HAVE_KERNEL)
  if(Function->Legendre <= 0) return -1.;
  const int i = Function->Legendre - 1;
  const int EntityFilter = Function->EntityFilter;
  const struct {
    Space space;
    int derivative, type, part, position;
  } slot = {(Space)descriptors[i][0], Function->LegendreDerivative,
            descriptors[i][1], descriptors[i][2], descriptors[i][3]};
  const int shape = getShape(ElementType);
  if(shape < 0) return -1.;
  // (the results are kept: finding the order of a function builds the bases
  // of the lower orders)
  static std::map<std::vector<int>, double> orders;
  const std::vector<int> key = {i, slot.derivative, shape, EntityFilter};
  auto it = orders.find(key);
  if(it != orders.end()) return it->second;
  double o = -1.;
  // the shapes giving the functions of the entities of the element (as in
  // BF_GetLegendreSpace): a line for the nodes and the edges, the triangles
  // and the quadrangles for the facets, the element itself for the volumes
  // and for L2
  const Shape &S = shapes[shape];
  std::vector<std::pair<int, int> > bearers; // shape, number of nodes
  if(slot.space == L2 || slot.type == 3) {
    if(slot.space == L2 || S.dim == 3) bearers.push_back({shape, 0});
  }
  else if(slot.type < 2) {
    if(S.dim >= 1 || slot.type == 0) bearers.push_back({LIN, 0});
  }
  else {
    for(int numNodes = 3; numNodes <= 4; numNodes++) {
      if(EntityFilter == ((numNodes == 3) ? ENTITYFILTER_QUADRANGLES :
                                            ENTITYFILTER_TRIANGLES))
        continue;
      bool found = (S.dim == 2 && S.numVertices == numNodes);
      for(int f = 0; f < S.numFacets && S.dim == 3; f++)
        if((S.facets[f][3] < 0) == (numNodes == 3)) found = true;
      if(found) bearers.push_back({facetShape(slot.space, numNodes), numNodes});
    }
  }
  for(auto &b : bearers) {
    Family *family = getFamily(slot.space, b.first);
    if(!family) continue;
    int p = family->position(slot.type, b.second, slot.part, slot.position);
    if(p < 0) continue;
    bool kernel = false;
    int order = family->order(slot.type, b.second, p, kernel);
    if(order < 0) continue;
    // (on the elements that are not simplices the functions of the edges
    // and of the triangles are not of lower degree in the element)
    o = std::max(o, getOrder(slot.space, slot.derivative,
                             S.simplex ? b.first : shape, order, kernel));
  }
  orders[key] = o;
  return o;
#else
  return -1.;
#endif
}

#if defined(HAVE_KERNEL)
#endif

unsigned long long BF_GetLegendreOrientation(struct Element *Element)
{
#if defined(HAVE_GMSH_HIERARCHICAL) && defined(HAVE_KERNEL)
  // the rank of each vertex in the order of the node keys (see _orient)
  int shape = getShape(Element->Type);
  if(shape < 0) return 0;
  struct Geo_Element *ge = Element->GeoElement;
  const int n = shapes[shape].numVertices;
  // The orientation is asked at each integration point of each term on the
  // element: that of the last element is kept. It is that of the same element
  // (same vertices) in the same mesh, with the same periodic nodes (their map
  // only grows, when the periodic nodes of a function space are generated).
  static struct {
    struct Geo_Element *element = nullptr;
    struct GeoData *geoData = nullptr;
    void *periodic = nullptr;
    std::size_t numPeriodic = 0;
    int nodes[8];
    unsigned long long orientation = 0;
  } last;
  auto *periodic = Current.GeoData->PeriodicNodes;
  const std::size_t numPeriodic = periodic ? periodic->size() : 0;
  if(last.element == ge && last.geoData == Current.GeoData &&
     last.periodic == (void *)periodic && last.numPeriodic == numPeriodic &&
     !memcmp(last.nodes, ge->NumNodes, n * sizeof(int)))
    return last.orientation;
  struct Geo_NodeKey key[8];
  for(int i = 0; i < n; i++) Geo_GetNodeKey(ge->NumNodes[i], key[i]);
  unsigned long long orientation = 0;
  for(int i = 0; i < n; i++) {
    unsigned long long rank = 0;
    for(int j = 0; j < n; j++)
      if(Geo_IsNodeKeyBefore(key[j], key[i])) rank++;
    orientation |= rank << (4 * i);
  }
  last.element = ge;
  last.geoData = Current.GeoData;
  last.periodic = (void *)periodic;
  last.numPeriodic = numPeriodic;
  memcpy(last.nodes, ge->NumNodes, n * sizeof(int));
  last.orientation = orientation;
  return orientation;
#else
  return 0;
#endif
}

// the names of the spaces: the space, whether it is the derivative, and
// whether it is made of the perpendicular functions (0, 0, N) of H(curl),
// with N in H1 (as BF_PerpendicularEdge from BF_Node), and the part of the
// space: all its functions (0), the gradients (1) or the other functions (2)
static const struct {
  const char *name;
  int space, derivative;
  bool perpendicular;
  int part;
} legendreNames[] = {{"BF_H1Legendre", 0, 0, false, 0},
                     {"BF_GradH1Legendre", 0, 1, false, 0},
                     {"BF_HcurlLegendre", 1, 0, false, 0},
                     {"BF_CurlHcurlLegendre", 1, 1, false, 0},
                     {"BF_HcurlLegendreGrad", 1, 0, false, 1},
                     {"BF_CurlHcurlLegendreGrad", 1, 1, false, 1},
                     {"BF_HcurlLegendreNoGrad", 1, 0, false, 2},
                     {"BF_CurlHcurlLegendreNoGrad", 1, 1, false, 2},
                     {"BF_HdivLegendre", 2, 0, false, 0},
                     {"BF_DivHdivLegendre", 2, 1, false, 0},
                     {"BF_L2Legendre", 3, 0, false, 0},
                     {"BF_PerpendicularHcurlLegendre", 0, 0, true, 0},
                     {"BF_CurlPerpendicularHcurlLegendre", 0, 1, true, 0}};

bool BF_IsLegendreSpace(const char *Name)
{
  for(auto &n : legendreNames)
    if(!strcmp(Name, n.name)) return true;
  return false;
}

bool BF_GetLegendreSpace(const char *Name, int Order, int EntityType,
                         std::vector<struct BasisFunction> &Functions)
{
  Functions.clear();
  int sp = -1, derivative = 0, part = 0;
  bool perpendicular = false;
  for(auto &n : legendreNames) {
    if(!strcmp(Name, n.name)) {
      sp = n.space;
      derivative = n.derivative;
      perpendicular = n.perpendicular;
      part = n.part;
    }
  }
  if(sp < 0 || EntityType < 0 || EntityType > 3) return false;

#if defined(HAVE_GMSH_HIERARCHICAL) && defined(HAVE_KERNEL)
  Space space = (Space)sp;
  if(Order < ((space == H1) ? 1 : 0) || Order > MAX_ORDER) {
    Message::Error("Wrong order %d for '%s' (%d to %d)", Order, Name,
                   (space == H1) ? 1 : 0, MAX_ORDER);
    return false;
  }
  const int type = EntityType;
  // no functions on the entities of that type
  if(type < firstType(space)) return true;

  // the shapes of the entities of that type, with the number of nodes of the
  // facets, the shape giving their functions and the elements bearing them
  const int *e = elementTypes;
  struct Bearer {
    int shape, numNodes, elementType, entityFilter, count;
  };
  std::vector<Bearer> bearers;
  if(space == L2) {
    for(int s = LIN; s <= PRI; s++)
      bearers.push_back({s, 0, e[s], ENTITYFILTER_NONE, 0});
  }
  else if(type == 0) {
    // no function on the high order nodes of an element
    bearers.push_back(
      {LIN, 0, e[PNT] | e[LIN] | e[TRI] | e[QUA] | e[TET] | e[HEX] | e[PRI],
       ENTITYFILTER_VERTICES, 0});
  }
  else if(type == 1) {
    bearers.push_back(
      {LIN, 0, e[LIN] | e[TRI] | e[QUA] | e[TET] | e[HEX] | e[PRI],
       ENTITYFILTER_NONE, 0});
  }
  else if(type == 2) {
    bearers.push_back({facetShape(space, 3), 3, e[TRI] | e[TET] | e[PRI],
                       ENTITYFILTER_TRIANGLES, 0});
    bearers.push_back({facetShape(space, 4), 4, e[QUA] | e[HEX] | e[PRI],
                       ENTITYFILTER_QUADRANGLES, 0});
  }
  else {
    for(int s = TET; s <= PRI; s++)
      bearers.push_back({s, 0, e[s], ENTITYFILTER_NONE, 0});
  }
  int n = 0;
  for(auto &b : bearers) {
    Family *family = getFamily(space, b.shape);
    b.count = family ? family->count(type, b.numNodes, Order, part) : 0;
    n = std::max(n, b.count);
  }

  // a function is borne by the entities with at least that many functions at
  // that order: the triangular and quadrangular facets do not bear the same
  // number of functions, nor do the elements of different shapes
  for(int position = 0; position < n; position++) {
    int elementType = 0, entityFilter = ENTITYFILTER_NONE, num = 0;
    const Bearer *first = nullptr;
    for(auto &b : bearers) {
      if(position >= b.count) continue;
      elementType |= b.elementType;
      entityFilter = b.entityFilter;
      if(!first) first = &b;
      num++;
    }
    if(num > 1) entityFilter = ENTITYFILTER_NONE;
    struct BasisFunction bf;
    if(!setFunction(space, derivative, type, part, position, elementType,
                    entityFilter, first->shape, first->numNodes, perpendicular,
                    &bf)) {
      Message::Error("No function at position %d for '%s' of order %d",
                     position, Name, Order);
      return false;
    }
    Functions.push_back(bf);
  }
  return true;
#else
  (void)derivative;
  (void)perpendicular;
  (void)part;
  (void)Order;
  Message::Error("'%s' requires the HierarchicalBasis module of Gmsh", Name);
  return false;
#endif
}

bool BF_GetLegendre(const char *Name, struct BasisFunction *Function)
{
  const char *s = nullptr;
  int sp = 0, derivative = 0, part = 0;
  bool perpendicular = false;
  for(auto &n : legendreNames) {
    size_t l = strlen(n.name);
    if(!strncmp(Name, n.name, l) && Name[l] == '_') {
      s = Name + l + 1;
      sp = n.space;
      derivative = n.derivative;
      perpendicular = n.perpendicular;
      part = n.part;
    }
  }
  if(!s) return false;
  int type = (s[0] == 'N') ? 0 : (s[0] == 'E') ? 1 : (s[0] == 'F') ? 2 :
             (s[0] == 'V') ? 3 : -1;
  if(type < 0) return false;
  s++;
  // the shape of the entities bearing the function, if given: 1 to 6 for
  // lines, triangles, quadrangles, tetrahedra, hexahedra and prisms
  static const char *tags[7] = {"", "Lin", "Tri", "Qua", "Tet", "Hex", "Pri"};
  int tag = 0;
  for(int i = 1; i < 7; i++)
    if(!strncmp(s, tags[i], 3)) tag = i;
  if(tag) s += 3;
  // the position can follow an underscore, as in the names built in a loop
  // (BF_HcurlLegendre_E~{k})
  if(s[0] == '_') s++;
  if(!s[0] || strlen(s) > 4) return false;
  for(const char *c = s; *c; c++)
    if(*c < '0' || *c > '9') return false;
  int position = atoi(s);

#if defined(HAVE_GMSH_HIERARCHICAL) && defined(HAVE_KERNEL)
  Space space = (Space)sp;
  if(type < firstType(space)) {
    Message::Error("No function '%s': wrong type of entity for this space",
                   Name);
    return false;
  }
  // the shapes that can be given for the entity: triangles and quadrangles
  // for the facets, volumes for the volumes, any element for L2
  bool validTag = !tag || (space == L2 && type == 3) ||
                  (type == 2 && (tag == TRI || tag == QUA)) ||
                  (type == 3 && tag >= TET);
  if(!validTag) {
    Message::Error("No function '%s': wrong shape for this entity", Name);
    return false;
  }
  // the function is defined on the entity bearing it and on the elements it
  // bounds, whatever their shape if none is given; its order is then that on
  // the simplices
  const int *e = elementTypes;
  int elementType, entityFilter = ENTITYFILTER_NONE, shape;
  if(tag && type == 3) {
    elementType = e[tag];
    shape = tag;
  }
  else if(tag == TRI) {
    elementType = e[TRI] | e[TET] | e[PRI];
    entityFilter = ENTITYFILTER_TRIANGLES;
    shape = facetShape(space, 3);
  }
  else if(tag == QUA) {
    elementType = e[QUA] | e[HEX] | e[PRI];
    entityFilter = ENTITYFILTER_QUADRANGLES;
    shape = facetShape(space, 4);
  }
  else if(space == L2) {
    elementType = e[LIN] | e[TRI] | e[QUA] | e[TET] | e[HEX] | e[PRI];
    shape = TET;
  }
  else if(type == 0) {
    elementType = e[PNT] | e[LIN] | e[TRI] | e[QUA] | e[TET] | e[HEX] | e[PRI];
    // no function on the high order nodes of an element
    entityFilter = ENTITYFILTER_VERTICES;
    shape = LIN;
  }
  else if(type == 1) {
    elementType = e[LIN] | e[TRI] | e[QUA] | e[TET] | e[HEX] | e[PRI];
    shape = LIN;
  }
  else if(type == 2) {
    elementType = e[TRI] | e[QUA] | e[TET] | e[HEX] | e[PRI];
    shape = facetShape(space, 3);
  }
  else {
    elementType = e[TET] | e[HEX] | e[PRI];
    shape = TET;
  }
  if(!setFunction(space, derivative, type, part, position, elementType,
                  entityFilter, shape, (tag == QUA) ? 4 : 3, perpendicular,
                  Function)) {
    Message::Error("No function '%s' up to order %d", Name, MAX_ORDER);
    return false;
  }
  return true;
#else
  (void)sp;
  (void)derivative;
  (void)perpendicular;
  (void)part;
  (void)position;
  Message::Error("'%s' requires the HierarchicalBasis module of Gmsh", Name);
  return false;
#endif
}
