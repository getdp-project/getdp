// GetDP - Copyright (C) 1997-2027 P. Dular and C. Geuzaine, University of Liège
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

// Automatic choice of a quadrature rule: the rule with the fewest points that
// integrates exactly the polynomials of a given degree on an element (the
// total degree on the simplices, the degree in each variable on the
// quadrangle and the hexahedron, both on the prism: the total degree in the
// plane of the triangles and the degree along the axis, and the degree in each
// of the collapsed coordinates a = u/(1-w), b = v/(1-w) and t = 1-w on the
// pyramid, also with powers of 1/t down to 1/t^2).
//
// The rules are those of Gmsh when GetDP is built with Gmsh (symmetric rules
// for the simplices and the prisms, of any degree, with many fewer points than
// the product rules), and the rules of GetDP otherwise (see Gauss.h for their
// degrees). On the pyramids, the product rule of GetDP in the collapsed
// coordinates is always used: the basis functions are rational functions of
// (u, v, w), which the rules for polynomials only integrate approximately.

#include <map>
#include <utility>
#include <vector>
#include "GetDPConfig.h"
#include "ProData.h"
#include "Gauss.h"
#include "Message.h"

#if defined(HAVE_GMSH)
#include <gmsh/GaussIntegration.h>
#endif

namespace {
  enum Shape { PNT, LIN, TRI, QUA, TET, HEX, PRI, PYR, NUM_SHAPES };

  int getShape(int ElementType)
  {
    switch(ElementType) {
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
    case PYRAMID:
    case PYRAMID_2:
    case PYRAMID_2_13N:
    case PYRAMID_3: return PYR;
    }
    return -1;
  }

  typedef void (*Rule)(int, int, double *, double *, double *, double *);

  // the product rule of the pyramid for the degree
  int getPyramidRule(int degree, Rule *rule)
  {
    *rule = GaussLegendre_Pyramid;
    const int m = degree / 2 + 2;
    return m * m * m;
  }

#if defined(HAVE_GMSH)

  // The rules of Gmsh, by shape and number of points (a quadrature of GetDP
  // is a function giving the i-th point of the rule with a given number of
  // points)
  std::map<int, const IntPt *> gmshRules[NUM_SHAPES];

  template <int S> void GaussGmsh(int Nbr_Points, int Num, double *u, double *v,
                                  double *w, double *wght)
  {
    static const IntPt *last = nullptr;
    static int lastNbr = -1;
    if(Nbr_Points != lastNbr) {
      auto it = gmshRules[S].find(Nbr_Points);
      if(it == gmshRules[S].end()) {
        Message::Error("No automatic quadrature with %d points", Nbr_Points);
        *u = *v = *w = *wght = 0.;
        return;
      }
      last = it->second;
      lastNbr = Nbr_Points;
    }
    *u = last[Num].pt[0];
    *v = last[Num].pt[1];
    *w = last[Num].pt[2];
    *wght = last[Num].weight;
  }

  const Rule gmshRule[NUM_SHAPES] = {
    Gauss_Point,    GaussGmsh<LIN>, GaussGmsh<TRI>, GaussGmsh<QUA>,
    GaussGmsh<TET>, GaussGmsh<HEX>, GaussGmsh<PRI>, GaussGmsh<PYR>};

  // the points of the rule of Gmsh for the degree; returns their number
  int getGmshPoints(int shape, int degree, IntPt **points)
  {
    int n = 0;
    IntPt *p = nullptr;
    switch(shape) {
    case LIN:
      n = getNGQLPts(degree);
      p = getGQLPts(degree);
      break;
    case TRI:
      n = getNGQTPts(degree);
      p = getGQTPts(degree);
      break;
    case QUA: // (the product rules: the degree is the one in each variable)
      n = getNGQQPts(degree, true);
      p = getGQQPts(degree, true);
      break;
    case TET:
      n = getNGQTetPts(degree);
      p = getGQTetPts(degree);
      break;
    case HEX:
      n = getNGQHPts(degree, true);
      p = getGQHPts(degree, true);
      break;
    case PRI:
      n = getNGQPriPts(degree);
      p = getGQPriPts(degree);
      break;
    }
    *points = p;
    return p ? n : 0;
  }

