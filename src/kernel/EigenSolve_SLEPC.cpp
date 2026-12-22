// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.
//
// Contributor(s):
//   Guillaume Demesy

#include <math.h>
#include <algorithm>
#include <complex>
#include <vector>
#include "GetDPConfig.h"

#if defined(HAVE_SLEPC)

// SLEPc interface for solving eigenvalue problems: linear (EPS), polynomial
// (PEP) and rational (NEP) ones.
//
// The three solvers are set up in the same way. The arguments of EigenSolve in
// the .pro file (the number of eigenvalues, and the shift, which is the target
// of a shift-and-invert transformation done with a direct solver) and the
// other default choices are set first; the options of the command line or of
// ~/.petscrc are applied after them, and thus win: e.g. -eps_nev, -eps_target,
// -eps_smallest_real, -eps_ncv, -eps_tol, -st_type, -st_pc_type (with -pep_
// and -nep_ for the polynomial and the rational problems).

#include <sstream>
#include <string>
#include "ProData.h"
#include "DofData.h"
#include "Cal_Quantity.h"
#include "Message.h"
#include "MallocUtils.h"
#include "Cal_AssembleTerm.h"
#include <slepceps.h>
#include <slepcpep.h>
#include <slepcnep.h>

// Prints the first eigenvalue that has not converged yet: the one of the
// problem, i.e. after the back transformation of the spectral transformation
// st, if any (the solver iterates on the transformed problem)
static PetscErrorCode _myMonitor(const char *str, PetscInt its, PetscInt nconv,
                                 PetscScalar *eigr, PetscScalar *eigi,
                                 PetscReal *errest, PetscInt nest, ST st)
{
  if(!its || nconv >= nest) return 0;
  PetscScalar er = eigr[nconv], ei = eigi[nconv];
  if(st) _try(STBackTransform(st, 1, &er, &ei));
  std::ostringstream sstream;
  sstream << "  " << its << " " << str << " nconv=" << nconv
          << " first unconverged value "
#if defined(PETSC_USE_COMPLEX)
          << PetscRealPart(er) << " + i * (" << PetscImaginaryPart(er) << ")"
#else
          << er << " + i * (" << ei << ")"
#endif
          << " error " << errest[nconv];
  Message::Info("%s", sstream.str().c_str());
  return 0;
}

static PetscErrorCode _myEpsMonitor(EPS eps, PetscInt its,  PetscInt nconv,
                                    PetscScalar *eigr, PetscScalar *eigi,
                                    PetscReal *errest,  PetscInt nest, void *mctx)
{
  ST st;
  _try(EPSGetST(eps, &st));
  return _myMonitor("EPS", its, nconv, eigr, eigi, errest, nest, st);
}

static PetscErrorCode _myPepMonitor(PEP pep, PetscInt its, PetscInt nconv,
                                    PetscScalar *eigr, PetscScalar *eigi,
                                    PetscReal *errest, PetscInt nest, void *mctx)
{
  ST st;
  _try(PEPGetST(pep, &st));
  return _myMonitor("PEP", its, nconv, eigr, eigi, errest, nest, st);
}

// Changes the number of eigenvalues to compute, and keeps the sizes of the
// subspace given as options (-eps_ncv, -eps_mpd)
static void _setNumEigenValues(EPS eps, PetscInt nev)
{
  PetscInt ncv, mpd;
  _try(EPSGetDimensions(eps, NULL, &ncv, &mpd));
  _try(EPSSetDimensions(eps, nev, ncv > 0 ? ncv : PETSC_DECIDE,
                        mpd > 0 ? mpd : PETSC_DECIDE));
}

static void _setNumEigenValues(PEP pep, PetscInt nev)
{
  PetscInt ncv, mpd;
  _try(PEPGetDimensions(pep, NULL, &ncv, &mpd));
  _try(PEPSetDimensions(pep, nev, ncv > 0 ? ncv : PETSC_DECIDE,
                        mpd > 0 ? mpd : PETSC_DECIDE));
}

