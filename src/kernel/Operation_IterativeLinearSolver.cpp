// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.
//
// Contributed by Bertrand Thierry

#include <string.h>
#include <set>
#include <string>
#include <map>
#include <vector>
#include <algorithm>
#include "GetDPConfig.h"
#include "ProData.h"
#include "SolvingOperations.h"
#include "Message.h"
#include "LinAlg.h"

#if defined(HAVE_PETSC) && defined(HAVE_GMSH)

#include "petscksp.h"
#include <gmsh/PView.h>
#include <gmsh/PViewData.h>

// The fields (Gmsh views) that make the unknown of the solver: those of the
// rank, or those of all the ranks (ordered by rank)
class ILSField {
public:
  // number of fields
  PetscInt nb_field;
  // total number of values of the fields (the size of the linear system)
  PetscInt n_elem;
  // tag of the view of each field
  std::vector<PetscInt> GmshTag;
  // rank that owns each field
  std::vector<PetscInt> rank;
  // number of values of each field
  std::vector<PetscInt> size;

  // The exchange of the fields with the neighbours only (if all the ranks
  // gave the fields that theirs are exchanged with):
  static bool areNeighbor;
  // the numbers and the sizes of the lists of the views of the rank
  std::vector<std::vector<int> > myN, mySizeV;
  // the tags of the views to receive, with the numbers and sizes of their
  // lists
  std::vector<PetscInt> FieldToReceive;
  std::vector<std::vector<int> > theirN, theirSizeV;
  // the ranks that each field of the rank is sent to
  std::vector<std::vector<PetscInt> > RankToSend;

  int GetRankFromGmshTag(int gTag) const
  {
    for(int j = 0; j < nb_field; j++)
      if(GmshTag[j] == gTag) return rank[j];
    return -1; // error
  }
};

bool ILSField::areNeighbor = false;

// pointers to MyField and AllField, valid while Operation_LinearIterativeSolver
// is running; This is used by Operation_BroadcastFields to explicitely
// braodcast the fields in the middle of an ILSMatVec call.
static ILSField *MyStaticField = 0, *AllStaticField = 0;

// Context of the matrix-free operator and preconditioner
typedef struct {
  const char *LinearSystemType;
  ILSField *MyField;
  ILSField *AllField;
  struct Resolution *Resolution_P;
  struct Operation *Operation_P;
  struct DofData *DofData_P0;
  struct GeoData *GeoData_P0;
} ILSMat;

static PView *GetViewByTag(int tag)
{
  PView *view = PView::getViewByTag(tag);
  if(!view) Message::Error("View %d does not exist", tag);
  return view;
}

template <class T> static bool _has(const std::vector<T> &v, int i)
{
  return std::find(v.begin(), v.end(), (T)i) != v.end();
}

static void InitData(ILSField *MyField, ILSField *AllField,
                     struct Operation *Operation_P)
{
  int mpi_comm_size = Message::GetCommSize();
  int mpi_comm_rank = Message::GetCommRank();

  // the fields of the rank: tags and sizes
  List_T *tags = Operation_P->Case.IterativeLinearSolver.MyFieldTag;
  MyField->nb_field = List_Nbr(tags);
  MyField->GmshTag.resize(MyField->nb_field);
  MyField->rank.assign(MyField->nb_field, mpi_comm_rank);
  MyField->size.resize(MyField->nb_field);
  MyField->n_elem = 0;
  for(int iField = 0; iField < MyField->nb_field; iField++) {
    double d;
    List_Read(tags, iField, &d);
    MyField->GmshTag[iField] = (int)d;
    std::vector<std::vector<double> > values;
    GetViewByTag(MyField->GmshTag[iField])->getData()->toVector(values);
    MyField->size[iField] = values[0].size();
    MyField->n_elem += MyField->size[iField];
  }

