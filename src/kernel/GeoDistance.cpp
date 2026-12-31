// GetDP - Copyright (C) 1997-2027 P. Dular and C. Geuzaine, University of Liège
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include <math.h>
#include <algorithm>
#include <set>
#include <unordered_set>
#include <vector>
#include "GeoData.h"
#include "GeoDistance.h"
#include "ElementBoxTree.h"
#include "ProData.h"
#include "Message.h"

extern struct CurrentData Current;

// Points, segments and triangles (the facets of a mesh, with straight sides:
// those of high order are given by their vertices), and the search of the point
// of these that is the closest to a given one. The last points and their
// answers are kept: the terms of a formulation ask for the same integration
// points of an element one after the other, several times each (e.g. 9 times
// for the tensor of a perfectly matched layer), and the search is what an
// assembly with such terms spent most of its time in.
class Surface {
public:
  // (a quadrangle is two triangles)
  void add(const std::vector<long long> &nodes)
  {
    if(nodes.size() == 4) {
      add({nodes[0], nodes[1], nodes[2]});
      add({nodes[0], nodes[2], nodes[3]});
      return;
    }
    Simplex s;
    double min[3], max[3];
    s.n = (int)nodes.size();
    for(int i = 0; i < s.n; i++) {
      const struct Geo_Node *n = Geo_GetGeoNodeOfNum(llabs(nodes[i]));
      s.p[i][0] = n->x;
      s.p[i][1] = n->y;
      s.p[i][2] = n->z;
      for(int k = 0; k < 3; k++) {
        min[k] = i ? std::min(min[k], s.p[i][k]) : s.p[i][k];
        max[k] = i ? std::max(max[k], s.p[i][k]) : s.p[i][k];
      }
    }
    _all.push_back(s);
    _tree.add(min, max);
  }
  void build() { _tree.build(); }
  // false if there is nothing
  bool closest(const double x[3], double c[3])
  {
    for(const Answer &a : _last) {
      if(a.x[0] != x[0] || a.x[1] != x[1] || a.x[2] != x[2]) continue;
      std::copy(a.c, a.c + 3, c);
      return a.found;
    }
    const int i = _tree.nearest(x[0], x[1], x[2], [&](int j) {
      double q[3];
      return _closest(_all[j], x, q);
    });
    Answer a;
    std::copy(x, x + 3, a.x);
    a.found = (i >= 0);
    a.c[0] = a.c[1] = a.c[2] = 0.;
    if(a.found) _closest(_all[i], x, a.c);
    // (the oldest one is replaced)
    if(_last.size() < _nbrLast)
      _last.push_back(a);
    else
      _last[_oldest] = a;
    _oldest = (_oldest + 1) % _nbrLast;
    std::copy(a.c, a.c + 3, c);
    return a.found;
  }

private:
  struct Simplex {
    int n;
    double p[3][3];
  };
  std::vector<Simplex> _all;
  ElementBoxTree _tree;
  // the last points x, with the closest point c (if found); more than the
  // integration points of an element
  struct Answer {
    double x[3], c[3];
    bool found;
  };
  static const std::size_t _nbrLast = 64;
  std::vector<Answer> _last;
  std::size_t _oldest = 0;