// Copies a vector computed by SLEPc (its real and imaginary parts xr and xi in
// real arithmetic) in a solution vector: each rank sets the entries that it
// owns in xr and xi.
static void _storeVector(Vec xr, Vec xi, gVector *x)
{
  PetscInt lo, hi;
  _try(VecGetOwnershipRange(xr, &lo, &hi));
  const PetscScalar *tmpr, *tmpi = NULL;
  _try(VecGetArrayRead(xr, &tmpr));
  if(xi) _try(VecGetArrayRead(xi, &tmpi));
  int incr = (Current.NbrHar == 2) ? gCOMPLEX_INCREMENT : 1;
  for(PetscInt l = lo; l < hi; l++) {
    if(l % incr) continue;
#if defined(PETSC_USE_COMPLEX)
    PetscScalar v = tmpr[l - lo];
    if(Current.NbrHar != 2) v = PetscRealPart(v);
    _try(VecSetValues(x->V, 1, &l, &v, INSERT_VALUES));
#else
    PetscScalar v = tmpr[l - lo];
    _try(VecSetValues(x->V, 1, &l, &v, INSERT_VALUES));
    if(Current.NbrHar == 2) {
      PetscInt l1 = l + 1;
      v = tmpi ? tmpi[l - lo] : 0.;
      _try(VecSetValues(x->V, 1, &l1, &v, INSERT_VALUES));
    }
#endif
  }
  _try(VecRestoreArrayRead(xr, &tmpr));
  if(xi) _try(VecRestoreArrayRead(xi, &tmpi));
}

// With PETSc in real arithmetic, the matrices of a complex system (NbrHar == 2)
// are those of the real system of twice its size, each complex entry c being
// the 2x2 block [Re c, -Im c; Im c, Re c]. That system has the eigenvalues of
// the complex one and their conjugates (those of the conjugate system): each
// real eigenvalue comes twice, and each complex one with a spurious conjugate.
// SLEPc is thus asked for twice the eigenpairs, and _storeEigenVectors keeps
// one eigenvector of the complex system per eigenpair (see _realToComplex).
static bool _realified()
{
#if defined(PETSC_USE_COMPLEX)
  return false;
#else
  return Current.NbrHar == 2;
#endif
}

#if !defined(PETSC_USE_COMPLEX)
typedef std::vector<std::complex<double> > LocalComplexVec;

// For an eigenvector w = xr + i xi of the real system, whose entries 2k and
// 2k+1 are a_k and b_k, the eigenvector of the complex system (of the same
// eigenvalue) is z = a + i b, entry by entry; z is zero if the eigenvalue is
// a spurious one (of the conjugate system). The pairs 2k, 2k+1 are on the same
// rank (see _storeVector).
static void _realToComplex(Vec xr, Vec xi, LocalComplexVec &z)
{
  PetscInt lo, hi;
  _try(VecGetOwnershipRange(xr, &lo, &hi));
  const PetscScalar *r, *i;
  _try(VecGetArrayRead(xr, &r));
  _try(VecGetArrayRead(xi, &i));
  z.resize((hi - lo) / 2);
  for(PetscInt k = 0; k < (PetscInt)z.size(); k++) {
    std::complex<double> a(r[2 * k], i[2 * k]), b(r[2 * k + 1], i[2 * k + 1]);
    z[k] = a + std::complex<double>(0., 1.) * b;
  }
  _try(VecRestoreArrayRead(xr, &r));
  _try(VecRestoreArrayRead(xi, &i));
}

// (u, v) = sum of conj(u_k) v_k over all the ranks of the communicator of the
// vector x the local parts come from (one rank after MPI_SetCommSelf)
static std::complex<double> _dot(const LocalComplexVec &u,
                                 const LocalComplexVec &v, Vec x)
{
  std::complex<double> s = 0.;
  for(std::size_t k = 0; k < u.size(); k++) s += std::conj(u[k]) * v[k];
  double in[2] = {s.real(), s.imag()}, out[2];
  MPI_Allreduce(in, out, 2, MPI_DOUBLE, MPI_SUM,
                PetscObjectComm((PetscObject)x));
  return std::complex<double>(out[0], out[1]);
}

// Copies z, laid out as the vector xr of _realToComplex, in a solution vector
static void _storeComplexVector(const LocalComplexVec &z, Vec xr, gVector *x)
{
  PetscInt lo, hi;
  _try(VecGetOwnershipRange(xr, &lo, &hi));
  for(PetscInt k = 0; k < (PetscInt)z.size(); k++) {
    PetscInt l[2] = {lo + 2 * k, lo + 2 * k + 1};
    PetscScalar v[2] = {z[k].real(), z[k].imag()};
    _try(VecSetValues(x->V, 2, l, v, INSERT_VALUES));
  }
}
#endif