  // the fields of all the ranks, ordered by rank (the counts of MPI_Allgatherv
  // are int, the fields PetscInt)
  int nb_field_loc = MyField->nb_field;
  std::vector<int> counts(mpi_comm_size), displs(mpi_comm_size, 0);
  MPI_Allgather(&nb_field_loc, 1, MPI_INT, &counts[0], 1, MPI_INT,
                PETSC_COMM_WORLD);
  AllField->nb_field = 0;
  for(int irank = 0; irank < mpi_comm_size; irank++) {
    displs[irank] = AllField->nb_field;
    AllField->nb_field += counts[irank];
  }
  AllField->GmshTag.resize(AllField->nb_field);
  AllField->rank.resize(AllField->nb_field);
  AllField->size.resize(AllField->nb_field);
  MPI_Allgatherv(MyField->GmshTag.data(), nb_field_loc, MPIU_INT,
                 AllField->GmshTag.data(), &counts[0], &displs[0], MPIU_INT,
                 PETSC_COMM_WORLD);
  MPI_Allgatherv(MyField->rank.data(), nb_field_loc, MPIU_INT,
                 AllField->rank.data(), &counts[0], &displs[0], MPIU_INT,
                 PETSC_COMM_WORLD);
  MPI_Allgatherv(MyField->size.data(), nb_field_loc, MPIU_INT,
                 AllField->size.data(), &counts[0], &displs[0], MPIU_INT,
                 PETSC_COMM_WORLD);
  MPI_Allreduce(&MyField->n_elem, &AllField->n_elem, 1, MPIU_INT, MPI_SUM,
                PETSC_COMM_WORLD);

  // The neighbours of the fields of the rank, for the exchange. A list of
  // lists given as one list:
  //   NeighborFieldTag = {n_0, n_0 tags, n_1, n_1 tags, ...}
  // For example, with
  //   MyFieldTag = {0, 7}
  //   NeighborFieldTag = {2, 5, 1, 3, 2, 4, 6}
  // the field 0 has 2 neighbours (the fields 5 and 1) and the field 7 has 3
  // (the fields 2, 4 and 6). The fields are only exchanged between neighbours
  // if all the ranks that have fields give neighbours.
  List_T *neighbors = Operation_P->Case.IterativeLinearSolver.NeighborFieldTag;
  int given = (List_Nbr(neighbors) > 0 || !MyField->nb_field), all = 0;
  MPI_Allreduce(&given, &all, 1, MPI_INT, MPI_LAND, PETSC_COMM_WORLD);
  ILSField::areNeighbor = (mpi_comm_size > 1 && all);

  if(ILSField::areNeighbor) {
    // the fields to receive (those of the neighbours that are not mine) and,
    // for each field, the ranks that need it
    MyField->FieldToReceive.clear();
    MyField->RankToSend.assign(MyField->nb_field, std::vector<PetscInt>());
    int pos = 0;
    for(int ifield = 0; ifield < MyField->nb_field; ifield++) {
      double d;
      List_Read(neighbors, pos++, &d);
      int n_neigh = (int)d;
      for(int j = 0; j < n_neigh; j++) {
        List_Read(neighbors, pos++, &d);
        int tag = (int)d;
        if(!_has(MyField->GmshTag, tag) && !_has(MyField->FieldToReceive, tag))
          MyField->FieldToReceive.push_back(tag);
        int r = AllField->GetRankFromGmshTag(tag);
        if(r != mpi_comm_rank && !_has(MyField->RankToSend[ifield], r))
          MyField->RankToSend[ifield].push_back(r);
      }
    }

    // the numbers and the sizes of the lists of the views are exchanged once
    MyField->myN.resize(MyField->nb_field);
    MyField->mySizeV.resize(MyField->nb_field);
    std::vector<MPI_Request> requests;
    for(int mfield = 0; mfield < MyField->nb_field; mfield++) {
      std::vector<std::vector<double> *> V(24);
      MyField->myN[mfield].resize(24);
      MyField->mySizeV[mfield].resize(24);
      int GmshTag = MyField->GmshTag[mfield];
      GetViewByTag(GmshTag)->getData()->getListPointers(
        &MyField->myN[mfield][0], &V[0]);
      for(int j = 0; j < 24; j++) MyField->mySizeV[mfield][j] = V[j]->size();
      for(std::size_t j = 0; j < MyField->RankToSend[mfield].size(); j++) {
        MPI_Request sendN, sendSizeV;
        MPI_Isend(&MyField->myN[mfield][0], 24, MPI_INT,
                  MyField->RankToSend[mfield][j], 10 * GmshTag + 1,
                  PETSC_COMM_WORLD, &sendN);
        MPI_Isend(&MyField->mySizeV[mfield][0], 24, MPI_INT,
                  MyField->RankToSend[mfield][j], 10 * GmshTag + 2,
                  PETSC_COMM_WORLD, &sendSizeV);
        requests.push_back(sendN);
        requests.push_back(sendSizeV);
      }
    }
    std::size_t nb_recv = MyField->FieldToReceive.size();
    MyField->theirN.assign(nb_recv, std::vector<int>(24));
    MyField->theirSizeV.assign(nb_recv, std::vector<int>(24));
    for(std::size_t ifield = 0; ifield < nb_recv; ifield++) {
      MPI_Request recvN, recvSizeV;
      int GmshTag = MyField->FieldToReceive[ifield];
      int sender = AllField->GetRankFromGmshTag(GmshTag);
      MPI_Irecv(&MyField->theirN[ifield][0], 24, MPI_INT, sender,
                10 * GmshTag + 1, PETSC_COMM_WORLD, &recvN);
      MPI_Irecv(&MyField->theirSizeV[ifield][0], 24, MPI_INT, sender,
                10 * GmshTag + 2, PETSC_COMM_WORLD, &recvSizeV);
      requests.push_back(recvN);
      requests.push_back(recvSizeV);
    }
    MPI_Waitall(requests.size(), requests.data(), MPI_STATUSES_IGNORE);
  }

