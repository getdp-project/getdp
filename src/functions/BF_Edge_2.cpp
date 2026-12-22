// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include "ProData.h"
#include "Message.h"
#include "BF.h"

// BF_Edge_2

// PRISM.  With lambda the barycentric coordinates of the triangle (u, v), the
// function of a horizontal edge (a, b) is g(w) grad(lambda_a lambda_b), g =
// (1 -+ w)/2 being 1 on the triangle of the edge and 0 on the other one, and
// that of the vertical edge above the node a is -w/2 lambda_a e_w.  The trace
// is grad(lambda_a lambda_b) on the triangles (the tetrahedron's function) and
// -xi_e w_e on the lateral facets (the hexahedron's), and the tangential trace
// is zero on the facets that do not contain the edge.  The functions differ
// from grad(N_a N_b) (BF_GradNode_2E) by facet functions of the prism only
// (BF_Edge_3F_a..d), so both give the same second order space.
//
// Writes the value if Curl is 0, the curl if it is 1.
static int Pri_Edge_2E(int NumEntity, double u, double v, double w, int Curl,
                       double s[])
{
  // the edges of Den_Prism (kernel/GeoEntity.h): the two nodes of the triangle
  // for the horizontal edges, the node for the vertical ones
  static const int Edge[9][3] = {{0, 1, -1}, {0, 2, -1}, {0, 0, 0},
                                 {1, 2, -1}, {1, 1, 0},  {2, 2, 0},
                                 {0, 1, 1},  {0, 2, 1},  {1, 2, 1}};
  const double lam[3] = {1. - u - v, u, v};
  const double dlam[3][2] = {{-1., -1.}, {1., 0.}, {0., 1.}};

  if(NumEntity < 1 || NumEntity > 9) return 0;
  const int a = Edge[NumEntity - 1][0], b = Edge[NumEntity - 1][1];
  const int side = Edge[NumEntity - 1][2];

  if(!side) { // vertical edge
    if(!Curl) {
      s[0] = 0.;
      s[1] = 0.;
      s[2] = -0.5 * w * lam[a];
    }
    else {
      s[0] = -0.5 * w * dlam[a][1];
      s[1] = 0.5 * w * dlam[a][0];
      s[2] = 0.;
    }
    return 1;
  }

  const double g = 0.5 * (1. + side * w), dg = 0.5 * side;
  const double gx = lam[a] * dlam[b][0] + lam[b] * dlam[a][0];
  const double gy = lam[a] * dlam[b][1] + lam[b] * dlam[a][1];
  if(!Curl) {
    s[0] = g * gx;
    s[1] = g * gy;
    s[2] = 0.;
  }
  else { // grad g x grad(lambda_a lambda_b)
    s[0] = -dg * gy;
    s[1] = dg * gx;
    s[2] = 0.;
  }
  return 1;
}

// PYRAMID.  The function of an edge is grad(N_a N_b), N the (rational) vertex
// functions, as BF_GradNode_2E: its trace on the triangles is the
// tetrahedron's.  On the base the trace of grad(N_a N_b) is not the -xi_e w_e
// of the hexahedron and of the quadrangle, so the functions of the four edges
// of the base get a correction with the missing trace on the base and no
// tangential trace on the triangles (BF_Edge_2E_PyramidBase, with the facet
// functions of the base in BF_Edge_3.cpp).
static void Pyr_Edge_2E(struct Element *Element, int NumEntity, double u,
                        double v, double w, int Curl, double s[])
{
  // the vertex functions of the first-order pyramid, also on the higher-order
  // pyramids
  static struct Element Pyr;
  Pyr.Type = PYRAMID;

  double r[3] = {0., 0., 0.};
  s[0] = s[1] = s[2] = 0.;
  if(!Curl) BF_GradNode_2E(&Pyr, NumEntity, u, v, w, s);
  BF_Edge_2E_PyramidBase(Element, NumEntity, u, v, w, Curl, r);
  for(int d = 0; d < 3; d++) s[d] += r[d];
}

