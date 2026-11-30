// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

// 1 integration point: exact for the polynomials of total degree 1, and of
// degree 1 in each variable

static const double xq1[1] = {0.};
static const double yq1[1] = {0.};
static const double pq1[1] = {4.};

// 3 integration points: exact for the polynomials of total degree 2, and of
// degree 1 in each variable

static const double xq3[3] = {0.816496580928, -0.408248290464, -0.408248290464};
static const double yq3[3] = {0.0, 0.707106781187, -0.707106781187};
static const double pq3[3] = {1.33333333333, 1.33333333333, 1.33333333333};

// 4 integration points: exact for the polynomials of total degree 3, and of
// degree 3 in each variable

static const double xq4[4] = {0.577350269189, -0.577350269189, 0.577350269189,
                              -0.577350269189};
static const double yq4[4] = {0.577350269189, 0.577350269189, -0.577350269189,
                              -0.577350269189};
static const double pq4[4] = {1., 1., 1., 1.};

// 7 integration points: exact for the polynomials of total degree 5, and of
// degree 3 in each variable

static const double xq7[7] = {0.,
                              0.,
                              0.,
                              0.7745966692414834,
                              0.7745966692414834,
                              -0.7745966692414834,
                              -0.7745966692414834};
static const double yq7[7] = {0.,
                              0.9660917830792959,
                              -0.9660917830792959,
                              0.5773502691896258,
                              -0.5773502691896258,
                              0.5773502691896258,
                              -0.5773502691896258};
static const double pq7[7] = {1.1428571428571428,  0.31746031746031744,
                              0.31746031746031744, 0.5555555555555556,
                              0.5555555555555556,  0.5555555555555556,
                              0.5555555555555556};

// GAUSS QUADRANGLE WITH 1/R SINGULARITY OVER NODE (-1,-1,0)
//
// ref.: H. L. G. Pina, J. L. M. Fernandes, C. A. Brebbia,
//       Some numerical integration formulae over triangles and
//   squares with a 1/R singularity,
//   Appl. Math. Modelling, Vol 5, June 1981, pp 209--211

// 1 integration point

static const double xqs1[1] = {-0.26501817};
static const double yqs1[1] = {-0.26501817};
static const double pqs1[1] = {3.52549435};

// 3 integration points

static const double xqs3[3] = {-0.58105530, 1.0, -0.21877566};
static const double yqs3[3] = {-0.58105530, -0.21877566, 1.0};
static const double pqs3[3] = {2.37881900, 0.57333767, 0.57333767};

// 4 integration points

static const double xqs4[4] = {-0.37512304, 0.69629093, -0.92928746,
                               -0.15602536};
static const double yqs4[4] = {-0.92928746, -0.15602536, -0.37512304,
                               0.69629093};
static const double pqs4[4] = {1.02276580, 0.73998134, 1.02276580, 0.73998134};
