// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include <algorithm>
#include <functional>
#include <queue>
#include <string.h>
#include <vector>
#include "DofData.h"
#include "Pos_Formulation.h"
#include "Pos_Element.h"
#include "Pos_Print.h"
#include "Pos_Parallel.h"
#include "Pos_Format.h"
#include "Message.h"

#if defined(HAVE_MPI)
#include <mpi.h>
#endif

extern struct CurrentData Current;

// How the Prints are done in parallel
// ------------------------------------
//
// A Print that each rank can evaluate on its own mesh partition is a local
// Print: a Print of a local quantity (not integrated over a support), which
// needs no elements of other partitions (Skin) and stores nothing in a
// register, a variable or a mesh-based field. Then:
//
// - A mesh-based Gmsh view of a local Print is evaluated by all the ranks,
//   each one on the elements of its partition, and written by all of them in
//   the file (POS_MODE_ALL_RANKS_WRITE, with or without rank-local Dofs; see
//   Format_CanGmshParallel).
//
// With rank-local Dofs, where each rank only has the Dofs of its partition:
//
// - The Prints on a region (global quantities) and at given points (OnPoint,
//   OnLine, OnPlane, OnBox) share their work among the ranks themselves (each
//   rank evaluates at the points in its partition, see Pos_PrintOnGrid;
//   POS_MODE_DEFAULT).
//
// - A local Print on the elements that stores a list-based field
//   (StoreInField) is evaluated by each rank on its partition, and each rank
//   keeps the field of its partition (POS_MODE_BY_PARTITION): the field
//   functions (Field[], ScalarField[], ...) are evaluated by a rank at the
//   points of its elements, where it has the field, if the field and the
//   elements are on the same regions. If the Print also writes a file, the file
//   is then written as a gathered Print, without storing the fields (see
//   Pos_Formulation).
//
// - The other local Prints on the elements (or on a section of them), not
//   written in a mesh-based Gmsh view, are evaluated by all the ranks, each one
//   on its partition, and written by the first rank, which gathers the
//   evaluated elements of all the ranks and formats them in the order of their
//   numbers, as without MPI (POS_MODE_GATHERED, see EvaluatedPostElements).
//
// - The remaining Prints (that need the elements of several partitions at
//   once, store their result, or are written in a mesh-based Gmsh view other
//   than by all the ranks) are done by the first rank alone, which needs the
//   Dofs of all the ranks for that (POS_MODE_FIRST_RANK).
//
// (A SingleProcess Print is done by a single rank, with all the Dofs, see
// Treatment_PostOperation.)

static bool Pos_IsLocalPrint(struct PostSubOperation *PSO_P)
{
  const struct PostSubOperation *p = PSO_P;
  return p->Type == POP_PRINT && p->PostQuantityIndex >= 0 &&
         p->PostQuantitySupport < 0 && !p->Skin &&
         p->StoreInMeshBasedField < 0 && p->StoreInRegister < 0 &&
         !p->StoreInVariable;
}

static bool StoreFields = true;
void Pos_SetStoreFields(bool store) { StoreFields = store; }
bool Pos_GetStoreFields() { return StoreFields; }

int Pos_GetPrintMode(struct Formulation *Formulation_P,
                     struct PostSubOperation *PSO_P)
{
  const struct PostSubOperation *p = PSO_P;
  if(p->Type != POP_PRINT) return POS_MODE_DEFAULT;
  const bool local = Pos_IsLocalPrint(PSO_P);
  if(local && Formulation_P->Type == FEMEQUATION &&
     Format_CanGmshParallel(PSO_P))
    return POS_MODE_ALL_RANKS_WRITE;
  if(!Dof_UseLocalDofs()) return POS_MODE_DEFAULT;
  switch(p->SubType) {
  case PRINT_ONREGION:
  case PRINT_ONGRID_0D:
  case PRINT_ONGRID_1D:
  case PRINT_ONGRID_2D:
  case PRINT_ONGRID_3D:
  case PRINT_ONGRID_PARAM: return POS_MODE_DEFAULT;
  case PRINT_ONELEMENTSOF:
    if(local && StoreFields && p->Format == FORMAT_GMSH &&
       p->StoreInField >= 0 && !p->Smoothing && !p->Sort &&
       !Pos_StoresMinMax(PSO_P))
      return POS_MODE_BY_PARTITION;
    // fall through
  case PRINT_ONSECTION_2D:
    if(local && !(p->Format == FORMAT_GMSH && Format_GmshMeshBased(PSO_P)) &&
       (p->StoreInField < 0 || !StoreFields))
      return POS_MODE_GATHERED;
    return POS_MODE_FIRST_RANK;
  default: return POS_MODE_FIRST_RANK;
  }
}

