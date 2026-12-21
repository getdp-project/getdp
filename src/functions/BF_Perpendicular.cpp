// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include "ProData.h"
#include "BF.h"

#define ARGS                                                                   \
  struct Element *Element, int NumEntity, double u, double v, double w,        \
    double *s

// BF_PerpendicularEdge

#define BF(BF_PerpendicularEdge_X, BF_Node_X)                                  \
  s[0] = s[1] = 0.;                                                            \
  (BF_Node_X)(Element, NumEntity, u, v, w, &s[2]);

void BF_PerpendicularEdge(ARGS) { BF("BF_PerpendicularEdge", BF_Node); }
void BF_PerpendicularEdge_1N(ARGS)
{
  BF("BF_PerpendicularEdge_1N", BF_Node_1N);
}
void BF_PerpendicularEdge_2E(ARGS)
{
  BF("BF_PerpendicularEdge_2E", BF_Node_2E);
}
void BF_PerpendicularEdge_2F(ARGS)
{
  BF("BF_PerpendicularEdge_2F", BF_Node_2F);
}
void BF_PerpendicularEdge_2V(ARGS)
{
  BF("BF_PerpendicularEdge_2V", BF_Node_2V);
}
void BF_PerpendicularEdge_3E(ARGS)
{
  BF("BF_PerpendicularEdge_3E", BF_Node_3E);
}
void BF_PerpendicularEdge_3F(ARGS)
{
  BF("BF_PerpendicularEdge_3F", BF_Node_3F);
}

#undef BF

// BF_CurlPerpendicularEdge

#define BF(BF_CurlPerpendicularEdge_X, BF_GradNode_X)                          \
  double ss;                                                                   \
  (BF_GradNode_X)(Element, NumEntity, u, v, w, s);                             \
  ss = s[0];                                                                   \
  s[0] = s[1];                                                                 \
  s[1] = -ss;

void BF_CurlPerpendicularEdge(ARGS)
{
  BF("BF_CurlPerpendicularEdge", BF_GradNode);
}
void BF_CurlPerpendicularEdge_1N(ARGS)
{
  BF("BF_CurlPerpendicularEdge_1N", BF_GradNode_1N);
}
void BF_CurlPerpendicularEdge_2E(ARGS)
{
  BF("BF_CurlPerpendicularEdge_2E", BF_GradNode_2E);
}
void BF_CurlPerpendicularEdge_2F(ARGS)
{
  BF("BF_CurlPerpendicularEdge_2F", BF_GradNode_2F);
}
void BF_CurlPerpendicularEdge_2V(ARGS)
{
  BF("BF_CurlPerpendicularEdge_2V", BF_GradNode_2V);
}
void BF_CurlPerpendicularEdge_3E(ARGS)
{
  BF("BF_CurlPerpendicularEdge_3E", BF_GradNode_3E);
}
void BF_CurlPerpendicularEdge_3F(ARGS)
{
  BF("BF_CurlPerpendicularEdge_3F", BF_GradNode_3F);
}

#undef BF

// BF_PerpendicularFacet

#define BF(BF_PerpendicularFacet_X, BF_Edge_X)                                 \
  double ss;                                                                   \
  (BF_Edge_X)(Element, NumEntity, u, v, w, s);                                 \
  ss = s[0];                                                                   \
  s[0] = -s[1];                                                                \
  s[1] = ss;

void BF_PerpendicularFacet(ARGS) { BF("BF_PerpendicularFacet", BF_Edge); }
void BF_PerpendicularFacet_2E(ARGS)
{
  BF("BF_PerpendicularFacet_2E", BF_Edge_2E);
}
void BF_PerpendicularFacet_3F_a(ARGS)
{
  BF("BF_PerpendicularFacet_3F_a", BF_Edge_3F_a);
}
void BF_PerpendicularFacet_3F_b(ARGS)
{
  BF("BF_PerpendicularFacet_3F_b", BF_Edge_3F_b);
}
void BF_PerpendicularFacet_3F_c(ARGS)
{
  BF("BF_PerpendicularFacet_3F_c", BF_Edge_3F_c);
}
void BF_PerpendicularFacet_4E(ARGS)
{
  BF("BF_PerpendicularFacet_4E", BF_Edge_4E);
}
void BF_PerpendicularFacet_4F(ARGS)
{
  BF("BF_PerpendicularFacet_4F", BF_Edge_4F);
}

#undef BF

// BF_DivPerpendicularFacet

#define BF(BF_DivPerpendicularFacet_X, BF_CurlEdge_X)                          \
  (BF_CurlEdge_X)(Element, NumEntity, u, v, w, s);                             \
  s[0] = -s[2];                                                                \
  s[2] = 0.;

void BF_DivPerpendicularFacet(ARGS)
{
  BF("BF_DivPerpendicularFacet", BF_CurlEdge);
}
void BF_DivPerpendicularFacet_2E(ARGS)
{
  BF("BF_DivPerpendicularFacet_2E", BF_CurlEdge_2E);
}
void BF_DivPerpendicularFacet_3F_a(ARGS)
{
  BF("BF_DivPerpendicularFacet_3F_a", BF_CurlEdge_3F_a);
}
void BF_DivPerpendicularFacet_3F_b(ARGS)
{
  BF("BF_DivPerpendicularFacet_3F_b", BF_CurlEdge_3F_b);
}
void BF_DivPerpendicularFacet_3F_c(ARGS)
{
  BF("BF_DivPerpendicularFacet_3F_c", BF_CurlEdge_3F_c);
}
void BF_DivPerpendicularFacet_4E(ARGS)
{
  BF("BF_DivPerpendicularFacet_4E", BF_CurlEdge_4E);
}
void BF_DivPerpendicularFacet_4F(ARGS)
{
  BF("BF_DivPerpendicularFacet_4F", BF_CurlEdge_4F);
}

#undef BF

#undef ARGS
