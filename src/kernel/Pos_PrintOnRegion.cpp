// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include <string.h>
#include <vector>
#include <sstream>
#include "Cal_PostQuantity.h"
#include "ExtendedGroup.h"
#include "Get_DofOfElement.h"
#include "Cal_Quantity.h"
#include "Cal_Value.h"
#include "Pos_Formulation.h"
#include "Pos_Search.h"
#include "Pos_Print.h"
#include "Pos_Format.h"
#include "Message.h"

// Print OnRegion and OnGlobal: global quantities (or quantities integrated
// over a support), region by region; Print with an argument (the quantity as a
// function of an expression)

void Pos_PrintOnRegion(struct PostQuantity *PQ_P,
                       struct DefineQuantity *DefineQuantity_P0,
                       struct QuantityStorage *QuantityStorage_P0,
                       struct PostSubOperation *PSO_P)
{
  // (the quantity is integrated over a support)
  const bool Integrated = (PSO_P->PostQuantitySupport >= 0);
  struct Element Element;
  struct Value Value, ValueSummed;
  struct Group *Group_P;

  List_T *Region_L, *Support_L;
  int i, iTime, NbrTimeStep;
  int Nbr_Region = 0, Num_Region, Group_FunctionType;
  int Type_Evaluation = 0;
  double u, v, w;

  Get_InitDofOfElement(&Element);

  NbrTimeStep = Pos_InitTimeSteps(PSO_P);

  if(Integrated) {
    // If the PostQuantityTerm is an Integral quantity to be integrated
    // over a support in this 'Print' PostOperation
    // (i.e. syntax: PQ[ Support ]), the InitialList (list of regions) of the
    // group 'Support' is affected to Support_L.
    // If however the group 'Support' is of type ELEMENTLIST,
    // the latter is substituted to the ->InIndex of the PostQuantityTerm here,
    // i.e., just before evaluation.
    //
    // For consistency, it should be checked that all ellements
    // in the ELEMENTLIST Support are indeed in the region
    // PostQuantityTerm->InIndex. This is not done.

    // FIXME reuse Group_P instead of definig a specific variable ?
    struct Group *SupportGroup_P =
      (struct Group *)List_Pointer(Problem_S.Group, PSO_P->PostQuantitySupport);

    Support_L = SupportGroup_P->InitialList; // for e.g. PQ[ Support ] ...

    if(SupportGroup_P->Type == ELEMENTLIST) {
      ((struct PostQuantityTerm *)List_Pointer(PQ_P->PostQuantityTerm, 0))
        ->InIndex = SupportGroup_P->Num;
      // FIXME What if PostQuantity has several PostQuantityTerm's ?
      // Here only the first term (index 0) is considered.
    }
  }
  else {
    Support_L = NULL;
  }

  Format_PostHeader(PSO_P, NbrTimeStep,
                    PSO_P->Label ? PSO_P->Label : PQ_P->Name);

  Group_P = (PSO_P->Case.OnRegion.RegionIndex < 0) ?
              NULL :
              (struct Group *)List_Pointer(Problem_S.Group,
                                           PSO_P->Case.OnRegion.RegionIndex);

  Region_L = Group_P ? Group_P->InitialList : NULL;
  Group_FunctionType = Group_P ? Group_P->FunctionType : REGION;

  // A quantity whose first term is a Term of a local quantity is evaluated at
  // the nodes of a group of nodes (OnRegion NodesOf), but has no value in a
  // region (a Term without quantity, a constant, has one: see
  // Pos_TermOverRegions)
  struct PostQuantityTerm *First_P =
    List_Nbr(PQ_P->PostQuantityTerm) ?
      (struct PostQuantityTerm *)List_Pointer(PQ_P->PostQuantityTerm, 0) :
      NULL;
  if(!Support_L && First_P && First_P->Type == LOCALQUANTITY &&
     First_P->EvaluationType == LOCAL &&
     (Group_FunctionType != REGION || First_P->NbrQuantityIndex > 0)) {
    if(Group_FunctionType == REGION) {
      Message::Error("PostProcessing Quantity '%s' has a Term of a local "
                     "quantity, which has no value per region: print it "
                     "OnElementsOf or OnPoint, or integrate it (Integral)",
                     PQ_P->Name);
      return;
    }
    else
      Type_Evaluation = LOCAL;
  }
  else
    Type_Evaluation = GLOBAL;

  // (at the nodes of a group of nodes, the quantity is evaluated in elements:
  // the Integrals of Type Global, by all the ranks at once)
  if(Type_Evaluation == LOCAL)
    Cal_PrepareGlobalIntegrals(PQ_P, DefineQuantity_P0, QuantityStorage_P0,
                               PSO_P->SingleProcess, PSO_P->TimeStep_L);
  else
    Cal_ClearGlobalIntegrals(); // (those of a previous Print)

