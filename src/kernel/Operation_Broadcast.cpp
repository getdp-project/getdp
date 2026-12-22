// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include <algorithm>
#include <map>
#include <set>
#include <vector>
#include <string>
#include <sstream>
#include <cstring>
#include <stdio.h>
#include "GetDPConfig.h"
#include "ProData.h"
#include "SolvingOperations.h"
#include "Cal_Quantity.h"
#include "Cal_Value.h"
#include "Pos_Format.h"
#include "Message.h"

#if defined(HAVE_GMSH)
#include <gmsh.h>
#endif

// The operations that send the run-time variables ($a = ...) and the fields
// (Gmsh views) of a rank to other ranks. All the ranks call them: the data go
// through Message::Gather (from all the ranks to all the ranks) or
// Message::Exchange (from each rank to each rank), which also work without MPI.

#define STRING_SIZE 256

// A run-time variable, as it is sent
struct Variable {
  char name[STRING_SIZE];
  struct Value value;
};

// The run-time variables of the rank that are named in a list (name, or
// name_id for each id of a list of ids), or all of them if there is no name
// and allIfNone
static std::vector<Variable> _getVariables(const char *operation,
                                           List_T *Names,
                                           const std::vector<std::string> &ids,
                                           bool allIfNone = false)
{
  std::map<std::string, struct Value> &values = Get_AllValueSaved();
  std::vector<std::string> names;
  for(int i = 0; i < List_Nbr(Names); i++) {
    char *s;
    List_Read(Names, i, &s);
    if(ids.empty())
      names.push_back(s);
    else
      for(std::size_t j = 0; j < ids.size(); j++)
        names.push_back(std::string(s) + "_" + ids[j]);
  }
  if(!List_Nbr(Names) && allIfNone)
    for(std::map<std::string, struct Value>::iterator it = values.begin();
        it != values.end(); it++)
      names.push_back(it->first);

  std::vector<Variable> variables;
  for(std::size_t i = 0; i < names.size(); i++) {
    std::map<std::string, struct Value>::iterator it = values.find(names[i]);
    if(it == values.end()) {
      Message::Warning("%s: Unknown variable %s", operation, names[i].c_str());
      continue;
    }
    Variable v;
    strncpy(v.name, names[i].c_str(), STRING_SIZE - 1);
    v.name[STRING_SIZE - 1] = '\0';
    v.value = it->second;
    variables.push_back(v);
  }
  return variables;
}

// The ids of a list, as they are appended to the names
static std::vector<std::string> _getIds(List_T *Ids)
{
  std::vector<std::string> ids;
  for(int j = 0; j < List_Nbr(Ids); j++) {
    double id;
    List_Read(Ids, j, &id);
    char tmp[STRING_SIZE];
    snprintf(tmp, sizeof(tmp), "%g", id);
    ids.push_back(tmp);
  }
  return ids;
}

static void _setVariable(const Variable &v)
{
  Get_AllValueSaved()[v.name] = v.value;
}

// The given rank, if it exists
static bool _checkRank(const char *operation, int rank, int smallest)
{
  if(rank >= smallest && rank < Message::GetCommSize()) return true;
  Message::Warning("%s: rank %d does not exist => %s is aborted", operation,
                   rank, operation);
  return false;
}

// With rank-local Dofs a run-time variable that is set during the assembly
// (e.g. for each element, with SetVariable) only exists on the rank that
// assembles the element. Before a Print that the first rank does alone, on
// the whole mesh, it gets the variables of the other ranks that it has not set
// itself (those it does not have, and those it got here before, which may have
// changed).
void Operation_GatherVariablesOnFirstRank()
{
  static std::set<std::string> received;
  std::vector<Variable> variables;
  if(Message::GetCommRank())
    variables = _getVariables("Print", NULL, std::vector<std::string>(), true);
  Message::Gather(variables, false);
  if(Message::GetCommRank()) return;
  std::map<std::string, struct Value> &values = Get_AllValueSaved();
  for(std::size_t i = 0; i < variables.size(); i++) {
    const std::string name(variables[i].name);
    if(values.count(name) && !received.count(name)) continue;
    received.insert(name);
    values[name] = variables[i].value;
  }
}

