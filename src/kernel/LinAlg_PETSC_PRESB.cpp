// GetDP - Copyright (C) 1997-2027 P. Dular and C. Geuzaine, University of Liège
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

// The PRESB preconditioner of -getdp_solver auto for complex systems in real
// arithmetic (see LinAlg_PETSC.cpp), e.g. eddy currents in the frequency
// domain.
//
// In real arithmetic the real and imaginary parts of a complex unknown are two
// unknowns (Dofs of harmonics 0 and 1), and the complex system
// (Ar + i Ai) (xr + i xi) = f + i g is the real system
//
//   [ Ar  -Ai ] [ xr ]   [ f ]
//   [ Ai   Ar ] [ xi ] = [ g ]
//
// PRESB (preconditioned square block: O. Axelsson, M. Neytcheva and B. Ahmad,
// A comparison of iterative methods to solve complex valued linear algebraic
// systems, Numer. Algorithms 66, 2014) preconditions it with
//
//   [ Ar  -Ai        ]
//   [ Ai   Ar + 2 Ai ]
//
// whose eigenvalues with respect to the system are in [1/2, 1] when Ar and Ai
// are symmetric positive semi-definite (e.g. Ar the curl-curl matrix and Ai
// omega times the conductivity mass matrix), and which is applied with two
// solves with B = Ar + Ai: h = B^-1 (f + g), y = B^-1 (Ar h - f), x = h - y.
// B is a real matrix of the type of Ar, solved by AMS (edge unknowns),
// GAMG (nodal unknowns) or a fieldsplit of both (by type of Dofs), with
// the prefix presb_ (e.g. -presb_pc_hypre_ams_cycle_type). With Ai negative
// semi-definite (the opposite convention of the time dependence), the
// imaginary parts are taken with the opposite sign, which gives Ai >= 0.
//
// The other unknowns (global quantities, other basis functions) make the field
// "rest" of a multiplicative fieldsplit, with the direct solver of
// -getdp_solver auto, and the nodal and edge unknowns the field "presb", whose
// preconditioner is PRESB.

#include <algorithm>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include "GetDPConfig.h"
#include "LinAlg.h"
#include "SparseRows.h"
#include "LinAlg_PETSC.h"
#include "Message.h"
#include "DofData.h"

#if defined(HAVE_PETSC)

#if defined(PETSC_HAVE_HYPRE) && !defined(PETSC_USE_COMPLEX)

// The unknowns of a complex system on this rank: the rows of the real and
// imaginary parts of the nodal and edge unknowns (in increasing order of the
// real parts) and their type of Dofs, and the rows of the other unknowns
struct _PRESBRows {
  std::vector<PetscInt> re, im;
  std::vector<int> type;
  std::vector<PetscInt> rest;
};

// Gets the rows of the complex system of A; returns false (on all the ranks) if
// the real and imaginary parts of a nodal or edge unknown are not both
// unknowns of the same rank
static bool _getPRESBRows(struct DofData *D, Mat A, _PRESBRows &r)
{
  PetscInt first, last;
  _try(MatGetOwnershipRange(A, &first, &last));
  struct Pair {
    PetscInt re, im;
    int type;
  };
  std::vector<Pair> pairs;
  std::map<int, DofKind> kinds;
  PetscInt n = 0; // the rows of the nodal and edge unknowns of this rank
  int bad = 0;
  auto unknown = [](struct Dof *d) {
    return d && (d->Type == DOF_UNKNOWN || d->Type == DOF_UNKNOWN_INIT);
  };
  for(int i = 0; i < List_Nbr(D->DofList); i++) {
    struct Dof *d = (struct Dof *)List_Pointer(D->DofList, i);
    if(!unknown(d)) continue;
    PetscInt row = d->Case.Unknown.NumDof - 1;
    if(row < first || row >= last) continue;
    auto k = kinds.find(d->NumType);
    if(k == kinds.end())
      k = kinds.emplace(d->NumType, _kindOfDofType(d->NumType)).first;
    if(k->second == DOF_KIND_OTHER) {
      r.rest.push_back(row);
      continue;
    }
    n++;
    if(d->Harmonic % 2) continue; // (with its real part)
    struct Dof *e =
      Dof_GetDofStruct(D, d->NumType, d->Entity, d->Harmonic + 1);
    PetscInt im = unknown(e) ? e->Case.Unknown.NumDof - 1 : -1;
    if(im < first || im >= last)
      bad = 1;
    else
      pairs.push_back({row, im, d->NumType});
  }
  if((PetscInt)(2 * pairs.size()) != n) bad = 1;
  MPI_Allreduce(MPI_IN_PLACE, &bad, 1, MPI_INT, MPI_MAX,
                PetscObjectComm((PetscObject)A));
  if(bad) return false;
  std::sort(pairs.begin(), pairs.end(),
            [](const Pair &a, const Pair &b) { return a.re < b.re; });
  for(auto &p : pairs) {
    r.re.push_back(p.re);
    r.im.push_back(p.im);
    r.type.push_back(p.type);
  }
  std::sort(r.rest.begin(), r.rest.end());
  return true;
}

