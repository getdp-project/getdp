// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.
//
// Contributor(s):
//   Ruth Sabariego
//

#include <math.h>
#include "Message.h"

#define THESIGN(a) ((a) >= 0 ? 1 : -1)
#define THEABS(a) ((a) >= 0 ? a : -a)
#define ONE_OVER_FOUR_PI 7.9577471545947668E-02

double Factorial(double n)
{
  // FACTORIAL(n) is the product of all the integers from 1 to n
  double F;

  if(n < 0) {
    Message::Error("Factorial(n): n must be a positive integer");
    return 0;
  }
  if(n == 0) return 1.;
  if(n <= 2) return n;

  F = n;
  while(n > 2) {
    n--;
    F *= n;
  }

  return F;
}

double Legendre(int l, int m, double x)
{
  // Computes the associated Legendre polynomial P_l^m(x).  Here the
  // degree l and the order m are the integers satisfying -l<=m<=l,
  // while x lies in the range -1<=x<=1

  double fact, pll = 0., pmm, pmmp1, somx2, Cte;
  int i, ll;

  if(THEABS(m) > l || fabs(x) > 1.) {
    Message::Error("Bad arguments for Legendre: P_l^m(x) with -l<=m<=l (int),"
                   " -1<=x<=1 l = %d m = %d x = %.8g",
                   l, m, x);
    return 0.;
  }

  Cte = (m > 0) ?
          1. :
          Factorial((double)(l - THEABS(m))) /
            Factorial((double)(l + THEABS(m))) * pow(-1., (double)THEABS(m));
  m = THEABS(m);

  pmm = 1.;

  if(m > 0) {
    somx2 = sqrt((1. - x) * (1. + x));
    fact = 1.;
    for(i = 1; i <= m; i++) {
      pmm *= -fact * somx2;
      fact += 2.;
    }
  }
  if(l == m) { return Cte * pmm; }
  else {
    pmmp1 = x * (2 * m + 1) * pmm;
    if(l == (m + 1)) { return Cte * pmmp1; }
    else {
      for(ll = (m + 2); ll <= l; ll++) {
        pll = (x * (2 * ll - 1) * pmmp1 - (ll + m - 1) * pmm) / (ll - m);
        pmm = pmmp1;
        pmmp1 = pll;
      }
      return Cte * pll;
    }
  }
}
