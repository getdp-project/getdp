// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include <map>
#include <string>
#include <vector>
#include <string.h>
#include "GetDPConfig.h"
#include "ProData.h"
#include "ProParser.h"
#include "GeoData.h"
#include "DofData.h"
#include "Cal_Quantity.h"
#include "MovingBand2D.h"
#include "SolvingOperations.h"
#include "Pos_Format.h"
#include "Message.h"

#if defined(HAVE_GMSH)
#include <gmsh/GmshGlobal.h>
#include <gmsh/PView.h>
#include <gmsh/PViewData.h>
#include <gmsh.h>
#endif

// The operations on the meshes and on the Gmsh data.

// Moving Band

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
  if(Message::GetVerbosity() == 10)
    Message::Info("MeshMovingBand2D");
  Mesh_MovingBand2D((struct Group *)List_Pointer(
    Problem_S.Group, Operation_P->Case.Mesh_MovingBand2D.GroupIndex));
}

#if defined(HAVE_GMSH)
// The name of the file read by GmshRead, GmshMerge or GmshOpen, and the tag
// given to its first view, if any. The name can be a format, for the value of a
// run-time variable or of an expression.
static std::string Gmsh_FileToRead(const char *operation,
                                   struct Operation *Operation_P)
{
  // FIXME: this is really ugly and unsafe - we should verify that the name
  // contains a valid format specification. It would also be nice to have a
  // mechanism to build strings at run-time for all the operations that use
  // e.g. filenames (SaveMesh, CreateDirectory, DeleteFile, ...) - the ad-hoc
  // solution for ReadTable and SaveMesh is not great; idem for the
  // AppendExpressionToFileName in PostOperations
  std::string name = Operation_P->Case.GmshRead.FileName;
  struct Value Value;
  if(Operation_P->Case.GmshRead.RunTimeVar) {
    Cal_GetValueSaved(&Value, Operation_P->Case.GmshRead.RunTimeVar);
    name = Format_FileName(Operation_P->Case.GmshRead.FileName, Value.Val[0]);
  }
  else if(Operation_P->Case.GmshRead.ExprIndex >= 0) {
    Get_ValueOfExpressionByIndex(Operation_P->Case.GmshRead.ExprIndex, NULL, 0.,
                                 0., 0., &Value);
    name = Format_FileName(Operation_P->Case.GmshRead.FileName, Value.Val[0]);
  }
  const int tag = Operation_P->Case.GmshRead.ViewTag;
  if(tag >= 0) {
    PView::setGlobalTag(tag);
    Message::Info("%s[%s] -> View[%d]", operation, name.c_str(), tag);
  }
  else
    Message::Info("%s[%s]", operation, name.c_str());
  return name;
}
#endif

void Operation_GmshRead(struct Resolution *Resolution_P,
                        struct Operation *Operation_P,
                        struct DofData *DofData_P0,
                        struct GeoData *GeoData_P0,
                        struct Resolution *Resolution2_P,
                        struct DofData *DofData2_P0)
{
#if defined(HAVE_GMSH)
  GmshMergePostProcessingFile(Gmsh_FileToRead("GmshRead", Operation_P));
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
  GmshMergeFile(Gmsh_FileToRead("GmshMerge", Operation_P));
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
  GmshOpenProject(Gmsh_FileToRead("GmshOpen", Operation_P));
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
  const int tag = Operation_P->Case.GmshRead.ViewTag;
  PView *view = PView::getViewByTag(tag);
  if(!view) {
    Message::Error("View %d does not exist", tag);
    return;
  }
  if(Message::GetCommSize() == 1 || !Message::GetIsCommWorld()) {
    view->write(Operation_P->Case.GmshRead.FileName, 10);
    return;
  }
  // in parallel the first rank writes the file alone. If each rank has the
  // part of a list-based field on its mesh partition (StoreInField with
  // rank-local Dofs), the first rank gets the parts of the others (a header
  // for each list, with the two letters of its type, its number of elements
  // and its size, and the values of the lists)
  if(!Format_IsFieldInParts(tag)) {
    if(!Message::GetCommRank())
      view->write(Operation_P->Case.GmshRead.FileName, 10);
    return;
  }
  std::vector<int> header;
  std::vector<double> values;
  {
    std::vector<std::vector<double> > data;
    std::vector<std::string> dataTypes;
    std::vector<int> numElements;
    gmsh::view::getListData(tag, dataTypes, numElements, data);
    for(std::size_t i = 0; i < dataTypes.size(); i++) {
      header.push_back(dataTypes[i][0]);
      header.push_back(dataTypes[i][1]);
      header.push_back(numElements[i]);
      header.push_back((int)data[i].size());
      values.insert(values.end(), data[i].begin(), data[i].end());
    }
  }
  Message::Gather(header, false);
  Message::Gather(values, false);
  if(Message::GetCommRank()) return;
  // (adding a list to a view replaces the one of the same type)
  std::map<std::string, std::pair<int, std::vector<double> > > lists;
  std::vector<double>::iterator it = values.begin();
  for(std::size_t h = 0; h < header.size(); h += 4) {
    const char dataType[3] = {(char)header[h], (char)header[h + 1], 0};
    std::pair<int, std::vector<double> > &list = lists[dataType];
    list.first += header[h + 2];
    list.second.insert(list.second.end(), it, it + header[h + 3]);
    it += header[h + 3];
  }
  const int whole = gmsh::view::add(view->getData()->getName());
  for(auto &l : lists)
    gmsh::view::addListData(whole, l.first, l.second.first, l.second.second);
  PView::getViewByTag(whole)->write(Operation_P->Case.GmshRead.FileName, 10);
  gmsh::view::remove(whole);
}

#else
  Message::Error(
    "You need to compile GetDP with Gmsh support to use 'GmshWrite'");
#endif
}

void Operation_SaveMesh(struct Resolution *Resolution_P,
                        struct Operation *Operation_P,
                        struct DofData *DofData_P0,
                        struct GeoData *GeoData_P0,
                        struct Resolution *Resolution2_P,
                        struct DofData *DofData2_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;
  struct Value Value;

  Init_OperationOnSystem("SaveMesh", Resolution_P, Operation_P, DofData_P0,
                         GeoData_P0, &DefineSystem_P, &DofData_P,
                         Resolution2_P);

  // FIXME: wrong on Windows -- see Fix_RelativePath
  std::string FileName = Operation_P->Case.SaveMesh.FileName;
  const bool absolute = (FileName[0] == '/' || FileName[0] == '\\');

  if(Operation_P->Case.SaveMesh.ExprIndex >= 0) {
    // (the % signs of the directory of the problem are not those of the
    // format)
    Get_ValueOfExpressionByIndex(Operation_P->Case.SaveMesh.ExprIndex, NULL,
                                 0., 0., 0., &Value);
    if(!absolute) FileName = Escape_Percent(Opt.Path) + FileName;
    FileName = Format_FileName(FileName.c_str(), Value.Val[0]);
  }
  else if(!absolute)
    FileName = Opt.Path + FileName;

  Geo_SaveMesh(Current.GeoData,
               ((struct Group *)List_Pointer(
                  Problem_S.Group, Operation_P->Case.SaveMesh.GroupIndex))
                 ->InitialList,
               (char *)FileName.c_str());
}