// CheckVariables[names]{ids}{from}: prints the variables of the rank from (of
// all the ranks if -1), rank by rank
int Operation_CheckVariables(struct Resolution *Resolution_P,
                             struct Operation *Operation_P,
                             struct DofData *DofData_P0,
                             struct GeoData *GeoData_P0)
{
  const int from = Operation_P->Case.CheckVariables.from;
  std::vector<Variable> mine = _getVariables(
    "CheckVariables", Operation_P->Case.CheckVariables.Names,
    _getIds(Operation_P->Case.CheckVariables.id), true);
  for(int rank = 0; rank < Message::GetCommSize(); rank++) {
    if(rank == Message::GetCommRank() && (from == -1 || rank == from)) {
      for(std::size_t i = 0; i < mine.size(); i++)
        printf("On rank %d: %s = %s\n", rank, mine[i].name,
               Print_Value_ToString(&mine[i].value).c_str());
      fflush(stdout);
    }
    Message::Barrier();
  }
  return 0;
}

// BroadcastVariables[names]{ids}{from}: all the ranks get the variables (those
// named: name, or name_id for each id; or all of them) of the rank from, or of
// all the ranks if -1 (the value of the first rank that has a variable is then
// kept)
int Operation_BroadcastVariables(struct Resolution *Resolution_P,
                                 struct Operation *Operation_P,
                                 struct DofData *DofData_P0,
                                 struct GeoData *GeoData_P0)
{
  const int from = Operation_P->Case.BroadcastVariables.from;
  Message::Info("BroadcastVariables: rank %d (size %d)", Message::GetCommRank(),
                Message::GetCommSize());
  if(!_checkRank("BroadcastVariables", from, -1)) return 0;

  std::vector<Variable> variables;
  if(from == -1 || from == Message::GetCommRank())
    variables =
      _getVariables("BroadcastVariables",
                    Operation_P->Case.BroadcastVariables.Names,
                    _getIds(Operation_P->Case.BroadcastVariables.id), true);
  Message::Gather(variables, true);
  for(std::size_t i = variables.size(); i > 0; i--)
    _setVariable(variables[i - 1]);
  return 0;
}

// GatherVariables[names]{ids}{to}: the rank to (all the ranks if -1) gets the
// variables named (name, or name_id for each id) of all the ranks (the value
// of the last rank that has a variable is kept)
int Operation_GatherVariables(struct Resolution *Resolution_P,
                              struct Operation *Operation_P,
                              struct DofData *DofData_P0,
                              struct GeoData *GeoData_P0)
{
  const int to = Operation_P->Case.GatherVariables.to;
  Message::Info("GatherVariables: rank %d (size %d)", Message::GetCommRank(),
                Message::GetCommSize());
  if(!_checkRank("GatherVariables", to, -1)) return 0;

  std::vector<Variable> variables =
    _getVariables("GatherVariables", Operation_P->Case.GatherVariables.Names,
                  _getIds(Operation_P->Case.GatherVariables.id));
  if(variables.empty())
    Message::Warning(
      "GatherVariables: No known variable given to gather for rank %d",
      Message::GetCommRank());
  if(to == -1)
    Message::Gather(variables, true);
  else {
    std::vector<std::vector<Variable> > send(Message::GetCommSize()), recv;
    send[to] = variables;
    Message::Exchange(send, recv);
    variables.clear();
    for(std::size_t r = 0; r < recv.size(); r++)
      variables.insert(variables.end(), recv[r].begin(), recv[r].end());
  }
  for(std::size_t i = 0; i < variables.size(); i++) _setVariable(variables[i]);
  return 0;
}

// ScatterVariables[names]{ids}{from}: each rank gets from the rank from the
// variables name_id, for each of the ids that the rank gives
int Operation_ScatterVariables(struct Resolution *Resolution_P,
                               struct Operation *Operation_P,
                               struct DofData *DofData_P0,
                               struct GeoData *GeoData_P0)
{
  const int from = Operation_P->Case.ScatterVariables.from;
  const int np = Message::GetCommSize();
  Message::Info("ScatterVariables: rank %d (size %d)", Message::GetCommRank(),
                np);
  if(!_checkRank("ScatterVariables", from, 0)) return 0;

  // the ids of each rank, for the rank that scatters
  std::vector<std::vector<int> > sendIds(np), recvIds;
  for(int j = 0; j < List_Nbr(Operation_P->Case.ScatterVariables.id); j++) {
    double id;
    List_Read(Operation_P->Case.ScatterVariables.id, j, &id);
    sendIds[from].push_back((int)id);
  }
  Message::Exchange(sendIds, recvIds);

  std::vector<std::vector<Variable> > send(np), recv;
  if(Message::GetCommRank() == from) {
    for(int r = 0; r < np; r++) {
      std::vector<std::string> ids;
      for(std::size_t j = 0; j < recvIds[r].size(); j++)
        ids.push_back(std::to_string(recvIds[r][j]));
      if(ids.size())
        send[r] = _getVariables("ScatterVariables",
                                Operation_P->Case.ScatterVariables.Names, ids);
    }
  }
  Message::Exchange(send, recv);
  for(std::size_t i = 0; i < recv[from].size(); i++)
    _setVariable(recv[from][i]);
  return 0;
}