// The rows of the field "presb" (the nodal and edge unknowns), sorted
static std::vector<PetscInt> _presbField(const _PRESBRows &r)
{
  std::vector<PetscInt> rows(r.re);
  rows.insert(rows.end(), r.im.begin(), r.im.end());
  std::sort(rows.begin(), rows.end());
  return rows;
}

// The context of the PRESB preconditioner: the system matrix A, its rows, the
// positions of the real and imaginary parts of the pairs in the vectors of the
// operator of the preconditioner (A, or its field "presb"), on this rank and
// in the whole operator (isRe, isIm), the blocks Ar and Ai of the operator,
// B = Ar + sign Ai and its solver, and work vectors
struct _PRESB {
  struct DofData *D = nullptr;
  Mat A = NULL;
  _PRESBRows rows;
  std::vector<PetscInt> posRe, posIm;
  IS isRe = NULL, isIm = NULL;
  Mat Ar = NULL, Ai = NULL, B = NULL;
  KSP ksp = NULL;
  Vec f = NULL, g = NULL, h = NULL, y = NULL, t = NULL;
  PetscReal sign = 1.;
};

static void _freePRESBSetup(_PRESB *p)
{
  _try(MatDestroy(&p->Ar));
  _try(MatDestroy(&p->Ai));
  _try(MatDestroy(&p->B));
  _try(KSPDestroy(&p->ksp));
  _try(VecDestroy(&p->f));
  _try(VecDestroy(&p->g));
  _try(VecDestroy(&p->h));
  _try(VecDestroy(&p->y));
  _try(VecDestroy(&p->t));
}

static PetscErrorCode _destroyPRESB(PC pc)
{
  PetscFunctionBeginUser;
  _PRESB *p = NULL;
  PetscCall(PCShellGetContext(pc, (void **)&p));
  if(p) {
    _freePRESBSetup(p);
    PetscCall(ISDestroy(&p->isRe));
    PetscCall(ISDestroy(&p->isIm));
    delete p;
  }
  PetscFunctionReturn(PETSC_SUCCESS);
}

