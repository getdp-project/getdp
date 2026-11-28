// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include <string.h>
#include <string>
#include "ProParser.h"
#include "GeoData.h"
#include "ExtendedGroup.h"
#include "Cal_Quantity.h"
#include "Cal_Value.h"
#include "Pos_Formulation.h"
#include "Pos_Element.h"
#include "Pos_Print.h"
#include "Pos_Format.h"
#include "Message.h"

extern struct Problem Problem_S;

extern FILE *PostStream;

// The Prints of a post-operation (see Pos_Formulation, which prepares each one
// and calls the function of its kind):
//
//   OnElementsOf, OnGrid (in a group)  Pos_PrintOnElementsOf.cpp
//     on the elements of the mesh, possibly divided (Depth), at their Gauss
//     points, on their skin (Skin), smoothed, sorted or as iso-values
//   OnSection                          Pos_PrintOnSection.cpp
//     on the intersection of the elements with a plane
//   OnPoint, OnLine, OnPlane, OnBox,   Pos_PrintOnGrid.cpp
//   OnGrid (parametric)
//     interpolated at the points of a grid
//   OnRegion, OnGlobal, with argument  Pos_PrintOnRegion.cpp
//     global quantities, or quantities integrated over a support, region by
//     region; a quantity as a function of an expression
//   expressions, groups                this file
//     Print of expressions or of strings, and PrintGroup (the elements of a
//     group), which need no quantity
//
// Each Print evaluates its quantity and writes the values in the format of the
// Print (see Pos_Format.cpp). In parallel, how a Print is shared among the
// ranks is given by its mode (see Pos_Parallel.cpp).

// Whether a Print stores the minimum or the maximum of its values (or their
// coordinates) in registers
bool Pos_StoresMinMax(struct PostSubOperation *PSO_P)
{
  const struct PostSubOperation *p = PSO_P;
  return p->StoreMinInRegister >= 0 || p->StoreMaxInRegister >= 0 ||
         p->StoreMinXinRegister >= 0 || p->StoreMaxXinRegister >= 0 ||
         p->StoreMinYinRegister >= 0 || p->StoreMaxYinRegister >= 0 ||
         p->StoreMinZinRegister >= 0 || p->StoreMaxZinRegister >= 0;
}

/* ------------------------------------------------------------------------ */
/*  P o s _ P r i n t E x p r e s s i o n                                   */
/* ------------------------------------------------------------------------ */

void Pos_PrintExpression(struct PostSubOperation *PSO_P)
{
  int NbrTimeStep, iTime;
  struct Value Value;
  char *str = PSO_P->Case.Expression.String;
  char *str2 = PSO_P->Case.Expression.String2;
  List_T *expr = PSO_P->Case.Expression.Expressions;

  if((!str || !strlen(str)) && (!str2 || !strlen(str2)) && !List_Nbr(expr))
    return; // nothing to print; useful to request merging an existing file

  NbrTimeStep = Pos_InitTimeSteps(PSO_P);

  for(iTime = 0; iTime < NbrTimeStep; iTime++) {
    Pos_InitAllSolutions(PSO_P->TimeStep_L, iTime);
    if(List_Nbr(expr) &&
       str2) { // old style, unformatted single expession output
      int j;
      List_Read(expr, 0, &j);
      Get_ValueOfExpressionByIndex(j, NULL, 0., 0., 0., &Value);
      if(PostStream) {
        if(str) fprintf(PostStream, "%s", str);
        fprintf(PostStream, "%s", Print_Value_ToString(&Value).c_str());
      }
    }
    else if(List_Nbr(expr) &&
            str) { // new style, same syntax as in resolution operations
      List_T *list = List_Create(10, 10, sizeof(double));
      for(int i = 0; i < List_Nbr(expr); i++) {
        int j;
        List_Read(expr, i, &j);
        Get_ValueOfExpressionByIndex(j, NULL, 0., 0., 0., &Value);
        List_Add(list, &Value.Val[0]);
      }
      std::string buffer;
      Print_ListOfDouble(str, list, buffer);
      if(PostStream) fprintf(PostStream, "%s", buffer.c_str());
      List_Delete(list);
    }
    else if(str2) {
      if(PostStream) {
        if(str) fprintf(PostStream, "%s", str);
        fprintf(PostStream, "%s", str2);
      }
    }
    else if(str) {
      if(PostStream) fprintf(PostStream, "%s", str);
    }

    if(PostStream) {
      if(PSO_P->NoNewLine)
        fprintf(PostStream, " ");
      else
        fprintf(PostStream, "\n");
    }
  }
}

/* ------------------------------------------------------------------------ */
/*  P o s _ P r i n t G r o u p                                             */
/* ------------------------------------------------------------------------ */

