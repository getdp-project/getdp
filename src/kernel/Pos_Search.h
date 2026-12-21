// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#ifndef POS_SEARCH_H
#define POS_SEARCH_H

#include <vector>
#include "ProData.h"
#include "GeoData.h"
#include "ListUtils.h"

struct ElementBox {
  double Xmin, Xmax;
  double Ymin, Ymax;
  double Zmin, Zmax;
};

void Free_ElementSearch(struct GeoData *GeoData);
void Pos_SearchInPartitionOfThisRank(bool own);
int DimensionOfElementType(int Type);
bool Pos_IsInGroup(struct Group *Group_P, struct Geo_Element *GE);
bool Pos_IsInGroups(const std::vector<struct Group *> &Groups,
                    struct Geo_Element *GE);

void InWhichElement(struct GeoData *GeoData, List_T *ExcludeRegion,
                    struct Element *Element, int Dim, double x, double y,
                    double z, double *u, double *v, double *w,
                    const std::vector<struct Group *> &PreferredGroups =
                      std::vector<struct Group *>());

int PointInElement(struct Element *Element, List_T *ExcludeRegion_L, double x,
                   double y, double z, double *u, double *v, double *w);

bool xyz2uvwInAnElement(struct Element *Element, double x, double y, double z,
                        double *u, double *v, double *w);

#endif