// The solver of B: AMS or GAMG if the pairs are of a single type of Dofs,
// a multiplicative fieldsplit with one field per type otherwise, AMS being
// given the discrete gradient of the real rows of its type (see _setupAMS)
static void _setupPRESBSolver(_PRESB *p)
{
  MPI_Comm comm = PetscObjectComm((PetscObject)p->B);
  // the types of Dofs of the pairs of all the ranks
  std::vector<int> types(p->rows.type);
  for(int k = 0; k < 2; k++) {
    std::sort(types.begin(), types.end());
    types.erase(std::unique(types.begin(), types.end()), types.end());
    PetscMPIInt size;
    MPI_Comm_size(comm, &size);
    if(k || size == 1) break;
    Message::Gather(types, true);
  }

  _try(KSPCreate(comm, &p->ksp));
  _try(KSPSetOptionsPrefix(p->ksp, "presb_"));
  _try(KSPSetOperators(p->ksp, p->B, p->B));
  _try(KSPSetType(p->ksp, KSPPREONLY));
  PC pc;
  _try(KSPGetPC(p->ksp, &pc));
  // the positions in B, and in A for AMS, of the real rows of each type
  PetscInt first;
  _try(MatGetOwnershipRange(p->B, &first, NULL));
  std::map<int, std::vector<PetscInt> > inB, inA, imA;
  for(std::size_t i = 0; i < p->rows.type.size(); i++) {
    inB[p->rows.type[i]].push_back(first + (PetscInt)i);
    inA[p->rows.type[i]].push_back(p->rows.re[i]);
    imA[p->rows.type[i]].push_back(p->rows.im[i]);
  }
  std::vector<DofField> fields;
  DofKind k0 = _kindOfDofType(types[0]);
  if(types.size() == 1 && (k0 == DOF_KIND_NODE || k0 == DOF_KIND_EDGE)) {
    DofKind k = k0;
    if(k == DOF_KIND_EDGE) {
      _try(PCSetType(pc, PCHYPRE));
      _try(PCHYPRESetType(pc, "ams"));
    }
    else // (GAMG, or BoomerAMG on request: see _setAutoFieldOptions)
      _setAutoFieldOptions("-presb_", {"", {types[0]}}, 0, comm);
  }
  else {
    _try(PCSetType(pc, PCFIELDSPLIT));
    _try(PCFieldSplitSetType(pc, PC_COMPOSITE_MULTIPLICATIVE));
    fields = _fieldsOfTypes(types);
    for(auto &field : fields) {
      std::vector<PetscInt> rows;
      for(int t : field.types)
        rows.insert(rows.end(), inB[t].begin(), inB[t].end());
      std::sort(rows.begin(), rows.end());
      IS is;
      _try(ISCreateGeneral(comm, (PetscInt)rows.size(), rows.data(),
                           PETSC_COPY_VALUES, &is));
      _try(PCFieldSplitSetIS(pc, field.name.c_str(), is));
      _try(ISDestroy(&is));
      _setAutoFieldOptions("-presb_fieldsplit_" + field.name + "_", field,
                           (PetscInt)rows.size(), comm);
    }
  }
  _try(KSPSetFromOptions(p->ksp));

  // the discrete gradients of AMS, from the real rows of its type in A
  auto setupAMS = [&](PC amsPC, Mat M, int type) {
    std::vector<PetscInt> &rows = inA[type];
    AMSField field = {type, p->A, NULL, true};
    _try(ISCreateGeneral(comm, (PetscInt)rows.size(), rows.data(),
                         PETSC_COPY_VALUES, &field.is));
    _setupAMS(p->D, amsPC, M, &field);
    _try(ISDestroy(&field.is));
    // (the gradients of the nodes in the regions without mass term, if any,
    // for the imaginary rows: their real rows are set by _setupAMS, see
    // _cleanRHSForAMS)
    std::vector<PetscInt> &im = imA[type];
    IS is;
    _try(ISCreateGeneral(comm, (PetscInt)im.size(), im.data(),
                         PETSC_COPY_VALUES, &is));
    _cleanRHSForAMSInRows(amsPC, p->A, is, "getdp_ams_clean_im");
    _try(ISDestroy(&is));
  };
  if(_needsAMSSetup(pc))
    setupAMS(pc, p->B, types[0]);
  else if(!fields.empty()) {
    PetscBool split;
    _try(PetscObjectTypeCompare((PetscObject)pc, PCFIELDSPLIT, &split));
    if(split) {
      _try(KSPSetUp(p->ksp));
      PetscInt n;
      KSP *sub;
      _try(PCFieldSplitGetSubKSP(pc, &n, &sub));
      for(PetscInt i = 0; i < n && i < (PetscInt)fields.size(); i++) {
        PC subpc;
        _try(KSPGetPC(sub[i], &subpc));
        if(!_needsAMSSetup(subpc) || fields[i].types.size() != 1) continue;
        Mat subB;
        _try(KSPGetOperators(sub[i], &subB, NULL));
        setupAMS(subpc, subB, fields[i].types[0]);
      }
      _try(PetscFree(sub));
    }
  }
  _try(KSPSetUp(p->ksp));
}