// Stores the eigenvectors of the nconv eigenpairs computed by SLEPc, at most
// numWanted of them (all if 0), those for which the filter expression is true.
static void _storeEigenVectors(struct DofData *DofData_P, PetscInt nconv, EPS eps,
                               PEP pep, NEP nep,
                               int filterExpressionIndex, PetscInt numWanted = 0)
{
  if(nconv <= 0) return;

  // temporary (parallel) vectors to store real and imaginary part of
  // eigenvectors
  Vec xr, xi;
  if(!nep) {
    _try(MatCreateVecs(DofData_P->M1.M, NULL, &xr));
    _try(MatCreateVecs(DofData_P->M1.M, NULL, &xi));
  }
  else {
    _try(MatCreateVecs(DofData_P->M7.M, NULL, &xr));
    _try(MatCreateVecs(DofData_P->M7.M, NULL, &xi));
  }

  Message::Info("               %-24s%-24s%-12s", "Re", "Im", "Relative error");
  // The first eigenvector is stored in the current solution, the one that the
  // generation of the system made for the current time step; unless it holds
  // the last eigenvector of a previous EigenSolve of the same system, which
  // must be kept
  bool newsol = DofData_P->CurrentSolution->HasEigenvalue &&
                DofData_P->CurrentSolution->TimeStep != (int)Current.TimeStep;
  PetscInt numStored = 0;
#if !defined(PETSC_USE_COMPLEX)
  // the eigenvalues kept (realified system), each with an eigenvector made
  // orthonormal to those kept before for the same eigenvalue
  std::vector<std::complex<double> > keptValues;
  std::vector<LocalComplexVec> keptVectors;
#endif
  for(int i = 0; i < nconv; i++) {
    if(numWanted && numStored >= numWanted) break;
    PetscScalar kr = 0., ki = 0.;
    PetscReal error = 0.;
    if(eps) {
      _try(EPSGetEigenpair(eps, i, &kr, &ki, xr, xi));
      _try(EPSComputeError(eps, i, EPS_ERROR_RELATIVE, &error));
    }
    else if(pep) {
      _try(PEPGetEigenpair(pep, i, &kr, &ki, xr, xi));
      _try(PEPComputeError(pep, i, PEP_ERROR_BACKWARD, &error));
    }
    else if(nep) {
      _try(NEPGetEigenpair(nep, i, &kr, &ki, xr, xi));
      _try(NEPComputeError(nep, i, NEP_ERROR_RELATIVE, &error));
    }

#if defined(PETSC_USE_COMPLEX)
    PetscReal re = PetscRealPart(kr), im = PetscImaginaryPart(kr);
#else
    PetscReal re = kr, im = ki;
    LocalComplexVec z;
    if(_realified()) {
      _realToComplex(xr, xi, z);
      PetscReal nr, ni;
      _try(VecNorm(xr, NORM_2, &nr));
      _try(VecNorm(xi, NORM_2, &ni));
      double nz2 = _dot(z, z, xr).real(), nw2 = nr * nr + ni * ni;
      // |z|^2 is between |w|^2 and 2 |w|^2 for an eigenvalue of the complex
      // system, 0 for a spurious one
      if(nz2 < 1e-6 * nw2) {
        Message::Debug("Skipping spurious eigenvalue %g + i * %g", re, im);
        continue;
      }
      // the second copy of an eigenvalue: z is then in the span of the
      // eigenvectors kept for it
      std::complex<double> lambda(re, im);
      LocalComplexVec r = z;
      for(std::size_t j = 0; j < keptValues.size(); j++) {
        if(std::abs(keptValues[j] - lambda) >
           1e-3 * std::max(std::abs(lambda), std::abs(keptValues[j])))
          continue;
        std::complex<double> c = _dot(keptVectors[j], r, xr);
        for(std::size_t k = 0; k < r.size(); k++)
          r[k] -= c * keptVectors[j][k];
      }
      double nr2 = _dot(r, r, xr).real();
      if(nr2 < 1e-4 * nz2) {
        Message::Debug("Skipping second copy of eigenvalue %g + i * %g", re,
                       im);
        continue;
      }
      for(std::size_t k = 0; k < r.size(); k++) r[k] /= sqrt(nr2);
      keptValues.push_back(lambda);
      keptVectors.push_back(r);
    }
#endif
    double ore = 0, oim = 0;
    if(eps) {
      Message::Info("EIG %03d w^2 = %s%.16e %s%.16e  %3.6e", i,
                    (re < 0) ? "" : " ", re, (im < 0) ? "" : " ", im, error);
      double abs = sqrt(re * re + im * im), arg = atan2(im, re);
      ore = sqrt(abs) * cos(0.5 * arg);
      oim = sqrt(abs) * sin(0.5 * arg);
      double fre = ore / 2. / M_PI, fim = oim / 2. / M_PI;
      Message::Info("          w = %s%.16e %s%.16e", (ore < 0) ? "" : " ", ore,
                    (oim < 0) ? "" : " ", oim);
      Message::Info("          f = %s%.16e %s%.16e", (fre < 0) ? "" : " ", fre,
                    (fim < 0) ? "" : " ", fim);
    }
    else {
      // lambda = iw
      ore = im;
      oim = -re;
      Message::Info("EIG %03d   w = %s%.16e %s%.16e  %3.6e", i,
                    (ore < 0) ? "" : " ", ore, (oim < 0) ? "" : " ", oim,
                    error);
      double fre = ore / 2. / M_PI, fim = oim / 2. / M_PI;
      Message::Info("          f = %s%.16e %s%.16e", (fre < 0) ? "" : " ", fre,
                    (fim < 0) ? "" : " ", fim);
    }

    // the current eigenvalue ($EigenvalueReal, $EigenvalueImag), for the
    // filter expression
    Current.EigenvalueReal = ore;
    Current.EigenvalueImag = oim;

    // test filter expression and continue without storing if false
    if(filterExpressionIndex >= 0) {
      struct Value val;
      Get_ValueOfExpressionByIndex(filterExpressionIndex, NULL, 0., 0., 0.,
                                   &val);
      if(!val.Val[0]) {
        Message::Debug("Skipping eigenvalue %g + i * %g", ore, oim);
        continue;
      }
    }

    Message::AddOnelabNumberChoice(Message::GetOnelabClientName() +
                                     "/Re(Omega)",
                                   std::vector<double>(1, ore));
    Message::AddOnelabNumberChoice(Message::GetOnelabClientName() +
                                     "/Im(Omega)",
                                   std::vector<double>(1, oim));

    // create new solution vector if necessary
    if(newsol) {
      struct Solution Solution_S;
      Solution_S.TimeFunctionValues = NULL;
      LinAlg_CreateVector(&Solution_S.x, DofData_P, DofData_P->NbrDof);
      List_Add(DofData_P->Solutions, &Solution_S);
      DofData_P->CurrentSolution = (struct Solution *)List_Pointer(
        DofData_P->Solutions, List_Nbr(DofData_P->Solutions) - 1);
    }
    newsol = true;
    Dof_SetSolutionAttributes(DofData_P, DofData_P->CurrentSolution);
    DofData_P->CurrentSolution->HasEigenvalue = 1;
    DofData_P->CurrentSolution->EigenvalueReal = ore;
    DofData_P->CurrentSolution->EigenvalueImag = oim;
    DofData_P->CurrentSolution->TimeStep = (int)Current.TimeStep;
    Free(DofData_P->CurrentSolution->TimeFunctionValues);
    DofData_P->CurrentSolution->TimeFunctionValues = NULL;
    DofData_P->CurrentSolution->SolutionExist = 1;

#if !defined(PETSC_USE_COMPLEX)
    if(_realified())
      _storeComplexVector(z, xr, &DofData_P->CurrentSolution->x);
    else
#endif
      _storeVector(xr, xi, &DofData_P->CurrentSolution->x);
    LinAlg_AssembleVector(&DofData_P->CurrentSolution->x);
    numStored++;

    // SLEPc returns eigenvectors normalized in L-2 norm. Renormalize them in
    // L-infty norm so that the absolute value of the largest element is 1
    double norm = 0;
#if !defined(PETSC_USE_COMPLEX)
    if(_realified()) {
      // (the largest modulus of the complex values, as in complex arithmetic,
      // and not the largest of their real and imaginary parts)
      double in = 0.;
      for(std::size_t k = 0; k < z.size(); k++)
        in = std::max(in, std::abs(z[k]));
      MPI_Allreduce(&in, &norm, 1, MPI_DOUBLE, MPI_MAX,
                    PetscObjectComm((PetscObject)xr));
    }
    else
#endif
      LinAlg_VectorNormInf(&DofData_P->CurrentSolution->x, &norm);
    if(norm > 1.e-16)
      LinAlg_ProdVectorDouble(&DofData_P->CurrentSolution->x, 1. / norm,
                              &DofData_P->CurrentSolution->x);

    // increment the global timestep counter so that a future
    // GenerateSystem knows which solutions exist
    Current.TimeStep += 1.;
  }

  _try(VecDestroy(&xr));
  _try(VecDestroy(&xi));
}