  // keep track of fields for external use
  MyStaticField = MyField;
  AllStaticField = AllField;
}

// Sends the views of the fields to the ranks that need them: to all of them,
// or to the neighbours only (but for the fields to skip)
static void PViewBCast(const ILSField &MyField, const ILSField &AllField,
                       const std::set<int> &fieldsToSkip = std::set<int>())
{
  if(Message::GetCommSize() == 1) // serial: all views are available to everyone
    return;

  if(!ILSField::areNeighbor) {
    // each view is broadcast by its rank: the numbers and the sizes of its
    // lists, then the lists
    for(int iField = 0; iField < AllField.nb_field; iField++) {
      int GmshTag = AllField.GmshTag[iField];
      int root = AllField.rank[iField];
      bool mine = (Message::GetCommRank() == root);
      std::vector<std::vector<double> *> V(24);
      std::vector<int> sizes(48);
      std::vector<double> data;
      if(mine) {
        GetViewByTag(GmshTag)->getData()->getListPointers(&sizes[0], &V[0]);
        for(int j = 0; j < 24; j++) {
          sizes[24 + j] = V[j]->size();
          data.insert(data.end(), V[j]->begin(), V[j]->end());
        }
      }
      MPI_Bcast(&sizes[0], 48, MPI_INT, root, PETSC_COMM_WORLD);
      int total = 0;
      for(int j = 0; j < 24; j++) total += sizes[24 + j];
      data.resize(total);
      if(total)
        MPI_Bcast(data.data(), total, MPI_DOUBLE, root, PETSC_COMM_WORLD);
      if(!mine) {
        std::vector<std::vector<double> > lists(24);
        std::vector<double>::iterator it = data.begin();
        for(int j = 0; j < 24; j++) {
          lists[j].assign(it, it + sizes[24 + j]);
          it += sizes[24 + j];
          V[j] = &lists[j];
        }
        PView *view = new PView(GmshTag);
        view->getData()->importLists(&sizes[0], &V[0]);
      }
    }
  }
  else {
    // asynchronous exchange with the neighbours. A rank does not know which
    // fields its neighbours send: BroadcastFields can be called by one rank
    // at a time (e.g. in the sweeps of GetDDM, under SetCommSelf), with fields
    // to skip that differ from one side to the other. Each rank thus first
    // tells each neighbour the tags of the fields that it sends (all of them
    // but those to skip), and receives exactly the fields that its neighbours
    // announce: the fields to skip only limit what a rank sends, and the
    // exchange completes when the neighbours have called BroadcastFields as
    // many times. (The tags of these messages, 98 and 99, are not those of
    // the lists of the views, 100 * tag + j with j < 24.)
    std::map<int, std::vector<int> > sendTags, recvTags;
    for(int ifield = 0; ifield < MyField.nb_field; ifield++) {
      int GmshTag = MyField.GmshTag[ifield];
      for(std::size_t i = 0; i < MyField.RankToSend[ifield].size(); i++) {
        std::vector<int> &tags = sendTags[MyField.RankToSend[ifield][i]];
        if(!fieldsToSkip.count(GmshTag)) tags.push_back(GmshTag);
      }
    }
    for(std::size_t ifield = 0; ifield < MyField.FieldToReceive.size();
        ifield++)
      recvTags[AllField.GetRankFromGmshTag(MyField.FieldToReceive[ifield])];
    for(auto &it : recvTags) sendTags[it.first];
    for(auto &it : sendTags) recvTags[it.first];
    std::vector<MPI_Request> requests;
    std::map<int, int> sendCount, recvCount;
    for(auto &it : sendTags) {
      sendCount[it.first] = (int)it.second.size();
      MPI_Request r1, r2;
      MPI_Isend(&sendCount[it.first], 1, MPI_INT, it.first, 98,
                PETSC_COMM_WORLD, &r1);
      MPI_Irecv(&recvCount[it.first], 1, MPI_INT, it.first, 98,
                PETSC_COMM_WORLD, &r2);
      requests.push_back(r1);
      requests.push_back(r2);
    }
    MPI_Waitall(requests.size(), requests.data(), MPI_STATUSES_IGNORE);
    requests.clear();
    for(auto &it : sendTags) {
      int r = it.first;
      recvTags[r].resize(recvCount[r]);
      MPI_Request request;
      if(sendCount[r]) {
        MPI_Isend(it.second.data(), sendCount[r], MPI_INT, r, 99,
                  PETSC_COMM_WORLD, &request);
        requests.push_back(request);
      }
      if(recvCount[r]) {
        MPI_Irecv(recvTags[r].data(), recvCount[r], MPI_INT, r, 99,
                  PETSC_COMM_WORLD, &request);
        requests.push_back(request);
      }
    }
    MPI_Waitall(requests.size(), requests.data(), MPI_STATUSES_IGNORE);
    requests.clear();

    for(int ifield = 0; ifield < MyField.nb_field; ifield++) {
      int GmshTag = MyField.GmshTag[ifield];
      if(fieldsToSkip.count(GmshTag)) continue;
      std::vector<std::vector<double> *> V(24);
      std::vector<int> N(24);
      GetViewByTag(GmshTag)->getData()->getListPointers(&N[0], &V[0]);
      for(int j = 0; j < 24; j++) {
        int n_data = MyField.mySizeV[ifield][j];
        if(!n_data) continue;
        for(std::size_t i = 0; i < MyField.RankToSend[ifield].size(); i++) {
          MPI_Request request;
          MPI_Isend(V[j]->data(), n_data, MPI_DOUBLE,
                    MyField.RankToSend[ifield][i], 100 * GmshTag + j,
                    PETSC_COMM_WORLD, &request);
          requests.push_back(request);
        }
      }
    }
    // the fields announced by the neighbours (among those to receive)
    std::vector<std::size_t> received;
    for(auto &it : recvTags) {
      for(int GmshTag : it.second) {
        std::size_t ifield = 0;
        while(ifield < MyField.FieldToReceive.size() &&
              MyField.FieldToReceive[ifield] != GmshTag)
          ifield++;
        if(ifield == MyField.FieldToReceive.size()) {
          Message::Error("BroadcastFields: unexpected field %d from rank %d",
                         GmshTag, it.first);
          continue;
        }
        received.push_back(ifield);
      }
    }
    std::size_t nb_recv = MyField.FieldToReceive.size();
    std::vector<std::vector<std::vector<double> > > lists(nb_recv);
    for(std::size_t ifield : received) {
      int GmshTag = MyField.FieldToReceive[ifield];
      int sender = AllField.GetRankFromGmshTag(GmshTag);
      lists[ifield].resize(24);
      for(int j = 0; j < 24; j++) {
        int n_data = MyField.theirSizeV[ifield][j];
        lists[ifield][j].resize(n_data);
        if(!n_data) continue;
        MPI_Request request;
        MPI_Irecv(lists[ifield][j].data(), n_data, MPI_DOUBLE, sender,
                  100 * GmshTag + j, PETSC_COMM_WORLD, &request);
        requests.push_back(request);
      }
    }
    MPI_Waitall(requests.size(), requests.data(), MPI_STATUSES_IGNORE);
    for(std::size_t ifield : received) {
      int GmshTag = MyField.FieldToReceive[ifield];
      std::vector<std::vector<double> *> V(24);
      for(int j = 0; j < 24; j++) V[j] = &lists[ifield][j];
      std::vector<int> N = MyField.theirN[ifield];
      PView *view = new PView(GmshTag);
      view->getData()->importLists(&N[0], &V[0]);
    }
  }
}