  if(Region_L) {
    if(Group_P->FunctionType == REGION) {
      List_Sort(Region_L, fcmp_int);
      Nbr_Region = List_Nbr(Region_L);

      if(!PSO_P->NoTitle && PSO_P->Format != FORMAT_SPACE_TABLE &&
         PSO_P->Format != FORMAT_VALUE_ONLY && PSO_P->Format != FORMAT_GETDP) {
        std::ostringstream sstream;
        if(PSO_P->Format == FORMAT_GMSH)
          sstream << "// ";
        else
          sstream << "# ";
        sstream << (PSO_P->ValueName ? PSO_P->ValueName : PQ_P->Name) << " on";
        for(i = 0; i < Nbr_Region; i++) {
          List_Read(Region_L, i, &Num_Region);
          sstream << " " << Num_Region;
        }
        if(View.Stream == stdout || View.Stream == stderr)
          Message::Direct("%s", sstream.str().c_str());
        else if(View.Stream)
          fprintf(View.Stream, "%s\n", sstream.str().c_str());
      }
      else if(!PSO_P->NoTitle && PSO_P->Format == FORMAT_VALUE_ONLY) {
        std::ostringstream sstream;
        sstream << (PSO_P->ValueName ? PSO_P->ValueName : PQ_P->Name);
        for(i = 0; i < Nbr_Region; i++) {
          List_Read(Region_L, i, &Num_Region);
          sstream << "_" << Num_Region;
        }
        sstream << (PSO_P->Comma ? PSO_P->Comma : "");
        if(View.Stream) fprintf(View.Stream, "%s", sstream.str().c_str());
      }
    }
    else if(Group_P->FunctionType == NODESOF) {
      if(!Group_P->ExtendedList) Generate_ExtendedGroup(Group_P);
      Region_L = Group_P->ExtendedList; // (a new Region_L)
      Nbr_Region = List_Nbr(Region_L);
    }
    else {
      Message::Error("Function type (%d) not allowed for PrintOnRegion",
                     Group_P->FunctionType);
      return;
    }
  }
  else {
    Nbr_Region = 1;
    if(View.Stream && !PSO_P->NoTitle && PSO_P->Format == FORMAT_VALUE_ONLY) {
      fprintf(View.Stream, "%s%s",
              (PSO_P->ValueName ? PSO_P->ValueName : PQ_P->Name),
              PSO_P->Comma ? PSO_P->Comma : "");
    }
  }