#if defined(PETSC_USE_COMPLEX) // (for the rational problem)
static void _storeExpansion(struct DofData *DofData_P,
                            int nbApplyResolventRealFreqs,
                            std::vector<PetscReal> tabApplyResolventRealFreqs,
                            std::vector<Vec> &ListOfExpansionResults)
{
  // ($Time is the frequency for the solutions stored here only)
  const double time = Current.Time;
  for(int i = 0; i < nbApplyResolventRealFreqs; i++) {
    Vec x = ListOfExpansionResults[i];

    Current.Time = tabApplyResolventRealFreqs[i];
    // a new solution vector
    struct Solution Solution_S;
    Solution_S.TimeFunctionValues = NULL;
    LinAlg_CreateVector(&Solution_S.x, DofData_P, DofData_P->NbrDof);
    List_Add(DofData_P->Solutions, &Solution_S);
    DofData_P->CurrentSolution = (struct Solution *)List_Pointer(
      DofData_P->Solutions, List_Nbr(DofData_P->Solutions) - 1);
    DofData_P->CurrentSolution->Time = tabApplyResolventRealFreqs[i];
    DofData_P->CurrentSolution->TimeStep = (int)Current.TimeStep;
    Free(DofData_P->CurrentSolution->TimeFunctionValues);
    DofData_P->CurrentSolution->TimeFunctionValues = NULL;
    DofData_P->CurrentSolution->SolutionExist = 1;

    _storeVector(x, NULL, &DofData_P->CurrentSolution->x);
    LinAlg_AssembleVector(&DofData_P->CurrentSolution->x);

    // increment the global timestep counter so that a future
    // GenerateSystem knows which solutions exist
    Current.TimeStep += 1.;
    _try(VecDestroy(&ListOfExpansionResults[i]));
  }
  Current.Time = time;
}
#endif