// Extracts Ar and Ai from the operator of the preconditioner and sets up the
// solver of B = Ar + sign Ai, every time the operator changes (the solver of B
// is created again: hypre's AMS cannot be set up again for a new matrix)
static PetscErrorCode _setUpPRESB(PC pc)
{
  PetscFunctionBeginUser;
  _PRESB *p = NULL;
  PetscCall(PCShellGetContext(pc, (void **)&p));
  _freePRESBSetup(p);
  Mat op;
  PetscCall(PCGetOperators(pc, &op, NULL));
  PetscCall(MatCreateSubMatrix(op, p->isRe, p->isRe, MAT_INITIAL_MATRIX,
                               &p->Ar));
  PetscCall(MatCreateSubMatrix(op, p->isIm, p->isRe, MAT_INITIAL_MATRIX,
                               &p->Ai));
  // the sign of Ai (e.g. omega times a mass matrix), from its trace
  PetscCall(MatCreateVecs(p->Ai, &p->f, &p->g));
  PetscCall(MatGetDiagonal(p->Ai, p->f));
  PetscScalar trace;
  PetscCall(VecSum(p->f, &trace));
  p->sign = (trace < 0.) ? -1. : 1.;
  PetscCall(MatDuplicate(p->Ar, MAT_COPY_VALUES, &p->B));
  PetscCall(MatAXPY(p->B, p->sign, p->Ai, UNKNOWN_NONZERO_PATTERN));
  PetscCall(VecDuplicate(p->f, &p->h));
  PetscCall(VecDuplicate(p->f, &p->y));
  PetscCall(VecDuplicate(p->f, &p->t));
  _setupPRESBSolver(p);
  PetscInt n;
  PetscCall(MatGetSize(p->B, &n, NULL));
  Message::Info("PRESB: %ld complex unknowns%s", (long)n,
                p->sign < 0 ? " (imaginary parts of the opposite sign)" : "");
  PetscFunctionReturn(PETSC_SUCCESS);
}

// x = P^-1 r, with r = [f; g] and x = [h - y; y] in the positions of the pairs
static PetscErrorCode _applyPRESB(PC pc, Vec r, Vec x)
{
  PetscFunctionBeginUser;
  _PRESB *p = NULL;
  PetscCall(PCShellGetContext(pc, (void **)&p));
  const PetscScalar *ra;
  PetscScalar *fa, *ga;
  const std::size_t n = p->posRe.size();
  PetscCall(VecGetArrayRead(r, &ra));
  PetscCall(VecGetArray(p->f, &fa));
  PetscCall(VecGetArray(p->g, &ga));
  for(std::size_t i = 0; i < n; i++) {
    fa[i] = ra[p->posRe[i]];
    ga[i] = p->sign * ra[p->posIm[i]];
  }
  PetscCall(VecRestoreArrayRead(r, &ra));
  PetscCall(VecRestoreArray(p->f, &fa));
  PetscCall(VecRestoreArray(p->g, &ga));
  PetscCall(VecWAXPY(p->t, 1., p->f, p->g));
  PetscCall(KSPSolve(p->ksp, p->t, p->h));
  PetscCall(MatMult(p->Ar, p->h, p->t));
  PetscCall(VecAXPY(p->t, -1., p->f));
  PetscCall(KSPSolve(p->ksp, p->t, p->y));
  const PetscScalar *ha, *ya;
  PetscScalar *xa;
  PetscCall(VecGetArrayRead(p->h, &ha));
  PetscCall(VecGetArrayRead(p->y, &ya));
  PetscCall(VecGetArray(x, &xa));
  for(std::size_t i = 0; i < n; i++) {
    xa[p->posRe[i]] = ha[i] - ya[i];
    xa[p->posIm[i]] = p->sign * ya[i];
  }
  PetscCall(VecRestoreArrayRead(p->h, &ha));
  PetscCall(VecRestoreArrayRead(p->y, &ya));
  PetscCall(VecRestoreArray(x, &xa));
  PetscFunctionReturn(PETSC_SUCCESS);
}