// The part of a vector that a rank owns holds the values of its fields, one
// field after the other: complex values for a complex system (the two steps
// of the view are the real and the imaginary part), or the real and the
// imaginary part one after the other with PETSc in real arithmetic.

// Copies the fields of the rank to a vector
static void FieldsToVec(const ILSField &Local, Vec v)
{
  PetscScalar *a;
  _try(VecGetArray(v, &a));
  PetscInt n = 0;
  for(int k = 0; k < Local.nb_field; k++) {
    std::vector<std::vector<double> > values;
    GetViewByTag(Local.GmshTag[k])->getData()->toVector(values);
    for(PetscInt i = 0; i < Local.size[k]; i++) {
      if(Current.NbrHar == 2) {
#if defined(PETSC_USE_COMPLEX)
        a[n++] = values[0][i] + PETSC_i * values[1][i];
#else
        a[n++] = values[0][i];
        a[n++] = values[1][i];
#endif
      }
      else
        a[n++] = values[0][i];
    }
  }
  _try(VecRestoreArray(v, &a));
}

// Copies a vector to the fields of the rank
static void VecToFields(Vec v, const ILSField &Local)
{
  const PetscScalar *a;
  _try(VecGetArrayRead(v, &a));
  PetscInt n = 0;
  for(int k = 0; k < Local.nb_field; k++) {
    std::vector<std::vector<double> > values(
      Current.NbrHar == 2 ? 2 : 1, std::vector<double>(Local.size[k]));
    for(PetscInt i = 0; i < Local.size[k]; i++) {
      if(Current.NbrHar == 2) {
#if defined(PETSC_USE_COMPLEX)
        values[0][i] = PetscRealPart(a[n]);
        values[1][i] = PetscImaginaryPart(a[n++]);
#else
        values[0][i] = a[n++];
        values[1][i] = a[n++];
#endif
      }
      else
        values[0][i] = PetscRealPart(a[n++]);
    }
    GetViewByTag(Local.GmshTag[k])->getData()->fromVector(values);
  }
  _try(VecRestoreArrayRead(v, &a));
}