// The shift given in the .pro file, as the target of the solver
static PetscScalar _target(double shift_r, double shift_i)
{
#if defined(PETSC_USE_COMPLEX)
  return shift_r + PETSC_i * shift_i;
#else
  if(shift_i)
    Message::Warning(
      "Imaginary part of shift discarded: use PETSc with complex numbers");
  return shift_r;
#endif
}

// Shift-and-invert with a direct solver (MUMPS if PETSc has it), by default
static void _setShiftAndInvert(ST st)
{
  _try(STSetType(st, STSINVERT));
  KSP ksp;
  _try(STGetKSP(st, &ksp));
  _try(KSPSetType(ksp, KSPPREONLY));
  PC pc;
  _try(KSPGetPC(ksp, &pc));
  _try(PCSetType(pc, PCLU));
#if defined(PETSC_HAVE_MUMPS)
  _try(PCFactorSetMatSolverType(pc, "mumps"));
#endif
}

// Prints what a solver is about to do
static void _printSetup(const char *type, PetscInt nev, PetscReal tol,
                        PetscInt maxit)
{
  Message::Info("SLEPc solution method: %s", type);
  Message::Info("SLEPc number of requested eigenvalues: %d", (int)nev);
  Message::Info("SLEPc stopping condition: tol=%g, maxit=%d", tol, (int)maxit);
  Message::Info("SLEPc solving...");
}

// Prints how a solve ended (reason is negative if it did not converge: the
// eigenpairs that did are kept, if any)
static void _printConvergence(PetscInt its, int reason, const char *text,
                              PetscInt nconv)
{
  if(reason > 0)
    Message::Info("SLEPc converged in %d iterations", (int)its);
  else if(nconv > 0)
    Message::Warning("SLEPc did not converge (%s after %d iterations): only "
                     "the converged eigenpairs are kept", text, (int)its);
  else
    Message::Error("SLEPc did not converge (%s after %d iterations)", text,
                   (int)its);
  Message::Info("SLEPc number of converged eigenpairs: %d", (int)nconv);
}

static void _linearEVP(struct DofData *DofData_P, int numEigenValues,
                       double shift_r, double shift_i,
                       int filterExpressionIndex)
{
  Message::Info("Solving linear eigenvalue problem");

  // GetDP notation: -w^2 M3 x + M1 x = 0
  // SLEPc notation: A x - lambda B x = 0, with lambda = w^2 (the shift is on
  // w^2)
  Mat A = DofData_P->M1.M;
  Mat B = DofData_P->M3.M;
  EPS eps;
  _try(EPSCreate(PetscObjectComm((PetscObject)A), &eps));
  _try(EPSSetOperators(eps, A, B));
  _try(EPSSetProblemType(eps, EPS_GNHEP));
  if(numEigenValues)
    _try(EPSSetDimensions(eps, numEigenValues, PETSC_DECIDE, PETSC_DECIDE));
  _try(EPSSetTolerances(eps, 1.e-6, 100));
  _try(EPSSetType(eps, EPSKRYLOVSCHUR));
  _try(EPSSetWhichEigenpairs(eps, EPS_TARGET_MAGNITUDE));
  _try(EPSSetTarget(eps, _target(shift_r, shift_i)));
  _try(EPSMonitorSet(eps, _myEpsMonitor, NULL, NULL));
  ST st;
  _try(EPSGetST(eps, &st));
  _setShiftAndInvert(st);
  _try(EPSSetFromOptions(eps));

  const char *type = "";
  _try(EPSGetType(eps, &type));
  PetscInt nev, maxit;
  _try(EPSGetDimensions(eps, &nev, NULL, NULL));
  PetscReal tol;
  _try(EPSGetTolerances(eps, &tol, &maxit));
  _printSetup(type, nev, tol, maxit);
  // twice the eigenpairs of a complex system in real arithmetic (see
  // _realified)
  if(_realified()) _setNumEigenValues(eps, 2 * nev);

  _try(EPSSolve(eps));

  PetscInt its, nconv;
  _try(EPSGetIterationNumber(eps, &its));
  EPSConvergedReason reason;
  _try(EPSGetConvergedReason(eps, &reason));
  _try(EPSGetConverged(eps, &nconv));
  _printConvergence(its, reason, EPSConvergedReasons[reason], nconv);

  // (no more eigenpairs than what was asked)
  nconv = std::min(nconv, _realified() ? 2 * nev : nev);
  _storeEigenVectors(DofData_P, nconv, eps, NULL, NULL,
                     filterExpressionIndex, nev);

  _try(EPSDestroy(&eps));
}

