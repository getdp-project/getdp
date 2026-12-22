// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.
//
// Contributor(s):
//   Ruth Sabariego
//

#include <math.h>
#include "GetDPConfig.h"
#include "ProData.h"
#include "ProDefine.h"
#include "BF.h"
#include "GF.h"
#include "Message.h"

#if defined(HAVE_KERNEL)
#include "Gauss.h"
#include "GeoData.h"
#endif

#define SQU(a) ((a) * (a))
#define CUB(a) ((a) * (a) * (a))
#define ONE_OVER_FOUR_PI 7.9577471545947668E-02

#define MAX_NODES 6
#define EPSILON 1.e-10

void GF_HelmholtzxForm(GF_ARGX)
{
#if !defined(HAVE_KERNEL)
  Message::Error("GF_HelmholtzxForm requires Kernel");
#else
  double xs[MAX_NODES], ys[MAX_NODES], zs[MAX_NODES], u[3], v[3], n[3], l2[2];
  double xl, yl, zl;
  int i, j = 1, node = 0;
  int i_IntPoint, NGT_Points = 7;
  double a, b, c, d, us, vs, ws, usi, vsi, wsi, Ri, wghti;
  double s0m, s0p, s1m, s1p, s2m, s2p, t00, t10, t20, t0m, t0p, t1p;
  double r00, r10, r20, r0p, r0m, r1p, f0, f1, f2, B0, B1, B2;
  double IS, valr, vali, area, rr, ri;
  struct Value ValLaplace;

  switch((int)Fct->Para[0]) {
  case DIM_3D:

    switch(Element->ElementSource->Type) {
    case TRIANGLE:
    case QUADRANGLE:
      // BF_Volume (the mean over the element), or BF_Node on triangles (the
      // linear function of the node EntityNum)
      if(xFunctionBF == (void (*)())BF_Node) {
        if(Element->ElementSource->Type == QUADRANGLE) {
          Message::Error("Analytic integration of Helmholtz[] with BF_Node "
                         "is not available on quadrangles: use a Gauss "
                         "integration");
          break;
        }
        node = EntityNum;
      }
      else if(xFunctionBF != (void (*)())BF_Volume) {
        Message::Error("Unknown Basis Function Type for 'GF_HelmholtzxForm'");
        break;
      }

      xs[0] = Element->ElementSource->x[0];
      ys[0] = Element->ElementSource->y[0];
      zs[0] = Element->ElementSource->z[0];
      xs[1] = Element->ElementSource->x[1];
      ys[1] = Element->ElementSource->y[1];
      zs[1] = Element->ElementSource->z[1];
      xs[2] = Element->ElementSource->x[2];
      ys[2] = Element->ElementSource->y[2];
      zs[2] = Element->ElementSource->z[2];

      valr = 0.;
      vali = 0.;
      IS = 0.;
      area = 0.;

      if(Element->ElementSource->Type == QUADRANGLE) {
        xs[3] = Element->ElementSource->x[3];
        ys[3] = Element->ElementSource->y[3];
        zs[3] = Element->ElementSource->z[3];
        j = 0;
      };

      for(i = j; i < 2; i++) {
        // triangle side lengths
        a = sqrt(SQU(xs[1] - xs[0]) + SQU(ys[1] - ys[0]) + SQU(zs[1] - zs[0]));
        b = sqrt(SQU(xs[2] - xs[1]) + SQU(ys[2] - ys[1]) + SQU(zs[2] - zs[1]));
        c = sqrt(SQU(xs[2] - xs[0]) + SQU(ys[2] - ys[0]) + SQU(zs[2] - zs[0]));

        // local system (u,v,w) centered at (xs[0],ys[0],zs[0])
        u[0] = (xs[1] - xs[0]) / a;
        u[1] = (ys[1] - ys[0]) / a;
        u[2] = (zs[1] - zs[0]) / a;

        // triangle normal
        Geo_CreateNormal(Element->ElementSource->Type, xs, ys, zs, n);

        v[0] = n[1] * u[2] - n[2] * u[1];
        v[1] = n[2] * u[0] - n[0] * u[2];
        v[2] = n[0] * u[1] - n[1] * u[0];

        l2[0] = (xs[2] - xs[0]) * u[0] + (ys[2] - ys[0]) * u[1] +
                (zs[2] - zs[0]) * u[2]; // u2 coordinate
        l2[1] = (xs[2] - xs[0]) * v[0] + (ys[2] - ys[0]) * v[1] +
                (zs[2] - zs[0]) * v[2]; // triangle height, v2 coordinate

        // local coordinates of the observation point (xl, yl, zl)
        xl = u[0] * (x - xs[0]) + u[1] * (y - ys[0]) + u[2] * (z - zs[0]);
        yl = v[0] * (x - xs[0]) + v[1] * (y - ys[0]) + v[2] * (z - zs[0]);
        zl = n[0] * (x - xs[0]) + n[1] * (y - ys[0]) + n[2] * (z - zs[0]);

        s0m = -((a - xl) * (a - l2[0]) + yl * l2[1]) / b;
        s0p = s0m + b;
        s1p = (xl * l2[0] + yl * l2[1]) / c;
        s1m = s1p - c;
        s2m = -xl;
        s2p = a - xl;

        // distance observation point projection on triangle plane to triangle
        // local vertices
        t00 = (yl * (l2[0] - a) + l2[1] * (a - xl)) / b;
        t10 = (xl * l2[1] - yl * l2[0]) / c;
        t20 = yl;
        t0m = sqrt((a - xl) * (a - xl) + yl * yl);
        t0p = sqrt((l2[0] - xl) * (l2[0] - xl) + (l2[1] - yl) * (l2[1] - yl));
        t1p = sqrt(xl * xl + yl * yl);

        // minimum distances from the observation point to each triangle side
        r00 = sqrt(SQU(t00) + SQU(zl));
        r10 = sqrt(SQU(t10) + SQU(zl));
        r20 = sqrt(SQU(t20) + SQU(zl));

        // distances from observation point to the vertices
        r0p = sqrt(SQU(t0p) + SQU(zl));
        r0m = sqrt(SQU(t0m) + SQU(zl));
        r1p = sqrt(SQU(t1p) + SQU(zl));

        // intermediate functions

        f0 = r00 <= EPSILON ? 0 : log((r0p + s0p) / (r0m + s0m));
        f1 = r10 <= EPSILON ? 0 : log((r1p + s1p) / (r0p + s1m));
        f2 = r20 <= EPSILON ? 0 : log((r0m + s2p) / (r1p + s2m));

        B0 = fabs(t00) <= EPSILON ?
               0 :
               atan(t00 * s0p / (SQU(r00) + fabs(zl) * r0p)) -
                 atan(t00 * s0m / (SQU(r00) + fabs(zl) * r0m));
        B1 = fabs(t10) <= EPSILON ?
               0 :
               atan(t10 * s1p / (SQU(r10) + fabs(zl) * r1p)) -
                 atan(t10 * s1m / (SQU(r10) + fabs(zl) * r0p));
        B2 = fabs(t20) <= EPSILON ?
               0 :
               atan(t20 * s2p / (SQU(r20) + fabs(zl) * r0m)) -
                 atan(t20 * s2m / (SQU(r20) + fabs(zl) * r1p));
        d = a * l2[1]; // twice the area of the triangle

        // the integral of 1/r over the triangle
        IS += -fabs(zl) * (B0 + B1 + B2) + t00 * f0 + t10 * f1 + t20 * f2;

        // the integral of (exp(-j k r) - 1) / r, numerically: the Gauss
        // points of the reference triangle mapped to the triangle, in the
        // local system (u, v, n), the weights summing to 1/2 (times the
        // function of the node, for BF_Node)
        rr = 0.;
        ri = 0.;
        for(i_IntPoint = 0; i_IntPoint < NGT_Points; i_IntPoint++) {
          Gauss_Triangle(NGT_Points, i_IntPoint, &us, &vs, &ws, &wghti);
          if(node == 1)
            wghti *= 1. - us - vs;
          else if(node == 2)
            wghti *= us;
          else if(node == 3)
            wghti *= vs;
          usi = a * us + l2[0] * vs;
          vsi = l2[1] * vs;
          wsi = 0.;
          Ri = sqrt(SQU(xl - usi) + SQU(yl - vsi) + SQU(zl - wsi));
          rr += Ri > EPSILON ? (wghti * (cos(Fct->Para[1] * Ri) - 1) / Ri) : 0;
          ri += Ri > EPSILON ? (-wghti * sin(Fct->Para[1] * Ri) / Ri) :
                               (-wghti * Fct->Para[1]);
        }
        valr += d * rr;
        vali += d * ri;
        area += d / 2;

        if(j == 0) {
          xs[1] = xs[2];
          ys[1] = ys[2];
          zs[1] = zs[2];
          xs[2] = xs[3];
          ys[2] = ys[3];
          zs[2] = zs[3];
        }
      }
      if(node) {
        // the integral of exp(-j k r) / (4 Pi r) times the function of the
        // node: that of 1 / (4 Pi r) is the one of Laplace[]
        GF_LaplacexForm(Element, Fct, xFunctionBF, EntityNum, x, y, z,
                        &ValLaplace);
        Val->Val[0] = ValLaplace.Val[0] + ONE_OVER_FOUR_PI * valr;
        Val->Val[MAX_DIM] = ONE_OVER_FOUR_PI * vali;
      }
      else {
        // the mean over the element (BF_Volume), of exp(-j k r) / (4 Pi r)
        Val->Val[0] = ONE_OVER_FOUR_PI * (IS + valr) / area;
        Val->Val[MAX_DIM] = ONE_OVER_FOUR_PI * vali / area;
      }
      Val->Type = SCALAR;
      break;

    default:
      Message::Error(
        "Unknown Element Type (%s) for 'GF_HelmholtzxForm'",
        Get_StringForDefine(Element_Type, Element->ElementSource->Type));
    }
    break;

  default:
    Message::Error("Unknown Dimension (%d) for 'GF_HelmholtzxForm'",
                   (int)Fct->Para[0]);
  }
#endif
}