// Y = the fields after the operations applied to the fields X
static void Apply(ILSMat *ctx, List_T *Operations, Vec X, Vec Y)
{
  VecToFields(X, *ctx->MyField);
  PViewBCast(*ctx->MyField, *ctx->AllField);
  Treatment_Operation(ctx->Resolution_P, Operations, ctx->DofData_P0,
                      ctx->GeoData_P0, NULL, NULL);
  FieldsToVec(*ctx->MyField, Y);
}

// Matrix-free operator: A, I - A or I + A
static PetscErrorCode MatMultILSMat(Mat A, Vec X, Vec Y)
{
  ILSMat *ctx;
  _try(MatShellGetContext(A, &ctx));
  Apply(ctx, ctx->Operation_P->Case.IterativeLinearSolver.Operations_Ax, X, Y);
  if(!strcmp(ctx->LinearSystemType, "I-A"))
    _try(VecAYPX(Y, -1., X));
  else if(!strcmp(ctx->LinearSystemType, "I+A"))
    _try(VecAYPX(Y, 1., X));
  return 0;
}

// Matrix-free preconditioner
static PetscErrorCode MatMultPC(PC pc, Vec X, Vec Y)
{
  ILSMat *ctx;
  _try(PCShellGetContext(pc, (void **)&ctx));
  Apply(ctx, ctx->Operation_P->Case.IterativeLinearSolver.Operations_Mx, X, Y);
  return 0;
}

static PetscErrorCode KspMonitor(KSP ksp, PetscInt it, PetscReal rnorm,
                                 void *mctx)
{
  Message::Cpu(3, false, true, true, true, false,
               "%3ld KSP Residual norm %14.12e", (long)it, rnorm);
  Current.KSPIteration = it;
  Current.KSPResidual = rnorm;
  return 0;
}

int Operation_IterativeLinearSolver(struct Resolution *Resolution_P,
                                    struct Operation *Operation_P,
                                    struct DofData *DofData_P0,
                                    struct GeoData *GeoData_P0)
{
  ILSField MyField, AllField;

  Message::Info("Initializing Iterative Linear Solver");
  InitData(&MyField, &AllField, Operation_P);

