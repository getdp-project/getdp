// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#ifndef GEO_DISTANCE_H
#define GEO_DISTANCE_H

// For a point of the overlap of the subdomain of this rank: the vector from the
// closest point of its partition, and the vector to the closest point of the
// boundary of the subdomain (zero without overlap)
void Geo_VectorFromPartition(double x, double y, double z, double v[3]);
void Geo_VectorToSubdomainBoundary(double x, double y, double z, double v[3]);

#endif
