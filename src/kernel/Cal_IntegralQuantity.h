// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#ifndef CAL_INTEGRAL_QUANTITY_H
#define CAL_INTEGRAL_QUANTITY_H

#include "ProData.h"

void Cal_InitIntegralQuantity(struct Element *Element,
                              struct IntegralQuantityActive *IQA,
                              struct QuantityStorage *QuantityStorage_P);

void Cal_NumericalIntegralQuantity(struct Element *Element,
                                   struct IntegralQuantityActive *IQA,
                                   struct QuantityStorage *QuantityStorage_P0,
                                   struct QuantityStorage *QuantityStorage_P,
                                   int Type_DefineQuantity, int Nbr_Dof,
                                   void (*xFunctionBF[])(),
                                   struct Value vBFxDof[]);

void Cal_AnalyticIntegralQuantity(struct Element *Element,
                                  struct QuantityStorage *QuantityStorage_P,
                                  int Nbr_Dof, void (*xFunctionBF[])(),
                                  struct Value vBFxDof[]);

// The current point of the field (Current.x, y, z), from the shape functions of
// Element
void Cal_SetFieldPoint(struct Element *Element);

// The geometry of the integration point i_IntPoint of the element ES of the
// source, in ES (shape functions, Jacobian) and Current (us, vs, ws, xs, ys,
// zs); returns the weight of the point
double Cal_SourcePoint(struct Element *ES, struct IntegralQuantityActive *IQA,
                       int i_IntPoint);

// What is kept from one point to the next for the integral quantities (the
// geometry of the sources, their tables) is kept in an operation only (the
// generation of a formulation, a post-processing): the mesh and the solutions
// do not change in it
class IntegralQuantitiesScope {
public:
  IntegralQuantitiesScope();
  ~IntegralQuantitiesScope();
};

// Whether the expression of an integral quantity with Dof also has a local
// quantity without Dof
bool Cal_HasLocalQuantityWithDof(struct IntegralQuantity *IQ_P);

// A local quantity was loaded in the elements of a source: gives it back the
// basis functions of Element, if it had them, for what is evaluated next in
// the same term
void Cal_RestoreQuantityOfElement(struct Element *Element,
                                  struct QuantityStorage *QuantityStorage_P);

// In Cal_IntegralQuantityTable.cpp

void Cal_ResetIntegralQuantityTables();

// The integral of an integral quantity (with a Dof: with the solution) at the
// current point of Element from the table of its source, in Val (the
// components of each harmonic): returns the type of the value, or -1 if it is
// to be computed in the general way; it is then
// given to Cal_KeepIntegralQuantity
int Cal_IntegralQuantityFromTable(struct Element *Element,
                                  struct IntegralQuantityActive *IQA,
                                  struct QuantityStorage *QuantityStorage_P0,
                                  struct QuantityStorage *QuantityStorage_P,
                                  double Val[]);

// Keeps the integral computed in the general way at the current point, Val of
// type Type, to check the table if one is made at another point
void Cal_KeepIntegralQuantity(struct QuantityStorage *QuantityStorage_P,
                              const double Val[], int Type);
#endif
