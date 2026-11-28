// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.
//
// Contributor(s):
//   Johan Gyselinck
//   Ruth Sabariego
//

#include <string.h>
#include <math.h>
#include <set>
#include <string>
#include "GetDPConfig.h"
#include "ProData.h"
#include "ProDefine.h"
#include "ProParser.h"
#include "GeoData.h"
#include "DofData.h"
#include "Cal_AssembleTerm.h"
#include "Cal_Quantity.h"
#include "Cal_Value.h"
#include "MovingBand2D.h"
#include "EigenSolve.h"
#include "Treatment_Formulation.h"
#include "SolvingAnalyse.h"
#include "SolvingOperations.h"
#include "MallocUtils.h"
#include "OS.h"
#include "Message.h"

#if defined(HAVE_GMSH)
#include <gmsh/GmshGlobal.h>
#include <gmsh/PView.h>
#endif

extern struct Problem Problem_S;
extern struct CurrentData Current;
extern char *Name_Generic, *Name_Path;

// The operations on the meshes and on the Gmsh data.

/*  -->  M o v i n g   B a n d                  */
/*  ------------------------------------------  */
void Operation_InitMovingBand2D(struct Resolution *Resolution_P,
                                struct Operation *Operation_P,
                                struct DofData *DofData_P0,
                                struct GeoData *GeoData_P0,
                                struct Resolution *Resolution2_P,
                                struct DofData *DofData2_P0)
{
  Message::Info("InitMovingBand2D");
  Init_MovingBand2D((struct Group *)List_Pointer(
    Problem_S.Group, Operation_P->Case.Init_MovingBand2D.GroupIndex));
}

void Operation_MeshMovingBand2D(struct Resolution *Resolution_P,
                                struct Operation *Operation_P,
                                struct DofData *DofData_P0,
                                struct GeoData *GeoData_P0,
                                struct Resolution *Resolution2_P,
                                struct DofData *DofData2_P0)
{
  if(Message::GetVerbosity() == 10) // +++
    Message::Info("MeshMovingBand2D");
  Mesh_MovingBand2D((struct Group *)List_Pointer(
    Problem_S.Group, Operation_P->Case.Mesh_MovingBand2D.GroupIndex));
}

/*  -->  G m s h R e a d                        */
/*  ------------------------------------------  */
void Operation_GmshRead(struct Resolution *Resolution_P,
                        struct Operation *Operation_P,
                        struct DofData *DofData_P0,
                        struct GeoData *GeoData_P0,
                        struct Resolution *Resolution2_P,
                        struct DofData *DofData2_P0)
{
  struct Value Value;

#if defined(HAVE_GMSH)
  if(Operation_P->Case.GmshRead.RunTimeVar) {
    // FIXME: well, this is reaaally ugly and unsafe - we should sanitize
    // the string and verify that it contains a valid format specification
    // :-)
    struct Value val;
    Cal_GetValueSaved(&val, Operation_P->Case.GmshRead.RunTimeVar);
    char tmp[256];
    sprintf(tmp, Operation_P->Case.GmshRead.FileName, val.Val[0]);
    Message::Info("GmshRead[%s]", tmp);
    GmshMergePostProcessingFile(tmp);
  }
  else {
    char name[256];
    if(Operation_P->Case.GmshRead.ExprIndex >= 0) {
      // TODO: it would be nice to have a mechanism to build strings at
      // run-time for all the operations that use e.g. filenames (SaveMesh,
      // CreateDirectory, DeleteFile, ...) - the ad-hoc solution for
      // ReadTable and SaveMesh is not great; idem for the
      // AppendExpressionToFileName in PostOperations
      Get_ValueOfExpressionByIndex(Operation_P->Case.GmshRead.ExprIndex, NULL,
                                   0., 0., 0., &Value);
      sprintf(name, Operation_P->Case.GmshRead.FileName, Value.Val[0]);
    }
    else {
      strcpy(name, Operation_P->Case.GmshRead.FileName);
    }
    if(Operation_P->Case.GmshRead.ViewTag >= 0) {
      PView::setGlobalTag(Operation_P->Case.GmshRead.ViewTag);
      Message::Info("GmshRead[%s] -> View[%d]", name,
                    Operation_P->Case.GmshRead.ViewTag);
    }
    else {
      Message::Info("GmshRead[%s]", name);
    }
    GmshMergePostProcessingFile(name);
  }
#else
  Message::Error(
    "You need to compile GetDP with Gmsh support to use 'GmshRead'");
#endif
}

