// GetDP - Copyright (C) 1997-2027 P. Dular and C. Geuzaine, University of Liège
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#ifndef GET_CONSTRAINT_OF_ELEMENT_H
#define GET_CONSTRAINT_OF_ELEMENT_H

#include "ProData.h"

// Finds the constraint, if any, of a basis function of an element (BF_P),
// borne by the entity i_Entity of the element; EntityType is the type of the
// entities that bear the basis function (NODESOF, EDGESOF, FACETSOF, ...)
void Treatment_ConstraintForElement(struct FunctionSpace *FunctionSpace_P,
                                    struct QuantityStorageBasisFunction *BF_P,
                                    long long Num_Entity[], int i_Entity,
                                    int i_BFunction, int EntityType);

void Treatment_ConstraintForRegion(struct GlobalQuantity *GlobalQuantity_P,
                                   struct FunctionSpace *FunctionSpace_P,
                                   struct QuantityStorage *QuantityStorage_P);

void Get_ValueForConstraint(struct ConstraintInFS *Constraint_P, double Value[],
                            double Value2[], int *Index_TimeFunction,
                            bool KeepCurrentElement = false);
void Get_PreResolutionForConstraint(struct ConstraintInFS *Constraint_P,
                                    int *Index_TimeFunction);
void Generate_PeriodicNodes(struct FunctionSpace *FunctionSpace_P);
void Generate_TreeLinks(struct FunctionSpace *FunctionSpace_P);
bool Get_LinkForConstraint(struct ConstraintInFS *Constraint_P,
                           long long Num_Entity, long long *CodeEntity_Link,
                           int Orient, double Value[]);

#endif
