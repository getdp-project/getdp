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

// SLEPc interface for solving eigenvalue problems
//
// SLEPc can solve both linear and quadratic eigenvalue
// problems. SLEPc options can be specified in the .petscrc file, or
// directly on the command line.
//
// For example, to use MUMPs for a linear evp:
//   -eps_type krylovschur
//   -st_ksp_type preonly -st_pc_type lu
//   -st_pc_factor_mat_solver_package mumps
//
// With SLEPc < 3.5, to solve a quadratic evp by linearization, using the first
// canonic form, and building the operator explicitly so we can use a direct
// solver:
//   -qep_type linear -qep_linear_cform 1 -qep_linear_explicitmatrix
//   -qep_eps_type krylovschur
//   -qep_st_ksp_type preonly -qep_st_pc_type lu
//   -qep_st_pc_factor_mat_solver_package mumps
// Or to solve the quadratic evp directly using arnoldi iter:
//   -qep_type qarnoldi -qep_eps_type krylovschur
//   -qep_st_ksp_type gmres -qep_st_pc_type ilu
//
// SLEPc >= 3.5 options are similar, but with pep instead of qep
//
// SLEPc >= 3.7 options are similar, new nep (non-linear class of solvers)

#include <sstream>
#include <cstring>
#include "ProData.h"
#include "DofData.h"
#include "Cal_Quantity.h"
#include "Message.h"
#include "MallocUtils.h"
#include <slepceps.h>
#include <slepcpep.h>
#include <slepcnep.h>

static void _try(int ierr)
{
  CHKERRCONTINUE(ierr);
  if(PetscUnlikely(ierr)) {
    const char *text;
    PetscErrorMessage(ierr, &text, 0);
    Message::Error("PETSc error: %s", text);
    Message::SetLastPETScError(ierr);
  }
}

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

// Sets the number of eigenvalues given in the .pro file, and keeps the sizes
// of the subspace given as options (-eps_ncv, -eps_mpd)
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