static void _polynomialEVP(struct DofData *DofData_P, int numEigenValues,
                           double shift_r, double shift_i,
                           int filterExpressionIndex)
{
  // GetDP notation: M1 x + iw M2 x - w^2 M3 x - iw^3 M4 x + w^4 M5 x + iw^5 M6
  // x = 0
  // SLEPc notation: sum_k lambda^k A[k] x = 0, with lambda = iw (the shift is
  // on iw)

  // the degree is the highest order that has a matrix; a lower order without
  // term (e.g. the odd orders of a problem in w^2) gets an empty matrix
  int degree = 2;
  for(int k = 3; k <= 5; k++)
    if(DofData_P->Flag_Init[k + 1]) degree = k;
  std::vector<Mat> A(degree + 1);
  for(int k = 0; k <= degree; k++) {
    gMatrix *M;
    gVector *m;
    List_T **ms;
    Cal_GetSeparate(DofData_P, k + 1, &M, &m, &ms);
    if(!DofData_P->Flag_Init[k + 1]) {
      struct DofData *current = Current.DofData;
      Current.DofData = DofData_P;
      Cal_InitSeparate(k + 1);
      Current.DofData = current;
      LinAlg_AssembleMatrix(M);
    }
    A[k] = M->M;
  }
  Message::Info("Solving polynomial eigenvalue problem of degree %d using PEP",
                degree);

  PEP pep;
  _try(PEPCreate(PetscObjectComm((PetscObject)A[0]), &pep));
  _try(PEPSetOperators(pep, degree + 1, A.data()));
  _try(PEPSetProblemType(pep, PEP_GENERAL));
  if(numEigenValues)
    _try(PEPSetDimensions(pep, numEigenValues, PETSC_DECIDE, PETSC_DECIDE));
  _try(PEPSetTolerances(pep, 1.e-6, 100));
  _try(PEPSetType(pep, PEPTOAR));
  _try(PEPSetWhichEigenpairs(pep, PEP_TARGET_MAGNITUDE));
  _try(PEPSetTarget(pep, _target(shift_r, shift_i)));
  _try(PEPSetScale(pep, PEP_SCALE_SCALAR, PETSC_DECIDE, NULL, NULL,
                   PETSC_DECIDE, PETSC_DECIDE));
  _try(PEPMonitorSet(pep, _myPepMonitor, NULL, NULL));
  ST st;
  _try(PEPGetST(pep, &st));
  _setShiftAndInvert(st);
  _try(PEPSetFromOptions(pep));

  PEPType type = "";
  _try(PEPGetType(pep, &type));
  PetscInt nev, maxit;
  _try(PEPGetDimensions(pep, &nev, NULL, NULL));
  PetscReal tol;
  _try(PEPGetTolerances(pep, &tol, &maxit));
  _printSetup(type, nev, tol, maxit);
  // twice the eigenpairs of a complex system in real arithmetic (see
  // _realified)
  if(_realified()) _setNumEigenValues(pep, 2 * nev);

  _try(PEPSolve(pep));

  PetscInt its, nconv;
  _try(PEPGetIterationNumber(pep, &its));
  PEPConvergedReason reason;
  _try(PEPGetConvergedReason(pep, &reason));
  _try(PEPGetConverged(pep, &nconv));
  _printConvergence(its, reason, PEPConvergedReasons[reason], nconv);

  // (no more eigenpairs than what was asked)
  nconv = std::min(nconv, _realified() ? 2 * nev : nev);
  _storeEigenVectors(DofData_P, nconv, NULL, pep, NULL,
                     filterExpressionIndex, nev);

  _try(PEPDestroy(&pep));
}

#if defined(PETSC_USE_COMPLEX)

static PetscErrorCode _myNepMonitor(NEP nep, PetscInt its, PetscInt nconv,
                                    PetscScalar *eigr, PetscScalar *eigi,
                                    PetscReal *errest, PetscInt nest, void *mctx)
{
  return _myMonitor("NEP", its, nconv, eigr, eigi, errest, nest, NULL);
}