// With -getdp_solver auto, sets up the new solver ksp of the complex system A
// (in real arithmetic) with PRESB: right-preconditioned GMRES as for the other
// systems (see _autoSolver), with PRESB as preconditioner, or with a
// multiplicative fieldsplit whose field "presb" has PRESB (set by _setupPRESB)
// and whose field "rest" has the direct solver of -getdp_solver auto. Returns
// false if the real and imaginary parts of an unknown are on different ranks,
// or if there are no nodal or edge unknowns.
bool _autoSolverPRESB(struct DofData *D, KSP ksp, Mat A)
{
  _PRESBRows r;
  if(!_getPRESBRows(D, A, r)) {
    Message::Warning("PRESB needs the real and imaginary parts of each "
                     "unknown on the same process");
    return false;
  }
  MPI_Comm comm = PetscObjectComm((PetscObject)A);
  PetscInt n[2] = {(PetscInt)r.re.size(), (PetscInt)r.rest.size()};
  MPI_Allreduce(MPI_IN_PLACE, n, 2, MPIU_INT, MPI_SUM, comm);
  if(!n[0]) return false;
  PC pc;
  _try(KSPGetPC(ksp, &pc));
  _try(KSPSetType(ksp, KSPGMRES));
  _try(KSPGMRESSetRestart(ksp, 100));
  _try(KSPSetPCSide(ksp, PC_RIGHT));
  _try(KSPSetTolerances(ksp, 1e-8, PETSC_DEFAULT, PETSC_DEFAULT, 1000));
  std::vector<PetscInt> rows = _presbField(r);
  IS is;
  _try(ISCreateGeneral(comm, (PetscInt)rows.size(), rows.data(),
                       PETSC_COPY_VALUES, &is));
  if(!n[1])
    _try(PCSetType(pc, PCSHELL));
  else {
    _try(PCSetType(pc, PCFIELDSPLIT));
    _try(PCFieldSplitSetType(pc, PC_COMPOSITE_MULTIPLICATIVE));
    _try(PCFieldSplitSetIS(pc, "presb", is));
    IS rest;
    _try(ISCreateGeneral(comm, (PetscInt)r.rest.size(), r.rest.data(),
                         PETSC_COPY_VALUES, &rest));
    _try(PCFieldSplitSetIS(pc, "rest", rest));
    _try(ISDestroy(&rest));
    // (the preconditioner of the field "presb" becomes PRESB in _setupPRESB)
    _setDefaultOption("-fieldsplit_presb_ksp_type", "preonly");
    _setDefaultOption("-fieldsplit_presb_pc_type", "none");
    _setDefaultOption("-fieldsplit_rest_ksp_type", "preonly");
    _setRestOptions("-fieldsplit_rest_", (PetscInt)r.rest.size(), comm);
  }
  // (marks the preconditioner, see _isPRESB)
  _try(PetscObjectCompose((PetscObject)pc, "getdp_presb", (PetscObject)is));
  _try(ISDestroy(&is));
  Message::Info("PRESB for %ld complex unknowns%s", (long)n[0],
                n[1] ? ", in a fieldsplit with the other unknowns" : "");
  return true;
}