  double Tol = Operation_P->Case.IterativeLinearSolver.Tolerance;
  int MaxIter = Operation_P->Case.IterativeLinearSolver.MaxIter;
  int Restart = Operation_P->Case.IterativeLinearSolver.Restart;
  std::string Solver = Operation_P->Case.IterativeLinearSolver.Type;
  const char *LinearSystemType =
    Operation_P->Case.IterativeLinearSolver.OpMatMult;
  if(strcmp(LinearSystemType, "I-A") && strcmp(LinearSystemType, "I+A") &&
     strcmp(LinearSystemType, "A")) {
    Message::Error(
      "Linear system type \"%s\" unknown. Try \"A\", \"I-A\" or \"I+A\".",
      LinearSystemType);
  }
  Message::Info(3, "Linear system type: (%s)X = B", LinearSystemType);
  Message::Info(3, "Number of Processes: %d", Message::GetCommSize());
  Message::Info(3, "Iterative solver: %s", Solver.c_str());
  Message::Info(3, "Tolerance: %g", Tol);
  Message::Info(3, "Max. numb. of iterations: %i", MaxIter);
  Message::Info(3, "Number of Fields: %d", (int)AllField.nb_field);
  if(ILSField::areNeighbor)
    Message::Info(3, "Neighbors are specified: Fast exchange between process");
  for(int iField = 0; iField < AllField.nb_field; iField++)
    Message::Info(3, "Size of Field %d: %d (on CPU %d)",
                  (int)AllField.GmshTag[iField], (int)AllField.size[iField],
                  (int)AllField.rank[iField]);
  Message::Info(3, "Total system size: %d", (int)AllField.n_elem);

#if !defined(PETSC_USE_COMPLEX)
  if(Current.NbrHar == 2) {
    AllField.n_elem *= 2;
    MyField.n_elem *= 2;
    Message::Info(3, "PETSc REAL arithmetic: system size is doubled: n=%d",
                  (int)AllField.n_elem);
  }
#endif

  // the unknown X, and the right-hand side B: the fields on entry
  Vec X, B;
  _try(VecCreate(PETSC_COMM_WORLD, &X));
  _try(VecSetSizes(X, MyField.n_elem, AllField.n_elem));
  _try(VecSetFromOptions(X));
  _try(VecDuplicate(X, &B));
  FieldsToVec(MyField, B);

  // the matrix-free operator
  ILSMat ctx = {LinearSystemType, &MyField,   &AllField, Resolution_P,
                Operation_P,      DofData_P0, GeoData_P0};
  Mat A;
  _try(MatCreateShell(PETSC_COMM_WORLD, MyField.n_elem, MyField.n_elem,
                      AllField.n_elem, AllField.n_elem, &ctx, &A));
  _try(MatShellSetOperation(A, MATOP_MULT, (void (*)(void))MatMultILSMat));