  // whether all the points of a rule are in the reference element (or on its
  // boundary)
  bool isInside(int shape, int n, const IntPt *p)
  {
    const double tol = 1.e-12;
    for(int i = 0; i < n; i++) {
      const double u = p[i].pt[0], v = p[i].pt[1], w = p[i].pt[2];
      switch(shape) {
      case LIN:
        if(u < -1. - tol || u > 1. + tol) return false;
        break;
      case TRI:
        if(u < -tol || v < -tol || u + v > 1. + tol) return false;
        break;
      case QUA:
        if(u < -1. - tol || u > 1. + tol || v < -1. - tol || v > 1. + tol)
          return false;
        break;
      case TET:
        if(u < -tol || v < -tol || w < -tol || u + v + w > 1. + tol)
          return false;
        break;
      case HEX:
        if(u < -1. - tol || u > 1. + tol || v < -1. - tol || v > 1. + tol ||
           w < -1. - tol || w > 1. + tol)
          return false;
        break;
      case PRI:
        if(u < -tol || v < -tol || u + v > 1. + tol || w < -1. - tol ||
           w > 1. + tol)
          return false;
        break;
      }
    }
    return true;
  }

  // The rule of Gmsh for the degree; returns its number of points. Some rules
  // of Gmsh have points outside the element (on the tetrahedra for the degree
  // 9, on the triangles for the degrees 11, 15, 16, 18 and 20): the rule of the
  // next degree with all its points in the element is used instead, as the
  // integrand may not be defined outside, e.g. beyond the outer boundary of a
  // shell transformation (#251).
  int getRule(int shape, int degree, Rule *rule)
  {
    if(shape == PYR) return getPyramidRule(degree, rule);
    *rule = gmshRule[shape];
    if(shape == PNT) return 1;
    for(int d = degree; d <= degree + 10; d++) {
      IntPt *p = nullptr;
      int n = getGmshPoints(shape, d, &p);
      if(n <= 0) return 0;
      if(!isInside(shape, n, p)) continue;
      gmshRules[shape][n] = p;
      return n;
    }
    return 0;
  }

#else

  // the rule of GetDP for the degree (see Gauss.h); returns its number of
  // points
  int getRule(int shape, int degree, Rule *rule)
  {
    // the smallest of the n given rules with at least the degree, if any
    auto pick = [&](int n, const int points[], const int degrees[]) {
      for(int i = 0; i < n; i++)
        if(degrees[i] >= degree) return points[i];
      return 0;
    };
    int n, m;
    switch(shape) {
    case PNT:
      *rule = Gauss_Point;
      return 1;
    case LIN:
      *rule = Gauss_Line;
      n = degree / 2 + 1;
      return (n <= 20) ? n : 0;
    case TRI: {
      static const int points[] = {1, 3, 4, 6, 7, 12, 13, 16};
      static const int degrees[] = {1, 2, 3, 4, 5, 6, 7, 8};
      if((n = pick(8, points, degrees))) {
        *rule = Gauss_Triangle;
        return n;
      }
      *rule = GaussLegendre_Triangle;
      m = (degree + 3) / 2;
      return m * m;
    }
    case QUA:
      *rule = GaussLegendre_Quadrangle;
      m = degree / 2 + 1;
      return m * m;
    case TET: {
      static const int points[] = {1, 4, 5, 15, 29};
      static const int degrees[] = {1, 2, 3, 5, 6};
      if((n = pick(5, points, degrees))) {
        *rule = Gauss_Tetrahedron;
        return n;
      }
      *rule = GaussLegendre_Tetrahedron;
      m = (degree + 4) / 2;
      return m * m * m;
    }
    case HEX:
      *rule = GaussLegendre_Hexahedron;
      m = degree / 2 + 1;
      return m * m * m;
    case PRI: {
      static const int points[] = {6, 21};
      static const int degrees[] = {2, 5};
      if((n = pick(2, points, degrees))) {
        *rule = Gauss_Prism;
        return n;
      }
      *rule = GaussLegendre_Prism;
      m = (degree + 3) / 2;
      return m * m * m;
    }
    case PYR: return getPyramidRule(degree, rule);
    }
    return 0;
  }

#endif
} // namespace

struct Quadrature *Get_AutomaticQuadrature(int ElementType, int Degree)
{
  static std::map<std::pair<int, int>, struct Quadrature> quadratures;
  if(Degree < 0) Degree = 0;
  auto key = std::make_pair(ElementType, Degree);
  auto it = quadratures.find(key);
  if(it != quadratures.end()) return &it->second;

  int shape = getShape(ElementType);
  Rule rule = nullptr;
  int n = (shape >= 0) ? getRule(shape, Degree, &rule) : 0;
  if(n <= 0) {
    Message::Error("No automatic quadrature of degree %d for this type of "
                   "element (%d)", Degree, ElementType);
    return NULL;
  }
  struct Quadrature Q;
  Q.ElementType = ElementType;
  Q.NumberOfPoints = n;
  Q.Function = (void (*)())rule;
  return &quadratures.insert(std::make_pair(key, Q)).first->second;
}
