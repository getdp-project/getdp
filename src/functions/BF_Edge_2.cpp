// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include "ProData.h"
#include "Message.h"

// BF_Edge_2

// Edges

#define WrongNumEntity Message::Error("Wrong Edge number in 'BF_Edge_2E'")

// Along an edge, with xi in [-1, 1] its reference coordinate, the tangential
// trace of BF_Edge_2E per d xi is -xi/2 on every element type that has a case
// (LINE, TRIANGLE, TETRAHEDRON, QUADRANGLE, HEXAHEDRON): grad(N_a N_b) on the
// simplices, -xi_e w_e on the quadrangles and hexahedra (w_e the Whitney
// function of the edge, xi_e the coordinate along it).  So the function is
// H(curl) conforming between these elements.  PRISM and PYRAMID have no case:
// on meshes with them use BF_GradNode_2E, grad(N_a N_b) on every element type.
// It is a pure gradient (its dofs must be gauged away wherever only the curl
// is assembled); on quadrangles and hexahedra, together with BF_Edge_3F_a..d
// (and BF_Edge_3V_a..f), it spans the same second order space as -xi_e w_e.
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

  // Not implemented.  s[] is zeroed rather than left alone: Message::Error does
  // not stop GetDP here, so an untouched s[] would hand the assembly whatever
  // was on the stack -- which is how a hexahedral conductor bridged to a
  // tetrahedral air by PYRAMIDS (gmsh puts them there by itself) came out with
  // twice the right inductance instead of stopping.
  case PRISM:
  case PRISM_2:
  case PRISM_2_15N:
  case PRISM_3:
  case PRISM_4:
    s[0] = s[1] = s[2] = 0.;
    Message::Error("BF_Edge_2E not ready for PRISM");
    break;

  case PYRAMID:
  case PYRAMID_2:
  case PYRAMID_2_13N:
  case PYRAMID_3: // case PYRAMID_4
    s[0] = s[1] = s[2] = 0.;
    Message::Error("BF_Edge_2E not ready for PYRAMID");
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

  default: // for all other defined element types
    s[0] = 0.;
    s[1] = 0.;
    s[2] = 0.;
  }
}

#undef WrongNumEntity