  for(iTime = 0; iTime < NbrTimeStep; iTime++) {
    Pos_InitAllSolutions(PSO_P->TimeStep_L, iTime);

    if(PSO_P->Format == FORMAT_REGION_VALUE ||
       PSO_P->Format == FORMAT_FREQUENCY_REGION_VALUE) {
      Cal_ZeroValue(&ValueSummed);
    }

    if(Nbr_Region > 1) Message::ResetProgressMeter();

    for(i = 0; i < Nbr_Region; i++) {
      if(Region_L)
        List_Read(Region_L, i, &Num_Region);
      else
        Num_Region = NO_REGION;
      Current.SubRegion = Num_Region; // Region being a GlobalQuantity Entity no

      Current.NumEntity = Num_Region; // for OnRegion NodesOf

      Element.GeoElement = NULL;
      Element.Num = NO_ELEMENT;
      Element.Type = -1;
      Current.Region = Element.Region = Num_Region;
      Current.x = Current.y = Current.z = 0.;

      if(Type_Evaluation == GLOBAL) {
        // (a value per region, except in the nodes of a group of nodes)
        Cal_PostQuantity(PQ_P, DefineQuantity_P0, QuantityStorage_P0,
                         PSO_P->SingleProcess, Support_L, &Element, 0., 0., 0.,
                         &Value, Group_FunctionType == REGION);
      }
      else {
        if(Group_FunctionType == NODESOF)
          Geo_GetNodesCoordinates(1, &Num_Region, &Current.x, &Current.y,
                                  &Current.z);
        InWhichElement(Current.GeoData, NULL, &Element, PSO_P->Dimension,
                       Current.x, Current.y, Current.z, &u, &v, &w);

        Cal_PostQuantity(PQ_P, DefineQuantity_P0, QuantityStorage_P0,
                         PSO_P->SingleProcess, Support_L, &Element, u, v, w,
                         &Value);
      }

      if(PSO_P->Format != FORMAT_REGION_VALUE &&
         PSO_P->Format != FORMAT_FREQUENCY_REGION_VALUE) {
        if(PSO_P->StoreInRegister >= 0)
          Cal_StoreInRegister(&Value, PSO_P->StoreInRegister);
        if(PSO_P->StoreInVariable)
          Cal_StoreInVariable(&Value, PSO_P->StoreInVariable);
        if(PSO_P->SendToServer && strcmp(PSO_P->SendToServer, "No")) {
          std::vector<double> v;
          Export_Value(&Value, v, PSO_P->SendToServerList);
          Message::AddOnelabNumberChoice(PSO_P->SendToServer, v, PSO_P->Color,
                                         PSO_P->Units, PSO_P->Label,
                                         PSO_P->Visible, PSO_P->Closed);
        }
      }

      Format_PostValue(PQ_P, PSO_P, PSO_P->Format, PSO_P->Comma,
                       Group_FunctionType, iTime, Pos_StepValue(), NbrTimeStep, i,
                       Current.NumEntity, Nbr_Region, Current.NbrHar,
                       PSO_P->HarmonicToTime, PSO_P->FourierTransform,
                       PSO_P->NoNewLine, &Value);

      if(PSO_P->Format == FORMAT_REGION_VALUE ||
         PSO_P->Format == FORMAT_FREQUENCY_REGION_VALUE) {
        ValueSummed.Type = Value.Type;
        Cal_AddValue(&ValueSummed, &Value, &ValueSummed);
      }

      if(Nbr_Region > 1)
        Message::ProgressMeter(i + 1, Nbr_Region, "Post-processing (OnRegion)");
    }

    if(PSO_P->Format == FORMAT_REGION_VALUE ||
       PSO_P->Format == FORMAT_FREQUENCY_REGION_VALUE) {
      // (there is no stream with File "", when the value is only stored)
      if(View.Stream)
        fprintf(View.Stream, "%s", Print_Value_ToString(&ValueSummed).c_str());
      if(PSO_P->StoreInRegister >= 0)
        Cal_StoreInRegister(&ValueSummed, PSO_P->StoreInRegister);
      if(PSO_P->StoreInVariable)
        Cal_StoreInVariable(&ValueSummed, PSO_P->StoreInVariable);
      if(PSO_P->SendToServer && strcmp(PSO_P->SendToServer, "No")) {
        std::vector<double> v;
        Export_Value(&ValueSummed, v, PSO_P->SendToServerList);
        Message::AddOnelabNumberChoice(PSO_P->SendToServer, v, PSO_P->Color,
                                       PSO_P->Units, PSO_P->Label,
                                       PSO_P->Visible, PSO_P->Closed);
      }
    }
  }

  // prevent SendToServer here, as we have alredy done it
  Format_PostFooter(PSO_P, 0, false);
}

void Pos_PrintWithArgument(struct PostQuantity *PQ_P,
                           struct DefineQuantity *DefineQuantity_P0,
                           struct QuantityStorage *QuantityStorage_P0,
                           struct PostSubOperation *PSO_P)
{
  // (the quantity is integrated over a support)
  const bool Integrated = (PSO_P->PostQuantitySupport >= 0);
  struct Element Element;
  struct Value Value;

  struct Expression *Expression_P;
  List_T *Region_L;
  int i, N, Num_Region;
  double X[2], S, x;

  if(Integrated) {
    Message::Error("PostProcessing Quantity integrated over a support in "
                   "PrintWithArgument not done");
    return;
  }

  X[0] = PSO_P->Case.WithArgument.x[0];
  X[1] = PSO_P->Case.WithArgument.x[1];
  N = PSO_P->Case.WithArgument.n;

  Expression_P = (struct Expression *)List_Pointer(
    Problem_S.Expression, PSO_P->Case.WithArgument.ArgumentIndex);

  Cal_ClearGlobalIntegrals(); // (those of a previous Print)

  Region_L = ((struct Group *)List_Pointer(
                Problem_S.Group, PSO_P->Case.WithArgument.RegionIndex))
               ->InitialList;

  if(List_Nbr(Region_L))
    List_Read(Region_L, 0, &Num_Region);
  else
    Num_Region = NO_REGION;

  for(i = 0; i <= N; i++) {
    S = (double)i / (double)(N ? N : 1);
    x = X[0] + (X[1] - X[0]) * S;
    Expression_P->Case.Constant = x;

    Element.GeoElement = NULL;
    Element.Num = NO_ELEMENT;
    Element.Type = -1;
    Current.Region = Element.Region = Num_Region;
    Current.x = Current.y = Current.z = 0.;

    Cal_PostQuantity(PQ_P, DefineQuantity_P0, QuantityStorage_P0,
                     PSO_P->SingleProcess, NULL, &Element, 0., 0., 0., &Value,
                     true);

    Format_PostValue(PQ_P, PSO_P, PSO_P->Format, PSO_P->Comma, REGION, 0, x, 1,
                     0, 0, 1, Current.NbrHar, PSO_P->HarmonicToTime,
                     PSO_P->FourierTransform, PSO_P->NoNewLine, &Value);
  }
}
