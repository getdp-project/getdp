// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.
//
// Contributor(s):
//   Ruth Sabariego
//

// g++ -std=c++11 on mingw does not define bessel functions
#if defined(WIN32) && !defined(__CYGWIN__)
#undef __STRICT_ANSI__
#endif

#include <math.h>
#include "GetDPConfig.h"
#include "ProData.h"
#include "GF.h"
#include "Cal_Value.h"
#include "Message.h"

#if defined(HAVE_KERNEL)
#include "GeoData.h"
#endif

#define SQU(a) ((a) * (a))
#define CUB(a) ((a) * (a) * (a))
#define ONE_OVER_FOUR_PI 7.9577471545947668E-02

void GF_Helmholtz(GF_ARG)
{
  double r, kr;

  if(Current.NbrHar != 2)
    Message::Error("Wrong Number of Harmonics in 'GF_Helmholtz'");

  V->Type = SCALAR;

  switch((int)Fct->Para[0]) {
  case DIM_2D:
    r = sqrt(SQU(Current.x - Current.xs) + SQU(Current.y - Current.ys));
    if(!r) Message::Error("1/0 in 'GF_Helmholtz'");
    kr = Fct->Para[1] * r;

    V->Val[0] = -y0(kr) / 4;
    V->Val[MAX_DIM] = -j0(kr) / 4;
    break;

  case DIM_3D:
    r = sqrt(SQU(Current.x - Current.xs) + SQU(Current.y - Current.ys) +
             SQU(Current.z - Current.zs));
    if(!r) Message::Error("1/0 in 'GF_Helmholtz'");

    kr = Fct->Para[1] * r;
    V->Val[0] = ONE_OVER_FOUR_PI * cos(kr) / r;
    V->Val[MAX_DIM] = -ONE_OVER_FOUR_PI * sin(kr) / r;
    break;

  default:
    Message::Error("Bad Parameter for 'GF_Helmholtz' (%d)", (int)Fct->Para[0]);
    break;
  }
}

void GF_HelmholtzThinWire(GF_ARG)
{
  double a, r, kr;

  if(Current.NbrHar != 2)
    Message::Error("Wrong Number of Harmonics in 'GF_HelmholtzThinWire'");

  V->Type = SCALAR;

  switch((int)Fct->Para[0]) {
  case DIM_2D:
    a = Fct->Para[2];
    r =
      sqrt(SQU(Current.x - Current.xs) + SQU(Current.y - Current.ys) + SQU(a));
    if(!r) Message::Error("1/0 in 'GF_HelmholtzThinWire'");
    kr = Fct->Para[1] * r;

    V->Val[0] = -y0(kr) / 4;
    V->Val[MAX_DIM] = -j0(kr) / 4;
    break;

  case DIM_3D:
    a = Fct->Para[2];

    r = sqrt(SQU(Current.x - Current.xs) + SQU(Current.y - Current.ys) +
             SQU(Current.z - Current.zs) + SQU(a));
    if(!r) Message::Error("1/0 in 'GF_HelmholtzThinWire'");

    kr = Fct->Para[1] * r;
    V->Val[0] = ONE_OVER_FOUR_PI * cos(kr) / r;
    V->Val[MAX_DIM] = -ONE_OVER_FOUR_PI * sin(kr) / r;
    break;

  default:
    Message::Error("Bad Parameter for 'GF_HelmholtzThinWire' (%d)",
                   (int)Fct->Para[0]);
    break;
  }
}

// the gradient is taken relative to the destination point (x,y,z)

void GF_GradHelmholtz(GF_ARG)
{
  double xxs, yys, zzs, r, kr, k0r;
  double c1, c2, cr, ci;

  if(Current.NbrHar != 2)
    Message::Error("Wrong Number of Harmonics in 'GF_GradHelmholtz'");

  V->Type = VECTOR;

  switch((int)Fct->Para[0]) {
  case DIM_2D:
    xxs = Current.x - Current.xs;
    yys = Current.y - Current.ys;
    r = sqrt(SQU(xxs) + SQU(yys));
    k0r = Fct->Para[1] * r;

    if(!r)
      Cal_ZeroValue(V);
    else {
      c1 = Fct->Para[1] / 4 / r;
      cr = c1 * y1(k0r);
      ci = c1 * j1(k0r);
      V->Val[0] = xxs * cr;
      V->Val[MAX_DIM] = xxs * ci;
      V->Val[1] = yys * cr;
      V->Val[MAX_DIM + 1] = yys * ci;
      V->Val[2] = V->Val[MAX_DIM + 2] = 0.;
    }
    break;

  case DIM_3D:
    xxs = Current.x - Current.xs;
    yys = Current.y - Current.ys;
    zzs = Current.z - Current.zs;
    r = sqrt(SQU(xxs) + SQU(yys) + SQU(zzs));
    kr = Fct->Para[1] * r;

    if(!r)
      Cal_ZeroValue(V);
    else {
      c1 = -ONE_OVER_FOUR_PI / CUB(r);
      c2 = ONE_OVER_FOUR_PI * Fct->Para[1] / SQU(r);
      cr = c1 * cos(kr) - c2 * sin(kr);
      ci = -c1 * sin(kr) - c2 * cos(kr);

      V->Val[0] = xxs * cr;
      V->Val[MAX_DIM] = xxs * ci;
      V->Val[1] = yys * cr;
      V->Val[MAX_DIM + 1] = yys * ci;
      V->Val[2] = zzs * cr;
      V->Val[MAX_DIM + 2] = zzs * ci;
    }
    break;

  default:
    Message::Error("Bad Parameter for 'GF_GradHelmholtz' (%d)",
                   (int)Fct->Para[0]);
    break;
  }
}