// Edges

#define WrongNumEntity Message::Error("Wrong Edge number in 'BF_Edge_2E'")

// Along an edge, with xi in [-1, 1] its reference coordinate, the tangential
// trace of BF_Edge_2E per d xi is -xi/2 on every element type that has a case
// (LINE, TRIANGLE, TETRAHEDRON, QUADRANGLE, HEXAHEDRON): grad(N_a N_b) on the
// simplices, -xi_e w_e on the quadrangles and hexahedra (w_e the Whitney
// function of the edge, xi_e the coordinate along it).  So the function is
// H(curl) conforming between these elements.  PRISM and PYRAMID follow the
// same rule (see Pri_Edge_2E and Pyr_Edge_2E above): grad(N_a N_b) on their
// triangles, -xi_e w_e on their quadrangles.
// BF_GradNode_2E is grad(N_a N_b) on every element type.  It is a pure
// gradient (its dofs must be gauged away wherever only the curl is assembled);
// on quadrangles, hexahedra, prisms and pyramids, together with
// BF_Edge_3F_a..d (and BF_Edge_3V_a..f), it spans the same second order space
// as BF_Edge_2E.
void BF_Edge_2E(struct Element *Element, int NumEntity, double u, double v,
                double w, double s[])
{
  switch(Element->Type) {
  case LINE:
  case LINE_2:
  case LINE_3:
  case LINE_4:
    switch(NumEntity) {
    case 1:
      // trace of the triangle and tetrahedron functions grad(l_i l_j) on the
      // reference line [-1, 1], as BF_GradNode_2E
      s[0] = -0.5 * u;
      s[1] = 0.;
      s[2] = 0.;
      break;
    default: WrongNumEntity;
    }
    break;

  case TRIANGLE:
  case TRIANGLE_2:
  case TRIANGLE_3:
  case TRIANGLE_4:
    switch(NumEntity) {
    case 1:
      s[0] = -2.0 * u + 1.0 - v;
      s[1] = -u;
      s[2] = 0.;
      break;
    case 2:
      s[0] = -v;
      s[1] = -2.0 * v + 1.0 - u;
      s[2] = 0.;
      break;
    case 3:
      s[0] = v;
      s[1] = u;
      s[2] = 0.;
      break;
    default: WrongNumEntity;
    }
    break;

  case QUADRANGLE:
  case QUADRANGLE_2:
  case QUADRANGLE_2_8N:
  case QUADRANGLE_3:
  case QUADRANGLE_4:
    // scaled so that the tangential trace on each edge is the line function
    // (-0.5 * u on the reference line [-1, 1])
    switch(NumEntity) {
    case 1:
      s[0] = -0.25 * (1.0 - v) * u;
      s[1] = 0.;
      s[2] = 0.;
      break;
    case 2:
      s[0] = 0.;
      s[1] = -0.25 * (1.0 - u) * v;
      s[2] = 0.;
      break;
    case 3:
      s[0] = 0.;
      s[1] = -0.25 * (1.0 + u) * v;
      s[2] = 0.;
      break;
    case 4:
      s[0] = -0.25 * (1.0 + v) * u;
      s[1] = 0.;
      s[2] = 0.;
      break;
    default: WrongNumEntity;
    }
    break;

  case TETRAHEDRON:
  case TETRAHEDRON_2:
  case TETRAHEDRON_3:
  case TETRAHEDRON_4:
    switch(NumEntity) {
    case 1:
      s[0] = -2.0 * u + 1.0 - v - w;
      s[1] = -u;
      s[2] = -u;
      break;
    case 2:
      s[0] = -v;
      s[1] = -2.0 * v + 1.0 - u - w;
      s[2] = -v;
      break;
    case 3:
      s[0] = -w;
      s[1] = -w;
      s[2] = -2.0 * w + 1.0 - u - v;
      break;
    case 4:
      s[0] = v;
      s[1] = u;
      s[2] = 0.;
      break;
    case 5:
      s[0] = w;
      s[1] = 0.;
      s[2] = u;
      break;
    case 6:
      s[0] = 0.;
      s[1] = w;
      s[2] = v;
      break;
    default: WrongNumEntity;
    }
    break;

  // The hexahedron, as the QUADRANGLE above: the Whitney function of the edge
  // times minus the coordinate along that edge, -xi_e w_e, whose trace on a
  // face is the QUADRANGLE function of the same edge (the trace of case 1 on
  // w = -1 is the quadrangle's case 1).  Its curl is not zero, so
  // BF_CurlEdge_2E below has a hexahedron case of its own.  xi_e and w_e both
  // change sign when the edge is traversed the other way, so the product does
  // not: the function is orientation free (Orient = 0 in BF_Function).
  case HEXAHEDRON:
  case HEXAHEDRON_2:
  case HEXAHEDRON_2_20N:
  case HEXAHEDRON_3:
  case HEXAHEDRON_4:
    switch(NumEntity) {
    case 1:
      s[0] = -0.125 * u * (1. - v) * (1. - w);
      s[1] = 0.;
      s[2] = 0.;
      break;
    case 2:
      s[0] = 0.;
      s[1] = -0.125 * v * (1. - u) * (1. - w);
      s[2] = 0.;
      break;
    case 3:
      s[0] = 0.;
      s[1] = 0.;
      s[2] = -0.125 * w * (1. - u) * (1. - v);
      break;
    case 4:
      s[0] = 0.;
      s[1] = -0.125 * v * (1. + u) * (1. - w);
      s[2] = 0.;
      break;
    case 5:
      s[0] = 0.;
      s[1] = 0.;
      s[2] = -0.125 * w * (1. + u) * (1. - v);
      break;
    case 6:
      s[0] = -0.125 * u * (1. + v) * (1. - w);
      s[1] = 0.;
      s[2] = 0.;
      break;
    case 7:
      s[0] = 0.;
      s[1] = 0.;
      s[2] = -0.125 * w * (1. + u) * (1. + v);
      break;
    case 8:
      s[0] = 0.;
      s[1] = 0.;
      s[2] = -0.125 * w * (1. - u) * (1. + v);
      break;
    case 9:
      s[0] = -0.125 * u * (1. - v) * (1. + w);
      s[1] = 0.;
      s[2] = 0.;
      break;
    case 10:
      s[0] = 0.;
      s[1] = -0.125 * v * (1. - u) * (1. + w);
      s[2] = 0.;
      break;
    case 11:
      s[0] = 0.;
      s[1] = -0.125 * v * (1. + u) * (1. + w);
      s[2] = 0.;
      break;
    case 12:
      s[0] = -0.125 * u * (1. + v) * (1. + w);
      s[1] = 0.;
      s[2] = 0.;
      break;
    default: WrongNumEntity;
    }
    break;

  case PRISM:
  case PRISM_2:
  case PRISM_2_15N:
  case PRISM_3:
  case PRISM_4:
    if(!Pri_Edge_2E(NumEntity, u, v, w, 0, s)) {
      s[0] = s[1] = s[2] = 0.;
      WrongNumEntity;
    }
    break;

  case PYRAMID:
  case PYRAMID_2:
  case PYRAMID_2_13N:
  case PYRAMID_3:
    if(NumEntity < 1 || NumEntity > 8) {
      s[0] = s[1] = s[2] = 0.;
      WrongNumEntity;
    }
    else
      Pyr_Edge_2E(Element, NumEntity, u, v, w, 0, s);
    break;

  default:
    s[0] = s[1] = s[2] = 0.;
    Message::Error("Unknown type of Element in BF_Edge_2E");
    break;
  }
}