void Pos_PrintGroup(struct PostSubOperation *PSO_P)
{
  struct Group *Group_P;
  struct Geo_Element *GeoElement;
  struct PostElement *SL, *ST, *SQ;
  List_T *Region_L;
  int i, NbrGeo, iGeo, *NumNodes;
  double x[NBR_MAX_NODES_IN_ELEMENT];
  double y[NBR_MAX_NODES_IN_ELEMENT];
  double z[NBR_MAX_NODES_IN_ELEMENT];

  NbrGeo = Geo_GetNbrGeoElements();

  Format_PostHeader(PSO_P, 1, PSO_P->Label);

  Region_L = ((struct Group *)List_Pointer(Problem_S.Group,
                                           PSO_P->Case.Group.GroupIndex))
               ->InitialList;
  Group_P = (struct Group *)List_Pointer(Problem_S.Group,
                                         PSO_P->Case.Group.ExtendedGroupIndex);

  SL = Create_PostElement(0, LINE, 2, 1);
  ST = Create_PostElement(0, TRIANGLE, 3, 1);
  SQ = Create_PostElement(0, QUADRANGLE, 4, 1);

  if(!Group_P->ExtendedList) Generate_ExtendedGroup(Group_P);

  Message::ResetProgressMeter();
  for(iGeo = 0; iGeo < NbrGeo; iGeo++) {
    GeoElement = Geo_GetGeoElement(iGeo);
    if(List_Search(Region_L, &GeoElement->Region, fcmp_int)) {
      Geo_GetNodesCoordinates(GeoElement->NbrNodes, GeoElement->NumNodes, x, y,
                              z);

      switch(Group_P->FunctionType) {
      case EDGESOF:
      case EDGESOFTREEIN:
        if(!GeoElement->NbrEdges) Geo_CreateEdgesOfElement(GeoElement);
        for(i = 0; i < GeoElement->NbrEdges; i++) {
          if(List_Search(Group_P->ExtendedList, &GeoElement->NumEdges[i],
                         fcmp_absint)) {
            NumNodes = Geo_GetNodesOfEdgeInElement(GeoElement, i);
            SL->Index = iGeo;
            SL->x[0] = x[abs(NumNodes[0]) - 1];
            SL->x[1] = x[abs(NumNodes[1]) - 1];
            SL->y[0] = y[abs(NumNodes[0]) - 1];
            SL->y[1] = y[abs(NumNodes[1]) - 1];
            SL->z[0] = z[abs(NumNodes[0]) - 1];
            SL->z[1] = z[abs(NumNodes[1]) - 1];
            SL->Value[0].Type = SL->Value[1].Type = SCALAR;
            SL->Value[0].Val[0] = SL->Value[1].Val[0] = GeoElement->NumEdges[i];
            Format_PostElement(PSO_P, PSO_P->Iso, 0, 0, 0, 1, 1, 1, NULL, SL);
          }
        }
        break;

      case FACETSOFTREEIN:
        if(!GeoElement->NbrFacets) Geo_CreateFacetsOfElement(GeoElement);
        for(i = 0; i < GeoElement->NbrFacets; i++) {
          if(List_Search(Group_P->ExtendedList, &GeoElement->NumFacets[i],
                         fcmp_absint)) {
            NumNodes = Geo_GetNodesOfFacetInElement(GeoElement, i);
            if(!NumNodes[3]) { // we have triangle
              ST->Index = iGeo;
              ST->x[0] = x[abs(NumNodes[0]) - 1];
              ST->x[1] = x[abs(NumNodes[1]) - 1];
              ST->y[0] = y[abs(NumNodes[0]) - 1];
              ST->y[1] = y[abs(NumNodes[1]) - 1];
              ST->z[0] = z[abs(NumNodes[0]) - 1];
              ST->z[1] = z[abs(NumNodes[1]) - 1];
              ST->x[2] = x[abs(NumNodes[2]) - 1];
              ST->y[2] = y[abs(NumNodes[2]) - 1];
              ST->z[2] = z[abs(NumNodes[2]) - 1];
              ST->Value[0].Type = ST->Value[1].Type = ST->Value[2].Type =
                SCALAR;
              ST->Value[0].Val[0] = ST->Value[1].Val[0] = ST->Value[2].Val[0] =
                GeoElement->NumFacets[i];
              Format_PostElement(PSO_P, PSO_P->Iso, 0, 0, 0, 1, 1, 1, NULL, ST);
            }
            else { // we have a quad
              SQ->Index = iGeo;
              SQ->x[0] = x[abs(NumNodes[0]) - 1];
              SQ->x[1] = x[abs(NumNodes[1]) - 1];
              SQ->y[0] = y[abs(NumNodes[0]) - 1];
              SQ->y[1] = y[abs(NumNodes[1]) - 1];
              SQ->z[0] = z[abs(NumNodes[0]) - 1];
              SQ->z[1] = z[abs(NumNodes[1]) - 1];
              SQ->x[2] = x[abs(NumNodes[2]) - 1];
              SQ->x[3] = x[abs(NumNodes[3]) - 1];
              SQ->y[2] = y[abs(NumNodes[2]) - 1];
              SQ->y[3] = y[abs(NumNodes[3]) - 1];
              SQ->z[2] = z[abs(NumNodes[2]) - 1];
              SQ->z[3] = z[abs(NumNodes[3]) - 1];
              SQ->Value[0].Type = SQ->Value[1].Type = SQ->Value[2].Type =
                SQ->Value[3].Type = SCALAR;
              SQ->Value[0].Val[0] = SQ->Value[1].Val[0] = SQ->Value[2].Val[0] =
                SQ->Value[3].Val[0] = GeoElement->NumFacets[i];
              Format_PostElement(PSO_P, PSO_P->Iso, 0, 0, 0, 1, 1, 1, NULL, SQ);
            }
          }
        }
        break;

      default:
        Message::Error("Print function not implemented for this kind of Group");
        break;
      }
    }
    Message::ProgressMeter(iGeo + 1, NbrGeo, "Post-processing (Compute)");
    if(Message::GetErrorCount()) break;
  }

  Destroy_PostElement(SL);

  Format_PostFooter(PSO_P, 0);
}