void GF_NPxGradHelmholtz(GF_ARG)
{
#if !defined(HAVE_KERNEL)
  Message::Error("GF_NPxGradHelmholtz requires Kernel");
#else
  double N[3];
  struct Value ValGrad;

  // Vectorial product N[] /\ Grad G
  if(Current.NbrHar != 2)
    Message::Error("Wrong Number of Harmonics in 'GF_NPxGradHelmholtz'");

  V->Type = VECTOR;

  if(Current.Element->Num == Current.ElementSource->Num) {
    Cal_ZeroValue(V);
    return;
  }

  switch((int)Fct->Para[0]) {
  case DIM_3D:
    Geo_CreateNormal(Current.Element->Type, Current.Element->x,
                     Current.Element->y, Current.Element->z, N);

    GF_GradHelmholtz(Fct, &ValGrad, &ValGrad);

    V->Val[0] = N[1] * ValGrad.Val[2] - N[2] * ValGrad.Val[1];
    V->Val[1] = -N[0] * ValGrad.Val[2] + N[2] * ValGrad.Val[0];
    V->Val[2] = N[0] * ValGrad.Val[1] - N[1] * ValGrad.Val[0];
    V->Val[MAX_DIM] =
      N[1] * ValGrad.Val[MAX_DIM + 2] - N[2] * ValGrad.Val[MAX_DIM + 1];
    V->Val[MAX_DIM + 1] =
      -N[0] * ValGrad.Val[MAX_DIM + 2] + N[2] * ValGrad.Val[MAX_DIM];
    V->Val[MAX_DIM + 2] =
      N[0] * ValGrad.Val[MAX_DIM + 1] - N[1] * ValGrad.Val[MAX_DIM];
    break;

  default:
    Message::Error("Bad Parameter for 'GF_NPxGradHelmholtz' (%d)",
                   (int)Fct->Para[0]);
    break;
  }
#endif
}

// n.grad G relative to the source point (xs,ys,zs), with the normal n of the
// source element, as NSxGradLaplace: minus the normal component of
// GradHelmholtz (0 on the source element)

void GF_NSxGradHelmholtz(GF_ARG)
{
  double x1x0, x2x0, y1y0, y2y0, z1z0, z2z0, xxs, yys, zzs, r, kr;
  double nx, ny, nz, n, nd, c1, c2, cr, ci;

  if(Current.NbrHar != 2)
    Message::Error("Wrong Number of Harmonics in 'GF_NSxGradHelmholtz'");

  V->Type = SCALAR;

  if(Current.Element->Num == Current.ElementSource->Num) {
    Cal_ZeroValue(V);
    return;
  }

  switch((int)Fct->Para[0]) {
  case DIM_2D:
    xxs = Current.x - Current.xs;
    yys = Current.y - Current.ys;
    r = sqrt(SQU(xxs) + SQU(yys));

    if(!r) {
      Cal_ZeroValue(V);
      break;
    }
    nx = Current.ElementSource->y[1] - Current.ElementSource->y[0];
    ny = Current.ElementSource->x[0] - Current.ElementSource->x[1];
    n = sqrt(SQU(nx) + SQU(ny));
    nd = (nx * xxs + ny * yys) / n;

    kr = Fct->Para[1] * r;
    c1 = Fct->Para[1] / 4 / r;
    V->Val[0] = -nd * c1 * y1(kr);
    V->Val[MAX_DIM] = -nd * c1 * j1(kr);
    break;

  case DIM_3D:
    xxs = Current.x - Current.xs;
    yys = Current.y - Current.ys;
    zzs = Current.z - Current.zs;
    r = sqrt(SQU(xxs) + SQU(yys) + SQU(zzs));

    if(!r) {
      Cal_ZeroValue(V);
      break;
    }
    x1x0 = Current.ElementSource->x[1] - Current.ElementSource->x[0];
    y1y0 = Current.ElementSource->y[1] - Current.ElementSource->y[0];
    z1z0 = Current.ElementSource->z[1] - Current.ElementSource->z[0];
    x2x0 = Current.ElementSource->x[2] - Current.ElementSource->x[0];
    y2y0 = Current.ElementSource->y[2] - Current.ElementSource->y[0];
    z2z0 = Current.ElementSource->z[2] - Current.ElementSource->z[0];
    nx = y1y0 * z2z0 - z1z0 * y2y0;
    ny = z1z0 * x2x0 - x1x0 * z2z0;
    nz = x1x0 * y2y0 - y1y0 * x2x0;
    n = sqrt(SQU(nx) + SQU(ny) + SQU(nz));
    nd = (nx * xxs + ny * yys + nz * zzs) / n;

    kr = Fct->Para[1] * r;
    c1 = -ONE_OVER_FOUR_PI / CUB(r);
    c2 = ONE_OVER_FOUR_PI * Fct->Para[1] / SQU(r);
    cr = c1 * cos(kr) - c2 * sin(kr);
    ci = -c1 * sin(kr) - c2 * cos(kr);
    V->Val[0] = -nd * cr;
    V->Val[MAX_DIM] = -nd * ci;
    break;

  default:
    Message::Error("Bad Parameter for 'GF_NSxGradHelmholtz' (%d)",
                   (int)Fct->Para[0]);
    break;
  }
}
