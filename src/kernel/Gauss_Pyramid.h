// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

// 8 integration points from Coulomb et al., IEEE tr.mag. 32(3) May
// 1996, p.1395: exact for the polynomials of total degree 3
//
// 2 planes parallel to the quadrangular base, 4 points per plane: enough to
// integrate exactly the nodal functions of degree 2
//
// cf. ../utils/pyram.c: exact for the polynomials of total degree 3

static const double upyr8[8] = {0.2631840555694285, -0.2631840555694285,
                                0.2631840555694285, -0.2631840555694285,
                                0.5066163033492386, -0.5066163033492386,
                                0.5066163033492386, -0.5066163033492386};
static const double vpyr8[8] = {0.2631840555694285,  0.2631840555694285,
                                -0.2631840555694285, -0.2631840555694285,
                                0.5066163033492386,  0.5066163033492386,
                                -0.5066163033492386, -0.5066163033492386};
static const double wpyr8[8] = {
  0.544151844011225, 0.544151844011225, 0.544151844011225, 0.544151844011225,
  0.122514822655441, 0.122514822655441, 0.122514822655441, 0.122514822655441};
static const double ppyr8[8] = {
  0.100785882079825, 0.100785882079825, 0.100785882079825, 0.100785882079825,
  0.232547451253508, 0.232547451253508, 0.232547451253508, 0.232547451253508};
