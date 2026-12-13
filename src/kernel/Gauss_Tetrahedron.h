// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

// 1 integration point: exact for the polynomials of total degree 1

static const double xtet1[1] = {0.25};
static const double ytet1[1] = {0.25};
static const double ztet1[1] = {0.25};
static const double ptet1[1] = {0.166666666667};

// 4 integration points: exact for the polynomials of total degree 2

static const double xtet4[4] = {0.138196601125, 0.138196601125, 0.138196601125,
                                0.585410196625};
static const double ytet4[4] = {0.138196601125, 0.138196601125, 0.585410196625,
                                0.138196601125};
static const double ztet4[4] = {0.138196601125, 0.585410196625, 0.138196601125,
                                0.138196601125};
static const double ptet4[4] = {0.0416666666667, 0.0416666666667,
                                0.0416666666667, 0.0416666666667};

// 5 integration points: exact for the polynomials of total degree 3

static const double xtet5[5] = {0.25, 0.166666666667, 0.166666666667,
                                0.166666666667, 0.5};
static const double ytet5[5] = {0.25, 0.166666666667, 0.166666666667, 0.5,
                                0.166666666667};
static const double ztet5[5] = {0.25, 0.166666666667, 0.5, 0.166666666667,
                                0.166666666667};
static const double ptet5[5] = {-0.133333333333, 0.075, 0.075, 0.075, 0.075};

// 15 integration points: exact for the polynomials of total degree 5

static const double xtet15[15] = {0.25,
                                  0.0919710780526,
                                  0.0919710780526,
                                  0.0919710780526,
                                  0.724086765841,
                                  0.319793627829,
                                  0.319793627829,
                                  0.319793627829,
                                  0.0406191165118,
                                  0.0563508326895,
                                  0.0563508326895,
                                  0.44364916731,
                                  0.0563508326895,
                                  0.44364916731,
                                  0.44364916731};
static const double ytet15[15] = {0.25,
                                  0.0919710780526,
                                  0.0919710780526,
                                  0.724086765841,
                                  0.0919710780526,
                                  0.319793627829,
                                  0.319793627829,
                                  0.0406191165118,
                                  0.319793627829,
                                  0.0563508326895,
                                  0.44364916731,
                                  0.0563508326895,
                                  0.44364916731,
                                  0.0563508326895,
                                  0.44364916731};
static const double ztet15[15] = {0.25,
                                  0.0919710780526,
                                  0.724086765841,
                                  0.0919710780526,
                                  0.0919710780526,
                                  0.319793627829,
                                  0.0406191165118,
                                  0.319793627829,
                                  0.319793627829,
                                  0.44364916731,
                                  0.0563508326895,
                                  0.0563508326895,
                                  0.44364916731,
                                  0.44364916731,
                                  0.0563508326895};
static const double ptet15[15] = {
  0.0197530864198,  0.0119895139632,  0.0119895139632,  0.0119895139632,
  0.0119895139632,  0.011511367871,   0.011511367871,   0.011511367871,
  0.011511367871,   0.00881834215168, 0.00881834215168, 0.00881834215168,
  0.00881834215168, 0.00881834215168, 0.00881834215168};

// 16 integration points: exact for the polynomials of total degree 4

#define a16 0.0503737941001228 / 6.0
#define b16 0.0665420686332923 / 6.0
#define c16 0.7716429020672371
#define d16 0.0761190326442543
#define e16 0.1197005277978019
#define f16 0.0718316452676693
#define g16 0.4042339134672644

static const double xtet16[16] = {c16, d16, d16, d16, e16, f16, e16, f16,
                                  g16, g16, g16, g16, e16, f16, g16, g16};
static const double ytet16[16] = {d16, c16, d16, d16, f16, e16, g16, g16,
                                  g16, g16, e16, f16, g16, g16, e16, f16};
static const double ztet16[16] = {d16, d16, c16, d16, g16, g16, g16, g16,
                                  e16, f16, f16, e16, f16, e16, g16, g16};
static const double ptet16[16] = {a16, a16, a16, a16, b16, b16, b16, b16,
                                  b16, b16, b16, b16, b16, b16, b16, b16};
#undef a16
#undef b16
#undef c16
#undef d16
#undef e16
#undef f16
#undef g16

// 17 integration points: exact for the polynomials of total degree 5

#define a17 0.1884185567365407 / 6.0
#define b17 0.06703858372604277 / 6.0
#define c17 0.04528559236327401 / 6.0
#define p17 0.7316369079576179
#define q17 0.08945436401412737
#define e17 0.1325810999384657
#define f17 0.0245400379290301
#define g17 0.4214394310662521

static const double xtet17[17] = {0.25, p17, q17, q17, q17, e17, f17, e17, f17,
                                  g17,  g17, g17, g17, e17, f17, g17, g17};
static const double ytet17[17] = {0.25, q17, p17, q17, q17, f17, e17, g17, g17,
                                  g17,  g17, e17, f17, g17, g17, e17, f17};
static const double ztet17[17] = {0.25, q17, q17, p17, q17, g17, g17, g17, g17,
                                  e17,  f17, f17, e17, f17, e17, g17, g17};
static const double ptet17[17] = {a17, b17, b17, b17, b17, c17, c17, c17, c17,
                                  c17, c17, c17, c17, c17, c17, c17, c17};
#undef a17
#undef b17
#undef c17
#undef p17
#undef q17
#undef e17
#undef f17
#undef g17

// 29 integration points: exact for the polynomials of total degree 6

#define a29 0.0904012904601475 / 6.0
#define b29 0.0191198342789912 / 6.0
#define c29 0.0436149384066657 / 6.0
#define d29 0.0258116759619916 / 6.0
#define p29 0.8277192480479295
#define q29 0.0574269173173568
#define e29 0.0513518841255634
#define f29 0.4860510285706072
#define g29 0.2312985436519147
#define h29 0.2967538129690260
#define i29 0.6081079894015281
#define j29 0.0475690988147229

static const double xtet29[29] = {
  0.25, p29, q29, q29, q29, e29, f29, e29, f29, g29, g29, g29, g29, e29, f29,
  g29,  g29, h29, i29, h29, i29, j29, j29, j29, j29, h29, i29, j29, j29};
static const double ytet29[29] = {
  0.25, q29, p29, q29, q29, f29, e29, g29, g29, g29, g29, e29, f29, g29, g29,
  e29,  f29, i29, h29, j29, j29, j29, j29, h29, i29, j29, j29, h29, i29};
static const double ztet29[29] = {
  0.25, q29, q29, p29, q29, g29, g29, g29, g29, e29, f29, f29, e29, f29, e29,
  g29,  g29, j29, j29, j29, j29, h29, i29, i29, h29, i29, h29, j29, j29};
static const double ptet29[29] = {
  a29, b29, b29, b29, b29, c29, c29, c29, c29, c29, c29, c29, c29, c29, c29,
  c29, c29, d29, d29, d29, d29, d29, d29, d29, d29, d29, d29, d29, d29};
#undef a29
#undef b29
#undef c29
#undef d29
#undef p29
#undef q29
#undef e29
#undef f29
#undef g29
#undef h29
#undef i29
#undef j29