  static double _dot(const double a[3], const double b[3])
  { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
  static double _toSegment(const double a[3], const double b[3],
                           const double x[3], double c[3])
  {
    double ab[3], ax[3], d2 = 0.;
    for(int k = 0; k < 3; k++) {
      ab[k] = b[k] - a[k];
      ax[k] = x[k] - a[k];
    }
    const double l2 = _dot(ab, ab);
    double t = (l2 > 0.) ? _dot(ax, ab) / l2 : 0.;
    t = std::min(std::max(t, 0.), 1.);
    for(int k = 0; k < 3; k++) {
      c[k] = a[k] + t * ab[k];
      d2 += (x[k] - c[k]) * (x[k] - c[k]);
    }
    return d2;
  }
  // the point c of s that is the closest to x, and the squared distance
  static double _closest(const Simplex &s, const double x[3], double c[3])
  {
    if(s.n < 3) return _toSegment(s.p[0], s.p[s.n - 1], x, c);
    // in the triangle if the projection of x on its plane is in it
    double e1[3], e2[3], d[3];
    for(int k = 0; k < 3; k++) {
      e1[k] = s.p[1][k] - s.p[0][k];
      e2[k] = s.p[2][k] - s.p[0][k];
      d[k] = x[k] - s.p[0][k];
    }
    const double a11 = _dot(e1, e1), a12 = _dot(e1, e2), a22 = _dot(e2, e2);
    const double b1 = _dot(d, e1), b2 = _dot(d, e2);
    const double det = a11 * a22 - a12 * a12;
    if(det > 0.) {
      const double u = (a22 * b1 - a12 * b2) / det;
      const double v = (a11 * b2 - a12 * b1) / det;
      if(u >= 0. && v >= 0. && u + v <= 1.) {
        double d2 = 0.;
        for(int k = 0; k < 3; k++) {
          c[k] = s.p[0][k] + u * e1[k] + v * e2[k];
          d2 += (x[k] - c[k]) * (x[k] - c[k]);
        }
        return d2;
      }
    }
    // or on one of its sides
    double best = HUGE_VAL;
    for(int i = 0; i < 3; i++) {
      double q[3];
      const double d2 = _toSegment(s.p[i], s.p[(i + 1) % 3], x, q);
      if(d2 < best) {
        best = d2;
        std::copy(q, q + 3, c);
      }
    }
    return best;
  }
};

// The vertices of the facet i (edge in 2D, point in 1D) of an element of
// dimension dim, false if there is no such facet
static bool Geo_GetFacet(struct Geo_Element *ge, int dim, int i,
                         std::vector<long long> &nodes)
{
  nodes.clear();
  if(dim == 1) {
    if(i < 2) nodes.push_back(llabs(ge->NumNodes[i]));
    return i < 2;
  }
  int nbr;
  if(dim == 2)
    Geo_GetIM_Den(ge->Type, &nbr);
  else
    Geo_GetIM_Dfn(ge->Type, &nbr);
  if(i >= nbr) return false;
  const int *n = (dim == 2) ? Geo_GetNodesOfEdgeInElement(ge, i) :
                              Geo_GetNodesOfFacetInElement(ge, i);
  for(int k = 0; k < NBR_MAX_SUBENTITIES_IN_ELEMENT && n[k]; k++)
    nodes.push_back(llabs(ge->NumNodes[abs(n[k]) - 1]));
  return true;
}

// The facets between the partitions of this rank and their overlap, and those
// of the boundary of its subdomain, computed when the mesh changes (see
// GeometryVersion)
static void Geo_GetSurfacesOfOverlap(Surface **interface, Surface **boundary)
{
  static const struct GeoData *geo = NULL;
  static std::size_t version = 0;
  static Surface surfaces[2];
  *interface = &surfaces[0];
  *boundary = &surfaces[1];
  struct GeoData *GeoData_P = Current.GeoData;
  if(geo == GeoData_P && version == GeoData_P->GeometryVersion) return;
  geo = GeoData_P;
  version = GeoData_P->GeometryVersion;
  surfaces[0] = Surface();
  surfaces[1] = Surface();
  if(!GeoData_P->Overlap || !GeoData_P->SubdomainBoundary) return;

  const int n = Geo_GetNbrGeoElements();
  int dim = 0;
  for(int e = 0; e < n; e++)
    dim = std::max(dim, Geo_GetDimOfElement(Geo_GetGeoElement(e)->Type));
  if(!dim) return;
  for(struct Geo_Element *b : Geo_GetSubdomainBoundaryOfThisRank()) {
    if(Geo_GetDimOfElement(b->Type) != dim - 1) continue; // (an end)
    // (its vertices are its first nodes)
    int nbrVertices = 1;
    if(dim == 2) nbrVertices = 2;
    if(dim == 3) Geo_GetIM_Den(b->Type, &nbrVertices);
    surfaces[1].add(
      std::vector<long long>(b->NumNodes, b->NumNodes + nbrVertices));
  }

  std::vector<int> mine, others;
  std::vector<long long> nodes, key;
  std::unordered_set<long long> nodesOfOthers;
  for(int e = 0; e < n; e++) {
    struct Geo_Element *ge = Geo_GetGeoElement(e);
    if(Geo_GetDimOfElement(ge->Type) != dim) continue;
    if(Geo_RankOfPartition(ge->Partition) == Message::GetCommRank())
      mine.push_back(e);
    else if(Geo_IsElementInOverlapOfThisRank(e)) {
      others.push_back(e);
      for(int k = 0; k < ge->NbrNodes; k++)
        nodesOfOthers.insert(llabs(ge->NumNodes[k]));
    }
  }
  // of the partitions, near the overlap
  std::set<std::vector<long long> > facets;
  for(int e : mine) {
    for(int i = 0; Geo_GetFacet(Geo_GetGeoElement(e), dim, i, nodes); i++) {
      bool near = true;
      for(long long v : nodes) near = near && nodesOfOthers.count(v);
      if(!near) continue;
      std::sort(nodes.begin(), nodes.end());
      facets.insert(nodes);
    }
  }
  for(int e : others) {
    for(int i = 0; Geo_GetFacet(Geo_GetGeoElement(e), dim, i, nodes); i++) {
      key = nodes;
      std::sort(key.begin(), key.end());
      if(facets.erase(key)) surfaces[0].add(nodes);
    }
  }
  surfaces[0].build();
  surfaces[1].build();
}

void Geo_VectorFromPartition(double x, double y, double z, double v[3])
{
  Surface *interface, *boundary;
  const double p[3] = {x, y, z};
  double c[3];
  Geo_GetSurfacesOfOverlap(&interface, &boundary);
  const bool found = interface->closest(p, c);
  for(int k = 0; k < 3; k++) v[k] = found ? p[k] - c[k] : 0.;
}

void Geo_VectorToSubdomainBoundary(double x, double y, double z, double v[3])
{
  Surface *interface, *boundary;
  const double p[3] = {x, y, z};
  double c[3];
  Geo_GetSurfacesOfOverlap(&interface, &boundary);
  const bool found = boundary->closest(p, c);
  for(int k = 0; k < 3; k++) v[k] = found ? c[k] - p[k] : 0.;
}