static int CurrentPrintMode = POS_MODE_DEFAULT;
void Pos_SetCurrentPrintMode(int mode) { CurrentPrintMode = mode; }
int Pos_GetCurrentPrintMode() { return CurrentPrintMode; }

void EvaluatedPostElements::addElement(struct PostElement *PE, int num)
{
  ints.insert(ints.end(), {num, PE->Type, PE->Depth, PE->NbrNodes});
  ints.insert(ints.end(), PE->NumNodes, PE->NumNodes + PE->NbrNodes);
  for(double *c : {PE->u, PE->v, PE->w, PE->x, PE->y, PE->z})
    reals.insert(reals.end(), c, c + PE->NbrNodes);
}
void EvaluatedPostElements::addValues(struct PostElement *PE)
{
  const int nbVal = Current.NbrHar * MAX_DIM;
  for(int i = 0; i < PE->NbrNodes; i++) {
    ints.push_back(PE->Value[i].Type);
    reals.insert(reals.end(), PE->Value[i].Val, PE->Value[i].Val + nbVal);
  }
}

void EvaluatedPostElements::gatherAndFormat(
  int NbTimeStep, List_T *TimeStep_L,
  const std::function<void(struct PostElement *, int)> &value,
  const std::function<bool(struct PostElement *)> &element)
{
  const int nbVal = Current.NbrHar * MAX_DIM;
  // the sizes of an element in ints and in reals
  auto sizes = [&](const int *I) {
    std::size_t n = I[3];
    return std::make_pair(4 + n + NbTimeStep * n,
                          6 * n + NbTimeStep * n * nbVal);
  };
  // the elements of this rank (their starts in ints and reals), in the order
  // of their numbers
  std::vector<std::pair<std::size_t, std::size_t> > start;
  for(std::size_t i = 0, r = 0; i < ints.size();) {
    start.push_back({i, r});
    auto s = sizes(&ints[i]);
    i += s.first;
    r += s.second;
  }
  std::stable_sort(start.begin(), start.end(),
                   [this](const std::pair<std::size_t, std::size_t> &a,
                          const std::pair<std::size_t, std::size_t> &b) {
                     return ints[a.first] < ints[b.first];
                   });
  // the element (ints I, reals R) made and given to value and element
  auto format = [&](const int *I, const double *R) {
    const int n = I[3];
    struct PostElement *PE = Create_PostElement(NO_ELEMENT, I[1], n, I[2]);
    PE->NumElement = I[0];
    for(int i = 0; i < n; i++) PE->NumNodes[i] = I[4 + i];
    double *c[6] = {PE->u, PE->v, PE->w, PE->x, PE->y, PE->z};
    for(int j = 0; j < 6; j++) memcpy(c[j], R + j * n, n * sizeof(double));
    for(int iTime = 0; iTime < NbTimeStep; iTime++) {
      for(int i = 0; i < n; i++) {
        PE->Value[i].Type = I[4 + n + iTime * n + i];
        memcpy(PE->Value[i].Val, R + 6 * n + (iTime * n + i) * nbVal,
               nbVal * sizeof(double));
      }
      Pos_InitAllSolutions(TimeStep_L, iTime);
      value(PE, iTime);
    }
    if(!element(PE)) Destroy_PostElement(PE);
  };
  const int np = Message::GetCommSize(), rank = Message::GetCommRank();
#if defined(HAVE_MPI)
  enum { REQUEST = 7301, INTS, REALS };
  if(np > 1 && rank) {
    // send the next block of elements each time the first rank asks for
    // it, until an empty one
    const std::size_t block = std::max<std::size_t>(1 << 16, (1 << 26) / np);
    for(std::size_t k = 0;;) {
      int request;
      MPI_Recv(&request, 1, MPI_INT, 0, REQUEST, MPI_COMM_WORLD,
               MPI_STATUS_IGNORE);
      std::vector<int> bi;
      std::vector<double> br;
      while(k < start.size() &&
            bi.size() * sizeof(int) + br.size() * sizeof(double) < block) {
        const int *I = &ints[start[k].first];
        const double *R = &reals[start[k].second];
        auto s = sizes(I);
        bi.insert(bi.end(), I, I + s.first);
        br.insert(br.end(), R, R + s.second);
        k++;
      }
      MPI_Send(bi.data(), (int)bi.size(), MPI_INT, 0, INTS, MPI_COMM_WORLD);
      MPI_Send(br.data(), (int)br.size(), MPI_DOUBLE, 0, REALS, MPI_COMM_WORLD);
      if(bi.empty()) return;
    }
  }
#endif
  if(rank) return;
  // the next element of each rank: its ints and reals, and where it is in
  // the elements of this rank or in the block received from another
  struct Next {
    std::vector<int> I;
    std::vector<double> R;
    std::size_t i = 0, r = 0;
  };
  std::vector<Next> next(np);
  std::size_t k0 = 0; // (in start, for this rank)
  auto current = [&](int q) {
    if(!q)
      return std::make_pair(&ints[start[k0].first], &reals[start[k0].second]);
    return std::make_pair(&next[q].I[next[q].i], &next[q].R[next[q].r]);
  };
  // whether rank q has another element (the next block is asked for if
  // needed)
  auto more = [&](int q) -> bool {
    if(!q) return k0 < start.size();
    Next &x = next[q];
    if(x.i < x.I.size()) return true;
#if defined(HAVE_MPI)
    int request = 1, n;
    MPI_Status status;
    MPI_Send(&request, 1, MPI_INT, q, REQUEST, MPI_COMM_WORLD);
    MPI_Probe(q, INTS, MPI_COMM_WORLD, &status);
    MPI_Get_count(&status, MPI_INT, &n);
    x.I.resize(n);
    MPI_Recv(x.I.data(), n, MPI_INT, q, INTS, MPI_COMM_WORLD,
             MPI_STATUS_IGNORE);
    MPI_Probe(q, REALS, MPI_COMM_WORLD, &status);
    MPI_Get_count(&status, MPI_DOUBLE, &n);
    x.R.resize(n);
    MPI_Recv(x.R.data(), n, MPI_DOUBLE, q, REALS, MPI_COMM_WORLD,
             MPI_STATUS_IGNORE);
    x.i = x.r = 0;
    return !x.I.empty();
#else
    return false;
#endif
  };
  // merge: the smallest number first, of the first rank if several
  typedef std::pair<int, int> NumberRank;
  std::priority_queue<NumberRank, std::vector<NumberRank>,
                      std::greater<NumberRank> >
    queue;
  for(int q = 0; q < np; q++)
    if(more(q)) queue.push({current(q).first[0], q});
  while(!queue.empty()) {
    const int q = queue.top().second;
    queue.pop();
    auto c = current(q);
    format(c.first, c.second);
    if(!q)
      k0++;
    else {
      auto s = sizes(c.first);
      next[q].i += s.first;
      next[q].r += s.second;
    }
    if(more(q)) queue.push({current(q).first[0], q});
  }
}