#undef WrongNumEntity

// BF_CurlEdge_2

// Edges

#define WrongNumEntity Message::Error("Wrong Edge number in 'BF_CurlEdge_2E'")

void BF_CurlEdge_2E(struct Element *Element, int NumEntity, double u, double v,
                    double w, double s[])
{
  switch(Element->Type) {
  case QUADRANGLE:
  case QUADRANGLE_2:
  case QUADRANGLE_2_8N:
  case QUADRANGLE_3:
  case QUADRANGLE_4:
    switch(NumEntity) {
    case 1:
      s[0] = 0.;
      s[1] = 0.;
      s[2] = -0.25 * u;
      break;
    case 2:
      s[0] = 0.;
      s[1] = 0.;
      s[2] = 0.25 * v;
      break;
    case 3:
      s[0] = 0.;
      s[1] = 0.;
      s[2] = -0.25 * v;
      break;
    case 4:
      s[0] = 0.;
      s[1] = 0.;
      s[2] = 0.25 * u;
      break;
    default: WrongNumEntity;
    }
    break;
  // Curl of the hexahedron functions of BF_Edge_2E above: each has a single
  // non-zero component f along its own axis, so the curl is grad(f) x e_axis.
  case HEXAHEDRON:
  case HEXAHEDRON_2:
  case HEXAHEDRON_2_20N:
  case HEXAHEDRON_3:
  case HEXAHEDRON_4:
    switch(NumEntity) {
    case 1:
      s[0] = 0.;
      s[1] = 0.125 * u * (1. - v);
      s[2] = -0.125 * u * (1. - w);
      break;
    case 2:
      s[0] = -0.125 * v * (1. - u);
      s[1] = 0.;
      s[2] = 0.125 * v * (1. - w);
      break;
    case 3:
      s[0] = 0.125 * w * (1. - u);
      s[1] = -0.125 * w * (1. - v);
      s[2] = 0.;
      break;
    case 4:
      s[0] = -0.125 * v * (1. + u);
      s[1] = 0.;
      s[2] = -0.125 * v * (1. - w);
      break;
    case 5:
      s[0] = 0.125 * w * (1. + u);
      s[1] = 0.125 * w * (1. - v);
      s[2] = 0.;
      break;
    case 6:
      s[0] = 0.;
      s[1] = 0.125 * u * (1. + v);
      s[2] = 0.125 * u * (1. - w);
      break;
    case 7:
      s[0] = -0.125 * w * (1. + u);
      s[1] = 0.125 * w * (1. + v);
      s[2] = 0.;
      break;
    case 8:
      s[0] = -0.125 * w * (1. - u);
      s[1] = -0.125 * w * (1. + v);
      s[2] = 0.;
      break;
    case 9:
      s[0] = 0.;
      s[1] = -0.125 * u * (1. - v);
      s[2] = -0.125 * u * (1. + w);
      break;
    case 10:
      s[0] = 0.125 * v * (1. - u);
      s[1] = 0.;
      s[2] = 0.125 * v * (1. + w);
      break;
    case 11:
      s[0] = 0.125 * v * (1. + u);
      s[1] = 0.;
      s[2] = -0.125 * v * (1. + w);
      break;
    case 12:
      s[0] = 0.;
      s[1] = -0.125 * u * (1. + v);
      s[2] = 0.125 * u * (1. + w);
      break;
    default: WrongNumEntity;
    }
    break;

  case PRISM:
  case PRISM_2:
  case PRISM_2_15N:
  case PRISM_3:
  case PRISM_4:
    if(!Pri_Edge_2E(NumEntity, u, v, w, 1, s)) {
      s[0] = s[1] = s[2] = 0.;
      WrongNumEntity;
    }
    break;

  case PYRAMID:
  case PYRAMID_2:
  case PYRAMID_2_13N:
  case PYRAMID_3:
    if(NumEntity < 1 || NumEntity > 8) {
      s[0] = s[1] = s[2] = 0.;
      WrongNumEntity;
    }
    else
      Pyr_Edge_2E(Element, NumEntity, u, v, w, 1, s);
    break;

  default: // for all other defined element types
    s[0] = 0.;
    s[1] = 0.;
    s[2] = 0.;
  }
}

#undef WrongNumEntity