// (u, v) = sum of conj(u_k) v_k over all the ranks
static std::complex<double> _dot(const LocalComplexVec &u,
                                 const LocalComplexVec &v)
{
  std::complex<double> s = 0.;
  for(std::size_t k = 0; k < u.size(); k++) s += std::conj(u[k]) * v[k];
  double in[2] = {s.real(), s.imag()}, out[2];
  MPI_Allreduce(in, out, 2, MPI_DOUBLE, MPI_SUM, PETSC_COMM_WORLD);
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
  bool newsol = false;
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
      double nz2 = _dot(z, z).real(), nw2 = nr * nr + ni * ni;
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
        std::complex<double> c = _dot(keptVectors[j], r);
        for(std::size_t k = 0; k < r.size(); k++)
          r[k] -= c * keptVectors[j][k];
      }
      double nr2 = _dot(r, r).real();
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
    else if(pep) {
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
    else if(nep) {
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
  bool newsol = true;
  for(int i = 0; i < nbApplyResolventRealFreqs; i++) {
    Vec x = ListOfExpansionResults[i];

    Current.Time = tabApplyResolventRealFreqs[i];
    // create new solution vector if necessary
    if(newsol) {
      struct Solution Solution_S;
      Solution_S.TimeFunctionValues = NULL;
      LinAlg_CreateVector(&Solution_S.x, DofData_P, DofData_P->NbrDof);
      List_Add(DofData_P->Solutions, &Solution_S);
      DofData_P->CurrentSolution = (struct Solution *)List_Pointer(
        DofData_P->Solutions, List_Nbr(DofData_P->Solutions) - 1);
    }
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

static void _linearEVP(struct DofData *DofData_P, int numEigenValues,
                       double shift_r, double shift_i,
                       int filterExpressionIndex)
{
  Message::Info("Solving linear eigenvalue problem");

  // GetDP notation: -w^2 M3 x (+ iw M2 x) + M1 x = 0
  // SLEPC notation for generalized linear EVP: A x - \lambda B x = 0
  Mat A = DofData_P->M1.M;
  Mat B = DofData_P->M3.M;
  EPS eps;
  _try(EPSCreate(PETSC_COMM_WORLD, &eps));
  _try(EPSSetOperators(eps, A, B));
  _try(EPSSetProblemType(eps, EPS_GNHEP));

  // set some default options
  if(numEigenValues)
    _try(EPSSetDimensions(eps, numEigenValues, PETSC_DECIDE, PETSC_DECIDE));
  _try(EPSSetTolerances(eps, 1.e-6, 100));
  _try(EPSSetType(eps, EPSKRYLOVSCHUR));
  _try(EPSSetWhichEigenpairs(eps, EPS_SMALLEST_MAGNITUDE));
  _try(EPSMonitorSet(eps, _myEpsMonitor, NULL, NULL));

  // apply shift-and-invert transformation, with a direct solver by default
  ST st;
  _try(EPSGetST(eps, &st));
  _try(STSetType(st, STSINVERT));
  KSP ksp;
  _try(STGetKSP(st, &ksp));
  _try(KSPSetType(ksp, "preonly"));
  PC pc;
  _try(KSPGetPC(ksp, &pc));
  _try(PCSetType(pc, PCLU));
#if defined(PETSC_HAVE_MUMPS)
  _try(PCFactorSetMatSolverType(pc, "mumps"));
#endif

  // override these options at runtime, petsc-style (e.g. -st_ksp_type and
  // -st_pc_type for the linear solver of the spectral transformation)
  _try(EPSSetFromOptions(eps));

  // force options specified directly as arguments
  if(numEigenValues) _setNumEigenValues(eps, numEigenValues);
  _try(EPSSetWhichEigenpairs(eps, EPS_TARGET_MAGNITUDE));
  if(shift_r || shift_i) {
#if defined(PETSC_USE_COMPLEX)
    PetscScalar shift = shift_r + PETSC_i * shift_i;
#else
    PetscScalar shift = shift_r;
    if(shift_i)
      Message::Warning(
        "Imaginary part of shift discarded: use PETSc with complex numbers");
#endif
    _try(EPSSetTarget(eps, shift));
  }

  // print info
  const char *type = "";
  _try(EPSGetType(eps, &type));
  Message::Info("SLEPc solution method: %s", type);
  PetscInt nev;
  _try(EPSGetDimensions(eps, &nev, NULL, NULL));
  // twice the eigenpairs of a complex system in real arithmetic (see
  // _realified)
  if(_realified())
    _try(EPSSetDimensions(eps, 2 * nev, PETSC_DECIDE, PETSC_DECIDE));
  Message::Info("SLEPc number of requested eigenvalues: %d", nev);
  PetscReal tol;
  PetscInt maxit;
  _try(EPSGetTolerances(eps, &tol, &maxit));
  Message::Info("SLEPc stopping condition: tol=%g, maxit=%d", tol, maxit);

  // solve
  Message::Info("SLEPc solving...");
  _try(EPSSolve(eps));

  // check convergence
  PetscInt its;
  _try(EPSGetIterationNumber(eps, &its));
  EPSConvergedReason reason;
  _try(EPSGetConvergedReason(eps, &reason));
  if(reason == EPS_CONVERGED_TOL)
    Message::Info("SLEPc converged in %d iterations", (int)its);
  else if(reason == EPS_DIVERGED_ITS)
    Message::Error("SLEPc diverged after %d iterations", (int)its);
  else if(reason == EPS_DIVERGED_BREAKDOWN)
    Message::Error("SLEPc generic breakdown in method");

  // get number of converged approximate eigenpairs
  PetscInt nconv;
  _try(EPSGetConverged(eps, &nconv));
  Message::Info("SLEPc number of converged eigenpairs: %d", nconv);

  // ignore additional eigenvalues if we get more than what we asked
  if(nconv > (_realified() ? 2 * nev : nev))
    nconv = _realified() ? 2 * nev : nev;

  // print eigenvalues and store eigenvectors in DofData
  _storeEigenVectors(DofData_P, nconv, eps, NULL, NULL,
                     filterExpressionIndex, nev);

  _try(EPSDestroy(&eps));
}

static void _quadraticEVP(struct DofData *DofData_P, int numEigenValues,
                          double shift_r, double shift_i,
                          int filterExpressionIndex)
{
  Message::Info("Solving quadratic eigenvalue problem using PEP");

  // GetDP notation: -w^2 M3 x + iw M2 x + M1 x = 0
  // SLEPC notations for quadratic EVP: (\lambda^2 A[2] + \lambda A[1] + A[0]) x
  // = 0

  PEP pep;
  ST st;
  KSP ksp;
  PC pc;
  PEPType type;

  Mat A[3] = {DofData_P->M1.M, DofData_P->M2.M, DofData_P->M3.M};

  _try(PEPCreate(PETSC_COMM_WORLD, &pep));
  _try(PEPSetOperators(pep, 3, A));
  _try(PEPSetProblemType(pep, PEP_GENERAL));

  // set some default options
  if(numEigenValues)
    _try(PEPSetDimensions(pep, numEigenValues, PETSC_DECIDE, PETSC_DECIDE));
  _try(PEPSetTolerances(pep, 1.e-6, 100));
  _try(PEPSetType(pep, PEPTOAR));
  _try(PEPGetST(pep, &st));
  _try(STSetType(st, STSINVERT));
  _try(PEPSetWhichEigenpairs(pep, PEP_TARGET_MAGNITUDE));
  _try(STGetKSP(st, &ksp));
  _try(KSPSetType(ksp, KSPPREONLY));
  _try(KSPGetPC(ksp, &pc));
  _try(PCSetType(pc, PCLU));
#if defined(PETSC_HAVE_MUMPS)
  _try(PCFactorSetMatSolverType(pc, "mumps"));
#endif
  _try(PEPMonitorSet(pep, _myPepMonitor, NULL, NULL));
#if defined(PETSC_USE_COMPLEX)
  PetscScalar shift = shift_r + PETSC_i * shift_i;
#else
  PetscScalar shift = shift_r;
  Message::Warning(
    "Imaginary part of shift discarded: use PETSc with complex numbers");
#endif
  _try(PEPSetTarget(pep, shift));

  _try(PEPSetScale(pep, PEP_SCALE_SCALAR, PETSC_DECIDE, NULL, NULL,
                   PETSC_DECIDE, PETSC_DECIDE));

  // override these options at runtime, petsc-style
  _try(PEPSetFromOptions(pep));

  // force options specified directly as arguments
  if(numEigenValues) _setNumEigenValues(pep, numEigenValues);

  // print info
  _try(PEPGetType(pep, &type));
  Message::Info("SLEPc solution method: %s", type);
  PetscInt nev;
  _try(PEPGetDimensions(pep, &nev, NULL, NULL));
  // twice the eigenpairs of a complex system in real arithmetic (see
  // _realified)
  if(_realified())
    _try(PEPSetDimensions(pep, 2 * nev, PETSC_DECIDE, PETSC_DECIDE));
  Message::Info("SLEPc number of requested eigenvalues: %d", nev);
  PetscReal tol;
  PetscInt maxit;
  _try(PEPGetTolerances(pep, &tol, &maxit));
  Message::Info("SLEPc stopping condition: tol=%g, maxit=%d", tol, maxit);

  // solve
  _try(PEPSolve(pep));

  // check convergence
  PetscInt its;
  _try(PEPGetIterationNumber(pep, &its));
  PEPConvergedReason reason;
  _try(PEPGetConvergedReason(pep, &reason));
  if(reason == PEP_CONVERGED_TOL)
    Message::Info("SLEPc converged in %d iterations", (int)its);
  else if(reason == PEP_DIVERGED_ITS)
    Message::Error("SLEPc diverged after %d iterations", (int)its);
  else if(reason == PEP_DIVERGED_BREAKDOWN)
    Message::Error("SLEPc generic breakdown in method");

  // get number of converged approximate eigenpairs
  PetscInt nconv;
  _try(PEPGetConverged(pep, &nconv));
  Message::Info("SLEPc number of converged eigenpairs: %d", nconv);

  // ignore additional eigenvalues if we get more than what we asked
  if(nconv > (_realified() ? 2 * nev : nev))
    nconv = _realified() ? 2 * nev : nev;

  // print eigenvalues and store eigenvectors in DofData
  _storeEigenVectors(DofData_P, nconv, NULL, pep, NULL,
                     filterExpressionIndex, nev);

  _try(PEPDestroy(&pep));
}

static void _polynomialEVP(struct DofData *DofData_P, int numEigenValues,
                           double shift_r, double shift_i,
                           int filterExpressionIndex)
{
  PEP pep;
  ST st;
  KSP ksp;
  PC pc;

  Message::Info("Solving polynomial eigenvalue problem using PEP");

  _try(PEPCreate(PETSC_COMM_WORLD, &pep));
  if(DofData_P->Flag_Init[6]) {
    Message::Info(
      "Solving polynomial i*w^5 M6 x + w^4 M5 x + -iw^3 M4 x +"
      " -w^2 M3 x + iw M2 x + M1 x = 0 eigenvalue problem using PEP");
    Mat A[6] = {DofData_P->M1.M, DofData_P->M2.M, DofData_P->M3.M,
                DofData_P->M4.M, DofData_P->M5.M, DofData_P->M6.M};
    _try(PEPSetOperators(pep, 6, A));
  }
  if(DofData_P->Flag_Init[5] && !DofData_P->Flag_Init[6]) {
    Message::Info("Solving polynomial w^4 M5 x + -iw^3 M4 x + -w^2 M3 x + "
                  "iw M2 x + M1 x = 0 eigenvalue problem using PEP");
    Mat A[5] = {DofData_P->M1.M, DofData_P->M2.M, DofData_P->M3.M,
                DofData_P->M4.M, DofData_P->M5.M};
    _try(PEPSetOperators(pep, 5, A));
  }
  if(!DofData_P->Flag_Init[5] && !DofData_P->Flag_Init[6]) {
    Message::Info("Solving polynomial -iw^3 M4 x + -w^2 M3 x + iw M2 x + "
                  "M1 x = 0 eigenvalue problem using PEP");
    Mat A[4] = {DofData_P->M1.M, DofData_P->M2.M, DofData_P->M3.M,
                DofData_P->M4.M};
    _try(PEPSetOperators(pep, 4, A));
  }
  _try(PEPSetProblemType(pep, PEP_GENERAL));

  // set some default options
  if(numEigenValues)
    _try(PEPSetDimensions(pep, numEigenValues, PETSC_DECIDE, PETSC_DECIDE));
  _try(PEPSetTolerances(pep, 1.e-6, 100));
  _try(PEPSetType(pep, PEPTOAR));
  _try(PEPGetST(pep, &st));
  _try(STSetType(st, STSINVERT));
  _try(PEPSetWhichEigenpairs(pep, PEP_TARGET_MAGNITUDE));
  _try(STGetKSP(st, &ksp));
  _try(KSPSetType(ksp, KSPPREONLY));
  _try(KSPGetPC(ksp, &pc));
  _try(PCSetType(pc, PCLU));
#if defined(PETSC_HAVE_MUMPS)
  _try(PCFactorSetMatSolverType(pc, "mumps"));
#endif
  _try(PEPMonitorSet(pep, _myPepMonitor, NULL, NULL));
#if defined(PETSC_USE_COMPLEX)
  PetscScalar shift = shift_r + PETSC_i * shift_i;
#else
  PetscScalar shift = shift_r;
#endif
  _try(PEPSetTarget(pep, shift));
  _try(PEPSetFromOptions(pep));

  // force options specified directly as arguments
  if(numEigenValues) _setNumEigenValues(pep, numEigenValues);

  // print info
  PetscInt nev;
  _try(PEPGetDimensions(pep, &nev, NULL, NULL));
  // twice the eigenpairs of a complex system in real arithmetic (see
  // _realified)
  if(_realified())
    _try(PEPSetDimensions(pep, 2 * nev, PETSC_DECIDE, PETSC_DECIDE));
  Message::Info("SLEPc number of requested eigenvalues: %d", nev);
  PetscReal tol;
  PetscInt maxit;
  _try(PEPGetTolerances(pep, &tol, &maxit));
  Message::Info("SLEPc stopping condition: tol=%g, maxit=%d", tol, maxit);
  _try(PEPSetScale(pep, PEP_SCALE_SCALAR, PETSC_DECIDE, NULL, NULL,
                   PETSC_DECIDE, PETSC_DECIDE));

  // solve
  _try(PEPSolve(pep));

  // check convergence
  PetscInt its;
  _try(PEPGetIterationNumber(pep, &its));
  PEPConvergedReason reason;
  _try(PEPGetConvergedReason(pep, &reason));
  if(reason == PEP_CONVERGED_TOL)
    Message::Info("SLEPc converged in %d iterations", (int)its);
  else if(reason == PEP_DIVERGED_ITS)
    Message::Error("SLEPc diverged after %d iterations", (int)its);
  else if(reason == PEP_DIVERGED_BREAKDOWN)
    Message::Error("SLEPc generic breakdown in method");

  // get number of converged approximate eigenpairs
  PetscInt nconv;
  _try(PEPGetConverged(pep, &nconv));
  Message::Info("SLEPc number of converged eigenpairs: %d", nconv);

  // ignore additional eigenvalues if we get more than what we asked
  if(nconv > (_realified() ? 2 * nev : nev))
    nconv = _realified() ? 2 * nev : nev;

  // print eigenvalues and store eigenvectors in DofData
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

static void _rationalEVP(struct DofData *DofData_P, int numEigenValues,
                         double shift_r, double shift_i,
                         int filterExpressionIndex, List_T *RationalCoefsNum,
                         List_T *RationalCoefsDen,
                         List_T *ApplyResolventRealFreqs,
                         struct DofData *DofData_P2)
{
  NEP nep;
  NEPType type;
  const int max_Nchar = 1000;
  char str_coefsNum[6][max_Nchar];
  char str_coefsDen[6][max_Nchar];
  char str_buff[50];
  int NumOperators = 2;

  int Flag_ApplyResolvent = 0;

  int nbApplyResolventRealFreqs = (int)List_Nbr(ApplyResolventRealFreqs);

#if defined(PETSC_USE_COMPLEX)
  PetscScalar shift = shift_r + PETSC_i * shift_i;
#else
  Message::Warning("Discarding imaginary part in shift");
  PetscScalar shift = shift_r;
#endif

  if(List_Nbr(RationalCoefsNum) > 6 || List_Nbr(RationalCoefsDen) > 6) {
    Message::Error(
      "Too many rational terms in nonlinear eigenvalue problem (max = 6)");
    return;
  }

  if(nbApplyResolventRealFreqs > 0) {
    Flag_ApplyResolvent = 1;
    if(nbApplyResolventRealFreqs != DofData_P2->CounterOfRHS)
      Message::Error("Please provide a number of RHS terms equal to the number "
                     "of real pulsations");
  }

  std::vector<PetscScalar> tabCoefsNum[6], tabCoefsDen[6];
  for(int i = 0; i < List_Nbr(RationalCoefsNum); i++) {
    List_T *coefs;
    List_Read(RationalCoefsNum, i, &coefs);
    for(int j = 0; j < List_Nbr(coefs); j++) {
      double c;
      List_Read(coefs, j, &c);
      tabCoefsNum[i].push_back(c);
    }
  }
  for(int i = 0; i < List_Nbr(RationalCoefsDen); i++) {
    List_T *coefs;
    List_Read(RationalCoefsDen, i, &coefs);
    for(int j = 0; j < List_Nbr(coefs); j++) {
      double c;
      List_Read(coefs, j, &c);
      tabCoefsDen[i].push_back(c);
    }
  }

  std::vector<PetscReal> tabApplyResolventRealFreqs;
  if(Flag_ApplyResolvent) {
    for(int i = 0; i < List_Nbr(ApplyResolventRealFreqs); i++) {
      double c;
      List_Read(ApplyResolventRealFreqs, i, &c);
      tabApplyResolventRealFreqs.push_back(c);
    }
  }
  _try(NEPCreate(PETSC_COMM_WORLD, &nep));

  // NLEig1Dof and NLEig2Dof
  if(DofData_P->Flag_Init[7] && DofData_P->Flag_Init[6] &&
     !DofData_P->Flag_Init[5] && !DofData_P->Flag_Init[4] &&
     !DofData_P->Flag_Init[3] && !DofData_P->Flag_Init[2]) {
    NumOperators = 2;
    Mat A[2] = {DofData_P->M7.M, DofData_P->M6.M};
    FN funs[2];
    for(int i = 0; i < 2; i++) {
      _try(FNCreate(PETSC_COMM_WORLD, &funs[i]));
      _try(FNSetType(funs[i], FNRATIONAL));
      _try(FNRationalSetNumerator(funs[i], tabCoefsNum[i].size(),
                                  &tabCoefsNum[i][0]));
      _try(FNRationalSetDenominator(funs[i], tabCoefsDen[i].size(),
                                    &tabCoefsDen[i][0]));
    }
    _try(NEPSetSplitOperator(nep, 2, A, funs, SUBSET_NONZERO_PATTERN));
    for(int i = 0; i < 2; i++) _try(FNDestroy(&funs[i]));
  }
  // NLEig1Dof, NLEig2Dof and  NLEig3Dof
  else if(DofData_P->Flag_Init[7] && DofData_P->Flag_Init[6] &&
          DofData_P->Flag_Init[5] && !DofData_P->Flag_Init[4] &&
          !DofData_P->Flag_Init[3] && !DofData_P->Flag_Init[2]) {
    NumOperators = 3;
    Mat A[3] = {DofData_P->M7.M, DofData_P->M6.M, DofData_P->M5.M};
    FN funs[3];
    for(int i = 0; i < 3; i++) {
      _try(FNCreate(PETSC_COMM_WORLD, &funs[i]));
      _try(FNSetType(funs[i], FNRATIONAL));
      _try(FNRationalSetNumerator(funs[i], tabCoefsNum[i].size(),
                                  &tabCoefsNum[i][0]));
      _try(FNRationalSetDenominator(funs[i], tabCoefsDen[i].size(),
                                    &tabCoefsDen[i][0]));
    }
    _try(NEPSetSplitOperator(nep, 3, A, funs, SUBSET_NONZERO_PATTERN));
    for(int i = 0; i < 3; i++) _try(FNDestroy(&funs[i]));
  }
  // NLEig1Dof, NLEig2Dof, NLEig3Dof and NLEig4Dof
  else if(DofData_P->Flag_Init[7] && DofData_P->Flag_Init[6] &&
          DofData_P->Flag_Init[5] && DofData_P->Flag_Init[4] &&
          !DofData_P->Flag_Init[3] && !DofData_P->Flag_Init[2]) {
    NumOperators = 4;
    Mat A[4] = {DofData_P->M7.M, DofData_P->M6.M, DofData_P->M5.M,
                DofData_P->M4.M};
    FN funs[4];
    for(int i = 0; i < 4; i++) {
      _try(FNCreate(PETSC_COMM_WORLD, &funs[i]));
      _try(FNSetType(funs[i], FNRATIONAL));
      _try(FNRationalSetNumerator(funs[i], tabCoefsNum[i].size(),
                                  &tabCoefsNum[i][0]));
      _try(FNRationalSetDenominator(funs[i], tabCoefsDen[i].size(),
                                    &tabCoefsDen[i][0]));
    }
    _try(NEPSetSplitOperator(nep, 4, A, funs, SUBSET_NONZERO_PATTERN));
    for(int i = 0; i < 4; i++) _try(FNDestroy(&funs[i]));
  }

  // NLEig1Dof, NLEig2Dof, NLEig3Dof, NLEig4Dof and NLEig5Dof
  else if(DofData_P->Flag_Init[7] && DofData_P->Flag_Init[6] &&
          DofData_P->Flag_Init[5] && DofData_P->Flag_Init[4] &&
          DofData_P->Flag_Init[3] && !DofData_P->Flag_Init[2]) {
    NumOperators = 5;
    Mat A[5] = {DofData_P->M7.M, DofData_P->M6.M, DofData_P->M5.M,
                DofData_P->M4.M, DofData_P->M3.M};
    FN funs[5];
    for(int i = 0; i < 5; i++) {
      _try(FNCreate(PETSC_COMM_WORLD, &funs[i]));
      _try(FNSetType(funs[i], FNRATIONAL));
      _try(FNRationalSetNumerator(funs[i], tabCoefsNum[i].size(),
                                  &tabCoefsNum[i][0]));
      _try(FNRationalSetDenominator(funs[i], tabCoefsDen[i].size(),
                                    &tabCoefsDen[i][0]));
    }
    _try(NEPSetSplitOperator(nep, 5, A, funs, SUBSET_NONZERO_PATTERN));
    for(int i = 0; i < 5; i++) _try(FNDestroy(&funs[i]));
  }

  // NLEig1Dof, NLEig2Dof, NLEig3Dof, NLEig4Dof, NLEig5Dof and NLEig6Dof
  else if(DofData_P->Flag_Init[7] && DofData_P->Flag_Init[6] &&
          DofData_P->Flag_Init[5] && DofData_P->Flag_Init[4] &&
          DofData_P->Flag_Init[3] && DofData_P->Flag_Init[2]) {
    NumOperators = 6;
    Mat A[6] = {DofData_P->M7.M, DofData_P->M6.M, DofData_P->M5.M,
                DofData_P->M4.M, DofData_P->M3.M, DofData_P->M2.M};
    FN funs[6];
    for(int i = 0; i < 6; i++) {
      _try(FNCreate(PETSC_COMM_WORLD, &funs[i]));
      _try(FNSetType(funs[i], FNRATIONAL));
      _try(FNRationalSetNumerator(funs[i], tabCoefsNum[i].size(),
                                  &tabCoefsNum[i][0]));
      _try(FNRationalSetDenominator(funs[i], tabCoefsDen[i].size(),
                                    &tabCoefsDen[i][0]));
    }
    _try(NEPSetSplitOperator(nep, 6, A, funs, SUBSET_NONZERO_PATTERN));
    for(int i = 0; i < 6; i++) _try(FNDestroy(&funs[i]));
  }
  else {
    Message::Error("Illegal use of Rational...");
    _try(NEPDestroy(&nep));
    return;
  }

  Message::Info("Solving non-linear eigenvalue problem using slepc NEP");
  Message::Info("Number of Operators %d - Setting %d Rational functions :",
                NumOperators, NumOperators);
  for(int k = 0; k < NumOperators; k++) {
    sprintf(str_coefsNum[k], "num%d(iw)=", k + 1);
    sprintf(str_coefsDen[k], "den%d(iw)=", k + 1);
    for(unsigned int i = 0; i < tabCoefsNum[k].size() - 1; i++) {
      sprintf(str_buff, " (%+.2e)*(iw)^%d +", PetscRealPart(tabCoefsNum[k][i]),
              int(tabCoefsNum[k].size() - 1 - i));
      strcat(str_coefsNum[k], str_buff);
    }
    sprintf(str_buff, " (%+.2e)",
            PetscRealPart(tabCoefsNum[k][tabCoefsNum[k].size() - 1]));
    strcat(str_coefsNum[k], str_buff);
    for(unsigned int i = 0; i < tabCoefsDen[k].size() - 1; i++) {
      sprintf(str_buff, " (%+.2e)*(iw)^%d +", PetscRealPart(tabCoefsDen[k][i]),
              int(tabCoefsDen[k].size() - 1 - i));
      strcat(str_coefsDen[k], str_buff);
    }
    sprintf(str_buff, " (%+.2e)",
            PetscRealPart(tabCoefsDen[k][tabCoefsDen[k].size() - 1]));
    strcat(str_coefsDen[k], str_buff);
    Message::Info(str_coefsNum[k]);
    Message::Info(str_coefsDen[k]);
  }

  if(numEigenValues)
    _try(NEPSetDimensions(nep, numEigenValues, PETSC_DECIDE, PETSC_DECIDE));
  _try(NEPSetTolerances(nep, 1.e-6, PETSC_DEFAULT));
  _try(NEPSetType(nep, NEPNLEIGS));
  _try(NEPSetProblemType(nep, NEP_RATIONAL));
  _try(NEPSetWhichEigenpairs(nep, NEP_TARGET_MAGNITUDE));
  _try(NEPMonitorSet(nep, _myNepMonitor, NULL, NULL));
  _try(NEPSetTarget(nep, shift));
  _try(NEPSetConvergenceTest(nep, NEP_CONV_REL));

  if(Flag_ApplyResolvent) {
    Message::Info("Using full basis variant (required for ApplyResolvent)");
    Message::Info("Using two sided variant  (required for ApplyResolvent)");
    _try(NEPNLEIGSSetFullBasis(nep, PETSC_TRUE));
    _try(NEPNLEIGSSetRestart(nep, 0.5));
    _try(NEPSetTwoSided(nep, PETSC_TRUE));
  }

  _try(NEPSetFromOptions(nep));

  // print info
  _try(NEPGetType(nep, &type));
  Message::Info("SLEPc solution method: %s", type);
  PetscInt nev;
  _try(NEPGetDimensions(nep, &nev, NULL, NULL));
  Message::Info("SLEPc number of requested eigenvalues: %d", nev);
  PetscReal tol;
  PetscInt maxit;
  _try(NEPGetTolerances(nep, &tol, &maxit));
  Message::Info("SLEPc stopping condition: tol=%g, maxit=%d", tol, maxit);

  // solve
  _try(NEPSolve(nep));

  // check convergence
  PetscInt its;
  _try(NEPGetIterationNumber(nep, &its));
  NEPConvergedReason reason;
  _try(NEPGetConvergedReason(nep, &reason));
  if(reason == NEP_CONVERGED_TOL)
    Message::Info("SLEPc converged in %d iterations", (int)its);
  else if(reason == NEP_DIVERGED_ITS)
    Message::Error("SLEPc diverged after %d iterations", (int)its);
  else if(reason == NEP_DIVERGED_BREAKDOWN)
    Message::Error("SLEPc generic breakdown in method");

  // TODO : we could also check left residual here

  // get number of converged approximate eigenpairs
  PetscInt nconv;
  _try(NEPGetConverged(nep, &nconv));
  Message::Info("SLEPc number of converged eigenpairs: %d", nconv);

  // ignore additional eigenvalues if we get more than what we asked
  if(nconv > nev) nconv = nev;

  _storeEigenVectors(DofData_P, nconv, NULL, NULL, nep,
                     filterExpressionIndex);
  // TODO ? : we could print the left eigenvectors as well

  PetscComplex Lambda;
  std::vector<Vec> ListOfExpansionResults;

  if(Flag_ApplyResolvent) {
    Message::Info("A RHS term is available for ApplyResolvent!");
    ListOfExpansionResults.resize(nbApplyResolventRealFreqs);
    for(int i = 0; i < nbApplyResolventRealFreqs; i++) {
      _try(
        MatCreateVecs(DofData_P->M7.M, NULL, &ListOfExpansionResults[i]));
      Lambda = PETSC_i * tabApplyResolventRealFreqs[i];
      Message::Info("Applying Resolvent with real angular frequency : %f",
                    tabApplyResolventRealFreqs[i]);
      _try(NEPApplyResolvent(nep, NULL, Lambda, DofData_P2->ListOfRHS[i].V,
                             ListOfExpansionResults[i]));
    }
    _storeExpansion(DofData_P, nbApplyResolventRealFreqs,
                    tabApplyResolventRealFreqs, ListOfExpansionResults);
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

  // GenerateSeparate[] can create up to six matrices M6, M5, M4, M3, M2, M1
  // such that i*w^5 M6 x + w^4 M5 x + -iw^3 M4 x + -w^2 M3 x + iw M2 x + M1 x =
  // 0 check Flag_Init[i] to see which operators exist.
  if(!DofData_P->Flag_Init[7]) {
    if(!DofData_P->Flag_Init[1] || !DofData_P->Flag_Init[3]) {
      Message::Error("No System available for EigenSolve: check 'DtDt' and "
                     "'GenerateSeparate'");
      return;
    }
    if(!DofData_P->Flag_Init[4] && !DofData_P->Flag_Init[5] &&
       !DofData_P->Flag_Init[6]) {
      if(!DofData_P->Flag_Init[2]) {
        // the shift refers to w^2
        _linearEVP(DofData_P, numEigenValues, shift_r, shift_i,
                   FilterExpressionIndex);
      }
      else {
        // the shift refers to w
        _quadraticEVP(DofData_P, numEigenValues, shift_r, shift_i,
                      FilterExpressionIndex);
      }
    }
    else {
      // the shift refers to w
      _polynomialEVP(DofData_P, numEigenValues, shift_r, shift_i,
                     FilterExpressionIndex);
    }
  }
  else {
#if defined(PETSC_USE_COMPLEX)
    _rationalEVP(DofData_P, numEigenValues, shift_r, shift_i,
                 FilterExpressionIndex, RationalCoefsNum, RationalCoefsDen,
                 ApplyResolventRealFreqs, DofData_P2);
#else
    Message::Error("Please compile Petsc/Slepc with complex arithmetic for non "
                   "linear EVP support!");
#endif
  }
}

#endif
