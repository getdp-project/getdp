// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#ifndef GET_GEOMETRY_H
#define GET_GEOMETRY_H

#include "ProData.h"

/* Get_Geometry & co */
/* ----------------- */

void Get_NodesCoordinatesOfElement(struct Element *Element);

void Get_BFGeoElement(struct Element *Element, double u, double v, double w);
void Get_BFGeoElementAtPoint(struct Element *Element,
                             struct Quadrature *Quadrature, int Index, double u,
                             double v, double w);

void *Get_JacobianFunction(int Type_Jacobian, int Type_Element,
                           int *Type_Dimension);

void *Get_JacobianFunctionAuto(int Type_Element, int Dimension);

void *Get_IntegrationFunctionAuto(int Type_Element, int Order, int *NumPoints);

/* Jacobian */
/* -------- */

#define JACOBIAN_ARG struct Element *Element, MATRIX3x3 *Jac

/* Vol */

double JacobianVol0D(JACOBIAN_ARG);

double JacobianVol1D(JACOBIAN_ARG);

double JacobianVol2D(JACOBIAN_ARG);
double JacobianVolSphShell2D(JACOBIAN_ARG);
double JacobianVolRectShell2D(JACOBIAN_ARG);
double JacobianVolPlpdX2D(JACOBIAN_ARG);

double JacobianVolAxi1D(JACOBIAN_ARG);
double JacobianVolAxi2D(JACOBIAN_ARG);
double JacobianVolAxiSphShell2D(JACOBIAN_ARG);
double JacobianVolAxiRectShell2D(JACOBIAN_ARG);
double JacobianVolAxiPlpdX2D(JACOBIAN_ARG);

double JacobianVolAxiSqu1D(JACOBIAN_ARG);
double JacobianVolAxiSqu2D(JACOBIAN_ARG);
double JacobianVolAxiSquSphShell2D(JACOBIAN_ARG);
double JacobianVolAxiSquRectShell2D(JACOBIAN_ARG);

double JacobianVol3D(JACOBIAN_ARG);
double JacobianVolSphShell3D(JACOBIAN_ARG);
double JacobianVolCylShell3D(JACOBIAN_ARG);
double JacobianVolRectShell3D(JACOBIAN_ARG);
double JacobianVolUniDirShell3D(JACOBIAN_ARG);

/* Sur */

double JacobianSur2D(JACOBIAN_ARG);
double JacobianSurSphShell2D(JACOBIAN_ARG);
double JacobianSurRectShell2D(JACOBIAN_ARG);
double JacobianSurAxi2D(JACOBIAN_ARG);
double JacobianSur3D(JACOBIAN_ARG);

/* Lin */

double JacobianLin3D(JACOBIAN_ARG);

#undef JACOBIAN_ARG

/* -------- */

void Get_InverseMatrix(int Type_Dimension, int Type_Element, double DetMat,
                       MATRIX3x3 *Mat, MATRIX3x3 *InvMat);
void Get_ProductMatrix(int Type_Dimension, MATRIX3x3 *A, MATRIX3x3 *B,
                       MATRIX3x3 *AB);

/* -------- */
// The change of coordinates of the values of the functions of a form, from
// the reference element to the element (with Flag_ChangeCoord, otherwise the
// values are kept): as a CHANGEOFCOORD_ value, and as a function
enum {
  CHANGEOFCOORD_NONE, // unknown form
  CHANGEOFCOORD_NO1, // a scalar, kept
  CHANGEOFCOORD_NO123, // a vector, kept
  CHANGEOFCOORD_FORM1,
  CHANGEOFCOORD_FORM2,
  CHANGEOFCOORD_FORM3,
  CHANGEOFCOORD_FORM1P,
  CHANGEOFCOORD_FORM2P,
  CHANGEOFCOORD_FORM1S
};
int Get_ChangeOfCoordinatesType(int Flag_ChangeCoord, int Type_Form);
void *Get_ChangeOfCoordinates(int Flag_ChangeCoord, int Type_Form);
// The change of coordinates of the values of n functions, from their values u
// in the reference element to their values x in the element: Type is the
// CHANGEOFCOORD_ value of the change, Function the same as a function (the
// usual ones are done here, without a call per function)
void ChangeOfCoordinates(int Type,
                         void (*Function)(struct Element *, double *, double *),
                         struct Element *Element, int n, double (*u)[MAX_DIM],
                         double (*x)[MAX_DIM]);

void ChangeOfCoord_No1(struct Element *Element, double vBFu[], double vBFx[]);
void ChangeOfCoord_No123(struct Element *Element, double vBFu[], double vBFx[]);
void ChangeOfCoord_Form1(struct Element *Element, double vBFu[], double vBFx[]);
void ChangeOfCoord_Form2(struct Element *Element, double vBFu[], double vBFx[]);
void ChangeOfCoord_Form3(struct Element *Element, double vBFu[], double vBFx[]);
void ChangeOfCoord_Form1P(struct Element *Element, double vBFu[],
                          double vBFx[]);
void ChangeOfCoord_Form2P(struct Element *Element, double vBFu[],
                          double vBFx[]);
void ChangeOfCoord_Form1S(struct Element *Element, double vBFu[],
                          double vBFx[]);

/* -------- */

double Cal_Product123(double v1[], double v2[]);
double Cal_Product3(double v1[], double v2[]);
double Cal_Product1(double v1[], double v2[]);

#endif