// The preconditioner of B in PRESB, if pc is PRESB and is set up
PC _innerPCOfPRESB(PC pc)
{
  PetscBool shell;
  _try(PetscObjectTypeCompare((PetscObject)pc, PCSHELL, &shell));
  if(!shell) return NULL;
  const char *name = NULL;
  _try(PCShellGetName(pc, &name));
  if(!name || strcmp(name, "PRESB")) return NULL;
  _PRESB *p = NULL;
  _try(PCShellGetContext(pc, (void **)&p));
  if(!p || !p->ksp) return NULL;
  PC inner;
  _try(KSPGetPC(p->ksp, &inner));
  return inner;
}

bool _isPRESB(PC pc)
{
  PetscObject is = NULL;
  _try(PetscObjectQuery((PetscObject)pc, "getdp_presb", &is));
  return is != NULL;
}

// Makes the preconditioner of a solver set up by _autoSolverPRESB (pc, or the
// one of its field "presb") PRESB, unless another one was asked for (e.g.
// -pc_type lu, or -fieldsplit_presb_pc_type), and gives it the system matrix A
// of the current solve
void _setupPRESB(struct DofData *D, KSP ksp, PC pc, Mat A)
{
  if(!_isPRESB(pc)) return;
  PC target = pc;
  PetscBool split, shell;
  _try(PetscObjectTypeCompare((PetscObject)pc, PCFIELDSPLIT, &split));
  if(split) {
    _try(KSPSetUp(ksp));
    PetscInt n;
    KSP *sub;
    _try(PCFieldSplitGetSubKSP(pc, &n, &sub));
    _try(KSPGetPC(sub[0], &target));
    _try(PetscFree(sub));
    PetscBool none;
    _try(PetscObjectTypeCompare((PetscObject)target, PCNONE, &none));
    if(none) _try(PCSetType(target, PCSHELL));
  }
  _try(PetscObjectTypeCompare((PetscObject)target, PCSHELL, &shell));
  if(!shell) return;
  _PRESB *p = NULL;
  _try(PCShellGetContext(target, (void **)&p));
  if(p) {
    p->A = A;
    return;
  }
  p = new _PRESB;
  p->D = D;
  p->A = A;
  _getPRESBRows(D, A, p->rows);
  // the positions of the pairs in the operator of the preconditioner, whose
  // rows are those of the field "presb", in increasing order
  std::vector<PetscInt> rows = _presbField(p->rows);
  MPI_Comm comm = PetscObjectComm((PetscObject)A);
  PetscInt nloc = (PetscInt)rows.size(), offset = 0;
  MPI_Exscan(&nloc, &offset, 1, MPIU_INT, MPI_SUM, comm);
  PetscMPIInt rank;
  MPI_Comm_rank(comm, &rank);
  if(!rank) offset = 0;
  auto position = [&](PetscInt row) {
    return (PetscInt)(std::lower_bound(rows.begin(), rows.end(), row) -
                      rows.begin());
  };
  std::vector<PetscInt> re, im;
  for(std::size_t i = 0; i < p->rows.re.size(); i++) {
    p->posRe.push_back(position(p->rows.re[i]));
    p->posIm.push_back(position(p->rows.im[i]));
    re.push_back(offset + p->posRe.back());
    im.push_back(offset + p->posIm.back());
  }
  _try(ISCreateGeneral(comm, (PetscInt)re.size(), re.data(),
                       PETSC_COPY_VALUES, &p->isRe));
  _try(ISCreateGeneral(comm, (PetscInt)im.size(), im.data(),
                       PETSC_COPY_VALUES, &p->isIm));
  _try(PCShellSetContext(target, p));
  _try(PCShellSetSetUp(target, _setUpPRESB));
  _try(PCShellSetApply(target, _applyPRESB));
  _try(PCShellSetDestroy(target, _destroyPRESB));
  _try(PCShellSetName(target, "PRESB"));
}

#else

bool _autoSolverPRESB(struct DofData *D, KSP ksp, Mat A) { return false; }
bool _isPRESB(PC pc) { return false; }
PC _innerPCOfPRESB(PC pc) { return NULL; }
void _setupPRESB(struct DofData *D, KSP ksp, PC pc, Mat A) {}

#endif

#endif