// BroadcastFields[tags] outside IterativeLinearSolver (see
// Operation_BroadcastFields): each rank sends the views that it has, all of
// them or those of the list, to all the ranks
int Operation_BroadcastFieldsGeneric(struct Resolution *Resolution_P,
                                     struct Operation *Operation_P,
                                     struct DofData *DofData_P0,
                                     struct GeoData *GeoData_P0)
{
  const int commrank = Message::GetCommRank();
  if(Message::GetCommSize() == 1) {
    Message::Info("Nothing to broacast: communicator size is 1");
    return 0;
  }

#if !defined(HAVE_GMSH)
  Message::Error(
    "GetDP must be compiled with Gmsh support for BroadcastFields");
#else
  std::vector<int> tags, all;
  gmsh::view::getTags(all);
  for(int i = 0; i < List_Nbr(Operation_P->Case.BroadcastFields.ViewTags);
      i++) {
    double j;
    List_Read(Operation_P->Case.BroadcastFields.ViewTags, i, &j);
    if(std::find(all.begin(), all.end(), (int)j) != all.end())
      tags.push_back((int)j);
  }
  if(!List_Nbr(Operation_P->Case.BroadcastFields.ViewTags)) tags = all;

  Message::Info(0, "BroadcastFields: %d fields from rank %d (comm. size %d)",
                (int)tags.size(), commrank, Message::GetCommSize());

  // the views of the rank: a header (rank, tag, number of lists, and for each
  // list the two letters of its type, its number of elements and its size),
  // and the values of the lists
  std::vector<int> header;
  std::vector<double> values;
  for(std::size_t t = 0; t < tags.size(); t++) {
    std::vector<std::vector<double> > data;
    std::vector<std::string> dataTypes;
    std::vector<int> numElements;
    gmsh::view::getListData(tags[t], dataTypes, numElements, data);
    header.push_back(commrank);
    header.push_back(tags[t]);
    header.push_back((int)dataTypes.size());
    for(std::size_t i = 0; i < dataTypes.size(); i++) {
      header.push_back(dataTypes[i][0]);
      header.push_back(dataTypes[i][1]);
      header.push_back(numElements[i]);
      header.push_back((int)data[i].size());
      values.insert(values.end(), data[i].begin(), data[i].end());
    }
  }
  Message::Gather(header, true);
  Message::Gather(values, true);

  // the views of the other ranks. A view replaces the one that the rank has
  // under the same tag (the last sender wins), unless the ranks have the parts
  // of a field on their mesh partitions under this tag (StoreInField with
  // rank-local Dofs): the parts of the other ranks are then added to that of
  // the rank, list by list (adding a list to a view replaces the one of the
  // same type), and all the ranks have the whole field
  typedef std::map<std::string, std::pair<int, std::vector<double> > > Lists;
  std::map<int, Lists> views;
  std::map<int, int> sender;
  std::vector<double>::iterator it = values.begin();
  for(std::size_t h = 0; h < header.size();) {
    const int rank = header[h++], tag = header[h++], numLists = header[h++];
    const bool merge = Format_IsFieldInParts(tag);
    const bool take = merge || rank != commrank;
    if(take) {
      if(!merge) views[tag].clear();
      views[tag]; // (a view without lists is created too)
      if(rank != commrank) sender[tag] = rank;
    }
    for(int i = 0; i < numLists; i++) {
      const char dataType[3] = {(char)header[h], (char)header[h + 1], 0};
      const int numElements = header[h + 2], numData = header[h + 3];
      h += 4;
      if(take) {
        std::pair<int, std::vector<double> > &list = views[tag][dataType];
        list.first += numElements;
        list.second.insert(list.second.end(), it, it + numData);
      }
      it += numData;
    }
  }
  for(std::map<int, Lists>::iterator v = views.begin(); v != views.end();
      v++) {
    const int tag = v->first;
    const bool merge = Format_IsFieldInParts(tag);
    Format_SetFieldInParts(tag, false);
    if(!sender.count(tag)) continue; // only this rank has it
    const bool own = std::find(all.begin(), all.end(), tag) != all.end();
    if(!merge || !own) {
      std::stringstream stream;
      stream << "copy from rank " << sender[tag] << " to on rank " << commrank;
      gmsh::view::add(stream.str(), tag);
    }
    for(Lists::iterator l = v->second.begin(); l != v->second.end(); l++)
      gmsh::view::addListData(tag, l->first, l->second.first,
                              l->second.second);
  }
#endif
  return 0;
}
