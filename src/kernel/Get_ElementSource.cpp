// GetDP - Copyright (C) 1997-2027 P. Dular and C. Geuzaine, University of Liège
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include "ProData.h"
#include "GeoData.h"
#include "ExtendedGroup.h"
#include "Get_Geometry.h"
#include "Message.h"
#include "MallocUtils.h"
#include "GeoElementRTree.h"
#include "Get_DofOfElement.h"
#include "Get_ElementSource.h"
#include <deque>
#include <map>
#include <vector>

// The positions of the elements of the support of an integral quantity in the
// mesh, listed once for a mesh (an integral quantity goes through them at each
// point where it is evaluated), and again when its geometry changes (see
// Geo_GeometryChanged) or at the start of each operation (see
// Get_ResetElementSource)
namespace {
  struct ElementsOfSupport {
    std::size_t GeometryVersion = 0;
    int NbrElements = -1;
    std::vector<int> Positions;
  };
} // namespace
static std::map<std::pair<struct GeoData *, int>, ElementsOfSupport>
  ElementsOfSupports;

// The loops on the elements of a source, each one with its own element: an
// integral quantity can be evaluated in the loop of another one (e.g. in the
// coefficient of a term with the Dof of an integral quantity), see
// ElementSourceScope
namespace {
  struct SourceLoop {
    const std::vector<int> *Positions = nullptr;
    std::size_t i = 0;
    struct Element Element = {};
  };
} // namespace
static std::deque<SourceLoop> SourceLoops(1);
static std::size_t SourceLoopDepth = 0;

void Get_ResetElementSource()
{
  for(auto &L : SourceLoops) L.Positions = nullptr;
  ElementsOfSupports.clear();
}

ElementSourceScope::ElementSourceScope(struct Element *Element)
  : _element(Element), _elementSource(Element->ElementSource),
    _currentElementSource(Current.ElementSource),
    _supportIndex(Current.SourceIntegrationSupportIndex), _us(Current.us),
    _vs(Current.vs), _ws(Current.ws), _xs(Current.xs), _ys(Current.ys),
    _zs(Current.zs)
{
  if(++SourceLoopDepth >= SourceLoops.size()) SourceLoops.emplace_back();
}

ElementSourceScope::~ElementSourceScope()
{
  SourceLoopDepth--;
  _element->ElementSource = _elementSource;
  Current.ElementSource = _currentElementSource;
  Current.SourceIntegrationSupportIndex = _supportIndex;
  Current.us = _us;
  Current.vs = _vs;
  Current.ws = _ws;
  Current.xs = _xs;
  Current.ys = _ys;
  Current.zs = _zs;
}

void Get_InitElementSource(struct Element *Element, int InIndex)
{
  SourceLoop &L = SourceLoops[SourceLoopDepth];
  Element->ElementSource = &L.Element;
  // (the coordinates of the nodes are read again: the mesh may have moved)
  L.Element.NodesCoordinatesFor = -1;

  L.Positions = nullptr;
  L.i = 0;

  if(InIndex < 0) {
    Message::Error("Missing support (Region Group) in Integral Quantity");
    return;
  }
  Current.SourceIntegrationSupportIndex = InIndex;

  struct GeoData *G = Current.GeoData;
  const int n = Geo_GetNbrGeoElements();
  ElementsOfSupport &E = ElementsOfSupports[std::make_pair(G, InIndex)];
  if(E.GeometryVersion != G->GeometryVersion || E.NbrElements != n) {
    List_T *Regions_L =
      ((struct Group *)List_Pointer(Problem_S.Group, InIndex))->InitialList;
    E.Positions.clear();
    for(int i = 0; i < n; i++) {
      int Region = Geo_GetGeoElement(i)->Region;
      if(List_Search(Regions_L, &Region, fcmp_int)) E.Positions.push_back(i);
    }
    E.GeometryVersion = G->GeometryVersion;
    E.NbrElements = n;
  }
  L.Positions = &E.Positions;
}

int Get_NextElementSource(struct Element *ElementSource)
{
  SourceLoop &L = SourceLoops[SourceLoopDepth];
  if(!L.Positions || L.i >= L.Positions->size()) return 0;
  ElementSource->GeoElement = Geo_GetGeoElement((*L.Positions)[L.i++]);
  ElementSource->Region = ElementSource->GeoElement->Region;
  ElementSource->Num = ElementSource->GeoElement->Num;
  ElementSource->Type = ElementSource->GeoElement->Type;
  return 1;
}

// The position of the current element of the source among the elements of the
// support (0 for the first one), and their number
int Get_ElementSourcePosition()
{
  return (int)SourceLoops[SourceLoopDepth].i - 1;
}

int Get_NbrElementSource()
{
  const SourceLoop &L = SourceLoops[SourceLoopDepth];
  return L.Positions ? (int)L.Positions->size() : 0;
}