  if(Solver == "print") {
    // no solve: the matrix of the operator (e.g. to study its eigenvalues)
    // and the right-hand side are printed
    Message::Info(3, "Launching Print mode (no resolution):");
    Message::Info(3, "Building Iteration Matrix...");
    gMatrix M = gMatrix();
    _try(MatComputeOperator(A, MATAIJ, &M.M));
    Message::Info(3, "Printing Iteration Matrix...");
    LinAlg_PrintMatrix(NULL, &M, true, "file_mat_itmat.m", "IterationMatrix");
    Message::Info(3, "Printing Right Hand Side...");
    gVector b = gVector();
    b.V = B;
    LinAlg_PrintVector(NULL, &b, true, "file_vec_rhs.m", "RightHandSide");
    Message::Info(3, "done");
    _try(MatDestroy(&M.M));
  }
  else {
    KSP ksp;
    _try(KSPCreate(PETSC_COMM_WORLD, &ksp));
    _try(KSPSetOperators(ksp, A, A));
    _try(KSPSetTolerances(ksp, Tol, PETSC_DEFAULT, PETSC_DEFAULT, MaxIter));
    _try(KSPMonitorSet(ksp, KspMonitor, NULL, NULL));
    // the side of the preconditioner (right, unless the name of the solver
    // ends with _pcleft)
    bool pcright = true;
    std::string match = "_pcleft";
    std::size_t pos = Solver.find(match);
    if(pos != std::string::npos) {
      Solver.replace(pos, match.size(), "");
      pcright = false;
    }
    // the Jacobi iteration X = A X + B for the system (I - A) X = B is the
    // Richardson iteration without preconditioner
    bool jacobi = (Solver == "jacobi");
    if(jacobi) {
      if(strcmp(LinearSystemType, "I-A"))
        Message::Error(
          "Jacobi method implemented only for linear system of type \"I-A\"");
      Solver = KSPRICHARDSON;
    }
    PC pc;
    _try(KSPGetPC(ksp, &pc));
    if(jacobi || !List_Nbr(Operation_P->Case.IterativeLinearSolver.Operations_Mx))
      _try(PCSetType(pc, PCNONE));
    else {
      Message::Info(3, "%s preconditioner detected",
                    pcright ? "Right" : "Left");
      _try(PCSetType(pc, PCSHELL));
      _try(PCShellSetContext(pc, &ctx));
      _try(PCShellSetApply(pc, MatMultPC));
      _try(KSPSetPCSide(ksp, pcright ? PC_RIGHT : PC_LEFT));
    }
    _try(KSPSetType(ksp, Solver.c_str()));
    if(Restart > 0 && Solver.find("gmres") != std::string::npos) {
      _try(KSPGMRESSetRestart(ksp, Restart));
      Message::Info(3, "GMRES Restart: %i", Restart);
    }
    if(Restart > 0 && Solver.find("bcgsl") != std::string::npos) {
      _try(KSPBCGSLSetEll(ksp, Restart));
      Message::Info(3, "BiCGL Ell: %i", Restart);
    }
    _try(KSPSetFromOptions(ksp));

    _try(KSPSolve(ksp, B, X));
    if(Message::GetVerbosity() > 5)
      _try(KSPView(ksp, PETSC_VIEWER_STDOUT_WORLD));

    PetscInt its;
    _try(KSPGetIterationNumber(ksp, &its));
    Current.KSPIterations = its;
    KSPConvergedReason reason;
    _try(KSPGetConvergedReason(ksp, &reason));
    Current.KSPConvergedReason = (double)reason;
    if(reason < 0)
      Message::Warning("IterativeLinearSolver did not converge (%s after %d "
                       "iterations)", KSPConvergedReasons[reason], (int)its);
    _try(KSPDestroy(&ksp));

    // the solution, in the fields of all the ranks that need them
    VecToFields(X, MyField);
    PViewBCast(MyField, AllField);
  }

  _try(VecDestroy(&X));
  _try(VecDestroy(&B));
  _try(MatDestroy(&A));

  // reset pointers to static fields
  MyStaticField = AllStaticField = 0;
  return 0;
}

int Operation_BroadcastFields(struct Resolution *Resolution_P,
                              struct Operation *Operation_P,
                              struct DofData *DofData_P0,
                              struct GeoData *GeoData_P0)
{
  if(!MyStaticField || !AllStaticField) {
    // we are not in Operation_IterativeLinearSolver: call the new, generic
    // BroadcastFields operation:
    return Operation_BroadcastFieldsGeneric(Resolution_P, Operation_P,
                                            DofData_P0, GeoData_P0);
  }

  // in the IterativeLinearSolver-specific BroadCastFields operation, the list
  // of view tags contains the list of views to *not* broadcast
  std::set<int> fieldsToSkip;
  for(int i = 0; i < List_Nbr(Operation_P->Case.BroadcastFields.ViewTags);
      i++) {
    double j;
    List_Read(Operation_P->Case.BroadcastFields.ViewTags, i, &j);
    fieldsToSkip.insert((int)j);
  }

  PViewBCast(*MyStaticField, *AllStaticField, fieldsToSkip);
  return 0;
}

#else

int Operation_IterativeLinearSolver(struct Resolution *Resolution_P,
                                    struct Operation *Operation_P,
                                    struct DofData *DofData_P0,
                                    struct GeoData *GeoData_P0)
{
  Message::Error("IterativeLinearSolver requires PETSc and Gmsh");
  return 0;
}

int Operation_BroadcastFields(struct Resolution *Resolution_P,
                              struct Operation *Operation_P,
                              struct DofData *DofData_P0,
                              struct GeoData *GeoData_P0)
{
  return Operation_BroadcastFieldsGeneric(Resolution_P, Operation_P, DofData_P0,
                                          GeoData_P0);
}

#endif