// The Prints evaluated by all the ranks and written later (POS_EVALUATE), with
// what each rank has evaluated, in the order of the post-operation
static int GatherPhase = POS_EVALUATE_AND_WRITE;
static std::vector<std::pair<struct PostSubOperation *, EvaluatedPostElements> >
  EvaluatedLater;

void Pos_SetGatherPhase(int phase) { GatherPhase = phase; }
int Pos_GetGatherPhase() { return GatherPhase; }

void Pos_KeepEvaluated(struct PostSubOperation *PSO_P,
                       EvaluatedPostElements &evaluated)
{ EvaluatedLater.push_back({PSO_P, std::move(evaluated)}); }

EvaluatedPostElements Pos_TakeEvaluated(struct PostSubOperation *PSO_P)
{
  EvaluatedPostElements evaluated;
  for(auto it = EvaluatedLater.begin(); it != EvaluatedLater.end(); it++) {
    if(it->first != PSO_P) continue;
    evaluated = std::move(it->second);
    EvaluatedLater.erase(it);
    break;
  }
  return evaluated;
}

// A gathered Print is written later if it writes to a file of its own and
// stores nothing (the minimum and maximum are found when it is written)
bool Pos_IsWrittenLater(struct Formulation *Formulation_P,
                        struct PostSubOperation *PSO_P)
{
  const struct PostSubOperation *p = PSO_P;
  return Pos_GetPrintMode(Formulation_P, PSO_P) == POS_MODE_GATHERED &&
         p->FileOut && !p->CatFile && !Pos_StoresMinMax(PSO_P);
}

// The Prints to be written later must be written before an operation that is
// not a Print (which could use their files), a Print that stores something
// (which their formatting could use), or a Print to the terminal or to one of
// their files
bool Pos_MustWriteBefore(struct PostSubOperation *PSO_P,
                         const std::vector<struct PostSubOperation *> &later)
{
  const struct PostSubOperation *p = PSO_P;
  if(later.empty()) return false;
  if(p->Type != POP_PRINT || !p->FileOut || p->CatFile ||
     p->StoreInRegister >= 0 || p->StoreInVariable || p->StoreInField >= 0 ||
     p->StoreInMeshBasedField >= 0 || Pos_StoresMinMax(PSO_P))
    return true;
  for(auto q : later)
    if(!strcmp(q->FileOut, p->FileOut)) return true;
  return false;
}