// The coefficients of the polynomials of the rational functions (one list per
// operator, highest degree first)
static std::vector<std::vector<PetscScalar> > _coefficients(List_T *lists,
                                                            int num)
{
  std::vector<std::vector<PetscScalar> > c(num);
  for(int i = 0; i < std::min(num, List_Nbr(lists)); i++) {
    List_T *coefs;
    List_Read(lists, i, &coefs);
    for(int j = 0; j < List_Nbr(coefs); j++) {
      double v;
      List_Read(coefs, j, &v);
      c[i].push_back(v);
    }
  }
  return c;
}

static void _printPolynomial(const char *name, int num,
                             const std::vector<PetscScalar> &c)
{
  std::string str;
  for(std::size_t i = 0; i < c.size(); i++) {
    char tmp[64];
    if(i + 1 < c.size())
      snprintf(tmp, sizeof(tmp), " (%+.2e)*(iw)^%d +", PetscRealPart(c[i]),
               (int)(c.size() - 1 - i));
    else
      snprintf(tmp, sizeof(tmp), " (%+.2e)", PetscRealPart(c[i]));
    str += tmp;
  }
  Message::Info("%s%d(iw)=%s", name, num, str.c_str());
}

static void _rationalEVP(struct DofData *DofData_P, int numEigenValues,
                         double shift_r, double shift_i,
                         int filterExpressionIndex, List_T *RationalCoefsNum,
                         List_T *RationalCoefsDen,
                         List_T *ApplyResolventRealFreqs,
                         struct DofData *DofData_P2)
{
  // GetDP notation: sum_k num_k(iw) / den_k(iw) A[k] x = 0, where A[0], A[1],
  // ... are the matrices of the terms NLEig1Dof (M7), NLEig2Dof (M6), ...
  // SLEPc notation: sum_k f_k(lambda) A[k] x = 0, with lambda = iw (the shift
  // is on iw)

  // the operators: 1 to 6 of them, without gap, and the matrix of the terms
  // without Eig (M1) if there are such terms, which is the constant part of
  // the problem (a function equal to 1); at least 2 operators in all
  int num = 0;
  while(num < 6 && DofData_P->Flag_Init[7 - num]) num++;
  for(int k = 7 - num; k >= 2; k--)
    if(DofData_P->Flag_Init[k]) num = 0;
  const bool constant = DofData_P->Flag_Init[1];
  if(!num || num + (constant ? 1 : 0) < 2) {
    Message::Error("Illegal use of Rational...");
    return;
  }

  std::vector<PetscReal> freqs(List_Nbr(ApplyResolventRealFreqs));
  for(std::size_t i = 0; i < freqs.size(); i++) {
    double w;
    List_Read(ApplyResolventRealFreqs, i, &w);
    freqs[i] = w;
  }
  if(freqs.size() && (int)freqs.size() != DofData_P2->CounterOfRHS) {
    Message::Error("Please provide a number of RHS terms equal to the number "
                   "of real pulsations");
    return;
  }

  Message::Info("Solving non-linear eigenvalue problem using slepc NEP");
  std::vector<std::vector<PetscScalar> > numerators =
    _coefficients(RationalCoefsNum, num);
  std::vector<std::vector<PetscScalar> > denominators =
    _coefficients(RationalCoefsDen, num);
  if(constant) {
    numerators.push_back(std::vector<PetscScalar>(1, 1.));
    denominators.push_back(std::vector<PetscScalar>(1, 1.));
    num++;
  }
  Message::Info("Number of Operators %d - Setting %d Rational functions :",
                num, num);
  std::vector<Mat> A(num);
  std::vector<FN> f(num);
  for(int i = 0; i < num; i++) {
    gMatrix *M;
    gVector *m;
    List_T **ms;
    Cal_GetSeparate(DofData_P, (constant && i == num - 1) ? 1 : 7 - i, &M, &m,
                    &ms);
    A[i] = M->M;
    _try(FNCreate(PetscObjectComm((PetscObject)A[i]), &f[i]));
    _try(FNSetType(f[i], FNRATIONAL));
    _try(FNRationalSetNumerator(f[i], numerators[i].size(),
                                numerators[i].data()));
    _try(FNRationalSetDenominator(f[i], denominators[i].size(),
                                  denominators[i].data()));
    _printPolynomial("num", i + 1, numerators[i]);
    _printPolynomial("den", i + 1, denominators[i]);
  }

