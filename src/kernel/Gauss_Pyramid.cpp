// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include <math.h>
#include <vector>
#include "Gauss.h"
#include "Gauss_Pyramid.h"
#include "Message.h"

// Gauss integration over a pyramid
void Gauss_Pyramid(int Nbr_Points, int Num, double *u, double *v, double *w,
                   double *wght)
{
  switch(Nbr_Points) {
  case 8:
    *u = upyr8[Num];
    *v = vpyr8[Num];
    *w = wpyr8[Num];
    *wght = ppyr8[Num];
    break;

  default:
    Message::Error("Wrong number of Gauss points for Pyramid: "
                   "valid choice: 8");
    break;
  }
}

// Product rule in the coordinates a = u/(1-w), b = v/(1-w) and t = 1-w, where
// the pyramid is the box [-1,1]^2 x [0,1] and the volume element t^2 da db dt.
// The basis functions of the pyramid are rational functions of (u,v,w), with
// powers of 1/(1-w), but polynomials in a, b, t and 1/t: contrary to the rules
// for polynomials in (u,v,w), this one integrates their products exactly (up
// to 1/t^2)
void GaussLegendre_Pyramid(int Nbr_Points, int Num, double *u, double *v,
                           double *w, double *wght)
{
  struct Point {
    double u, v, w, wght;
  };
  static std::vector<Point> rules[MAX_LINE_POINTS];

  const int nb = (int)(cbrt((double)Nbr_Points) + 0.5);
  if(nb < 1 || nb * nb * nb != Nbr_Points || nb > MAX_LINE_POINTS) {
    Message::Error("Number of points should be n^3 with n in [1,%d]",
                   MAX_LINE_POINTS);
    return;
  }

  std::vector<Point> &rule = rules[nb - 1];
  if(rule.empty()) {
    Message::Info("Computing GaussLegendre %dx%dx%d for Pyramid", nb, nb, nb);
    double a, b, c, wa, wb, wc, dum;
    for(int i = 0; i < nb; i++) {
      Gauss_Line(nb, i, &a, &dum, &dum, &wa);
      for(int j = 0; j < nb; j++) {
        Gauss_Line(nb, j, &b, &dum, &dum, &wb);
        for(int k = 0; k < nb; k++) {
          Gauss_Line(nb, k, &c, &dum, &dum, &wc);
          const double t = 0.5 * (1. + c);
          rule.push_back({a * t, b * t, 1. - t, 0.5 * wa * wb * wc * t * t});
        }
      }
    }
  }

  *u = rule[Num].u;
  *v = rule[Num].v;
  *w = rule[Num].w;
  *wght = rule[Num].wght;
}
