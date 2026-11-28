// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#ifndef POS_PARALLEL_H
#define POS_PARALLEL_H

#include <vector>
#include <functional>
#include "ProData.h"
#include "ListUtils.h"

// How a Print is done in parallel: one mode, decided for each Print by
// Pos_GetPrintMode (see Pos_Parallel.cpp)
enum {
  // as without MPI: by each rank, with all the Dofs (no rank-local Dofs), or a
  // Print that shares its work among the ranks itself (OnRegion, OnPoint,
  // OnLine, OnPlane, OnBox)
  POS_MODE_DEFAULT,
  // a mesh-based Gmsh view, evaluated by all the ranks on their mesh
  // partitions and written by all of them in the file
  POS_MODE_ALL_RANKS_WRITE,
  // evaluated by all the ranks on their mesh partitions, gathered and written
  // by the first rank
  POS_MODE_GATHERED,
  // a field (StoreInField) evaluated and stored by each rank for its mesh
  // partition
  POS_MODE_BY_PARTITION,
  // done by the first rank alone, with the Dofs of all the ranks
  POS_MODE_FIRST_RANK
};
int Pos_GetPrintMode(struct Formulation *Formulation_P,
                     struct PostSubOperation *PostSubOperation_P);

// The mode of the Print that is being done (set by Pos_Formulation)
void Pos_SetCurrentPrintMode(int mode);
int Pos_GetCurrentPrintMode();

// While the file of a Print that stores a field by partition is written, the
// fields are not stored (see Pos_Formulation)
void Pos_SetStoreFields(bool store);
bool Pos_GetStoreFields();

// The phases of a gathered Print: evaluated and written at once, or evaluated
// by all the ranks and written later, when the post-operation reaches a point
// where the files must be complete (see Treatment_PostOperation)
enum { POS_EVALUATE_AND_WRITE, POS_EVALUATE, POS_WRITE };
void Pos_SetGatherPhase(int phase);
int Pos_GetGatherPhase();
bool Pos_IsWrittenLater(struct Formulation *Formulation_P,
                        struct PostSubOperation *PostSubOperation_P);
bool Pos_MustWriteBefore(struct PostSubOperation *PostSubOperation_P,
                         const std::vector<struct PostSubOperation *> &later);

// The post elements that a rank has evaluated, with their values at each time
// step: for each one, its number, type, depth, number of nodes and node
// numbers, then the type of its values at each node and time step (in ints),
// and its coordinates (u, v, w, x, y, z) and values (in reals)
struct EvaluatedPostElements {
  std::vector<int> ints;
  std::vector<double> reals;
  void addElement(struct PostElement *PE, int num);
  void addValues(struct PostElement *PE);
  // the first rank calls value(PE, iTime) for the elements of all the ranks,
  // in the order of their numbers (each one was evaluated by a single rank, in
  // the order of the Print without MPI), at each time step, and then
  // element(PE), which returns whether it keeps PE. The first rank merges the
  // elements of the ranks, each of which sends them in the order of their
  // numbers, by blocks, when the first rank asks for the next one: it thus
  // holds at most a block of each rank (64 MB in all, and at least 64 KB per
  // rank), and not all the elements.
  void
  gatherAndFormat(int NbTimeStep, List_T *TimeStep_L,
                  const std::function<void(struct PostElement *, int)> &value,
                  const std::function<bool(struct PostElement *)> &element);
};

// The elements evaluated by a Print written later, kept until it is written
void Pos_KeepEvaluated(struct PostSubOperation *PSO_P,
                       EvaluatedPostElements &evaluated);
EvaluatedPostElements Pos_TakeEvaluated(struct PostSubOperation *PSO_P);

#endif