void Operation_GmshMerge(struct Resolution *Resolution_P,
                         struct Operation *Operation_P,
                         struct DofData *DofData_P0,
                         struct GeoData *GeoData_P0,
                         struct Resolution *Resolution2_P,
                         struct DofData *DofData2_P0)
{
#if defined(HAVE_GMSH)
  if(Operation_P->Case.GmshRead.ViewTag >= 0) {
    PView::setGlobalTag(Operation_P->Case.GmshRead.ViewTag);
    Message::Info("GmshMerge[%s] -> View[%d]",
                  Operation_P->Case.GmshRead.FileName,
                  Operation_P->Case.GmshRead.ViewTag);
  }
  else {
    Message::Info("GmshMerge[%s]", Operation_P->Case.GmshRead.FileName);
  }
  GmshMergeFile(Operation_P->Case.GmshRead.FileName);
#else
  Message::Error(
    "You need to compile GetDP with Gmsh support to use 'GmshMerge'");
#endif
}

void Operation_GmshOpen(struct Resolution *Resolution_P,
                        struct Operation *Operation_P,
                        struct DofData *DofData_P0,
                        struct GeoData *GeoData_P0,
                        struct Resolution *Resolution2_P,
                        struct DofData *DofData2_P0)
{
#if defined(HAVE_GMSH)
  if(Operation_P->Case.GmshRead.ViewTag >= 0) {
    PView::setGlobalTag(Operation_P->Case.GmshRead.ViewTag);
    Message::Info("GmshOpen[%s] -> View[%d]",
                  Operation_P->Case.GmshRead.FileName,
                  Operation_P->Case.GmshRead.ViewTag);
  }
  else {
    Message::Info("GmshOpen[%s]", Operation_P->Case.GmshRead.FileName);
  }
  GmshOpenProject(Operation_P->Case.GmshRead.FileName);
#else
  Message::Error(
    "You need to compile GetDP with Gmsh support to use 'GmshOpen'");
#endif
}

void Operation_GmshClearAll(struct Resolution *Resolution_P,
                            struct Operation *Operation_P,
                            struct DofData *DofData_P0,
                            struct GeoData *GeoData_P0,
                            struct Resolution *Resolution2_P,
                            struct DofData *DofData2_P0)
{
#if defined(HAVE_GMSH)
  Message::Info("GmshClearAll[]");
  while(PView::list.size()) delete PView::list[0];
  PView::setGlobalTag(0);
#else
  Message::Error(
    "You need to compile GetDP with Gmsh support to use 'GmshClearAll'");
#endif
}

void Operation_GmshWrite(struct Resolution *Resolution_P,
                         struct Operation *Operation_P,
                         struct DofData *DofData_P0,
                         struct GeoData *GeoData_P0,
                         struct Resolution *Resolution2_P,
                         struct DofData *DofData2_P0)
{
#if defined(HAVE_GMSH)
{
  Message::Info("GmshWrite[%s]", Operation_P->Case.GmshRead.FileName);
  PView *view = PView::getViewByTag(Operation_P->Case.GmshRead.ViewTag);
  if(view)
    view->write(Operation_P->Case.GmshRead.FileName, 10);
  else
    Message::Error("View %d does not exist");
}

#else
  Message::Error(
    "You need to compile GetDP with Gmsh support to use 'GmshWrite'");
#endif
}

/*  -->  S a v e M e s h                        */
/*  ------------------------------------------  */
void Operation_SaveMesh(struct Resolution *Resolution_P,
                        struct Operation *Operation_P,
                        struct DofData *DofData_P0,
                        struct GeoData *GeoData_P0,
                        struct Resolution *Resolution2_P,
                        struct DofData *DofData2_P0)
{
  char FileName[256];
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;
  struct Value Value;

  Init_OperationOnSystem("SaveMesh", Resolution_P, Operation_P, DofData_P0,
                         GeoData_P0, &DefineSystem_P, &DofData_P,
                         Resolution2_P);

  // FIXME: wrong on Windows -- see Fix_RelativePath
  if(Operation_P->Case.SaveMesh.FileName[0] == '/' ||
     Operation_P->Case.SaveMesh.FileName[0] == '\\') {
    strcpy(FileName, Operation_P->Case.SaveMesh.FileName);
  }
  else {
    strcpy(FileName, Name_Path);
    strcat(FileName, Operation_P->Case.SaveMesh.FileName);
  }

  if(Operation_P->Case.SaveMesh.ExprIndex >= 0) {
    Get_ValueOfExpressionByIndex(Operation_P->Case.SaveMesh.ExprIndex, NULL,
                                 0., 0., 0., &Value);
    char fmt[256];
    strcpy(fmt, FileName);
    sprintf(FileName, fmt, Value.Val[0]);
  }

  Geo_SaveMesh(Current.GeoData,
               ((struct Group *)List_Pointer(
                  Problem_S.Group, Operation_P->Case.SaveMesh.GroupIndex))
                 ->InitialList,
               FileName);
}