  NEP nep;
  _try(NEPCreate(PetscObjectComm((PetscObject)A[0]), &nep));
  _try(NEPSetSplitOperator(nep, num, A.data(), f.data(),
                           SUBSET_NONZERO_PATTERN));
  for(int i = 0; i < num; i++) _try(FNDestroy(&f[i]));
  if(numEigenValues)
    _try(NEPSetDimensions(nep, numEigenValues, PETSC_DECIDE, PETSC_DECIDE));
  _try(NEPSetTolerances(nep, 1.e-6, PETSC_DEFAULT));
  _try(NEPSetType(nep, NEPNLEIGS));
  _try(NEPSetProblemType(nep, NEP_RATIONAL));
  _try(NEPSetWhichEigenpairs(nep, NEP_TARGET_MAGNITUDE));
  _try(NEPSetTarget(nep, _target(shift_r, shift_i)));
  _try(NEPSetConvergenceTest(nep, NEP_CONV_REL));
  _try(NEPMonitorSet(nep, _myNepMonitor, NULL, NULL));
  if(freqs.size()) {
    Message::Info("Using full basis variant (required for ApplyResolvent)");
    Message::Info("Using two sided variant  (required for ApplyResolvent)");
    _try(NEPNLEIGSSetFullBasis(nep, PETSC_TRUE));
    _try(NEPNLEIGSSetRestart(nep, 0.5));
    _try(NEPSetTwoSided(nep, PETSC_TRUE));
  }
  _try(NEPSetFromOptions(nep));

  NEPType type = "";
  _try(NEPGetType(nep, &type));
  PetscInt nev, maxit;
  _try(NEPGetDimensions(nep, &nev, NULL, NULL));
  PetscReal tol;
  _try(NEPGetTolerances(nep, &tol, &maxit));
  _printSetup(type, nev, tol, maxit);

  _try(NEPSolve(nep));

  PetscInt its, nconv;
  _try(NEPGetIterationNumber(nep, &its));
  NEPConvergedReason reason;
  _try(NEPGetConvergedReason(nep, &reason));
  _try(NEPGetConverged(nep, &nconv));
  _printConvergence(its, reason, NEPConvergedReasons[reason], nconv);

  // (no more eigenpairs than what was asked)
  nconv = std::min(nconv, nev);
  _storeEigenVectors(DofData_P, nconv, NULL, NULL, nep,
                     filterExpressionIndex);

  if(freqs.size()) {
    Message::Info("A RHS term is available for ApplyResolvent!");
    std::vector<Vec> results(freqs.size());
    for(std::size_t i = 0; i < freqs.size(); i++) {
      _try(MatCreateVecs(A[0], NULL, &results[i]));
      Message::Info("Applying Resolvent with real angular frequency : %f",
                    freqs[i]);
      _try(NEPApplyResolvent(nep, NULL, PETSC_i * freqs[i],
                             DofData_P2->ListOfRHS[i].V, results[i]));
    }
    _storeExpansion(DofData_P, (int)freqs.size(), freqs, results);
  }
  _try(NEPDestroy(&nep));
}

#endif

void EigenSolve_SLEPC(struct DofData *DofData_P, int numEigenValues,
                      double shift_r, double shift_i, int FilterExpressionIndex,
                      List_T *RationalCoefsNum, List_T *RationalCoefsDen,
                      List_T *ApplyResolventRealFreqs,
                      struct DofData *DofData_P2)
{
  // Warn if we are not in harmonic regime (we won't be able to compute/store
  // complex eigenvectors).
  if(Current.NbrHar != 2) {
    Message::Info(
      "EigenSolve will only store the real part of the eigenvectors; "
      "Define the system with \"Type Complex\" if this is an issue");
  }

#if !defined(PETSC_USE_COMPLEX)
  if(Current.NbrHar == 2) {
    Message::Warning(
      "Using PETSc in real arithmetic for complex-simulated-real matrices");
  }
#endif

  // the matrices of GenerateSeparate that exist (see Flag_Init) tell the
  // problem apart
  const int *init = DofData_P->Flag_Init;
  if(init[7]) {
#if defined(PETSC_USE_COMPLEX)
    _rationalEVP(DofData_P, numEigenValues, shift_r, shift_i,
                 FilterExpressionIndex, RationalCoefsNum, RationalCoefsDen,
                 ApplyResolventRealFreqs, DofData_P2);
#else
    Message::Error("Please compile Petsc/Slepc with complex arithmetic for non "
                   "linear EVP support!");
#endif
  }
  else if(!init[1] || !init[3])
    Message::Error("No System available for EigenSolve: check 'DtDt' and "
                   "'GenerateSeparate'");
  else if(init[2] || init[4] || init[5] || init[6])
    _polynomialEVP(DofData_P, numEigenValues, shift_r, shift_i,
                   FilterExpressionIndex);
  else
    _linearEVP(DofData_P, numEigenValues, shift_r, shift_i,
               FilterExpressionIndex);
}

#endif