// Get_ElementTrace

static int i_ElementTrace = -1;

int Get_InitElementTrace(struct Element *Element, int InIndex)
{
  struct Group *Group_P;
  struct TwoNum *Pair_P;

  for(std::size_t i = 0; i < Element->ElementTraceCandidates.size(); i++) {
    Free(Element->ElementTraceCandidates[i]);
  }
  Element->ElementTraceCandidates.clear();
  Element->ElementTrace = nullptr;

  Group_P = (struct Group *)List_Pointer(Problem_S.Group, InIndex);

  if(Group_P->Type == ELEMENTLIST &&
     Group_P->SuppListType == SUPPLIST_CONNECTEDTO) {
    if(!Group_P->ExtendedList) Generate_ExtendedGroup(Group_P);
    // (the list has the number of each element and the index of the element
    // it is connected to)
    long long Num_Element = Element->Num;
    if((Pair_P = (struct TwoNum *)List_PQuery(Group_P->ExtendedList,
                                              &Num_Element, fcmp_longlong))) {
      Element->ElementTraceCandidates.resize(1);
      Element->ElementTraceCandidates[0] =
        (struct Element *)Malloc(sizeof(struct Element));
      // (nothing cached from a previous element in the same memory)
      Get_InitDofOfElement(Element->ElementTraceCandidates[0]);
      Element->ElementTraceCandidates[0]->GeoElement =
        Geo_GetGeoElement((int)Pair_P->Num2);
    }
  }
  else {
    // always generate elements (even if the group is simply a region), so that
    // we don't have to define Trace explicitly on "ElementsOf"
    if(!Group_P->ExtendedList) {
      Generate_Elements(Group_P->InitialList, SUPPLIST_NONE, nullptr,
                        SUPPLIST_NONE, nullptr, &Group_P->ExtendedList);
    }
    if(!Group_P->ElementRTree) {
      // TODO: make this tolerance a parameter
      double tol = Current.GeoData->CharacteristicLength * 1.e-8;
      Group_P->ElementRTree = new GeoElementRTree(tol);
      for(int i = 0; i < List_Nbr(Group_P->ExtendedList); i++) {
        long long num;
        List_Read(Group_P->ExtendedList, i, &num);
        Group_P->ElementRTree->insert(Geo_GetGeoElementOfNum(num));
      }
    }
    std::vector<struct Geo_Element *> matches;
    if(Group_P->ElementRTree->find(Element->GeoElement, matches)) {
      Element->ElementTraceCandidates.resize(matches.size());
      for(std::size_t i = 0; i < matches.size(); i++) {
        Element->ElementTraceCandidates[i] =
          (struct Element *)Malloc(sizeof(struct Element));
        Get_InitDofOfElement(Element->ElementTraceCandidates[i]);
        Element->ElementTraceCandidates[i]->GeoElement = matches[i];
      }
    }
  }

  if(Element->ElementTraceCandidates.empty()) {
    Message::Error("Found no candidate elements for Trace calculation");
    return 0;
  }

  for(std::size_t i = 0; i < Element->ElementTraceCandidates.size(); i++) {
    Element->ElementTraceCandidates[i]->Region =
      Element->ElementTraceCandidates[i]->GeoElement->Region;
    Element->ElementTraceCandidates[i]->Num =
      Element->ElementTraceCandidates[i]->GeoElement->Num;
    Element->ElementTraceCandidates[i]->Type =
      Element->ElementTraceCandidates[i]->GeoElement->Type;
    Get_NodesCoordinatesOfElement(Element->ElementTraceCandidates[i]);
  }

  i_ElementTrace = 0;
  Element->ElementTrace = Element->ElementTraceCandidates[i_ElementTrace];
  Message::Debug("First element trace: %lld -> %lld", Element->Num,
                 Element->ElementTrace->Num);
  return 1;
}

int Get_NextElementTrace(Element *Element)
{
  if(!Element->ElementTrace || Element->ElementTraceCandidates.size() < 2)
    return 0;
  i_ElementTrace++;
  if(i_ElementTrace >= (int)Element->ElementTraceCandidates.size()) return 0;
  Element->ElementTrace = Element->ElementTraceCandidates[i_ElementTrace];
  Message::Debug("Next element trace: %lld -> %lld", Element->Num,
                 Element->ElementTrace->Num);
  return 1;
}

// Forgets the search trees of the elements of the groups used by Trace, to be
// called when nodes have moved: they are built again when they are needed
void Free_ElementTraceSearch()
{
  for(int i = 0; i < List_Nbr(Problem_S.Group); i++) {
    struct Group *Group_P = (struct Group *)List_Pointer(Problem_S.Group, i);
    delete Group_P->ElementRTree;
    Group_P->ElementRTree = NULL;
  }
}
