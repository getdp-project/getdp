// GetDP - Copyright (C) 1997-2027 P. Dular and C. Geuzaine, University of Liège
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.
//
// Contributor(s):
//   Johan Gyselinck
//   Ruth Sabariego
//

#include <map>
#include <stdarg.h>
#include <vector>
#include <algorithm>
#include <unordered_set>
#include <stdint.h>
#include <stdlib.h>
#include <set>
#include <complex>
#include <sstream>
#include <string.h>
#include <math.h>
#include "GetDPVersion.h"
#include "ProData.h"
#include "DofData.h"
#include "Cal_AssembleTerm.h"
#include "GeoData.h"
#include "ExtendedGroup.h"
#include "ListUtils.h"
#include "TreeUtils.h"
#include "MallocUtils.h"
#include "Message.h"
#include "ProParser.h"
#include "OS.h"

#if defined(HAVE_MPI)
#include <mpi.h>
#endif

#define TWO_PI 6.2831853071795865

FILE *File_PRE = 0;
static FILE *File_RES = 0, *File_TMP = 0;

// Hash index of the Dofs of a DofData, i.e. of its DofTree while the Dofs are
// being defined and of its sorted DofList afterwards: looking Dofs up in the
// avl tree or by binary search in the list is cache-unfriendly and dominated
// the pre-processing, assembly and post-processing times on large meshes. The
// index is rebuilt (lazily) when its container changes, and grown when Dofs are
// added to the tree with Dof_Add.
struct DofIndex {
  const void *container; // DofTree or DofList
  int n; // number of Dofs in the index
  std::vector<struct Dof *> slots; // open addressing, linear probing
};

static inline uint64_t Dof_Hash(const struct Dof *Dof_P)
{
  uint64_t h = (uint64_t)Dof_P->Entity * 0x9E3779B97F4A7C15ULL;
  h ^= ((uint64_t)(uint32_t)Dof_P->NumType << 32 |
        (uint64_t)(uint32_t)Dof_P->Harmonic) * 0xC2B2AE3D27D4EB4FULL;
  return h ^ (h >> 29);
}

static void DofIndex_Insert(struct DofIndex *I, struct Dof *Dof_P)
{
  size_t mask = I->slots.size() - 1, i = Dof_Hash(Dof_P) & mask;
  while(I->slots[i]) i = (i + 1) & mask;
  I->slots[i] = Dof_P;
  I->n++;
}

static void DofIndex_Reserve(struct DofIndex *I, int n)
{
  // keep the load factor below 1/2
  size_t size = 1024;
  while(size < 2 * (size_t)n) size *= 2;
  if(size <= I->slots.size()) return;
  std::vector<struct Dof *> old;
  old.swap(I->slots);
  I->slots.assign(size, (struct Dof *)NULL);
  I->n = 0;
  for(auto Dof_P : old)
    if(Dof_P) DofIndex_Insert(I, Dof_P);
}

static struct DofIndex *DofIndex_Reset(struct DofData *DofData_P,
                                       const void *container, int n)
{
  if(!DofData_P->DofIndex) DofData_P->DofIndex = new struct DofIndex;
  struct DofIndex *I = DofData_P->DofIndex;
  I->container = container;
  I->n = 0;
  I->slots.clear();
  DofIndex_Reserve(I, n);
  return I;
}

static struct DofIndex *DofIndex_Tree;
static void DofIndex_InsertFromTree(void *a, void *b)
{
  DofIndex_Insert(DofIndex_Tree, (struct Dof *)a);
}

// index of the DofTree (if tree is true) or of the DofList of DofData_P, valid
// as long as the container is not modified other than by Dof_Add
static struct DofIndex *Dof_GetIndex(struct DofData *DofData_P, bool tree)
{
  struct DofIndex *I = DofData_P->DofIndex;
  if(tree) {
    if(!DofData_P->DofTree) return NULL;
    int n = Tree_Nbr(DofData_P->DofTree);
    if(I && I->container == DofData_P->DofTree && I->n == n) return I;
    I = DofIndex_Reset(DofData_P, DofData_P->DofTree, n);
    DofIndex_Tree = I;
    Tree_Action(DofData_P->DofTree, DofIndex_InsertFromTree);
  }
  else {
    if(!DofData_P->DofList) return NULL;
    int n = List_Nbr(DofData_P->DofList);
    if(I && I->container == DofData_P->DofList && I->n == n) return I;
    I = DofIndex_Reset(DofData_P, DofData_P->DofList, n);
    for(int i = 0; i < n; i++)
      DofIndex_Insert(I, (struct Dof *)List_Pointer(DofData_P->DofList, i));
  }
  return I;
}

// replaces Tree_PQuery(DofData_P->DofTree, Dof_P) if tree is true, and
// List_PQuery(DofData_P->DofList, Dof_P, fcmp_Dof) otherwise
static struct Dof *Dof_Find(struct DofData *DofData_P, struct Dof *Dof_P,
                            bool tree)
{
  struct DofIndex *I = Dof_GetIndex(DofData_P, tree);
  if(!I) return NULL;
  size_t mask = I->slots.size() - 1, i = Dof_Hash(Dof_P) & mask;
  while(struct Dof *D = I->slots[i]) {
    if(D->NumType == Dof_P->NumType && D->Entity == Dof_P->Entity &&
       D->Harmonic == Dof_P->Harmonic)
      return D;
    i = (i + 1) & mask;
  }
  return NULL;
}

// replaces Tree_Add(DofData_P->DofTree, Dof_P), keeping the index up to date
static struct Dof *Dof_Add(struct DofData *DofData_P, struct Dof *Dof_P)
{
  struct DofIndex *I = Dof_GetIndex(DofData_P, true);
  struct Dof *D = (struct Dof *)Tree_Add(DofData_P->DofTree, Dof_P);
  DofIndex_Reserve(I, I->n + 1);
  DofIndex_Insert(I, D);
  return D;
}

int fcmp_Dof(const void *a, const void *b)
{
  const struct Dof *x = (const struct Dof *)a, *y = (const struct Dof *)b;

  if(x->NumType != y->NumType) return x->NumType - y->NumType;
  // (the numbers of the entities are in 64 bits)
  if(x->Entity != y->Entity) return (x->Entity < y->Entity) ? -1 : 1;
  return x->Harmonic - y->Harmonic;
}

void Dof_InitDofData(struct DofData *DofData_P, int Num, int ResolutionIndex,
                     int SystemIndex, char *Name_SolverDataFile)
{
  static int lastId = 0; // (see DofData::Id)
  int Index;

  DofData_P->Num = Num;
  DofData_P->Id = ++lastId;

  DofData_P->ResolutionIndex = ResolutionIndex;
  DofData_P->SystemIndex = SystemIndex;

  DofData_P->FunctionSpaceIndex = NULL;
  DofData_P->TimeFunctionIndex = List_Create(10, 5, sizeof(int));
  Index = 0;
  List_Add(DofData_P->TimeFunctionIndex, &Index);
  DofData_P->Pulsation = NULL;
  DofData_P->Val_Pulsation = NULL;
  DofData_P->NbrHar = 1;

  DofData_P->NbrAnyDof = 0;
  DofData_P->NbrDof = 0;
  DofData_P->DofTree = Tree_Create(sizeof(struct Dof), fcmp_Dof);
  DofData_P->DofList = NULL;
  DofData_P->DofIndex = NULL;

  DofData_P->SolverDataFileName = Name_SolverDataFile;
  DofData_P->HasSubdomain = false;
  DofData_P->NbrAuxiliaryDofs = 0;
  DofData_P->AuxiliaryDofsDefined = false;
  DofData_P->Flag_RHS = 0;
  DofData_P->Flag_JacWithA = 0;
  DofData_P->GenerateGroups = NULL;
  DofData_P->Flag_ListOfRHS = 0;
  DofData_P->TotalNumberOfRHS = 0;

  DofData_P->Flag_Init[0] = 0;
  DofData_P->Flag_Init[1] = 0;
  DofData_P->Flag_Init[2] = 0;
  DofData_P->Flag_Init[3] = 0;
  DofData_P->Flag_Init[4] = 0;
  DofData_P->Flag_Init[5] = 0;
  DofData_P->Flag_Init[6] = 0;
  DofData_P->Flag_Init[7] = 0;

  DofData_P->Flag_Only = 0;
  DofData_P->Flag_InitOnly[0] = 0;
  DofData_P->Flag_InitOnly[1] = 0;
  DofData_P->Flag_InitOnly[2] = 0;

  DofData_P->OnlyTheseMatrices = NULL;
  DofData_P->Flag_MHMoving = 0;
  DofData_P->Flag_MHMovingInSystem = 0;
  DofData_P->MHMovingGroup = NULL;

  DofData_P->Flag_PastSteps = 0;
  DofData_P->UpdateInitialized = 0;
  DofData_P->PastStepsUsed = 0;

  DofData_P->Solutions = NULL;
  DofData_P->CurrentSolution = NULL;

  DofData_P->CorrectionSolutions.Flag = 0;
  DofData_P->CorrectionSolutions.AllSolutions = NULL;

  DofData_P->DummyDof = NULL;
}

void Dof_FreeDofData(struct DofData *DofData_P)
{
  Message::Debug("Freeing DofData %d", DofData_P->Num);

  List_Delete(DofData_P->FunctionSpaceIndex);
  List_Delete(DofData_P->TimeFunctionIndex);
  List_Delete(DofData_P->Pulsation);
  Tree_Delete(DofData_P->DofTree);
  List_Delete(DofData_P->DofList);
  delete DofData_P->DofIndex;
  DofData_P->DofIndex = NULL;
  Free(DofData_P->DummyDof);

  if(DofData_P->Solutions) {
    for(int i = 0; i < List_Nbr(DofData_P->Solutions); i++) {
      Solution *Solution_P =
        (struct Solution *)List_Pointer(DofData_P->Solutions, i);
      if(Solution_P->SolutionExist) {
        LinAlg_DestroyVector(&Solution_P->x);
        Free(Solution_P->TimeFunctionValues);
        Solution_P->TimeFunctionValues = NULL;
        Solution_P->SolutionExist = 0;
      }
    }
    List_Delete(DofData_P->Solutions);
  }

  List_Delete(DofData_P->OnlyTheseMatrices);
  List_Delete(DofData_P->GenerateGroups);
  for(std::size_t i = 0; i < DofData_P->ListOfRHS.size(); i++)
    LinAlg_DestroyVector(&DofData_P->ListOfRHS[i]);
  std::vector<gVector>().swap(DofData_P->ListOfRHS);

  if(DofData_P->Flag_MHMoving) {
    LinAlg_DestroyMatrix(&DofData_P->A_MH_moving);
    LinAlg_DestroyVector(&DofData_P->b_MH_moving);
  }

  if(DofData_P->Flag_Init[0] == 1 || DofData_P->Flag_Init[0] == 2) {
    LinAlg_DestroyMatrix(&DofData_P->A);
    LinAlg_DestroyVector(&DofData_P->b);
    LinAlg_DestroyVector(&DofData_P->res);
    LinAlg_DestroyVector(&DofData_P->dx);
    LinAlg_DestroySolver(&DofData_P->Solver);
  }

  if(DofData_P->Flag_Init[0] == 2) { LinAlg_DestroyMatrix(&DofData_P->Jac); }

  if(DofData_P->Flag_PastSteps) {
    LinAlg_DestroyVector(&DofData_P->PastSteps);
    LinAlg_DestroyVector(&DofData_P->DtRows);
  }

  // (the matrices of GenerateSeparate that have been created)
  for(int k = 1; k <= 7; k++) {
    if(DofData_P->Flag_Init[k] != 1) continue;
    gMatrix *M;
    gVector *m;
    List_T **ms;
    Cal_GetSeparate(DofData_P, k, &M, &m, &ms);
    LinAlg_DestroyMatrix(M);
    LinAlg_DestroyVector(m);
    for(int i = 0; i < List_Nbr(*ms); i++)
      LinAlg_DestroyVector((gVector *)List_Pointer(*ms, i));
    List_Delete(*ms);
  }

  // (the matrices of GenerateOnly that have been created)
  for(int k = 1; k <= 3; k++) {
    if(DofData_P->Flag_InitOnly[k - 1] != 2) continue;
    gMatrix *A;
    gVector *b;
    Dof_GetOnlyMatrix(DofData_P, k, &A, &b);
    LinAlg_DestroyMatrix(A);
    LinAlg_DestroyVector(b);
  }

  // TODO: handle MH data and CorrectionSolutions
}

// Files ...

// In parallel, when each rank only has the Dofs and the elements of its part of
// the mesh, the .pre file is made of sections written by the ranks, one after
// the other: for each system the Dofs of each rank, then the edges and facets
// of the elements of each rank (see Geo_WriteFilePRE). The number of sections
// follows the number of systems in the file (it is 1 without it); a Dof that
// several ranks have is in the section of each of them. The ranks prepare
// their sections in SectionPRE and write them at the same time (MPI-IO).
//
// The file ends with the positions of these sections ($Sections: for each
// group of sections written together, the position of the section of each
// rank and of the end of the last one), followed by the position of this
// index. A run on the same number of ranks, after the pre-processing, uses it
// to read only the section of each rank (see Dof_ReadsOwnSectionsPRE).
static std::string Name_PRE, SectionPRE;
static int NbrSectionsPRE = 1;
static std::vector<std::vector<long long> > PositionsPRE;

void Dof_PrintfPRE(const char *fmt, ...)
{
  char str[1024];
  va_list args;
  va_start(args, fmt);
  int n = vsnprintf(str, sizeof(str), fmt, args);
  va_end(args);
  SectionPRE.append(str, std::min(n, (int)sizeof(str) - 1));
}

// writes the sections prepared by all the ranks (byRank), or the one of the
// rank that writes the file
void Dof_WriteSectionPRE(bool byRank)
{
  if(byRank) {
    std::vector<long long> positions;
    Message::WriteParallelSections(File_PRE, Name_PRE.c_str(), SectionPRE,
                                   &positions);
    if(!positions.empty()) PositionsPRE.push_back(positions);
  }
  else if(File_PRE && !SectionPRE.empty())
    fwrite(&SectionPRE[0], 1, SectionPRE.size(), File_PRE);
  std::string().swap(SectionPRE);
}

static bool Dof_SectionsByRankPRE()
{ return Dof_UseLocalDofs() && !Run.AllDofsOnFirstRank; }

void Dof_WriteIndexPRE()
{
  if(!File_PRE || PositionsPRE.empty()) return;
  long long index = ftell(File_PRE);
  fprintf(File_PRE, "$Sections\n%d %d\n", (int)PositionsPRE.size(),
          (int)PositionsPRE[0].size() - 1);
  for(auto &positions : PositionsPRE) {
    for(long long p : positions) fprintf(File_PRE, "%lld ", p);
    fprintf(File_PRE, "\n");
  }
  fprintf(File_PRE, "$EndSections\n%020lld\n", index);
}

static void Dof_ReadIndexPRE()
{
  PositionsPRE.clear();
  long long here = ftell(File_PRE), index = -1;
  char String[256];
  int nbr = 0, np = 0;
  if(!fseek(File_PRE, -21, SEEK_END) && fscanf(File_PRE, "%lld", &index) == 1 &&
     index > 0 && !fseek(File_PRE, index, SEEK_SET) &&
     fgets(String, sizeof(String), File_PRE) &&
     !strncmp(String, "$Sections", 9) &&
     fscanf(File_PRE, "%d %d", &nbr, &np) == 2) {
    PositionsPRE.assign(nbr, std::vector<long long>(np + 1));
    for(auto &positions : PositionsPRE)
      for(long long &p : positions)
        if(fscanf(File_PRE, "%lld", &p) != 1) nbr = 0;
    if(!nbr) PositionsPRE.clear();
  }
  fseek(File_PRE, here, SEEK_SET);
}

// After the pre-processing, a run on the number of ranks that wrote the
// sections of the .pre file gives each rank what it had: the Dofs and the part
// of the mesh of its partition (which is the same if the mesh is, see
// Geo_ReadFilePRE). On another number of ranks, or if a rank needs them all,
// all the sections are read and merged.
bool Dof_ReadsOwnSectionsPRE()
{
  return !Opt.Pre && Dof_UseLocalDofs() && !PositionsPRE.empty() &&
         NbrSectionsPRE == Message::GetCommSize();
}

// Moves from the sections of the other ranks to the section of this rank, or
// to what follows the sections.
void Dof_SkipOtherSectionsPRE()
{
  long long here = ftell(File_PRE);
  const int me = Message::GetCommRank(), np = Message::GetCommSize();
  for(auto &positions : PositionsPRE) {
    if(here < positions[0] || here >= positions[np]) continue;
    if(here < positions[me])
      fseek(File_PRE, positions[me], SEEK_SET);
    else if(here >= positions[me + 1])
      fseek(File_PRE, positions[np], SEEK_SET);
    return;
  }
}

void Dof_OpenFile(int Type, const char *Name, const char *Mode)
{
  if(Type == DOF_PRE) {
    PositionsPRE.clear();
    // all the ranks need the name of the file they write together
    Name_PRE = std::string(Name) + ".pre";
  }

  if((Message::GetIsCommWorld() && Message::GetCommRank()) &&
     (Mode[0] == 'w' || Mode[0] == 'a')) {
    switch(Type) {
    case DOF_PRE: File_PRE = 0; break;
    case DOF_RES: File_RES = 0; break;
    case DOF_TMP: File_RES = 0; break;
    default: break;
    }
    return;
  }

  const char *Extension;
  char FileName[GETDP_MAX_PATH];
  FILE *File_X;

  switch(Type) {
  case DOF_PRE: Extension = ".pre"; break;
  case DOF_RES: Extension = ""; break;
  case DOF_TMP: Extension = ""; break;
  default: Extension = ".pre"; break;
  }

  strcpy(FileName, Name);
  strcat(FileName, Extension);

  if(!(File_X = FOpen(FileName, Mode)))
    Message::Error("Unable to open file '%s'", FileName);

  switch(Type) {
  case DOF_PRE: File_PRE = File_X; break;
  case DOF_RES: File_RES = File_X; break;
  case DOF_TMP:
    File_TMP = File_RES;
    File_RES = File_X;
    break;
  default: break;
  }
}

void Dof_CloseFile(int Type)
{
  switch(Type) {
  case DOF_PRE:
    if(File_PRE) fclose(File_PRE);
    break;
  case DOF_RES:
    if(File_RES) fclose(File_RES);
    break;
  case DOF_TMP:
    if(File_RES) fclose(File_RES);
    File_RES = File_TMP;
    break;
  }
}

void Dof_WriteFilePRE0(int Num_Resolution, char *Name_Resolution,
                       int Nbr_DofData)
{
  if(Message::GetIsCommWorld() && Message::GetCommRank()) return;

  fprintf(File_PRE, "$Resolution /* '%s' */\n", Name_Resolution);
  fprintf(File_PRE, "%d %d %d\n", Num_Resolution, Nbr_DofData,
          Dof_SectionsByRankPRE() ? Message::GetCommSize() : 1);
  fprintf(File_PRE, "$EndResolution\n");
}

void Dof_ReadFilePRE0(int *Num_Resolution, int *Nbr_DofData)
{
  Message::Barrier();

  char String[256];

  do {
    if(!fgets(String, sizeof(String), File_PRE)) break;
    if(feof(File_PRE)) break;
  } while(String[0] != '$');

  if(feof(File_PRE)) {
    Message::Error("$Resolution field not found in file");
    return;
  }

  if(!strncmp(&String[1], "Resolution", 10)) {
    NbrSectionsPRE = 1;
    if(!fgets(String, sizeof(String), File_PRE) ||
       sscanf(String, "%d %d %d", Num_Resolution, Nbr_DofData,
              &NbrSectionsPRE) < 2) {
      Message::Error("Could not read resolution data");
      return;
    }
    if(NbrSectionsPRE > 1) Dof_ReadIndexPRE();
  }

  do {
    if(!fgets(String, sizeof(String), File_PRE) || feof(File_PRE)) {
      Message::Error("Premature end of file");
      break;
    }
  } while(String[0] != '$');
}

// Binary format of the Dofs in .pre files (written with -bin): for each Dof,
// the 6 integers {NumType, Entity, Harmonic, Type, a, b}, in 64 bits (Entity
// and EntityRef are numbers of entities of the mesh), followed by the
// doubles d of its type, scalars being always stored as (real, imaginary):
//   DOF_UNKNOWN:             a = NumDof, b = PartitionOrNonLocal
//   DOF_FIXEDWITHASSOCIATE:  a = NumDof, b = TimeFunctionIndex, d = Val
//   DOF_FIXED:               b = TimeFunctionIndex, d = Val
//   DOF_FIXED_SOLVE:         b = TimeFunctionIndex
//   DOF_FIXEDWITHASSOCIATE_SOLVE: a = NumDof, b = TimeFunctionIndex
//   DOF_UNKNOWN_INIT:        a = NumDof, b = PartitionOrNonLocal, d = Val, Val2
//   DOF_LINK, DOF_LINKCPLX:  b = EntityRef, d = Coef, Coef2
static int Dof_BinaryPRE = 0;

static int Dof_NbrDoublesPRE(int Type)
{
  switch(Type) {
  case DOF_FIXEDWITHASSOCIATE:
  case DOF_FIXED:
  case DOF_LINK:
  case DOF_LINKCPLX: return 2;
  case DOF_UNKNOWN_INIT: return 4;
  default: return 0;
  }
}

static void Dof_GetScalarPRE(gScalar *S, double *d)
{
  d[1] = 0.;
  if(gSCALAR_SIZE == 2)
    LinAlg_GetComplexInScalar(&d[0], &d[1], S);
  else
    LinAlg_GetDoubleInScalar(&d[0], S);
}

static void Dof_WriteDofBinaryPRE(struct Dof *Dof_P)
{
  long long i[6] = {
    Dof_P->NumType, Dof_P->Entity, Dof_P->Harmonic, Dof_P->Type, 0, 0};
  double d[4] = {0., 0., 0., 0.};
  switch(Dof_P->Type) {
  case DOF_UNKNOWN:
    i[4] = Dof_P->Case.Unknown.NumDof;
    i[5] = Dof_P->Case.Unknown.PartitionOrNonLocal;
    break;
  case DOF_FIXEDWITHASSOCIATE:
    i[4] = Dof_P->Case.FixedAssociate.NumDof;
    i[5] = Dof_P->Case.FixedAssociate.TimeFunctionIndex;
    Dof_GetScalarPRE(&Dof_P->Val, d);
    break;
  case DOF_FIXED:
    i[5] = Dof_P->Case.FixedAssociate.TimeFunctionIndex;
    Dof_GetScalarPRE(&Dof_P->Val, d);
    break;
  case DOF_FIXED_SOLVE:
    i[5] = Dof_P->Case.FixedAssociate.TimeFunctionIndex;
    break;
  case DOF_FIXEDWITHASSOCIATE_SOLVE:
    i[4] = Dof_P->Case.FixedAssociate.NumDof;
    i[5] = Dof_P->Case.FixedAssociate.TimeFunctionIndex;
    break;
  case DOF_UNKNOWN_INIT:
    i[4] = Dof_P->Case.Unknown.NumDof;
    i[5] = Dof_P->Case.Unknown.PartitionOrNonLocal;
    Dof_GetScalarPRE(&Dof_P->Val, d);
    Dof_GetScalarPRE(&Dof_P->Val2, d + 2);
    break;
  case DOF_LINK:
  case DOF_LINKCPLX:
    i[5] = Dof_P->Case.Link.EntityRef;
    d[0] = Dof_P->Case.Link.Coef;
    d[1] = (Dof_P->Type == DOF_LINKCPLX) ? Dof_P->Case.Link.Coef2 : 0.;
    break;
  }
  SectionPRE.append((const char *)i, 6 * sizeof(long long));
  SectionPRE.append((const char *)d,
                    Dof_NbrDoublesPRE(Dof_P->Type) * sizeof(double));
}

static bool Dof_ReadDofBinaryPRE(struct Dof *Dof_P)
{
  long long i[6];
  double d[4];
  if(fread(i, sizeof(long long), 6, File_PRE) != 6) {
    Message::Error("Could not read dof");
    return false;
  }
  Dof_P->NumType = (int)i[0];
  Dof_P->Entity = i[1];
  Dof_P->Harmonic = (int)i[2];
  Dof_P->Type = (int)i[3];
  int n = Dof_NbrDoublesPRE(Dof_P->Type);
  if(n && (int)fread(d, sizeof(double), n, File_PRE) != n) {
    Message::Error("Could not read dof");
    return false;
  }
  switch(Dof_P->Type) {
  case DOF_UNKNOWN:
    Dof_P->Case.Unknown.NumDof = i[4];
    Dof_P->Case.Unknown.PartitionOrNonLocal = (int)i[5];
    break;
  case DOF_FIXEDWITHASSOCIATE:
    Dof_P->Case.FixedAssociate.NumDof = i[4];
    Dof_P->Case.FixedAssociate.TimeFunctionIndex = (int)i[5];
    LinAlg_SetScalar(&Dof_P->Val, d);
    break;
  case DOF_FIXEDWITHASSOCIATE_SOLVE:
    Dof_P->Case.FixedAssociate.NumDof = i[4];
    Dof_P->Case.FixedAssociate.TimeFunctionIndex = (int)i[5];
    break;
  case DOF_FIXED:
  case DOF_FIXED_SOLVE:
    Dof_P->Case.FixedAssociate.TimeFunctionIndex = (int)i[5];
    if(n) LinAlg_SetScalar(&Dof_P->Val, d);
    break;
  case DOF_UNKNOWN_INIT:
    Dof_P->Case.Unknown.NumDof = i[4];
    Dof_P->Case.Unknown.PartitionOrNonLocal = (int)i[5];
    LinAlg_SetScalar(&Dof_P->Val, d);
    LinAlg_SetScalar(&Dof_P->Val2, d + 2);
    break;
  case DOF_LINK:
  case DOF_LINKCPLX:
    Dof_P->Case.Link.EntityRef = i[5];
    Dof_P->Case.Link.Coef = d[0];
    Dof_P->Case.Link.Coef2 = d[1];
    Dof_P->Case.Link.Dof = NULL;
    break;
  }
  return true;
}

static void Dof_WriteDofPRE(void *a, void *b);

// the Dofs of the subdomain of a rank (see Dof_AddSubdomainDof), sorted and
// each one once
static void Dof_SortSubdomainDofs(struct DofData *DofData_P)
{
  std::vector<std::pair<int, long long> > &dofs = DofData_P->SubdomainDofs;
  std::sort(dofs.begin(), dofs.end());
  dofs.erase(std::unique(dofs.begin(), dofs.end()), dofs.end());
}

// The Dofs of the subdomain of each rank, with the overlap of the mesh
// partitions, are written after the Dofs of a system ($SubdomainDofs: the rank,
// the number of ranks and the number of Dofs, then their basis function and
// entity), for a later run on the same number of ranks (-cal after -pre): each
// rank in its section, or the first rank for all the ranks if it writes the
// whole file (-all-dofs)
static void Dof_WriteSubdomainDofsPRE(int rank, const long long *pairs, int n)
{
  Dof_PrintfPRE("$SubdomainDofs\n%d %d %d%s\n", rank, Message::GetCommSize(), n,
                Dof_BinaryPRE ? " binary" : "");
  if(Dof_BinaryPRE) {
    SectionPRE.append((const char *)pairs, 2 * n * sizeof(long long));
    Dof_PrintfPRE("\n");
  }
  else
    for(int i = 0; i < n; i++)
      Dof_PrintfPRE("%lld %lld\n", pairs[2 * i], pairs[2 * i + 1]);
  Dof_PrintfPRE("$EndSubdomainDofs\n");
}

void Dof_WriteFilePRE(struct DofData *DofData_P)
{
  // each rank writes its Dofs, or the rank that writes the file writes them all
  const bool byRank = Dof_SectionsByRankPRE();

  // (as pairs, gathered on the first rank if it writes them all)
  std::vector<long long> subdomain;
  std::vector<int> sizes;
  const bool subdomains = Opt.MeshSubdomains && Message::GetCommSize() > 1 &&
                          Message::GetIsCommWorld();
  if(subdomains) {
    Dof_SortSubdomainDofs(DofData_P);
    for(auto &d : DofData_P->SubdomainDofs)
      subdomain.insert(subdomain.end(), {(long long)d.first, d.second});
    sizes.push_back((int)DofData_P->SubdomainDofs.size());
    if(!byRank) {
      Message::Gather(sizes, false);
      Message::Gather(subdomain, false);
    }
  }

  if(!byRank && Message::GetIsCommWorld() && Message::GetCommRank()) return;

  int i, Nbr_Index;
  struct Dof *Dof_P0;

  Dof_PrintfPRE("$DofData /* #%d */\n", DofData_P->Num);

  Dof_PrintfPRE("%d %d\n", DofData_P->ResolutionIndex,
          DofData_P->SystemIndex);

  Nbr_Index = List_Nbr(DofData_P->FunctionSpaceIndex);
  Dof_PrintfPRE("%d", Nbr_Index);
  for(i = 0; i < Nbr_Index; i++)
    Dof_PrintfPRE(" %d",
            *((int *)List_Pointer(DofData_P->FunctionSpaceIndex, i)));
  Dof_PrintfPRE("\n");

  Nbr_Index = List_Nbr(DofData_P->TimeFunctionIndex);
  Dof_PrintfPRE("%d", Nbr_Index);
  for(i = 0; i < Nbr_Index; i++)
    Dof_PrintfPRE(" %d",
            *((int *)List_Pointer(DofData_P->TimeFunctionIndex, i)));
  Dof_PrintfPRE("\n");

  // the first unknown of each mesh partition (a single 0 by the previous
  // versions)
  if(DofData_P->PartitionSplit.empty())
    Dof_PrintfPRE("1 0");
  else {
    Dof_PrintfPRE("%d", (int)DofData_P->PartitionSplit.size());
    for(long long split : DofData_P->PartitionSplit)
      Dof_PrintfPRE(" %lld", split);
  }
  Dof_PrintfPRE("\n");

  // with -bin, the Dofs are written in binary (see Dof_WriteDofPRE)
  Dof_BinaryPRE = Opt.Binary;
  Dof_PrintfPRE("%d %lld%s\n",
                (DofData_P->DofTree) ? Tree_Nbr(DofData_P->DofTree) :
                                       DofData_P->NbrAnyDof,
                DofData_P->NbrDof, Dof_BinaryPRE ? " binary" : "");

  if(DofData_P->DofTree)
    Tree_Action(DofData_P->DofTree, Dof_WriteDofPRE);
  else {
    if(DofData_P->NbrAnyDof) {
      Dof_P0 = (struct Dof *)List_Pointer(DofData_P->DofList, 0);
      for(i = 0; i < DofData_P->NbrAnyDof; i++)
        Dof_WriteDofPRE(Dof_P0 + i, NULL);
    }
  }
  if(Dof_BinaryPRE) Dof_PrintfPRE("\n");
  if(subdomains) {
    if(byRank)
      Dof_WriteSubdomainDofsPRE(Message::GetCommRank(), subdomain.data(),
                                sizes[0]);
    else
      for(std::size_t r = 0, k = 0; r < sizes.size(); k += 2 * sizes[r++])
        Dof_WriteSubdomainDofsPRE(r, subdomain.data() + k, sizes[r]);
  }
  Dof_PrintfPRE("$EndDofData\n");
  Dof_WriteSectionPRE(byRank);
}

static void Dof_PrintScalarPRE(gScalar *S)
{
  double d[2];
  Dof_GetScalarPRE(S, d);
  if(gSCALAR_SIZE == 2)
    Dof_PrintfPRE("%.17g %.17g", d[0], d[1]);
  else
    Dof_PrintfPRE("%.17g", d[0]);
}

static void Dof_WriteDofPRE(void *a, void *b)
{
  struct Dof *Dof_P;

  Dof_P = (struct Dof *)a;

  if(Dof_BinaryPRE) {
    Dof_WriteDofBinaryPRE(Dof_P);
    return;
  }

  Dof_PrintfPRE("%d %lld %d %d ", Dof_P->NumType, Dof_P->Entity,
                Dof_P->Harmonic, Dof_P->Type);

  switch(Dof_P->Type) {
  case DOF_UNKNOWN:
    Dof_PrintfPRE("%lld %d\n", Dof_P->Case.Unknown.NumDof,
                  Dof_P->Case.Unknown.PartitionOrNonLocal);
    break;
  case DOF_FIXEDWITHASSOCIATE:
    Dof_PrintfPRE("%lld ", Dof_P->Case.FixedAssociate.NumDof);
    Dof_PrintScalarPRE(&Dof_P->Val);
    Dof_PrintfPRE(" %d\n", Dof_P->Case.FixedAssociate.TimeFunctionIndex);
    break;
  case DOF_FIXED:
    Dof_PrintScalarPRE(&Dof_P->Val);
    Dof_PrintfPRE(" %d\n", Dof_P->Case.FixedAssociate.TimeFunctionIndex);
    break;
  case DOF_FIXED_SOLVE:
    Dof_PrintfPRE("%d\n", Dof_P->Case.FixedAssociate.TimeFunctionIndex);
    break;
  case DOF_FIXEDWITHASSOCIATE_SOLVE:
    Dof_PrintfPRE("%lld %d\n", Dof_P->Case.FixedAssociate.NumDof,
                  Dof_P->Case.FixedAssociate.TimeFunctionIndex);
    break;
  case DOF_UNKNOWN_INIT:
    Dof_PrintfPRE("%lld ", Dof_P->Case.Unknown.NumDof);
    Dof_PrintScalarPRE(&Dof_P->Val);
    Dof_PrintfPRE(" ");
    Dof_PrintScalarPRE(&Dof_P->Val2);
    Dof_PrintfPRE(" %d\n", Dof_P->Case.Unknown.PartitionOrNonLocal);
    break;
  case DOF_LINK:
    Dof_PrintfPRE("%.17g %lld\n", Dof_P->Case.Link.Coef,
                  Dof_P->Case.Link.EntityRef);
    break;
  case DOF_LINKCPLX:
    Dof_PrintfPRE("%.17g %.17g %lld\n", Dof_P->Case.Link.Coef,
                  Dof_P->Case.Link.Coef2, Dof_P->Case.Link.EntityRef);
    break;
  }
}

// Reads a Dof written in text by Dof_WriteDofPRE
static bool Dof_ReadDofTextPRE(struct Dof *Dof_P)
{
  if(fscanf(File_PRE, "%d %lld %d %d", &Dof_P->NumType, &Dof_P->Entity,
            &Dof_P->Harmonic, &Dof_P->Type) != 4) {
    Message::Error("Could not read dof");
    return false;
  }

  switch(Dof_P->Type) {
  case DOF_UNKNOWN:
    if(fscanf(File_PRE, "%lld %d", &Dof_P->Case.Unknown.NumDof,
              &Dof_P->Case.Unknown.PartitionOrNonLocal) != 2) {
      Message::Error("Could not read DOF_UNKNOWN");
      return false;
    }
    break;
  case DOF_FIXEDWITHASSOCIATE:
    if(fscanf(File_PRE, "%lld", &Dof_P->Case.FixedAssociate.NumDof) != 1) {
      Message::Error("Could not read DOF_FIXEDWITHASSOCIATE");
      return false;
    }
    LinAlg_ScanScalar(File_PRE, &Dof_P->Val);
    if(fscanf(File_PRE, "%d", &Dof_P->Case.FixedAssociate.TimeFunctionIndex) !=
       1) {
      Message::Error("Could not read DOF_FIXEDWITHASSOCIATE");
      return false;
    }
    break;
  case DOF_FIXED:
    LinAlg_ScanScalar(File_PRE, &Dof_P->Val);
    if(fscanf(File_PRE, "%d", &Dof_P->Case.FixedAssociate.TimeFunctionIndex) !=
       1) {
      Message::Error("Could not read DOF_FIXED");
      return false;
    }
    break;
  case DOF_FIXED_SOLVE:
    if(fscanf(File_PRE, "%d", &Dof_P->Case.FixedAssociate.TimeFunctionIndex) !=
       1) {
      Message::Error("Could not read DOF_FIXED_SOLVED");
      return false;
    }
    break;
  case DOF_FIXEDWITHASSOCIATE_SOLVE:
    if(fscanf(File_PRE, "%lld %d", &Dof_P->Case.FixedAssociate.NumDof,
              &Dof_P->Case.FixedAssociate.TimeFunctionIndex) != 2) {
      Message::Error("Could not read DOF_FIXEDWITHASSOCIATE_SOLVE");
      return false;
    }
    break;
  case DOF_UNKNOWN_INIT:
    if(fscanf(File_PRE, "%lld", &Dof_P->Case.Unknown.NumDof) != 1) {
      Message::Error("Could not read DOF_UNKNOWN_INIT");
      return false;
    }
    LinAlg_ScanScalar(File_PRE, &Dof_P->Val);
    LinAlg_ScanScalar(File_PRE, &Dof_P->Val2);
    if(fscanf(File_PRE, "%d", &Dof_P->Case.Unknown.PartitionOrNonLocal) != 1) {
      Message::Error("Could not read DOF_UNKNOWN_INIT");
      return false;
    }
    break;
  case DOF_LINK:
    if(fscanf(File_PRE, "%lf %lld", &Dof_P->Case.Link.Coef,
              &Dof_P->Case.Link.EntityRef) != 2) {
      Message::Error("Could not read DOF_LINK");
      return false;
    }
    Dof_P->Case.Link.Dof = NULL;
    break;
  case DOF_LINKCPLX:
    if(fscanf(File_PRE, "%lf %lf %lld", &Dof_P->Case.Link.Coef,
              &Dof_P->Case.Link.Coef2, &Dof_P->Case.Link.EntityRef) != 3) {
      Message::Error("Could not read DOF_LINKCPLX");
      return false;
    }
    Dof_P->Case.Link.Dof = NULL;
    break;
  }
  return true;
}

// Reads the Dofs of a section and adds them to the list, and the non-local
// equations to NonLocalEquations; last is the last unknown of each mesh
// partition.
static bool Dof_ReadSectionPRE(struct DofData *DofData_P, bool first,
                               std::map<int, long long> &last)
{
  int i, Nbr_Index, Int, Dummy, Nbr_Dof;
  long long Split;
  struct Dof Dof;
  char String[256];

  do {
    if(!fgets(String, sizeof(String), File_PRE)) break;
    if(feof(File_PRE)) break;
  } while(String[0] != '$');

  if(feof(File_PRE)) {
    Message::Error("$DofData field not found in file");
    return false;
  }

  if(!strncmp(&String[1], "DofData", 7)) {
    if(fscanf(File_PRE, "%d %d", &DofData_P->ResolutionIndex,
              &DofData_P->SystemIndex) != 2) {
      Message::Error("Could not read Resolution and DofData indices");
      return false;
    }

    if(fscanf(File_PRE, "%d", &Nbr_Index) != 1) {
      Message::Error("Could not read number of function spaces");
      return false;
    }
    List_Delete(DofData_P->FunctionSpaceIndex);
    DofData_P->FunctionSpaceIndex = List_Create(Nbr_Index, 1, sizeof(int));
    for(i = 0; i < Nbr_Index; i++) {
      if(fscanf(File_PRE, "%d", &Int) != 1) {
        Message::Error("Could not read FunctionSpace index");
        return false;
      }
      List_Add(DofData_P->FunctionSpaceIndex, &Int);
    }

    if(fscanf(File_PRE, "%d", &Nbr_Index) != 1) {
      Message::Error("Could not read number of time functions");
      return false;
    }
    List_Delete(DofData_P->TimeFunctionIndex);
    DofData_P->TimeFunctionIndex = List_Create(Nbr_Index, 1, sizeof(int));
    for(i = 0; i < Nbr_Index; i++) {
      if(fscanf(File_PRE, "%d", &Int) != 1) {
        Message::Error("Could not read TimeFunction index");
        return false;
      }
      List_Add(DofData_P->TimeFunctionIndex, &Int);
    }

    if(fscanf(File_PRE, "%d", &Dummy) != 1) {
      Message::Error("Format error");
      return false;
    }
    DofData_P->PartitionSplit.clear();
    for(i = 0; i < Dummy; i++) {
      if(fscanf(File_PRE, "%lld", &Split) != 1) {
        Message::Error("Format error");
        return false;
      }
      DofData_P->PartitionSplit.push_back(Split);
    }

    if(fscanf(File_PRE, "%d %lld", &Nbr_Dof, &DofData_P->NbrDof) != 2) {
      Message::Error("Could not read number of dofs");
      return false;
    }
    // the rest of the line tells if the Dofs are in binary
    if(!fgets(String, sizeof(String), File_PRE)) {
      Message::Error("Could not read number of dofs");
      return false;
    }
    bool binary = strstr(String, "binary");

    if(first) {
      DofData_P->DofList = List_Create(Nbr_Dof + 1, 1, sizeof(struct Dof));
      Tree_Delete(DofData_P->DofTree);
      DofData_P->DofTree = NULL;
      delete DofData_P->DofIndex;
      DofData_P->DofIndex = NULL;
    }

    for(i = 0; i < Nbr_Dof; i++) {
      if(binary ? !Dof_ReadDofBinaryPRE(&Dof) : !Dof_ReadDofTextPRE(&Dof))
        return false;
      List_Add(DofData_P->DofList, &Dof);
      if(Dof.Type != DOF_UNKNOWN && Dof.Type != DOF_UNKNOWN_INIT) continue;
      if(Dof.Case.Unknown.PartitionOrNonLocal < 0)
        DofData_P->NonLocalEquations.push_back(Dof.Case.Unknown.NumDof);
      else {
        long long &l = last[Dof.Case.Unknown.PartitionOrNonLocal];
        l = std::max(l, Dof.Case.Unknown.NumDof);
      }
    }
  }

  // (up to $EndDofData, reading the Dofs of the subdomain of this rank, see
  // Dof_WriteSubdomainDofsPRE)
  while(1) {
    if(!fgets(String, sizeof(String), File_PRE) || feof(File_PRE)) {
      Message::Error("Premature end of file");
      return false;
    }
    if(String[0] != '$' || !strncmp(&String[1], "EndSubdomainDofs", 16))
      continue;
    if(strncmp(&String[1], "SubdomainDofs", 13)) break;
    int rank, np, n;
    if(!fgets(String, sizeof(String), File_PRE) ||
       sscanf(String, "%d %d %d", &rank, &np, &n) != 3) {
      Message::Error("Could not read the Dofs of a subdomain");
      return false;
    }
    std::vector<long long> pairs(2 * n);
    bool ok = true;
    if(strstr(String, "binary"))
      ok =
        (int)fread(pairs.data(), sizeof(long long), 2 * n, File_PRE) == 2 * n;
    else
      for(int k = 0; k < 2 * n && ok; k++)
        ok = fscanf(File_PRE, "%lld", &pairs[k]) == 1;
    if(!ok) {
      Message::Error("Could not read the Dofs of a subdomain");
      return false;
    }
    if(rank != Message::GetCommRank() || np != Message::GetCommSize()) continue;
    DofData_P->HasSubdomain = true;
    DofData_P->SubdomainDofs.clear();
    for(int k = 0; k < n; k++)
      DofData_P->SubdomainDofs.push_back({(int)pairs[2 * k], pairs[2 * k + 1]});
  }
  return true;
}

// A list of the n Dofs d (which it sorts), sorted, with each Dof once
static List_T *Dof_SortedList(struct Dof *d, long long n)
{
  if(n) qsort(d, n, sizeof(struct Dof), fcmp_Dof);
  List_T *list = List_Create(std::max(n, 1LL), 1, sizeof(struct Dof));
  for(long long i = 0; i < n; i++)
    if(!i || fcmp_Dof(&d[i - 1], &d[i])) List_Add(list, &d[i]);
  return list;
}

// Prints the first equation of each partition (and the number of equations)
static void Dof_InfoPartitionSplit(struct DofData *DofData_P)
{
  if(DofData_P->PartitionSplit.size() <= 2) return;
  std::ostringstream sstream;
  for(auto p : DofData_P->PartitionSplit) sstream << p << " ";
  Message::Info("Dofs partitioning: %s", sstream.str().c_str());
}

void Dof_ReadFilePRE(struct DofData *DofData_P)
{
  Message::Barrier();

  std::map<int, long long> last;
  const bool own = Dof_ReadsOwnSectionsPRE() && Dof_HasOnlyOwnDofs();
  if(own) {
    Dof_SkipOtherSectionsPRE();
    if(!Dof_ReadSectionPRE(DofData_P, true, last)) return;
    Dof_SkipOtherSectionsPRE();
  }
  else
    for(int i = 0; i < NbrSectionsPRE; i++)
      if(!Dof_ReadSectionPRE(DofData_P, i == 0, last)) return;

  if(!own && NbrSectionsPRE > 1) {
    // a Dof is in the section of each rank that has it
    int n = List_Nbr(DofData_P->DofList);
    List_T *all = Dof_SortedList(
      n ? (struct Dof *)List_Pointer(DofData_P->DofList, 0) : NULL, n);
    List_Delete(DofData_P->DofList);
    DofData_P->DofList = all;
    std::vector<long long> &nl = DofData_P->NonLocalEquations;
    std::sort(nl.begin(), nl.end());
    nl.erase(std::unique(nl.begin(), nl.end()), nl.end());
  }
  DofData_P->NbrAnyDof = List_Nbr(DofData_P->DofList);

  if(DofData_P->PartitionSplit.size() < 2) { // not in the file
    DofData_P->PartitionSplit.clear();
    DofData_P->PartitionSplit.push_back(0);
    // add last dof num for each partition
    for(auto &p : last) {
      if(p.first > 0) DofData_P->PartitionSplit.push_back(p.second);
    }
    DofData_P->PartitionSplit.push_back(DofData_P->NbrDof);
  }

  Dof_InfoPartitionSplit(DofData_P);

  Dof_InitDofType(DofData_P);
}

void Dof_WriteFileRES0(char *Name_File, int Format)
{
  if(Message::GetIsCommWorld() && Message::GetCommRank()) return;

  Dof_OpenFile(DOF_RES, Name_File, (char *)(Format ? "wb" : "w"));
  fprintf(File_RES, "$ResFormat /* GetDP %s, %s */\n", GETDP_VERSION,
          Format ? "binary" : "ascii");
  fprintf(File_RES, "1.2 %d\n", Format);
  fprintf(File_RES, "$EndResFormat\n");
  Dof_CloseFile(DOF_RES);
}

void Dof_WriteFileRES_ExtendMH(char *Name_File, struct DofData *DofData_P,
                               int Format, int NbrH)
{
  if(Message::GetIsCommWorld() && Message::GetCommRank()) return;

  if(!DofData_P->CurrentSolution) {
    Message::Warning("No ExtendMH solution to save");
    return;
  }

  gVector x;
  double d;
  int i, inew;

  Dof_OpenFile(DOF_RES, Name_File, (char *)(Format ? "ab" : "a"));

  fprintf(File_RES, "$Solution  /* DofData #%d */\n", DofData_P->Num);
  fprintf(File_RES, "%d 0 0\n", DofData_P->Num);

  LinAlg_CreateVector(&x, DofData_P,
                      (DofData_P->NbrDof / Current.NbrHar) * NbrH,
                      true); // sequential!

  LinAlg_ZeroVector(&x);

  for(i = 0; i < DofData_P->NbrDof; i++) {
    LinAlg_GetDoubleInVector(&d, &DofData_P->CurrentSolution->x, i);
    inew = (i / Current.NbrHar) * NbrH + i % Current.NbrHar;
    LinAlg_SetDoubleInVector(d, &x, inew);
  }

  LinAlg_AssembleVector(&x);

  Format ? LinAlg_WriteVector(File_RES, &x) : LinAlg_PrintVector(File_RES, &x);

  fprintf(File_RES, "$EndSolution\n");

  Dof_CloseFile(DOF_RES);

  LinAlg_DestroyVector(&x);
}

void Dof_WriteFileRES_MHtoTime(char *Name_File, struct DofData *DofData_P,
                               int Format, List_T *Time_L)
{
  if(Message::GetIsCommWorld() && Message::GetCommRank()) return;

  if(!DofData_P->CurrentSolution) {
    Message::Warning("No solution to save");
    return;
  }

  gVector x;
  double Time, d1, d2, d, *Pulsation;
  int iT, i, j, k;

  Dof_OpenFile(DOF_RES, Name_File, (char *)(Format ? "ab" : "a"));

  for(iT = 0; iT < List_Nbr(Time_L); iT++) {
    List_Read(Time_L, iT, &Time);

    fprintf(File_RES, "$Solution  /* DofData #%d */\n", DofData_P->Num);
    fprintf(File_RES, "%d %.16g %d\n", DofData_P->Num, Time, iT);

    Pulsation = DofData_P->Val_Pulsation;

    LinAlg_CreateVector(&x, DofData_P, DofData_P->NbrDof / Current.NbrHar,
                        true); // sequential!

    LinAlg_ZeroVector(&x);

    for(i = 0; i < DofData_P->NbrDof / Current.NbrHar; i++) {
      d = 0;
      for(k = 0; k < Current.NbrHar / 2; k++) {
        j = i * Current.NbrHar + 2 * k;
        LinAlg_GetDoubleInVector(&d1, &DofData_P->CurrentSolution->x, j);
        LinAlg_GetDoubleInVector(&d2, &DofData_P->CurrentSolution->x, j + 1);
        d += d1 * cos(Pulsation[k] * Time) - d2 * sin(Pulsation[k] * Time);
      }
      LinAlg_SetDoubleInVector(d, &x, i);
    }

    LinAlg_AssembleVector(&x);

    Format ? LinAlg_WriteVector(File_RES, &x) :
             LinAlg_PrintVector(File_RES, &x);

    fprintf(File_RES, "$EndSolution\n");
    LinAlg_DestroyVector(&x);
  }

  Dof_CloseFile(DOF_RES);
}

void Dof_WriteFileRES(char *Name_File, struct DofData *DofData_P, int Format,
                      double Val_Time, int Val_TimeStep)
{
  // the first rank writes the header of the solution in the file, and each
  // rank writes the entries of the vector that it owns (MPI-IO)
  const bool write = !(Message::GetIsCommWorld() && Message::GetCommRank());

  if(!DofData_P->CurrentSolution) {
    if(write) Message::Warning("No solution to save");
    return;
  }

  if(write) {
    Dof_OpenFile(DOF_RES, Name_File, (char *)(Format ? "ab" : "a"));
    fprintf(File_RES, "$Solution  /* DofData #%d */\n", DofData_P->Num);
    fprintf(File_RES, "%d %.16g %d", DofData_P->Num, Val_Time, Val_TimeStep);
    // the attributes of the solution (format 1.2), ignored by older readers
    struct Solution *Solution_P = DofData_P->CurrentSolution;
    if(Solution_P->NbrPulsation) {
      fprintf(File_RES, " Frequency %d", Solution_P->NbrPulsation);
      for(int i = 0; i < Solution_P->NbrPulsation; i++)
        fprintf(File_RES, " %.16g", Solution_P->Pulsation[i] / TWO_PI);
    }
    if(Solution_P->HasEigenvalue)
      fprintf(File_RES, " Eigenvalue %.16g %.16g", Solution_P->EigenvalueReal,
              Solution_P->EigenvalueImag);
    fprintf(File_RES, "\n");
  }

  std::string entries;
  if(LinAlg_PrintOwnedEntries(&DofData_P->CurrentSolution->x, Format, entries))
    Message::WriteParallelSections(write ? File_RES : NULL, Name_File, entries);
  else if(write && !entries.empty())
    fwrite(&entries[0], 1, entries.size(), File_RES);

  if(write) {
    if(Format) fprintf(File_RES, "\n");
    fprintf(File_RES, "$EndSolution\n");
    Dof_CloseFile(DOF_RES);
  }
}

void Dof_WriteFileRES_WithEntityNum(char *Name_File, struct DofData *DofData_P,
                                    struct GeoData *GeoData_P0,
                                    struct Group *Group_P, bool saveFixed)
{
  if(Message::GetIsCommWorld() && Message::GetCommRank()) return;

  if(!DofData_P->CurrentSolution) {
    Message::Warning("No solution to save");
    return;
  }

  std::map<int, std::map<long long, std::complex<double> > > unknowns;

  List_T *l = !DofData_P->DofList ? Tree2List(DofData_P->DofTree) : 0;
  int N = l ? List_Nbr(l) : List_Nbr(DofData_P->DofList);
  for(int i = 0; i < N; i++) {
    struct Dof *dof;
    if(l)
      dof = (Dof *)List_Pointer(l, i);
    else
      dof = (Dof *)List_Pointer(DofData_P->DofList, i);
    // the first frequency only: in real arithmetic, its real and imaginary
    // parts are the Dofs of harmonics 0 and 1
    if(dof->Harmonic >= 2) continue;
    gScalar s;
    if(dof->Type == DOF_UNKNOWN || dof->Type == DOF_UNKNOWN_INIT)
      LinAlg_GetScalarInVector(&s, &DofData_P->CurrentSolution->x,
                               dof->Case.Unknown.NumDof - 1);
    else if(saveFixed && (dof->Type == DOF_FIXED ||
                          dof->Type == DOF_FIXEDWITHASSOCIATE))
      s = Dof_GetDofValue(DofData_P, dof); // (with its time function)
    else
      continue;
    std::complex<double> &v = unknowns[dof->NumType][dof->Entity];
    if(gSCALAR_SIZE == 1 && dof->Harmonic == 1)
      v += std::complex<double>(0., std::real(s.s));
    else
      v += s.s;
  }

  for(std::map<int, std::map<long long, std::complex<double> > >::iterator it =
        unknowns.begin();
      it != unknowns.end(); it++) {
    // create files that can be interpreted by ListFromFile and
    // Value/VectorFromIndex
    char FileRe[GETDP_MAX_PATH], FileIm[GETDP_MAX_PATH];
    if(unknowns.size() > 1) {
      sprintf(FileRe, "%s_%d", Name_File, it->first);
      sprintf(FileIm, "%s_%d", Name_File, it->first);
    }
    else {
      strcpy(FileRe, Name_File);
      strcpy(FileIm, Name_File);
    }
    if(Current.NbrHar > 1) {
      strcat(FileRe, "_Re.txt");
      strcat(FileIm, "_Im.txt");
    }
    else {
      strcat(FileRe, ".txt");
      strcat(FileIm, ".txt");
    }
    FILE *fpRe = FOpen(FileRe, "w");
    if(!fpRe) {
      Message::Error("Unable to open file '%s'", FileRe);
      return;
    }
    FILE *fpIm = 0;
    if(Current.NbrHar > 1) {
      fpIm = FOpen(FileIm, "w");
      if(!fpIm) {
        Message::Error("Unable to open file '%s'", FileIm);
        return;
      }
    }

    // create vectors that can be shared as lists
    std::vector<double> exportRe, exportIm;

    if(!Group_P) {
      int n = (int)it->second.size();
      fprintf(fpRe, "%d\n", n);
      exportRe.push_back(n);
      if(fpIm) {
        fprintf(fpIm, "%d\n", n);
        exportIm.push_back(n);
      }
      for(std::map<long long, std::complex<double> >::iterator it2 =
            it->second.begin();
          it2 != it->second.end(); it2++) {
        fprintf(fpRe, "%lld %.16g\n", it2->first, it2->second.real());
        exportRe.push_back((double)it2->first);
        exportRe.push_back(it2->second.real());
        if(fpIm) {
          fprintf(fpIm, "%lld %.16g\n", it2->first, it2->second.imag());
          exportIm.push_back((double)it2->first);
          exportIm.push_back(it2->second.imag());
        }
      }
    }
    else {
      Message::Info("Writing solution for all entities in group '%s'",
                    Group_P->Name);

      // force generation of extended list (necessary when using multiple
      // meshes)
      List_Delete(Group_P->ExtendedList);
      Generate_ExtendedGroup(Group_P);
      // the entities to write (SuppList assumed to be "Not"!)
      std::vector<long long> nums;
      for(int i = 0; i < List_Nbr(Group_P->ExtendedList); i++) {
        long long num;
        List_Read(Group_P->ExtendedList, i, &num);
        if(!Group_P->InitialSuppList ||
           (!List_Search(Group_P->ExtendedSuppList, &num, fcmp_longlong)))
          nums.push_back(num);
      }
      int n = (int)nums.size();
      fprintf(fpRe, "%d\n", n);
      exportRe.push_back(n);
      if(fpIm) {
        fprintf(fpIm, "%d\n", n);
        exportIm.push_back(n);
      }
      for(int i = 0; i < n; i++) {
        long long num = nums[i];
        if(it->second.count(num)) {
          std::complex<double> s = it->second[num];
          fprintf(fpRe, "%lld %.16g\n", num, s.real());
          exportRe.push_back((double)num);
          exportRe.push_back(s.real());
          if(fpIm) {
            fprintf(fpIm, "%lld %.16g\n", num, s.imag());
            exportIm.push_back((double)num);
            exportIm.push_back(s.imag());
          }
        }
        else {
          // yes, write zero: that's on purpose for the iterative schemes
          fprintf(fpRe, "%lld 0\n", num);
          exportRe.push_back((double)num);
          exportRe.push_back(0);
          if(fpIm) {
            fprintf(fpIm, "%lld 0\n", num);
            exportIm.push_back((double)num);
            exportIm.push_back(0);
          }
        }
      }
    }
    fclose(fpRe);
    GetDPNumbers[FileRe] = exportRe;
    if(fpIm) {
      fclose(fpIm);
      GetDPNumbers[FileIm] = exportIm;
    }
  }

  List_Delete(l);
}

// Reads a solution whose number of frequencies is not that (nh) of the system.
// The unknowns of the harmonics of an entity are consecutive, both in the file
// and in the system, and the entities are in the same order: the frequencies
// that the file does not have are zero, and those that the system does not have
// are left out; a system without frequencies gets the value at the time Time.
static void Dof_ReadSolutionOfFrequencies(struct DofData *DofData_P, int Format,
                                          const std::vector<double> &Pulsation,
                                          int nh, double Time, gVector *x)
{
  // the entries of an entity in the file and in the system
  const int nf = (int)Pulsation.size(), nFile = nf * gCOMPLEX_INCREMENT;
  const int n = nh ? nh * gCOMPLEX_INCREMENT : 1;
  long long lo, hi;
  LinAlg_GetLocalVectorRange(x, &lo, &hi);
  gVector xFile; // all the ranks read the whole solution
  LinAlg_CreateVector(&xFile, DofData_P, DofData_P->NbrDof / n * nFile, true);
  Format ? LinAlg_ReadVector(File_RES, &xFile) :
           LinAlg_ScanVector(File_RES, &xFile);
  LinAlg_ZeroVector(x);
  for(long long i = lo; i < hi; i++) {
    const long long j = i / n * nFile;
    if(!nh) {
      double v = 0., re, im;
      for(int f = 0; f < nf; f++) {
        const long long k = j + f * gCOMPLEX_INCREMENT;
        LinAlg_GetComplexInVector(&re, &im, &xFile, k, k + 1);
        v += re * cos(Pulsation[f] * Time) - im * sin(Pulsation[f] * Time);
      }
      LinAlg_SetDoubleInVector(v, x, i);
    }
    else if(i % n < nFile) {
      gScalar v;
      LinAlg_GetScalarInVector(&v, &xFile, j + i % n);
      LinAlg_SetScalarInVector(&v, x, i);
    }
  }
  LinAlg_AssembleVector(x);
  LinAlg_DestroyVector(&xFile);
}

void Dof_ReadFileRES(List_T *DofData_L, struct DofData *Read_DofData_P,
                     int Read_DofData, double *Time, double *TimeStep)
{
  Message::Barrier();

  int Num_DofData, Val_TimeStep, Format = 0, Read;
  double Val_Time = 0., Version = 0.;
  struct DofData *DofData_P = NULL;
  struct Solution Solution_S;
  // the pulsations of the solution being read
  std::vector<double> FilePulsation;
  char String[256];

  while(1) {
    do {
      if(!fgets(String, sizeof(String), File_RES)) break;
      if(feof(File_RES)) break;
    } while(String[0] != '$');

    if(feof(File_RES)) break;

    // Format

    if(!strncmp(&String[1], "ResFormat", 9)) {
      if(fscanf(File_RES, "%lf %d\n", &Version, &Format) != 2) {
        Message::Error("Could not read ResFormat");
        return;
      }
    }

    // Solution

    if(!strncmp(&String[1], "Solution", 8)) {
      // don't use fscanf directly on the stream here: the data that
      // follows can be binary, and the first character could be
      // e.g. 0x0d, which would cause fscanf to eat-up one character
      // too much, leading to an offset in fread
      std::string line;
      int c;
      while((c = fgetc(File_RES)) != EOF && c != '\n') line += (char)c;
      if(line.empty() && c == EOF) {
        Message::Error("Could not read Solution");
        return;
      }
      // the number of the DofData, the time and the time step (and, in format
      // 1.1, the imaginary part of the time between the two)
      int n = 0;
      double Val_TimeImag = 0.;
      if(Version > 1.05 && Version < 1.15)
        sscanf(line.c_str(), "%d %lf %lf %d%n", &Num_DofData, &Val_Time,
               &Val_TimeImag, &Val_TimeStep, &n);
      else
        sscanf(line.c_str(), "%d %lf %d%n", &Num_DofData, &Val_Time,
               &Val_TimeStep, &n);

      // the attributes of the solution (format 1.2); before, the eigenvalue
      // of an eigenvector was its (complex) time
      Solution_S.NbrPulsation = 0;
      FilePulsation.clear();
      Solution_S.HasEigenvalue = 0;
      Solution_S.EigenvalueReal = Val_Time;
      Solution_S.EigenvalueImag = Val_TimeImag;
      std::istringstream attributes(line.substr(n));
      std::string key;
      while(attributes >> key) {
        if(key == "Frequency") {
          int nf = 0;
          attributes >> nf;
          // (all the frequencies of the file, which can have more than the
          // solutions of this version of GetDP)
          for(int i = 0; i < nf; i++) {
            double f = 0.;
            attributes >> f;
            FilePulsation.push_back(f * TWO_PI);
            if(i < NBR_MAX_HARMONIC / 2) Solution_S.Pulsation[i] = f * TWO_PI;
          }
          Solution_S.NbrPulsation = std::min(nf, NBR_MAX_HARMONIC / 2);
        }
        else if(key == "Eigenvalue") {
          attributes >> Solution_S.EigenvalueReal >> Solution_S.EigenvalueImag;
          Solution_S.HasEigenvalue = 1;
        }
        else
          break; // unknown attribute (from a newer version)
      }

      if(Read_DofData < 0) {
        Read = 1;
        DofData_P = (struct DofData *)List_Pointer(DofData_L, Num_DofData);
      }
      else if(Num_DofData == Read_DofData) {
        Read = 1;
        DofData_P = Read_DofData_P;
      }
      else {
        Read = 0;
      }

      if(Read) {
        // required otherwise seg fault in LinAlg_CreateVector -> getLocalSize
        Current.DofData = DofData_P;

        Solution_S.Time = Val_Time;
        Solution_S.TimeStep = Val_TimeStep;
        Solution_S.SolutionExist = 1;
        Solution_S.TimeFunctionValues = NULL;

        int nf = (int)FilePulsation.size();
        int nh = (DofData_P->Val_Pulsation && DofData_P->NbrHar > 1) ?
                   DofData_P->NbrHar / 2 : 0;
        for(int i = 0; i < std::min(nf, nh) && nf != nh; i++)
          if(fabs(FilePulsation[i] - DofData_P->Val_Pulsation[i]) >
             1e-10 * std::max(1., fabs(DofData_P->Val_Pulsation[i]))) {
            Message::Error("The first frequencies of the solution (%d) are not "
                           "those of the system (%d)",
                           nf, nh);
            return;
          }
        LinAlg_CreateVector(&Solution_S.x, DofData_P, DofData_P->NbrDof);
        if(nf && nf != nh) {
          if(nh)
            Message::Info("Solution with %d frequencies read for a system with "
                          "%d",
                          nf, nh);
          else
            Message::Info("Solution with %d frequencies read at time %g", nf,
                          Val_Time);
          Dof_ReadSolutionOfFrequencies(DofData_P, Format, FilePulsation, nh,
                                        Val_Time, &Solution_S.x);
          Solution_S.NbrPulsation = nh;
          for(int i = 0; i < nh; i++)
            Solution_S.Pulsation[i] = DofData_P->Val_Pulsation[i];
        }
        else
          Format ? LinAlg_ReadVector(File_RES, &Solution_S.x) :
                   LinAlg_ScanVector(File_RES, &Solution_S.x);

        if(DofData_P->Solutions == NULL)
          DofData_P->Solutions = List_Create(20, 20, sizeof(struct Solution));
        List_Add(DofData_P->Solutions, &Solution_S);
      }
    }

    do {
      if(!fgets(String, sizeof(String), File_RES) || feof(File_RES)) {
        Message::Warning("Premature end of file (Time Step %d)", Val_TimeStep);
        break;
      }
    } while(String[0] != '$');
  } // while 1 ...

  *Time = Val_Time;
  *TimeStep = (double)Val_TimeStep;
}

// With rank-local Dofs, what the first rank does alone on the whole mesh needs
// the Dofs of all the ranks: the Prints that are not evaluated by all the ranks
// and the constraints that they use. The first rank only keeps them all, at the
// cost of the memory of one rank, if the problem has such a Print (see
// WhatNeedsAllDofsOnFirstRank); otherwise it gets them when it needs them, to
// transfer a solution that the ranks cannot transfer by themselves (each rank
// writes its own Dofs in the .pre file).

// True if this rank only has the Dofs of its partition: with rank-local Dofs,
// on all the ranks except the first one if it keeps them all
bool Dof_HasOnlyOwnDofs()
{
  return Dof_UseLocalDofs() &&
         (Message::GetCommRank() || !Run.AllDofsOnFirstRank);
}

// Returns the Dofs of all the ranks on the first rank, sorted (NULL on the
// others). Each Dof is sent by each rank that has it.
static List_T *Dof_GatherDofsOnFirstRank(struct DofData *DofData_P)
{
  std::vector<struct Dof> all(List_Nbr(DofData_P->DofList));
  for(std::size_t i = 0; i < all.size(); i++)
    List_Read(DofData_P->DofList, i, &all[i]);
  Message::Gather(all, false);
  if(Message::GetCommRank()) return NULL;
  return Dof_SortedList(all.data(), all.size());
}

void Dof_TransferDofTreeToList(struct DofData *DofData_P)
{
  if(DofData_P->DofTree) {
    DofData_P->DofList = Tree2List(DofData_P->DofTree);
    Tree_Delete(DofData_P->DofTree);
    DofData_P->DofTree = NULL;
    delete DofData_P->DofIndex;
    DofData_P->DofIndex = NULL;
    if(Dof_UseLocalDofs() && Run.AllDofsOnFirstRank) {
      List_T *all = Dof_GatherDofsOnFirstRank(DofData_P);
      if(all) {
        List_Delete(DofData_P->DofList);
        DofData_P->DofList = all;
      }
    }
    DofData_P->NbrAnyDof = List_Nbr(DofData_P->DofList);
  }

  Dof_InitDofType(DofData_P);
}

void Dof_InitDofType(struct DofData *DofData_P)
{
  struct Dof *Dof_P, *Dof_P0;
  int i;

  if(!DofData_P->NbrAnyDof) { return; }

  Dof_P0 = (struct Dof *)List_Pointer(DofData_P->DofList, 0);

  for(i = 0; i < DofData_P->NbrAnyDof; i++) {
    Dof_P = Dof_P0 + i;

    switch(Dof_P->Type) {
    case DOF_LINK:
    case DOF_LINKCPLX:
      Dof_P->Case.Link.Dof = Dof_GetDofStruct(
        DofData_P, Dof_P->NumType, Dof_P->Case.Link.EntityRef, Dof_P->Harmonic);
      if(Dof_P->Case.Link.Dof == NULL ||
         Dof_P->Case.Link.Dof == Dof_GetDofStruct(DofData_P, Dof_P->NumType,
                                                  Dof_P->Entity,
                                                  Dof_P->Harmonic)) {
        // (a Link to a Dof of the associate basis function, whose number
        // precedes that of the basis function)
        Dof_P->Case.Link.Dof =
          Dof_GetDofStruct(DofData_P, Dof_P->NumType - 1,
                           Dof_P->Case.Link.EntityRef, Dof_P->Harmonic);
        if(Dof_P->Case.Link.Dof == NULL)
          Message::Error(
            "Wrong Link Constraint: reference Dof (%d %lld %d) does not exist",
            Dof_P->NumType, Dof_P->Case.Link.EntityRef, Dof_P->Harmonic);
      }
      break;
    default: break;
    }
  }
}

// Makes plain unknowns of the Dofs with an initial value, as the generation of
// the system needs, and records them in InitialDofs: their initial value stays
// in Val (and Val2), for the next InitSolution
void Dof_FixInitialDofs(struct DofData *DofData_P)
{
  for(int i = 0; i < DofData_P->NbrAnyDof; i++) {
    struct Dof *Dof_P = (struct Dof *)List_Pointer(DofData_P->DofList, i);
    if(Dof_P->Type == DOF_UNKNOWN_INIT) {
      Dof_P->Type = DOF_UNKNOWN;
      DofData_P->InitialDofs.push_back(i);
    }
  }
}

// PREPROCESSING (Codes in Tree)

void Dof_AddFunctionSpaceIndex(int Index_FunctionSpace)
{
  if(Current.DofData->FunctionSpaceIndex == NULL)
    Current.DofData->FunctionSpaceIndex = List_Create(10, 5, sizeof(int));

  if(List_PQuery(Current.DofData->FunctionSpaceIndex, &Index_FunctionSpace,
                 fcmp_int) == NULL) {
    List_Add(Current.DofData->FunctionSpaceIndex, &Index_FunctionSpace);
    List_Sort(Current.DofData->FunctionSpaceIndex, fcmp_int);
  }
}

void Dof_AddTimeFunctionIndex(int Index_TimeFunction)
{
  if(List_PQuery(Current.DofData->TimeFunctionIndex, &Index_TimeFunction,
                 fcmp_int) == NULL) {
    List_Add(Current.DofData->TimeFunctionIndex, &Index_TimeFunction);
    List_Sort(Current.DofData->TimeFunctionIndex, fcmp_int);
  }
}

void Dof_AddPulsation(struct DofData *DofData_P, double Val_Pulsation)
{
  if(DofData_P->Pulsation == NULL)
    DofData_P->Pulsation = List_Create(1, 2, sizeof(double));
  List_Add(DofData_P->Pulsation, &Val_Pulsation);
}

// The last solution of a time step, or NULL. The solutions are in the order in
// which they were created, and several can have the same time step (e.g. those
// of InitSolution for the schemes with two past steps): they are not sorted to
// be searched, as the sort (qsort, which is not stable) could swap them, and a
// freed one (see Free_UnusedSolutions) would then be taken for a past step.
struct Solution *Dof_GetSolutionOfTimeStep(struct DofData *DofData_P,
                                           int TimeStep)
{
  if(!DofData_P->Solutions) return NULL;
  for(int i = List_Nbr(DofData_P->Solutions) - 1; i >= 0; i--) {
    struct Solution *Solution_P =
      (struct Solution *)List_Pointer(DofData_P->Solutions, i);
    if(Solution_P->TimeStep == TimeStep) return Solution_P;
  }
  return NULL;
}

// The time and the pulsations of a solution computed now (an eigenvector gets
// its eigenvalue afterwards)
void Dof_SetSolutionAttributes(struct DofData *DofData_P,
                               struct Solution *Solution_P)
{
  Solution_P->Time = Current.Time;
  Solution_P->NbrPulsation = 0;
  if(DofData_P->Val_Pulsation && DofData_P->NbrHar > 1) {
    Solution_P->NbrPulsation = DofData_P->NbrHar / 2;
    for(int i = 0; i < Solution_P->NbrPulsation; i++)
      Solution_P->Pulsation[i] = DofData_P->Val_Pulsation[i];
  }
  Solution_P->HasEigenvalue = 0;
  Solution_P->EigenvalueReal = Solution_P->EigenvalueImag = 0.;
}

// The pulsations of the system become those of its current solution (for the
// post-processing), if it has as many
void Dof_SetPulsationsOfCurrentSolution(struct DofData *DofData_P)
{
  struct Solution *Solution_P = DofData_P->CurrentSolution;
  if(!Solution_P || !DofData_P->Val_Pulsation || !Solution_P->NbrPulsation ||
     Solution_P->NbrPulsation != DofData_P->NbrHar / 2)
    return;
  for(int i = 0; i < Solution_P->NbrPulsation; i++)
    DofData_P->Val_Pulsation[i] = Solution_P->Pulsation[i];
}

// Dof_DefineXXX

// The Dofs of the pre-processing: there is one Dof for each harmonic
// (Harmonic = 0, 2, 4... with complex values, gSCALAR_SIZE being 2) of the
// basis function D1 on the entity D2. A Dof is defined once, by the first
// constraint (or the absence of constraint) found for it; Set gives its type
// and its data, for the harmonic k.
//
// An unknown belongs to the lowest of the partitions (Partition > 0) of the
// elements that use it, not to that of the first one, which depends on the order
// of the elements (with the overlap of the mesh partitions a rank also has
// elements of the other partitions): the unknowns of the nodes, edges and facets
// of an interface between two partitions then all have the same owner. The
// restricted additive Schwarz methods, which take each unknown from its owner,
// need it to converge well with basis functions of order 2 and more.
template <class SetFunction>
static void Dof_DefineDofs(int D1, long long D2, int NbrHar, SetFunction Set,
                           int Partition = 0)
{
  struct Dof Dof;
  Dof.NumType = D1;
  Dof.Entity = D2;
  for(int k = 0; k < NbrHar; k += gSCALAR_SIZE) {
    Dof.Harmonic = k;
    if(struct Dof *found = Dof_Find(Current.DofData, &Dof, true)) {
      if(Partition > 0 &&
         (found->Type == DOF_UNKNOWN || found->Type == DOF_UNKNOWN_INIT) &&
         found->Case.Unknown.NumDof == -1 &&
         found->Case.Unknown.PartitionOrNonLocal > Partition)
        found->Case.Unknown.PartitionOrNonLocal = Partition;
      continue;
    }
    Set(Dof, k);
    Dof_Add(Current.DofData, &Dof);
  }
}

// A fixed value (Assign), which also replaces an unknown defined before
void Dof_DefineAssignFixedDof(int D1, long long D2, int NbrHar, double *Val,
                              int Index_TimeFunction, int PartitionOrNonLocal)
{
  auto setFixed = [&](struct Dof &Dof, int k) {
    Dof.Type = DOF_FIXED;
    LinAlg_SetScalar(&Dof.Val, &Val[k]);
    Dof.Case.FixedAssociate.TimeFunctionIndex = Index_TimeFunction + 1;
    Dof_AddTimeFunctionIndex(Index_TimeFunction + 1);
    // A non-local fixed Dof (e.g. the current of a cut) is only defined by
    // the ranks with elements in its equations, but the ranks with other
    // elements of its support need its value too: keep its key, to send the
    // value (Dof_ShareNonLocalFixedDofs). Once per Dof: setFixed is only
    // called when the Dof is created or turns from unknown to fixed.
    if(PartitionOrNonLocal < 0 && Dof_UseLocalDofs())
      Current.DofData->NonLocalFixedDofs.push_back(Dof);
  };
  struct Dof Dof;
  Dof.NumType = D1;
  Dof.Entity = D2;
  for(int k = 0; k < NbrHar; k += gSCALAR_SIZE) {
    Dof.Harmonic = k;
    struct Dof *Dof_P = Dof_Find(Current.DofData, &Dof, true);
    if(!Dof_P) {
      setFixed(Dof, k);
      Dof_Add(Current.DofData, &Dof);
    }
    else if(Dof_P->Type == DOF_UNKNOWN) {
      if(Message::GetVerbosity() == 10)
        Message::Info("Overriding unknown Dof with fixed Dof");
      setFixed(*Dof_P, k);
    }
  }
}

// A fixed value given by another resolution (AssignFromResolution)
void Dof_DefineAssignSolveDof(int D1, long long D2, int NbrHar,
                              int Index_TimeFunction, int PartitionOrNonLocal)
{
  Dof_DefineDofs(D1, D2, NbrHar, [&](struct Dof &Dof, int k) {
    Dof.Type = DOF_FIXED_SOLVE;
    // (set by TransferSolution; zero until then)
    LinAlg_ZeroScalar(&Dof.Val);
    LinAlg_ZeroScalar(&Dof.Val2);
    Dof.Case.FixedAssociate.TimeFunctionIndex = Index_TimeFunction + 1;
    Dof_AddTimeFunctionIndex(Index_TimeFunction + 1);
    // as in Dof_DefineAssignFixedDof: the ranks that lack a non-local Dof get
    // it (still waiting for its value) when the Dofs are numbered, so that
    // TransferSolution gives them its value too
    if(PartitionOrNonLocal < 0 && Dof_UseLocalDofs())
      Current.DofData->NonLocalFixedDofs.push_back(Dof);
  });
}

// An unknown with an initial value (Init)
void Dof_DefineInitFixedDof(int D1, long long D2, int NbrHar, double *Val,
                            double *Val2, int PartitionOrNonLocal)
{
  Dof_DefineDofs(D1, D2, NbrHar, [&](struct Dof &Dof, int k) {
    Dof.Type = DOF_UNKNOWN_INIT;
    LinAlg_SetScalar(&Dof.Val, &Val[k]);
    LinAlg_SetScalar(&Dof.Val2, &Val2[k]);
    Dof.Case.Unknown.NumDof = -1;
    Dof.Case.Unknown.PartitionOrNonLocal = PartitionOrNonLocal;
  }, PartitionOrNonLocal);
}

// An unknown with an initial value given by another resolution
// (InitFromResolution)
void Dof_DefineInitSolveDof(int D1, long long D2, int NbrHar,
                            int PartitionOrNonLocal)
{
  Dof_DefineDofs(D1, D2, NbrHar, [&](struct Dof &Dof, int k) {
    Dof.Type = DOF_UNKNOWN_INIT;
    // the values are set by the resolution that computes them; zero them
    // until then, so that the .pre file does not contain uninitialized data
    LinAlg_ZeroScalar(&Dof.Val);
    LinAlg_ZeroScalar(&Dof.Val2);
    Dof.Case.Unknown.NumDof = -1;
    Dof.Case.Unknown.PartitionOrNonLocal = PartitionOrNonLocal;
  }, PartitionOrNonLocal);
}

// A Dof linked to the Dof of another entity, times a real coefficient (Link)
void Dof_DefineLinkDof(int D1, long long D2, int NbrHar, double Value[],
                       long long D2_Link)
{
  Dof_DefineDofs(D1, D2, NbrHar, [&](struct Dof &Dof, int k) {
    Dof.Type = DOF_LINK;
    Dof.Case.Link.Coef = Value[0];
    Dof.Case.Link.EntityRef = D2_Link;
    Dof.Case.Link.Dof = NULL;
  });
}

// The same with a complex coefficient (LinkCplx)
void Dof_DefineLinkCplxDof(int D1, long long D2, int NbrHar, double Value[],
                           long long D2_Link)
{
  Dof_DefineDofs(D1, D2, NbrHar, [&](struct Dof &Dof, int k) {
    Dof.Type = DOF_LINKCPLX;
    Dof.Case.Link.Coef = Value[0];
    Dof.Case.Link.Coef2 = Value[1];
    Dof.Case.Link.EntityRef = D2_Link;
    Dof.Case.Link.Dof = NULL;
  });
}

// An unknown, numbered later (see Dof_NumberUnknownDof)
void Dof_DefineUnknownDof(int D1, long long D2, int NbrHar,
                          int PartitionOrNonLocal)
{
  Dof_DefineDofs(D1, D2, NbrHar, [&](struct Dof &Dof, int k) {
    Dof.Type = DOF_UNKNOWN;
    Dof.Case.Unknown.NumDof = -1;
    Dof.Case.Unknown.PartitionOrNonLocal = PartitionOrNonLocal;
  }, PartitionOrNonLocal);
}

bool Dof_UseLocalDofs()
{
  return Run.LocalDofs && Message::GetCommSize() > 1 &&
         Message::GetIsCommWorld();
}

// In parallel each element is assembled by a single rank, the one of its mesh
// partition, which adds all its contributions, whoever owns the rows (they are
// sent to their owner when the matrix or the vector is assembled; see
// Geo_RankOfPartition).
bool Dof_IsPartitionOfThisRank(int partition)
{
  return Geo_RankOfPartition(partition) == Message::GetCommRank();
}

// Copies the values of the unknowns of a system (in x1) to the same unknowns
// of another one (in x2). With rank-local Dofs each rank transfers the Dofs
// that it has in both systems; if a rank only has one of them in the first
// system, the first rank gets the Dofs of all the ranks and transfers them all.
void Dof_TransferSolution(struct DofData *DofData1_P, gVector *x1,
                          struct DofData *DofData2_P, gVector *x2)
{
  const bool localDofs = Dof_UseLocalDofs();
  List_T *from = DofData1_P->DofList, *to = DofData2_P->DofList;
  std::vector<gScalar> all; // the entries of x1, on the first rank
  for(int pass = 0; pass < 2; pass++) {
    int missing = 0;
    for(int i = 0; i < List_Nbr(from); i++) {
      struct Dof *Dof1_P = (struct Dof *)List_Pointer(from, i);
      if(Dof1_P->Type != DOF_UNKNOWN) continue;
      struct Dof *Dof2_P = (struct Dof *)List_PQuery(to, Dof1_P, fcmp_Dof);
      if(!Dof2_P) {
        missing++;
        continue;
      }
      gScalar tmp;
      if(pass)
        tmp = all[Dof1_P->Case.Unknown.NumDof - 1];
      else
        LinAlg_GetScalarInVector(&tmp, x1, Dof1_P->Case.Unknown.NumDof - 1);
      if(localDofs)
        LinAlg_SetScalarInVectorOffProcess(&tmp, x2,
                                           Dof2_P->Case.Unknown.NumDof - 1);
      else
        LinAlg_SetScalarInVector(&tmp, x2, Dof2_P->Case.Unknown.NumDof - 1);
      Dof2_P->Type = DOF_UNKNOWN;
    }
    if(!localDofs || pass) {
      if(missing) Message::Warning("Unknown Dof in TransferSolution");
      break;
    }
#if defined(HAVE_MPI)
    MPI_Allreduce(MPI_IN_PLACE, &missing, 1, MPI_INT, MPI_SUM, MPI_COMM_WORLD);
#endif
    if(!missing) break;
    from = Dof_GatherDofsOnFirstRank(DofData1_P);
    to = Dof_GatherDofsOnFirstRank(DofData2_P);
    LinAlg_GetVectorOnFirstRank(x1, all);
  }
  if(from != DofData1_P->DofList) {
    List_Delete(from);
    List_Delete(to);
  }
  LinAlg_AssembleVector(x2);
}

// A pre-resolution is requested by the first element that needs it, which a
// rank may not have: make all the ranks run the same ones, in the same order
void Dof_SyncPreResolutions(List_T *PreResolutionInfo_L)
{
  std::vector<struct PreResolutionInfo> all;
  for(int i = 0; i < List_Nbr(PreResolutionInfo_L); i++)
    all.push_back(
      *(struct PreResolutionInfo *)List_Pointer(PreResolutionInfo_L, i));
  Message::Gather(all, true);
  List_Reset(PreResolutionInfo_L);
  for(struct PreResolutionInfo &info : all)
    if(List_ISearchSeq(PreResolutionInfo_L, &info.Index, fcmp_int) < 0)
      List_Add(PreResolutionInfo_L, &info);
}

// The Dofs with a constraint assigned from a resolution (AssignFromResolution)
// are the unknowns of the systems of this resolution, where they are numbered
// after the others when the first operation is done on the system (see
// Dof_DefineUnknownDofFromSolveOrInitDof). With rank-local Dofs the numbers of
// the unknowns are computed once, by all the ranks together: these Dofs then
// become unknowns before, in the pre-processing of a pre-resolution
// (Run.SolveDofsAreUnknowns).

#if defined(HAVE_MPI)
// the unknown Dofs of this rank that have no number yet, with rank-local Dofs
// (see Dof_NumberUnknownDofLocal)
static std::vector<struct Dof *> UnnumberedLocalDofs;

static void GetUnnumberedLocalDofs(void *a, void *b)
{
  struct Dof *Dof_P = (struct Dof *)a;
  switch(Dof_P->Type) {
  case DOF_FIXEDWITHASSOCIATE_SOLVE:
  case DOF_FIXED_SOLVE:
    if(!Run.SolveDofsAreUnknowns) break;
    // defined by this rank for an element of its partition
    Dof_P->Type = DOF_UNKNOWN;
    Dof_P->Case.Unknown.NumDof = -1;
    Dof_P->Case.Unknown.PartitionOrNonLocal = Message::GetCommRank() + 1;
    UnnumberedLocalDofs.push_back(Dof_P);
    break;
  case DOF_UNKNOWN:
  case DOF_UNKNOWN_INIT:
    if(Dof_P->Case.Unknown.NumDof == -1) UnnumberedLocalDofs.push_back(Dof_P);
    break;
  default: break;
  }
}

// What a rank sends to the home rank of one of its Dofs (its key, and the
// partition for which the rank has defined it), and what it gets back (its
// number and its partition)
struct DofKey {
  long long entity;
  int type, harmonic, partition;
};
struct DofNumber {
  long long num;
  int partition;
};

// The home rank of the Dofs of an entity
static int Dof_HomeRank(long long entity, long long maxEntity)
{
  const int np = Message::GetCommSize();
  if(entity < 0) entity = -entity;
  // (in floating point: the product can exceed 64 bits)
  return (int)std::min((double)(np - 1),
                       (double)entity * np / ((double)maxEntity + 1.));
}

// Sends the keys of the unnumbered Dofs of this rank to their home rank, each
// Dof being the pos[i]-th of the keys sent there; returns the keys received
// from each rank
static std::vector<std::vector<DofKey> > Dof_SendKeysHome(long long maxEntity,
                                                          std::vector<int> &pos)
{
  std::vector<std::vector<DofKey> > send(Message::GetCommSize()), recv;
  pos.resize(UnnumberedLocalDofs.size());
  for(std::size_t i = 0; i < UnnumberedLocalDofs.size(); i++) {
    struct Dof *d = UnnumberedLocalDofs[i];
    std::vector<DofKey> &keys = send[Dof_HomeRank(d->Entity, maxEntity)];
    pos[i] = (int)keys.size();
    keys.push_back({d->Entity, d->NumType, d->Harmonic,
                    d->Case.Unknown.PartitionOrNonLocal});
  }
  Message::Exchange(send, recv);
  return recv;
}

// Groups the keys received by a home rank by Dof, the Dofs being sorted by
// key: dofOf[i] is the Dof of the i-th key. Returns the partition of each Dof:
// non-local if it is for one rank, else the lowest partition that has it, 0
// without any partition.
static std::vector<int> Dof_GroupKeys(const std::vector<DofKey> &keys,
                                      std::vector<int> &dofOf)
{
  const int n = (int)keys.size();
  std::vector<int> order(n);
  for(int i = 0; i < n; i++) order[i] = i;
  std::sort(order.begin(), order.end(), [&](int a, int b) {
    const DofKey &x = keys[a], &y = keys[b];
    if(x.type != y.type) return x.type < y.type;
    if(x.entity != y.entity) return x.entity < y.entity;
    if(x.harmonic != y.harmonic) return x.harmonic < y.harmonic;
    return a < b;
  });
  auto same = [&](int a, int b) {
    const DofKey &x = keys[a], &y = keys[b];
    return x.type == y.type && x.entity == y.entity && x.harmonic == y.harmonic;
  };
  std::vector<int> partitionOf;
  dofOf.resize(n);
  for(int i = 0; i < n;) {
    int j = i, part = 0;
    bool nonLocal = false;
    for(; j < n && same(order[i], order[j]); j++) {
      int p = keys[order[j]].partition;
      if(p < 0) nonLocal = true;
      else if(p > 0 && (!part || p < part)) part = p;
      dofOf[order[j]] = (int)partitionOf.size();
    }
    if(nonLocal) part = -1;
    partitionOf.push_back(part);
    i = j;
  }
  return partitionOf;
}

// Numbers the Dofs of the keys received by a home rank from each rank, and
// returns the number and the partition of the Dof of each key. The equations
// are numbered by block (one for each rank, for its partition, then one for
// the global Dofs), and each block by home rank. split gets the first equation
// of each partition, followed by the number of equations.
static std::vector<std::vector<DofNumber> >
Dof_NumberKeys(const std::vector<std::vector<DofKey> > &keys,
               std::vector<long long> &split)
{
  const int np = Message::GetCommSize(), me = Message::GetCommRank();
  const int blocks = np + 1;
  auto blockOf = [&](int p) { return p > 0 ? std::min(p, np) - 1 : np; };

  // group the keys of each Dof and find its partition
  std::vector<DofKey> all; // the keys received, from each rank in turn
  for(int r = 0; r < np; r++)
    all.insert(all.end(), keys[r].begin(), keys[r].end());
  std::vector<int> dofOf;
  std::vector<int> partitionOf = Dof_GroupKeys(all, dofOf);

  // the number of Dofs of each block on this home rank, on the home ranks
  // before it and on all the home ranks (and not the numbers of each home
  // rank: a table of the size of the number of ranks squared on each rank)
  std::vector<long long> count(blocks, 0), before(blocks, 0), total(blocks, 0);
  for(int part : partitionOf) count[blockOf(part)]++;
  MPI_Exscan(&count[0], &before[0], blocks, MPI_LONG_LONG, MPI_SUM,
             MPI_COMM_WORLD);
  // (MPI_Exscan does not define what the first rank gets)
  if(me == 0) before.assign(blocks, 0);
  MPI_Allreduce(&count[0], &total[0], blocks, MPI_LONG_LONG, MPI_SUM,
                MPI_COMM_WORLD);

  // the first number of each block on this home rank, and the partition split
  std::vector<long long> next(blocks);
  split.assign(1, 0);
  long long first = Current.DofData->NbrDof;
  for(int b = 0; b < blocks; b++) {
    next[b] = first + before[b];
    first += total[b];
    if(b < np) split.push_back(first);
  }
  split.push_back(first);

  // number the Dofs and answer in the order of the received keys
  std::vector<long long> num(partitionOf.size());
  for(std::size_t g = 0; g < partitionOf.size(); g++)
    num[g] = ++next[blockOf(partitionOf[g])];
  std::vector<std::vector<DofNumber> > numbers(np);
  for(int r = 0, i = 0; r < np; r++)
    for(std::size_t k = 0; k < keys[r].size(); k++, i++)
      numbers[r].push_back({num[dofOf[i]], partitionOf[dofOf[i]]});
  return numbers;
}

// Sends back to each rank the numbers of the keys it sent, and gives them to
// the unnumbered Dofs of this rank (see Dof_SendKeysHome)
static void
Dof_SendNumbersBack(const std::vector<std::vector<DofNumber> > &numbers,
                    long long maxEntity, const std::vector<int> &pos)
{
  std::vector<std::vector<DofNumber> > recv;
  Message::Exchange(numbers, recv);
  for(std::size_t i = 0; i < UnnumberedLocalDofs.size(); i++) {
    struct Dof *d = UnnumberedLocalDofs[i];
    const DofNumber &answer = recv[Dof_HomeRank(d->Entity, maxEntity)][pos[i]];
    d->Case.Unknown.NumDof = answer.num;
    d->Case.Unknown.PartitionOrNonLocal = answer.partition;
  }
}

// All the ranks get the global Dofs, numbered by the ranks that have them
static void Dof_ShareGlobalDofs()
{
  std::vector<struct Dof> globals;
  for(struct Dof *d : UnnumberedLocalDofs)
    if(d->Case.Unknown.PartitionOrNonLocal <= 0) globals.push_back(*d);
  Message::Gather(globals, true);
  std::set<long long> nonLocalEquations;
  for(struct Dof &d : globals) {
    if(!Dof_Find(Current.DofData, &d, true)) Dof_Add(Current.DofData, &d);
    if(d.Case.Unknown.PartitionOrNonLocal < 0)
      nonLocalEquations.insert(d.Case.Unknown.NumDof);
  }
  for(long long n : nonLocalEquations)
    Current.DofData->NonLocalEquations.push_back(n);
}

// Numbers the unknown Dofs with rank-local Dofs, when each rank has only
// defined the Dofs of its mesh partition. The Dofs are sent to a "home" rank
// chosen from their entity, which keeps the entities of neighboring numbers
// together.
//
// The home rank knows all the ranks that have a Dof: this gives it one owner.
// As for the numbering by partition with all the Dofs on all the ranks, the
// equations of each partition are consecutive, and the global Dofs come last.
// The numbers only depend on the blocks counted on each home rank, so that they
// can be computed there and sent back without a second exchange.
//
// Global Dofs: a rank whose partition has no element in the region of a global
// Dof has not defined it, but it needs it, e.g. for the global equations; all
// the ranks thus get them all, with the same numbers. The non-local equations
// belong to the last rank.
static void Dof_NumberUnknownDofLocal(void)
{
  UnnumberedLocalDofs.clear();
  Tree_Action(Current.DofData->DofTree, GetUnnumberedLocalDofs);

  // The associated Dofs of global quantities have already been numbered, first
  // (see Dof_DefineAssociateDof), and they belong to the first rank as with
  // all the Dofs on all the ranks. All the ranks treat the global terms, in the
  // same order, so that they must all have given the same numbers.
  long long base[2] = {Current.DofData->NbrDof, -Current.DofData->NbrDof};
  MPI_Allreduce(MPI_IN_PLACE, base, 2, MPI_LONG_LONG, MPI_MIN, MPI_COMM_WORLD);
  if(base[0] != -base[1]) {
    Message::Error("Rank-local Dofs (use -all-dofs): the ranks have numbered "
                   "different associated Dofs (between %lld and %lld)",
                   base[0], -base[1]);
    return;
  }

  Message::Info("Numbering the unknowns over the ranks");
  long long maxEntity = 0;
  for(auto d : UnnumberedLocalDofs)
    if(d->Case.Unknown.PartitionOrNonLocal > 0)
      maxEntity = std::max(maxEntity, d->Entity);
  MPI_Allreduce(MPI_IN_PLACE, &maxEntity, 1, MPI_LONG_LONG, MPI_MAX,
                MPI_COMM_WORLD);

  // send the keys of the Dofs to their home rank, which numbers them and sends
  // their numbers back
  std::vector<int> pos;
  std::vector<long long> split;
  std::vector<std::vector<DofKey> > keys = Dof_SendKeysHome(maxEntity, pos);
  Dof_SendNumbersBack(Dof_NumberKeys(keys, split), maxEntity, pos);

  Dof_ShareGlobalDofs();
  UnnumberedLocalDofs.clear();
  // the ranks that lack a non-local fixed Dof get it here, with its value
  Dof_ShareNonLocalFixedDofs();

  Current.DofData->NbrDof = split.back();
  Current.DofData->PartitionSplit = split;
  Dof_InfoPartitionSplit(Current.DofData);
}
#endif

// the unknown Dofs that have no number yet, by mesh partition (0 for the
// elements without partition, -1 for the non-local, e.g. global, Dofs)
static std::map<int, std::vector<struct Dof *>> UnnumberedDofs;

static void GetUnnumberedDofs(void *a, void *b)
{
  struct Dof *Dof_P = (struct Dof *)a;
  if((Dof_P->Type == DOF_UNKNOWN || Dof_P->Type == DOF_UNKNOWN_INIT) &&
     Dof_P->Case.Unknown.NumDof == -1) {
    UnnumberedDofs[Dof_P->Case.Unknown.PartitionOrNonLocal].push_back(Dof_P);
  }
}

void Dof_NumberUnknownDof(void)
{
#if defined(HAVE_MPI)
  if(Dof_UseLocalDofs()) {
    Dof_NumberUnknownDofLocal();
    return;
  }
#endif
  UnnumberedDofs.clear();
  if(Current.DofData->DofTree)
    Tree_Action(Current.DofData->DofTree, GetUnnumberedDofs);
  else
    List_Action(Current.DofData->DofList, GetUnnumberedDofs);

  Current.DofData->PartitionSplit.clear();
  Current.DofData->PartitionSplit.push_back(0);
  // number dofs by partition and keep track of last dof in each partition
  for(auto &p : UnnumberedDofs) {
    if(p.first > 0) {
      Message::Debug("Numbering %lu dofs in partition %d", p.second.size(),
                     p.first);
      for(auto &d : p.second) {
        d->Case.Unknown.NumDof = ++(Current.DofData->NbrDof);
      }
      Current.DofData->PartitionSplit.push_back(Current.DofData->NbrDof);
    }
  }

  // number remaining (global and non-partitioned) dofs
  for(auto &p : UnnumberedDofs) {
    if(p.first <= 0) {
      Message::Debug("Numbering %lu global or non-partitioned dofs",
                     p.second.size());
      for(auto &d : p.second) {
        d->Case.Unknown.NumDof = ++(Current.DofData->NbrDof);
        if(p.first < 0)
          Current.DofData->NonLocalEquations.push_back(Current.DofData->NbrDof);
      }
    }
  }

  Current.DofData->PartitionSplit.push_back(Current.DofData->NbrDof);
  UnnumberedDofs.clear();
  Dof_InfoPartitionSplit(Current.DofData);
}

// The Dof associated with a fixed Dof of a global quantity (e.g. the current
// of a region whose voltage is imposed): the fixed Dof (E1, E2), whose
// equation would otherwise be dropped, gets an equation of its own, for the
// associated unknown (D1, D2). Unlike the other unknowns, the associated ones
// are numbered here, when they are defined: before the unknowns numbered by
// Dof_NumberUnknownDof, and in the same order on all the ranks, which all treat
// the global terms.
void Dof_DefineAssociateDof(int E1, long long E2, int D1, long long D2,
                            int NbrHar, bool Init, double *Val, double *Val2)
{
  struct Dof Dof, Equ, *Equ_P;

  Equ.NumType = E1;
  Equ.Entity = E2;

  for(int k = 0; k < NbrHar; k += gSCALAR_SIZE) {
    Equ.Harmonic = k;
    if(!(Equ_P = Dof_Find(Current.DofData, &Equ, true))) continue;
    switch(Equ_P->Type) {
    case DOF_FIXED:
    case DOF_FIXED_SOLVE:
      Equ_P->Type = (Equ_P->Type == DOF_FIXED) ? DOF_FIXEDWITHASSOCIATE :
                                                 DOF_FIXEDWITHASSOCIATE_SOLVE;
      // (FIXME: the equation is numbered even if the associated Dof exists
      // already)
      Equ_P->Case.FixedAssociate.NumDof = ++(Current.DofData->NbrDof);
      Dof.NumType = D1;
      Dof.Entity = D2;
      Dof.Harmonic = k;
      if(!Dof_Find(Current.DofData, &Dof, true)) {
        Dof.Type = Init ? DOF_UNKNOWN_INIT : DOF_UNKNOWN;
        if(Init) {
          LinAlg_SetScalar(&Dof.Val, &Val[k]);
          LinAlg_SetScalar(&Dof.Val2, &Val2[k]);
        }
        Dof.Case.Unknown.NumDof = Current.DofData->NbrDof;
        Dof.Case.Unknown.PartitionOrNonLocal = -1;
        Current.DofData->NonLocalEquations.push_back(Dof.Case.Unknown.NumDof);
        Dof_Add(Current.DofData, &Dof);
      }
      else {
        Message::Warning("Associated Dof of a fixed Dof already defined");
      }
      break;
    case DOF_UNKNOWN:
    case DOF_UNKNOWN_INIT: {
      // the associated Dof of an unknown is an unknown (of this harmonic)
      struct Dof Unknown;
      Unknown.NumType = D1;
      Unknown.Entity = D2;
      Unknown.Harmonic = k;
      if(!Dof_Find(Current.DofData, &Unknown, true)) {
        Unknown.Type = Init ? DOF_UNKNOWN_INIT : DOF_UNKNOWN;
        if(Init) {
          LinAlg_SetScalar(&Unknown.Val, &Val[k]);
          LinAlg_SetScalar(&Unknown.Val2, &Val2[k]);
        }
        Unknown.Case.Unknown.NumDof = -1;
        Unknown.Case.Unknown.PartitionOrNonLocal = 0;
        Dof_Add(Current.DofData, &Unknown);
      }
    } break;
    }
  }
}

// PROCESSING (Codes in List)

// Whether the Dof (D1, D2) of the first harmonic is defined in the current
// system (in its tree in the pre-processing, in its list otherwise)
bool Dof_IsDefined(int D1, long long D2)
{
  struct Dof Dof;
  Dof.NumType = D1;
  Dof.Entity = D2;
  Dof.Harmonic = 0;
  return Dof_Find(Current.DofData, &Dof, Current.DofData->DofTree != NULL) !=
         NULL;
}

// Whether Dof_GetDofStruct looks for the auxiliary unknowns of the subdomain,
// those of which neighbor, and whether for an end on the boundary of the
// subdomain (see Dof_SearchAuxiliaryDofs)
static bool SearchAuxiliaryDofs = false;
static int NeighborOfAuxiliaryDofs = -1;
static bool EndOfAuxiliaryDofs = false;

static struct Dof *Dof_FindAuxiliary(struct DofData *DofData_P, int neighbor,
                                     const struct Dof *Dof_P)
{
  const std::vector<std::pair<int, int> > &all = DofData_P->AuxiliaryNeighbors;
  std::vector<struct Dof> &dofs = DofData_P->AuxiliaryDofs;
  for(std::size_t i = 0; i < all.size(); i++) {
    if(all[i].first != neighbor) continue;
    auto end =
      (i + 1 < all.size()) ? dofs.begin() + all[i + 1].second : dofs.end();
    auto it = std::lower_bound(dofs.begin() + all[i].second, end, *Dof_P,
                               [](const struct Dof &a, const struct Dof &b) {
                                 return fcmp_Dof(&a, &b) < 0;
                               });
    if(it != end && !fcmp_Dof(&*it, Dof_P)) return &*it;
  }
  return NULL;
}

struct Dof *Dof_GetDofStruct(struct DofData *DofData_P, int D1, long long D2,
                             int D3)
{
  struct Dof Dof;

  Dof.NumType = D1;
  Dof.Entity = D2;
  Dof.Harmonic = D3;

  if(SearchAuxiliaryDofs) {
    if(struct Dof *found =
         Dof_FindAuxiliary(DofData_P, NeighborOfAuxiliaryDofs, &Dof))
      return found;
    // (an end also has the unknowns of the other interfaces)
    if(EndOfAuxiliaryDofs)
      for(const std::pair<int, int> &other : DofData_P->AuxiliaryNeighbors) {
        if(other.first == NeighborOfAuxiliaryDofs) continue;
        if(struct Dof *found =
             Dof_FindAuxiliary(DofData_P, other.first, &Dof))
          return found;
      }
  }

  return Dof_Find(DofData_P, &Dof, false);
}

// With rank-local Dofs, all the ranks get the fixed Dofs of the non-local
// basis functions from the ranks that have defined them, with their values: a
// rank whose partition has no element in the equations of such a Dof (e.g. the
// current of a cohomology cut, fixed by Assign) has not defined it, but it
// needs it to evaluate the basis function on the other elements of its
// support. Done when the Dofs are numbered, and after each update of the
// constraints, which is only done by the ranks that have defined them. A Dof
// fixed by AssignFromResolution is shared without its value (numbering comes
// before the pre-resolutions): the ranks that lack it get it waiting, and
// TransferSolution gives it its value on all the ranks.
void Dof_ShareNonLocalFixedDofs()
{
#if defined(HAVE_MPI)
  if(!Dof_UseLocalDofs()) return;
  struct DofData *D = Current.DofData;
  const bool tree = D->DofTree != NULL;
  std::vector<struct Dof> fixed;
  for(struct Dof &key : D->NonLocalFixedDofs)
    fixed.push_back(*Dof_Find(D, &key, tree));
  Message::Gather(fixed, true);
  for(struct Dof &d : fixed) {
    if(struct Dof *Dof_P = Dof_Find(D, &d, tree)) {
      Dof_P->Val = d.Val;
      Dof_P->Val2 = d.Val2;
    }
    else { // missing: only at numbering time (UpdateConstraint adds none)
      Dof_Add(D, &d);
      Dof_AddTimeFunctionIndex(d.Case.FixedAssociate.TimeFunctionIndex);
    }
  }
  // All the ranks get the time functions of the fixed Dofs of all the ranks:
  // the separate assembly (GenerateSeparate, TimeLoopRungeKutta) has one
  // vector per time function, which all the ranks must create.
  std::vector<int> timeFunctions;
  for(int i = 0; i < List_Nbr(D->TimeFunctionIndex); i++)
    timeFunctions.push_back(*(int *)List_Pointer(D->TimeFunctionIndex, i));
  Message::Gather(timeFunctions, true);
  for(int index : timeFunctions) Dof_AddTimeFunctionIndex(index);
#endif
}

// In parallel, with the subdomains of the mesh partitions (Opt.MeshSubdomains),
// the subdomain of a rank is its partition, extended by its overlap if it is
// read (Opt.MeshOverlap): the elements of other partitions around it (see
// GeoData.Overlap). The rank defines the Dofs of its overlap elements in the
// pre-processing, as those of its partition (see IsElementOfThisRank in
// Treatment_Formulation.cpp): they get their
// numbers from the ranks that own them, and are ghosts of the vectors of the
// rank. The Dofs of the elements of the subdomain are recorded as they are
// defined, as a rank also has Dofs that are not in its subdomain (those of the
// regions of the Link constraints and of the global quantities, which all the
// ranks define).
static bool SubdomainElement = false;

void Dof_SetSubdomainElement(bool in) { SubdomainElement = in; }

void Dof_AddSubdomainDof(int D1, long long D2)
{
  if(!SubdomainElement) return;
  std::vector<std::pair<int, long long> > &dofs =
    Current.DofData->SubdomainDofs;
  // (the Dofs of an element are those of its neighbors: remove the duplicates
  // as they pile up)
  static std::size_t unique = 0;
  if(dofs.size() < unique) unique = 0;
  if(dofs.size() > 2 * unique + 1024) {
    Dof_SortSubdomainDofs(Current.DofData);
    unique = dofs.size();
  }
  dofs.push_back({D1, D2});
}

// The equations (starting at 0) of the unknowns of the subdomain of this rank:
// those of the Dofs of its elements that are unknowns (or the associated
// unknowns of fixed Dofs) or that are linked to unknowns, through the whole
// chain of the Link constraints (e.g. a corner linked twice by periodicity);
// fixed Dofs are not in it. The rows owned by the rank are not added here.
void Dof_GetSubdomainEquations(struct DofData *DofData_P,
                               std::vector<long long> &equ)
{
  equ.clear();
  Dof_SortSubdomainDofs(DofData_P);
  for(auto &d : DofData_P->SubdomainDofs) {
    for(int k = 0; k < DofData_P->NbrHar; k += gSCALAR_SIZE) {
      struct Dof *Dof_P = Dof_GetDofStruct(DofData_P, d.first, d.second, k);
      for(int chain = 0; Dof_P && chain < 100 &&
                         (Dof_P->Type == DOF_LINK || Dof_P->Type == DOF_LINKCPLX);
          chain++)
        Dof_P = Dof_P->Case.Link.Dof;
      if(!Dof_P) continue;
      switch(Dof_P->Type) {
      case DOF_UNKNOWN:
      case DOF_UNKNOWN_INIT: equ.push_back(Dof_P->Case.Unknown.NumDof - 1); break;
      case DOF_FIXEDWITHASSOCIATE:
      case DOF_FIXEDWITHASSOCIATE_SOLVE:
        equ.push_back(Dof_P->Case.FixedAssociate.NumDof - 1);
        break;
      default: break;
      }
    }
  }
  std::sort(equ.begin(), equ.end());
  equ.erase(std::unique(equ.begin(), equ.end()), equ.end());
}

void Dof_SearchAuxiliaryDofs(bool search, int neighbor, bool end)
{
  SearchAuxiliaryDofs = search;
  NeighborOfAuxiliaryDofs = neighbor;
  EndOfAuxiliaryDofs = end;
}

void Dof_GetAuxiliaryEquations(struct DofData *DofData_P,
                               std::vector<int> &neighbors,
                               std::vector<long long> &keys)
{
  neighbors.assign(DofData_P->NbrAuxiliaryDofs, -1);
  keys.assign(3 * DofData_P->NbrAuxiliaryDofs, 0);
  const std::vector<std::pair<int, int> > &all = DofData_P->AuxiliaryNeighbors;
  const std::vector<struct Dof> &dofs = DofData_P->AuxiliaryDofs;
  for(std::size_t i = 0; i < all.size(); i++) {
    const std::size_t end = (i + 1 < all.size()) ? all[i + 1].second :
                                                   dofs.size();
    for(std::size_t d = all[i].second; d < end; d++) {
      if(dofs[d].Type != DOF_AUXILIARY || !dofs[d].Case.Unknown.NumDof)
        continue;
      const int e = (int)(dofs[d].Case.Unknown.NumDof - DofData_P->NbrDof - 1);
      neighbors[e] = all[i].first;
      keys[3 * e] = dofs[d].NumType;
      keys[3 * e + 1] = dofs[d].Entity;
      keys[3 * e + 2] = dofs[d].Harmonic;
    }
  }
}

static bool Dof_IsInSubdomain(struct DofData *DofData_P, int D1, long long D2)
{
  return std::binary_search(DofData_P->SubdomainDofs.begin(),
                            DofData_P->SubdomainDofs.end(),
                            std::pair<int, long long>(D1, D2));
}

// (Dof_DefineAuxiliaryDof looks for the Dofs in those of the subdomain, which
// do not change until Dof_NumberAuxiliaryDofs: they are sorted once)
void Dof_StartAuxiliaryDofs(struct DofData *DofData_P)
{
  Dof_SortSubdomainDofs(DofData_P);
  DofData_P->DefinedAuxiliaryDofs.clear();
}

void Dof_DefineAuxiliaryDof(int D1, long long D2, int Constraint,
                            const double Value[], long long D2_Link)
{
  if(Dof_IsInSubdomain(Current.DofData, D1, D2)) return;
  // (an initial value leaves it unknown)
  if(Constraint == INIT || Constraint == INITFROMRESOLUTION) Constraint = NONE;
  struct DefinedAuxiliaryDof a = {
    NeighborOfAuxiliaryDofs, D1, Constraint, D2, 0, 1., 0., EndOfAuxiliaryDofs};
  if(Constraint == CST_LINK || Constraint == CST_LINKCPLX) {
    a.EntityRef = D2_Link;
    a.Coef = Value[0];
    if(Constraint == CST_LINKCPLX) a.Coef2 = Value[1];
  }
  Current.DofData->DefinedAuxiliaryDofs.push_back(a);
}

// Sorts the definitions by neighbor and by key, and keeps the first one of
// each Dof
static void
Dof_SortDefinedAuxiliaryDofs(std::vector<struct DefinedAuxiliaryDof> &all)
{
  std::stable_sort(
    all.begin(), all.end(),
    [](const struct DefinedAuxiliaryDof &a, const struct DefinedAuxiliaryDof &b) {
      if(a.Neighbor != b.Neighbor) return a.Neighbor < b.Neighbor;
      if(a.NumType != b.NumType) return a.NumType < b.NumType;
      return a.Entity < b.Entity;
    });
  all.erase(std::unique(all.begin(), all.end(),
                        [](const struct DefinedAuxiliaryDof &a,
                           const struct DefinedAuxiliaryDof &b) {
                          return a.Neighbor == b.Neighbor &&
                                 a.NumType == b.NumType && a.Entity == b.Entity;
                        }),
            all.end());
}

void Dof_NumberAuxiliaryDofs(struct DofData *DofData_P)
{
  std::vector<struct DefinedAuxiliaryDof> &all =
    DofData_P->DefinedAuxiliaryDofs;
  // the definitions of the ends: none for a Dof that another element defines,
  // for whatever neighbor, and no neighbor (-2) for the other ones if the
  // unknowns are by neighbor
  std::set<std::pair<int, long long> > notOfEnds;
  for(const struct DefinedAuxiliaryDof &a : all)
    if(!a.End) notOfEnds.insert({a.NumType, a.Entity});
  std::vector<struct DefinedAuxiliaryDof> kept;
  for(struct DefinedAuxiliaryDof a : all) {
    if(a.End) {
      if(notOfEnds.count({a.NumType, a.Entity})) continue;
      if(a.Neighbor >= 0) a.Neighbor = -2;
    }
    kept.push_back(a);
  }
  all.swap(kept);
  Dof_SortDefinedAuxiliaryDofs(all);
  // the references of the links that no element has defined are unknowns (last,
  // so that the definition of an element is kept)
  for(std::size_t i = 0, n = all.size(); i < n; i++) {
    const struct DefinedAuxiliaryDof a = all[i];
    if((a.Constraint == CST_LINK || a.Constraint == CST_LINKCPLX) &&
       !Dof_IsInSubdomain(DofData_P, a.NumType, a.EntityRef))
      all.push_back(
        {a.Neighbor, a.NumType, NONE, a.EntityRef, 0, 1., 0., a.End});
  }
  Dof_SortDefinedAuxiliaryDofs(all);

  DofData_P->AuxiliaryDofs.clear();
  DofData_P->AuxiliaryNeighbors.clear();
  DofData_P->NbrAuxiliaryDofs = 0;
  DofData_P->AuxiliaryDofsDefined = true;
  for(const struct DefinedAuxiliaryDof &a : all) {
    if(DofData_P->AuxiliaryNeighbors.empty() ||
       DofData_P->AuxiliaryNeighbors.back().first != a.Neighbor)
      DofData_P->AuxiliaryNeighbors.push_back(
        {a.Neighbor, (int)DofData_P->AuxiliaryDofs.size()});
    struct Dof Dof;
    Dof.NumType = a.NumType;
    Dof.Entity = a.Entity;
    for(int k = 0; k < DofData_P->NbrHar; k += gSCALAR_SIZE) {
      Dof.Harmonic = k;
      if(a.Constraint == CST_LINK || a.Constraint == CST_LINKCPLX) {
        Dof.Type = (a.Constraint == CST_LINK) ? DOF_LINK : DOF_LINKCPLX;
        Dof.Case.Link.EntityRef = a.EntityRef;
        Dof.Case.Link.Coef = a.Coef;
        Dof.Case.Link.Coef2 = a.Coef2;
        Dof.Case.Link.Dof = NULL;
      }
      else {
        Dof.Type = DOF_AUXILIARY;
        Dof.Case.Unknown.NumDof =
          (a.Constraint == NONE) ?
            DofData_P->NbrDof + ++DofData_P->NbrAuxiliaryDofs :
            0;
        Dof.Case.Unknown.PartitionOrNonLocal = 0;
      }
      DofData_P->AuxiliaryDofs.push_back(Dof);
    }
  }
  // the references of the links (the Dofs no longer move)
  std::size_t i = 0;
  for(const struct DefinedAuxiliaryDof &a : all)
    for(int k = 0; k < DofData_P->NbrHar; k += gSCALAR_SIZE, i++) {
      if(a.Constraint != CST_LINK && a.Constraint != CST_LINKCPLX) continue;
      struct Dof Dof;
      Dof.NumType = a.NumType;
      Dof.Entity = a.EntityRef;
      Dof.Harmonic = k;
      struct Dof *found = Dof_FindAuxiliary(DofData_P, a.Neighbor, &Dof);
      if(!found) found = Dof_Find(DofData_P, &Dof, false);
      if(!found) Message::Error("No reference for a linked auxiliary unknown");
      DofData_P->AuxiliaryDofs[i].Case.Link.Dof = found;
    }
  std::vector<struct DefinedAuxiliaryDof>().swap(all);

  // (the array of the dummy Dofs of a multi-harmonic system is read for all
  // the equations)
  if(DofData_P->DummyDof) {
    const long long n = DofData_P->NbrDof + DofData_P->NbrAuxiliaryDofs;
    DofData_P->DummyDof =
      (int *)Realloc(DofData_P->DummyDof, (n + 1) * sizeof(int));
    for(long long k = DofData_P->NbrDof; k < n; k++) DofData_P->DummyDof[k] = 0;
  }
}

void Dof_UpdateAssignFixedDof(int D1, long long D2, int NbrHar, double *Val,
                              double *Val2)
{
  struct Dof Dof, *Dof_P;
  int k;

  Dof.NumType = D1;
  Dof.Entity = D2;

  for(k = 0; k < NbrHar; k += gSCALAR_SIZE) {
    Dof.Harmonic = k;
    Dof_P = Dof_Find(Current.DofData, &Dof, Current.DofData->DofTree != NULL);
    LinAlg_SetScalar(&Dof_P->Val, &Val[Dof_P->Harmonic]);
    LinAlg_SetScalar(&Dof_P->Val2, &Val2[Dof_P->Harmonic]);
  }
}

void Dof_UpdateLinkDof(int D1, long long D2, int NbrHar, double Value[],
                       long long D2_Link)
{
  struct Dof Dof, *Dof_P;
  int k;

  Dof.NumType = D1;
  Dof.Entity = D2;

  for(k = 0; k < NbrHar; k += gSCALAR_SIZE) {
    Dof.Harmonic = k;
    Dof_P = Dof_Find(Current.DofData, &Dof, Current.DofData->DofTree != NULL);

    if(Dof_P->Type == DOF_LINK || Dof_P->Type == DOF_LINKCPLX) {
      Dof_P->Case.Link.Coef = Value[0];
      if(Dof_P->Type == DOF_LINKCPLX) Dof_P->Case.Link.Coef2 = Value[1];
      Dof_P->Case.Link.EntityRef = D2_Link;
      Dof_P->Case.Link.Dof = NULL;
    }
  }
}

// Whether the Dofs are numbered by mesh partition, with one partition for each
// MPI rank (plus possibly the non-partitioned Dofs, which go to the last rank)
bool Dof_HasRankPartitions()
{
  int np = Message::GetCommSize();
  if(np == 1 || !Message::GetIsCommWorld() || !Current.DofData) return false;
  int ns = (int)Current.DofData->PartitionSplit.size();
  return ns == np + 1 || ns == np + 2;
}

// Whether equation n (starting at 0) of the system is non-local, i.e. a global
// quantity coupled to many entities, whose equation belongs to the last rank
bool Dof_IsNonLocalEquation(const struct DofData *DofData_P, long long n)
{
  static int id = -1; // of the system in equ
  static std::size_t nb = 0;
  static std::unordered_set<long long> equ;
  const std::vector<long long> &nl = DofData_P->NonLocalEquations;
  if(nl.empty()) return false;
  if(id != DofData_P->Id || nb != nl.size()) {
    id = DofData_P->Id;
    nb = nl.size();
    equ.clear();
    for(long long e : nl) equ.insert(e - 1); // equation numbers start at 1
  }
  return equ.count(n) > 0;
}

// Adds Val, the coefficient of the unknown Dof_P in the equation Equ_P, to the
// matrix Mat, or to the right-hand side Vec if Dof_P is fixed. NbrHar only
// tells whether Val is a real value (1) or a complex one (more than 1: Val[0]
// + j Val[1], a 2x2 block of real values on the unknowns Equ_P, Equ_P + 1 and
// Dof_P, Dof_P + 1 in real arithmetic, see LinAlg_AddComplexInMatrix).
void Dof_AssembleInMat(struct Dof *Equ_P, struct Dof *Dof_P, int NbrHar,
                       double *Val, gMatrix *Mat, gVector *Vec, List_T *Vecs)
{
  gScalar tmp, tmp2;
  double valtmp[2], d1, d2;

  // (the auxiliary unknowns fixed by a constraint)
  if((Equ_P->Type == DOF_AUXILIARY && !Equ_P->Case.Unknown.NumDof) ||
     (Dof_P->Type == DOF_AUXILIARY && !Dof_P->Case.Unknown.NumDof))
    return;

  switch(Equ_P->Type) {
  case DOF_UNKNOWN:
  case DOF_FIXEDWITHASSOCIATE:
  case DOF_AUXILIARY:

    switch(Dof_P->Type) {
    case DOF_UNKNOWN:
    case DOF_AUXILIARY:
      if(Current.DofData->Flag_RHS) break;
      if(NbrHar == 1) {
        LinAlg_AddDoubleInMatrix(Val[0], Mat, Equ_P->Case.Unknown.NumDof - 1,
                                 Dof_P->Case.Unknown.NumDof - 1);
      }
      else
        LinAlg_AddComplexInMatrix(
          Val[0], Val[1], Mat, Equ_P->Case.Unknown.NumDof - 1,
          Dof_P->Case.Unknown.NumDof - 1,
          (gSCALAR_SIZE == 1) ? ((Equ_P + 1)->Case.Unknown.NumDof - 1) : -1,
          (gSCALAR_SIZE == 1) ? ((Dof_P + 1)->Case.Unknown.NumDof - 1) : -1);
      break;

    case DOF_FIXED:
    case DOF_FIXEDWITHASSOCIATE:
      if(Vec) {
        if(NbrHar == 1) {
          if(Val[0]) {
            LinAlg_ProdScalarDouble(
              &Dof_P->Val,
              Current.DofData->CurrentSolution->TimeFunctionValues
                [Dof_P->Case.FixedAssociate.TimeFunctionIndex],
              &tmp);
            LinAlg_ProdScalarDouble(&tmp, -Val[0], &tmp);
            LinAlg_AddScalarInVector(&tmp, Vec, Equ_P->Case.Unknown.NumDof - 1);
            if(Vecs) { // experimental
              int index = List_ISearchSeq(
                Current.DofData->TimeFunctionIndex,
                &Dof_P->Case.FixedAssociate.TimeFunctionIndex, fcmp_int);
              if(index >= 0 && index < List_Nbr(Vecs)) {
                gVector *v = (gVector *)List_Pointer(Vecs, index);
                LinAlg_AddScalarInVector(&tmp, v,
                                         Equ_P->Case.Unknown.NumDof - 1);
              }
              else {
                Message::Error("Something wrong in multi-vec assembly");
              }
            }
          }
        }
        else {
          LinAlg_ProdScalarDouble(
            &Dof_P->Val,
            Current.DofData->CurrentSolution->TimeFunctionValues
              [Dof_P->Case.FixedAssociate.TimeFunctionIndex],
            &tmp);
          if(gSCALAR_SIZE == 2) {
            LinAlg_ProdScalarComplex(&tmp, -Val[0], -Val[1], &valtmp[0],
                                     &valtmp[1]);
          }
          else {
            LinAlg_GetDoubleInScalar(&d1, &tmp);
            LinAlg_ProdScalarDouble(
              &(Dof_P + 1)->Val,
              Current.DofData->CurrentSolution->TimeFunctionValues
                [Dof_P->Case.FixedAssociate.TimeFunctionIndex],
              &tmp2);
            LinAlg_GetDoubleInScalar(&d2, &tmp2);
            valtmp[0] = -d1 * Val[0] + d2 * Val[1];
            valtmp[1] = -d1 * Val[1] - d2 * Val[0];
          }
          LinAlg_AddComplexInVector(
            valtmp[0], valtmp[1], Vec, Equ_P->Case.Unknown.NumDof - 1,
            (gSCALAR_SIZE == 1) ? ((Equ_P + 1)->Case.Unknown.NumDof - 1) : -1);
        }
      }
      break;

    case DOF_LINK:
      if(NbrHar == 1)
        valtmp[0] = Val[0] * Dof_P->Case.Link.Coef;
      else {
        valtmp[0] = Val[0] * Dof_P->Case.Link.Coef;
        valtmp[1] = Val[1] * Dof_P->Case.Link.Coef;
      }
      Dof_AssembleInMat(Equ_P, Dof_P->Case.Link.Dof, NbrHar, valtmp, Mat, Vec,
                        Vecs);
      break;

    case DOF_LINKCPLX:
      if(NbrHar == 1)
        Message::Error("LinkCplx only valid for Complex systems");
      else {
        valtmp[0] =
          Val[0] * Dof_P->Case.Link.Coef - Val[1] * Dof_P->Case.Link.Coef2;
        valtmp[1] =
          Val[1] * Dof_P->Case.Link.Coef + Val[0] * Dof_P->Case.Link.Coef2;
      }
      Dof_AssembleInMat(Equ_P, Dof_P->Case.Link.Dof, NbrHar, valtmp, Mat, Vec,
                        Vecs);
      break;

    case DOF_FIXED_SOLVE:
    case DOF_FIXEDWITHASSOCIATE_SOLVE:
      Message::Error("Wrong Constraints: "
                     "remaining Dof(s) waiting to be fixed by a Resolution");
      break;

    case DOF_UNKNOWN_INIT:
      Message::Error("Wrong Initial Constraints: "
                     "remaining Dof(s) with non-fixed initial conditions");
      break;
    }

    break;

  case DOF_LINK:
    if(NbrHar == 1)
      valtmp[0] = Val[0] * Equ_P->Case.Link.Coef;
    else {
      valtmp[0] = Val[0] * Equ_P->Case.Link.Coef;
      valtmp[1] = Val[1] * Equ_P->Case.Link.Coef;
    }
    Dof_AssembleInMat(Equ_P->Case.Link.Dof, Dof_P, NbrHar, valtmp, Mat, Vec,
                      Vecs);
    break;

  case DOF_LINKCPLX:
    if(NbrHar == 1)
      Message::Error("LinkCplx only valid for Complex systems");
    else { // Warning: conjugate!
      valtmp[0] =
        Val[0] * Equ_P->Case.Link.Coef + Val[1] * Equ_P->Case.Link.Coef2;
      valtmp[1] =
        Val[1] * Equ_P->Case.Link.Coef - Val[0] * Equ_P->Case.Link.Coef2;
    }
    Dof_AssembleInMat(Equ_P->Case.Link.Dof, Dof_P, NbrHar, valtmp, Mat, Vec,
                      Vecs);
    break;
  }
}

// Assembles an elementary matrix times Factor in Mat, as Dof_AssembleInMat
// does for each of its entries: Val gives the NbrHar values of the entry of
// the equation i and the Dof j at ((i * NbrCol) + j) * NbrHar (NbrHar is 1, or
// 2 with complex scalars). The row i is also multiplied by RowFactor[i], if
// given (real scalars).
//
// The matrix is not assembled at once: it is kept (Pending), and the
// elementary matrices of the next terms that have the same equations and Dofs
// and go to the same matrix (e.g. the stiffness and the mass terms of an
// element) are added to it, times their factor. Dof_FlushElementaryMatrix
// assembles the sum: each assembly inserts the rows in the matrix, which
// costs more than computing an elementary matrix at low order. It is called
// here when the next elementary matrix differs, and must be called when the
// element is done and before the matrices of the system are changed.
static struct {
  std::vector<struct Dof *> Equ, Dof;
  int NbrHar = 0;
  std::vector<double> Val; // the sum, with one column per Dof
  gMatrix *Mat = nullptr; // (NULL if there is no pending matrix)
  gVector *Vec = nullptr;
  List_T *Vecs = nullptr;
} Pending;

void Dof_AssembleElementaryMatrix(int NbrEqu, struct Dof **Equ, int NbrDof,
                                  struct Dof **Dof, int NbrHar,
                                  const double *Val, int NbrCol,
                                  const double Factor[2], gMatrix *Mat,
                                  gVector *Vec, List_T *Vecs,
                                  const double *RowFactor)
{
  const bool same =
    Pending.Mat == Mat && Pending.Vec == Vec && Pending.Vecs == Vecs &&
    Pending.NbrHar == NbrHar && (int)Pending.Equ.size() == NbrEqu &&
    (int)Pending.Dof.size() == NbrDof &&
    !memcmp(Pending.Equ.data(), Equ, NbrEqu * sizeof(struct Dof *)) &&
    !memcmp(Pending.Dof.data(), Dof, NbrDof * sizeof(struct Dof *));
  if(!same) {
    Dof_FlushElementaryMatrix();
    Pending.Equ.assign(Equ, Equ + NbrEqu);
    Pending.Dof.assign(Dof, Dof + NbrDof);
    Pending.NbrHar = NbrHar;
    Pending.Val.assign((std::size_t)NbrEqu * NbrDof * NbrHar, 0.);
    Pending.Mat = Mat;
    Pending.Vec = Vec;
    Pending.Vecs = Vecs;
  }
  for(int i = 0; i < NbrEqu; i++) {
    const double *v = Val + (std::size_t)i * NbrCol * NbrHar;
    double *w = Pending.Val.data() + (std::size_t)i * NbrDof * NbrHar;
    if(NbrHar == 2)
      for(int j = 0; j < NbrDof; j++) {
        const double a = v[2 * j], b = v[2 * j + 1];
        w[2 * j] += a * Factor[0] - b * Factor[1];
        w[2 * j + 1] += a * Factor[1] + b * Factor[0];
      }
    else {
      const double f = RowFactor ? Factor[0] * RowFactor[i] : Factor[0];
      for(int j = 0; j < NbrDof; j++) w[j] += f * v[j];
    }
  }
}

// Assembles the pending elementary matrix, if any. The entries of the
// equations and Dofs that are unknowns (directly or through links with real
// coefficients), i.e. nearly all of them, are added one row at a time, with
// the columns sorted once for all the rows: assembling them one by one costs
// a search in the row of the matrix for each entry, which dominates for the
// high order elements. The other entries (fixed Dofs, etc.) are assembled one
// by one.
void Dof_FlushElementaryMatrix()
{
  if(!Pending.Mat) return;
  const int NbrEqu = (int)Pending.Equ.size(), NbrDof = (int)Pending.Dof.size();
  const int NbrHar = Pending.NbrHar;
  static std::vector<long long> row, col, cols;
  static std::vector<int> order;
  static std::vector<double> rowCoef, colCoef, re, im;

  // follows the links with real coefficients
  auto resolve = [](struct Dof *D, double &coef) {
    coef = 1.;
    while(D->Type == DOF_LINK) {
      coef *= D->Case.Link.Coef;
      D = D->Case.Link.Dof;
    }
    return D;
  };

  // the rows and the columns of the unknowns (-1 for the others)
  row.resize(NbrEqu);
  rowCoef.resize(NbrEqu);
  for(int i = 0; i < NbrEqu; i++) {
    struct Dof *D = resolve(Pending.Equ[i], rowCoef[i]);
    row[i] = (D->Type == DOF_UNKNOWN || D->Type == DOF_FIXEDWITHASSOCIATE ||
              D->Type == DOF_AUXILIARY) ?
               D->Case.Unknown.NumDof - 1 :
               -1;
  }
  col.resize(NbrDof);
  colCoef.resize(NbrDof);
  order.clear();
  for(int j = 0; j < NbrDof; j++) {
    struct Dof *D = resolve(Pending.Dof[j], colCoef[j]);
    col[j] = (D->Type == DOF_UNKNOWN || D->Type == DOF_AUXILIARY) ?
               D->Case.Unknown.NumDof - 1 :
               -1;
    if(col[j] >= 0) order.push_back(j);
  }
  std::sort(order.begin(), order.end(),
            [&](int a, int b) { return col[a] < col[b]; });
  const int n = (int)order.size();
  cols.resize(n);
  for(int k = 0; k < n; k++) cols[k] = col[order[k]];
  re.resize(n);
  im.resize(n);

  const bool complex = (NbrHar == 2);
  const bool noMatrix = Current.DofData->Flag_RHS;
  for(int i = 0; i < NbrEqu; i++) {
    double *v = Pending.Val.data() + (std::size_t)i * NbrDof * NbrHar;
    if(row[i] >= 0 && !noMatrix && n) {
      for(int k = 0; k < n; k++) {
        const int j = order[k];
        const double c = rowCoef[i] * colCoef[j];
        re[k] = c * v[NbrHar * j];
        if(complex) im[k] = c * v[2 * j + 1];
      }
      LinAlg_AddRowInMatrix(Pending.Mat, row[i], n, cols.data(), re.data(),
                            complex ? im.data() : NULL);
    }
    // the other entries
    if(row[i] >= 0 && n == NbrDof) continue;
    for(int j = 0; j < NbrDof; j++) {
      if(row[i] >= 0 && col[j] >= 0) continue;
      Dof_AssembleInMat(Pending.Equ[i], Pending.Dof[j], NbrHar,
                        v + j * NbrHar, Pending.Mat, Pending.Vec,
                        Pending.Vecs);
    }
  }
  Pending.Mat = nullptr;
}

void Dof_AssembleInVec(struct Dof *Equ_P, struct Dof *Dof_P, int NbrHar,
                       double *Val, struct Solution *OtherSolution,
                       gVector *Vec0, gVector *Vec)
{
  gScalar tmp;
  double valtmp[2];
  double a, b, c, d;

  switch(Equ_P->Type) {
  case DOF_UNKNOWN:
  case DOF_FIXEDWITHASSOCIATE:

    switch(Dof_P->Type) {
    case DOF_UNKNOWN:
      if(NbrHar == 1) {
        if(Val[0]) {
          LinAlg_GetDoubleInVector(&a, Vec0, Dof_P->Case.Unknown.NumDof - 1);
          a *= Val[0];
          LinAlg_AddDoubleInVector(a, Vec, Equ_P->Case.Unknown.NumDof - 1);
        }
      }
      else {
        LinAlg_GetComplexInVector(
          &a, &b, Vec0, Dof_P->Case.Unknown.NumDof - 1,
          (gSCALAR_SIZE == 1) ? ((Dof_P + 1)->Case.Unknown.NumDof - 1) : -1);
        c = a * Val[0] - b * Val[1];
        d = a * Val[1] + b * Val[0];
        LinAlg_AddComplexInVector(
          c, d, Vec, Equ_P->Case.Unknown.NumDof - 1,
          (gSCALAR_SIZE == 1) ? ((Equ_P + 1)->Case.Unknown.NumDof - 1) : -1);
      }
      break;

    case DOF_FIXED:
    case DOF_FIXEDWITHASSOCIATE:
      if(NbrHar == 1) {
        if(Val[0]) {
          LinAlg_ProdScalarDouble(
            &Dof_P->Val,
            Val[0] *
              OtherSolution->TimeFunctionValues[Dof_P->Case.FixedAssociate
                                                  .TimeFunctionIndex],
            &tmp);
          LinAlg_AddScalarInVector(&tmp, Vec, Equ_P->Case.Unknown.NumDof - 1);
        }
      }
      else {
        if(gSCALAR_SIZE == 2) {
          LinAlg_ProdScalarComplex(
            &Dof_P->Val,
            Val[0] *
              OtherSolution->TimeFunctionValues[Dof_P->Case.FixedAssociate
                                                  .TimeFunctionIndex],
            Val[1] *
              OtherSolution->TimeFunctionValues[Dof_P->Case.FixedAssociate
                                                  .TimeFunctionIndex],
            &a, &b);
          LinAlg_AddComplexInVector(
            a, b, Vec, Equ_P->Case.Unknown.NumDof - 1,
            (gSCALAR_SIZE == 1) ? ((Equ_P + 1)->Case.Unknown.NumDof - 1) : -1);
        }
        else {
          Message::Error("Assemby in vectors with more than one harmonic not "
                         "yet implemented");
        }
      }
      break;

    case DOF_LINK:
      if(NbrHar == 1)
        valtmp[0] = Val[0] * Dof_P->Case.Link.Coef;
      else {
        valtmp[0] = Val[0] * Dof_P->Case.Link.Coef;
        valtmp[1] = Val[1] * Dof_P->Case.Link.Coef;
      }
      Dof_AssembleInVec(Equ_P, Dof_P->Case.Link.Dof, NbrHar, valtmp,
                        OtherSolution, Vec0, Vec);
      break;

    case DOF_LINKCPLX:
      if(NbrHar == 1)
        Message::Error("LinkCplx only valid for Complex systems");
      else {
        valtmp[0] =
          Val[0] * Dof_P->Case.Link.Coef - Val[1] * Dof_P->Case.Link.Coef2;
        valtmp[1] =
          Val[1] * Dof_P->Case.Link.Coef + Val[0] * Dof_P->Case.Link.Coef2;
      }
      Dof_AssembleInVec(Equ_P, Dof_P->Case.Link.Dof, NbrHar, valtmp,
                        OtherSolution, Vec0, Vec);
      break;

    case DOF_FIXED_SOLVE:
    case DOF_FIXEDWITHASSOCIATE_SOLVE:
      Message::Error("Wrong Constraints: "
                     "remaining Dof(s) waiting to be fixed by a Resolution");
      break;

    case DOF_UNKNOWN_INIT:
      Message::Error("Wrong Initial Constraints: "
                     "remaining Dof(s) with non-fixed initial conditions");
      break;
    }
    break;

  case DOF_LINK:
    if(NbrHar == 1)
      valtmp[0] = Val[0] * Equ_P->Case.Link.Coef;
    else {
      valtmp[0] = Val[0] * Equ_P->Case.Link.Coef;
      valtmp[1] = Val[1] * Equ_P->Case.Link.Coef;
    }
    Dof_AssembleInVec(Equ_P->Case.Link.Dof, Dof_P, NbrHar, valtmp,
                      OtherSolution, Vec0, Vec);
    break;

  case DOF_LINKCPLX:
    if(NbrHar == 1)
      Message::Error("LinkCplx only valid for Complex systems");
    else { // Warning: conjugate!
      valtmp[0] =
        Val[0] * Equ_P->Case.Link.Coef + Val[1] * Equ_P->Case.Link.Coef2;
      valtmp[1] =
        Val[1] * Equ_P->Case.Link.Coef - Val[0] * Equ_P->Case.Link.Coef2;
    }
    Dof_AssembleInVec(Equ_P->Case.Link.Dof, Dof_P, NbrHar, valtmp,
                      OtherSolution, Vec0, Vec);
    break;
  }
}

void Dof_TransferSolutionToConstraint(struct DofData *DofData_P)
{
  struct Dof *Dof_P, *Dof_P0;
  int i;

  if(!DofData_P->NbrAnyDof) { return; }

  if(!DofData_P->CurrentSolution) {
    Message::Warning("No solution to transfer to constraint - skipping");
    return;
  }

  if(!DofData_P->CurrentSolution->SolutionExist) {
    Message::Error("Empty solution in DofData %d", DofData_P->Num);
    return;
  }

  Dof_P0 = (struct Dof *)List_Pointer(DofData_P->DofList, 0);

  for(i = 0; i < DofData_P->NbrAnyDof; i++) {
    Dof_P = Dof_P0 + i;

    switch(Dof_P->Type) {
    case DOF_UNKNOWN:
      Dof_P->Type = DOF_FIXED;
      LinAlg_GetScalarInVector(&Dof_P->Val, &DofData_P->CurrentSolution->x,
                               Dof_P->Case.Unknown.NumDof - 1);
      Dof_P->Case.FixedAssociate.TimeFunctionIndex = 0;
      break;

    case DOF_FIXED:
    case DOF_FIXEDWITHASSOCIATE:
    case DOF_LINK:
    case DOF_LINKCPLX: break;

    default: break;
    }
  }

  DofData_P->NbrDof = 0;
}

// The weight of the previous solution of a system in the values of its Dofs
// at the point of the generalised midpoint rule (see MidpointRule), while
// the terms of the scheme are assembled: 0 if the values are those of the
// current solution (which is the case of a system that has not been generated
// yet at the current time step)
static double Dof_GetMidpointWeight(struct DofData *D)
{
  if(!Run.AtMidpoint) return 0.;
  struct Solution *S = D->CurrentSolution;
  if(!S || S->TimeStep != (int)Current.TimeStep ||
     S == (struct Solution *)List_Pointer(D->Solutions, 0))
    return 0.;
  return 1. - Current.Theta;
}

gScalar Dof_GetDofValue(struct DofData *DofData_P, struct Dof *Dof_P)
{
  gScalar tmp;
  const double w = Dof_GetMidpointWeight(DofData_P);

  switch(Dof_P->Type) {
  case DOF_AUXILIARY: {
    // the value of the unknown of the system with the same key, if any
    struct Dof *found = Dof_Find(DofData_P, Dof_P, false);
    if(found) return Dof_GetDofValue(DofData_P, found);
    LinAlg_ZeroScalar(&tmp);
    break;
  }

  case DOF_UNKNOWN:
    if(!DofData_P->CurrentSolution->SolutionExist)
      Message::Error("Empty solution in DofData %d", DofData_P->Num);
    else if(w) {
      double d[2] = {0., 0.}, d1;
      LinAlg_GetDoubleInVector(&d[0], &DofData_P->CurrentSolution->x,
                               Dof_P->Case.Unknown.NumDof - 1);
      LinAlg_GetDoubleInVector(&d1, &(DofData_P->CurrentSolution - 1)->x,
                               Dof_P->Case.Unknown.NumDof - 1);
      d[0] = (1. - w) * d[0] + w * d1;
      LinAlg_SetScalar(&tmp, d);
    }
    else
      LinAlg_GetScalarInVector(&tmp, &DofData_P->CurrentSolution->x,
                               Dof_P->Case.Unknown.NumDof - 1);
    break;

  case DOF_FIXED:
  case DOF_FIXEDWITHASSOCIATE:
    if(w && Dof_P->Case.FixedAssociate.TimeFunctionIndex) {
      int i = Dof_P->Case.FixedAssociate.TimeFunctionIndex;
      LinAlg_ProdScalarDouble(
        &Dof_P->Val,
        (1. - w) * DofData_P->CurrentSolution->TimeFunctionValues[i] +
          w * (DofData_P->CurrentSolution - 1)->TimeFunctionValues[i],
        &tmp);
      break;
    }
    LinAlg_ProdScalarDouble(
      &Dof_P->Val,
      ((Dof_P->Case.FixedAssociate.TimeFunctionIndex) ?
         DofData_P->CurrentSolution
           ->TimeFunctionValues[Dof_P->Case.FixedAssociate.TimeFunctionIndex] :
         1.),
      &tmp);
    break;

  case DOF_LINK:
    tmp = Dof_GetDofValue(DofData_P, Dof_P->Case.Link.Dof);
    LinAlg_ProdScalarDouble(&tmp, Dof_P->Case.Link.Coef, &tmp);
    break;

  case DOF_LINKCPLX:
    // Too soon to treat LinkCplx: we need the real and imaginary parts
    Message::Error("Cannot call Dof_GetDofValue for LinkCplx");
    break;

  default: LinAlg_ZeroScalar(&tmp); break;
  }

  return tmp;
}

void Dof_GetRealDofValue(struct DofData *DofData_P, struct Dof *Dof_P,
                         double *d)
{
  gScalar tmp;

  if(Dof_P->Type == DOF_LINKCPLX) {
    Message::Error("Cannot call Dof_GetRealDofValue for LinkCplx");
    return;
  }

  tmp = Dof_GetDofValue(DofData_P, Dof_P);
  LinAlg_GetDoubleInScalar(d, &tmp);
}

void Dof_GetComplexDofValue(struct DofData *DofData_P, struct Dof *Dof_P,
                            double *d1, double *d2)
{
  if(Dof_P->Type == DOF_AUXILIARY) { // (as in Dof_GetDofValue)
    struct Dof *found = Dof_Find(DofData_P, Dof_P, false);
    if(found)
      Dof_GetComplexDofValue(DofData_P, found, d1, d2);
    else
      *d1 = *d2 = 0.;
    return;
  }
  // a linked Dof: the complex value of its reference Dof (which can itself be
  // linked) times the coefficient of the link
  if(Dof_P->Type == DOF_LINK || Dof_P->Type == DOF_LINKCPLX) {
    double re, im;
    Dof_GetComplexDofValue(DofData_P, Dof_P->Case.Link.Dof, &re, &im);
    const double c = Dof_P->Case.Link.Coef;
    const double c2 =
      (Dof_P->Type == DOF_LINKCPLX) ? Dof_P->Case.Link.Coef2 : 0.;
    *d1 = c * re - c2 * im;
    *d2 = c * im + c2 * re;
    return;
  }
  gScalar tmp = Dof_GetDofValue(DofData_P, Dof_P);
  if(gSCALAR_SIZE == 2)
    LinAlg_GetComplexInScalar(d1, d2, &tmp);
  else {
    LinAlg_GetDoubleInScalar(d1, &tmp);
    tmp = Dof_GetDofValue(DofData_P, Dof_P + 1);
    LinAlg_GetDoubleInScalar(d2, &tmp);
  }
}

void Dof_DefineUnknownDofFromSolveOrInitDof(struct DofData **DofData_P)
{
  int i, Nbr_AnyDof;
  struct Dof *Dof_P;

  Nbr_AnyDof = List_Nbr((*DofData_P)->DofList);

  for(i = 0; i < Nbr_AnyDof; i++) {
    Dof_P = (struct Dof *)List_Pointer((*DofData_P)->DofList, i);

    switch(Dof_P->Type) {
    case DOF_FIXED_SOLVE:
    case DOF_FIXEDWITHASSOCIATE_SOLVE:
      Dof_P->Type = DOF_UNKNOWN;
      Dof_P->Case.Unknown.NumDof = ++((*DofData_P)->NbrDof);
      break;
    case DOF_UNKNOWN_INIT: Dof_P->Type = DOF_UNKNOWN; break;
    }
  }
}

// Gives the value of a Dof of a system to a Dof of another one that waits for
// it (a constraint or an initial value from a resolution)
static void Dof_TransferValues(struct Dof *Dof_P, gScalar Val, gScalar Val2)
{
  switch(Dof_P->Type) {
  case DOF_FIXED_SOLVE:
    Dof_P->Type = DOF_FIXED;
    Dof_P->Val = Val;
    break;
  case DOF_FIXEDWITHASSOCIATE_SOLVE:
    Dof_P->Type = DOF_FIXEDWITHASSOCIATE;
    Dof_P->Val = Val;
    break;
  case DOF_UNKNOWN_INIT:
    // A DOF_UNKNOWN_INIT will always use the value obtained by
    // pre-resolution even if a simple Init contraint is given; we should
    // introduce DOF_UNKNOWN_INIT_SOLVE
    Dof_P->Val = Val;
    Dof_P->Val2 = Val2;
    break;
  }
}

static bool Dof_WaitsForValues(struct Dof *Dof_P)
{
  return Dof_P->Type == DOF_FIXED_SOLVE ||
         Dof_P->Type == DOF_FIXEDWITHASSOCIATE_SOLVE ||
         Dof_P->Type == DOF_UNKNOWN_INIT;
}

#if defined(HAVE_MPI)
static std::vector<struct Dof *> *WaitingDofs = NULL;
static void Dof_GetWaitingDof(void *a, void *b)
{
  if(Dof_WaitsForValues((struct Dof *)a)) WaitingDofs->push_back((struct Dof *)a);
}
#endif

// The value of a Dof of the first system, and its value in the previous
// solution (zero if there is none)
static void Dof_GetValuesToTransfer(struct DofData *DofData_P1, struct Dof *Dof_P,
                                    gScalar *Val, gScalar *Val2)
{
  struct Solution *Solutions_P0 =
    (struct Solution *)List_Pointer(DofData_P1->Solutions, 0);
  *Val = Dof_GetDofValue(DofData_P1, Dof_P);
  if((DofData_P1->CurrentSolution - Solutions_P0) > 0) {
    DofData_P1->CurrentSolution -= 1;
    *Val2 = Dof_GetDofValue(DofData_P1, Dof_P);
    DofData_P1->CurrentSolution += 1;
  }
  else
    LinAlg_ZeroScalar(Val2);
}

void Dof_TransferDof(struct DofData *DofData_P1, struct DofData **DofData_P2)
{
  int i, Nbr_AnyDof;
  struct Dof *Dof_P;
  gScalar Val, Val2;

  Nbr_AnyDof = List_Nbr(DofData_P1->DofList);
  // the last solution (e.g. that of the last time step of a pre-resolution in
  // time), whose previous one is also transferred (see Dof_GetValuesToTransfer)
  DofData_P1->CurrentSolution = (struct Solution *)List_Pointer(
    DofData_P1->Solutions, List_Nbr(DofData_P1->Solutions) - 1);

  for(i = 0; i < Nbr_AnyDof; i++) {
    struct Dof *Dof1_P = (struct Dof *)List_Pointer(DofData_P1->DofList, i);
    Dof_P = Dof_Find(*DofData_P2, Dof1_P, (*DofData_P2)->DofTree != NULL);
    if(Dof_P && Dof_WaitsForValues(Dof_P)) {
      Dof_GetValuesToTransfer(DofData_P1, Dof1_P, &Val, &Val2);
      Dof_TransferValues(Dof_P, Val, Val2);
    }
  }

#if defined(HAVE_MPI)
  if(!Dof_UseLocalDofs()) return;

  // With rank-local Dofs a rank can have a Dof that waits for a value in the
  // second system without having it in the first one, which it only defines
  // for the elements of its partition (e.g. an edge of one of its volumes on
  // a surface whose elements belong to the other ranks). The ranks tell each
  // other which Dofs still wait, and those that have them send their values.
  std::vector<struct Dof *> waiting;
  std::vector<long long> keys;
  const bool tree1 = (DofData_P1->DofTree != NULL);
  WaitingDofs = &waiting;
  if((*DofData_P2)->DofTree)
    Tree_Action((*DofData_P2)->DofTree, Dof_GetWaitingDof);
  else
    List_Action((*DofData_P2)->DofList, Dof_GetWaitingDof);
  waiting.erase(std::remove_if(waiting.begin(), waiting.end(),
                               [&](struct Dof *d) {
                                 return Dof_Find(DofData_P1, d, tree1) != NULL;
                               }),
                waiting.end());
  for(struct Dof *d : waiting) {
    keys.push_back(d->NumType);
    keys.push_back(d->Entity);
    keys.push_back(d->Harmonic);
  }
  // (the waiting Dofs of this rank are those from first to last)
  const int first = Message::Gather(keys, true) / 3;
  const int last = first + (int)waiting.size();

  // for each waiting Dof that this rank has in the first system: its position
  // among the waiting ones and its values
  std::vector<double> answers;
  for(i = 0; i < (int)keys.size() / 3; i++) {
    struct Dof Dof;
    Dof.NumType = (int)keys[3 * i];
    Dof.Entity = keys[3 * i + 1];
    Dof.Harmonic = (int)keys[3 * i + 2];
    if(!(Dof_P = Dof_Find(DofData_P1, &Dof, tree1))) continue;
    double d[5] = {(double)i, 0., 0., 0., 0.};
    Dof_GetValuesToTransfer(DofData_P1, Dof_P, &Val, &Val2);
    Dof_GetScalarPRE(&Val, d + 1);
    Dof_GetScalarPRE(&Val2, d + 3);
    answers.insert(answers.end(), d, d + 5);
  }
  Message::Gather(answers, true);
  const double *all = answers.data();
  Message::Debug("TransferSolution: %d Dofs wait for a value of another rank",
                 (int)waiting.size());
  for(i = 0; i < (int)answers.size(); i += 5) {
    int k = (int)all[i];
    if(k < first || k >= last || !waiting[k - first] ||
       !Dof_WaitsForValues(waiting[k - first]))
      continue;
    double v[2] = {all[i + 1], all[i + 2]}, v2[2] = {all[i + 3], all[i + 4]};
    LinAlg_SetScalar(&Val, v);
    LinAlg_SetScalar(&Val2, v2);
    struct Dof *w = waiting[k - first];
    bool init = (w->Type == DOF_UNKNOWN_INIT);
    Dof_TransferValues(w, Val, Val2);
    if(init) waiting[k - first] = NULL; // its type does not change: only once
  }
#endif
}

// The Dofs that stand for the unknown of the terms without Dof{} (source
// terms), one per harmonic: fixed, with the value 1 for the real parts and 0
// for the imaginary parts, so that the coefficient of the term goes to the
// right-hand side.
void Dof_InitDofForNoDof(struct Dof *DofForNoDof, int NbrHar)
{
  int k;
  double Val[2] = {1., 0.};

  for(k = 0; k < NbrHar; k += gSCALAR_SIZE) {
    int incr = (gSCALAR_SIZE == 2) ? k / 2 : k;
    struct Dof *D = DofForNoDof + incr;
    D->Type = DOF_FIXED;
    LinAlg_SetScalar(&D->Val, &Val[k % 2]);
    D->Case.FixedAssociate.TimeFunctionIndex = 0;
  }
}

void Print_DofNumber(struct Dof *Dof_P)
{
  switch(Dof_P->Type) {
  case DOF_UNKNOWN:
    printf("%lld(%lld) ", Dof_P->Case.Unknown.NumDof, Dof_P->Entity);
    break;
  case DOF_FIXED: printf("Fixed(%lld) ", Dof_P->Entity); break;
  case DOF_FIXEDWITHASSOCIATE:
    printf("Assoc-%lld ", Dof_P->Case.FixedAssociate.NumDof);
    break;
  case DOF_LINK:
    printf("Link-");
    Print_DofNumber(Dof_P->Case.Link.Dof);
    break;
  case DOF_LINKCPLX:
    printf("LinkCplx-");
    Print_DofNumber(Dof_P->Case.Link.Dof);
    break;
  default: printf(" ? "); break;
  }
}

// Dummy Dofs

void Dof_GetDummies(struct DefineSystem *DefineSystem_P,
                    struct DofData *DofData_P)
{
  struct Formulation *Formulation_P;
  struct DefineQuantity *DefineQuantity_P;
  struct FunctionSpace *FunctionSpace_P;
  struct BasisFunction *BasisFunction_P;
  struct GlobalQuantity *GlobalQuantity_P;
  struct Dof *Dof_P;

  int i, j, k, l, ii, iit, iNum, iHar;
  long long iDof;
  int Nbr_Formulation, Index_Formulation;
  int *DummyDof;
  double FrequencySpectrum, *Val_Pulsation;

  if(!(Val_Pulsation = Current.DofData->Val_Pulsation)) {
    Message::Error("Dof_GetDummies can only be used for harmonic problems");
    return;
  }

  Free(DofData_P->DummyDof);
  DummyDof = DofData_P->DummyDof =
    (int *)Malloc(DofData_P->NbrDof * sizeof(int));
  for(iDof = 0; iDof < DofData_P->NbrDof; iDof++) DummyDof[iDof] = 0;

  Nbr_Formulation = List_Nbr(DefineSystem_P->FormulationIndex);

  for(i = 0; i < Nbr_Formulation; i++) {
    List_Read(DefineSystem_P->FormulationIndex, i, &Index_Formulation);
    Formulation_P = (struct Formulation *)List_Pointer(Problem_S.Formulation,
                                                       Index_Formulation);
    for(j = 0; j < List_Nbr(Formulation_P->DefineQuantity); j++) {
      DefineQuantity_P =
        (struct DefineQuantity *)List_Pointer(Formulation_P->DefineQuantity, j);
      for(l = 0; l < List_Nbr(DefineQuantity_P->FrequencySpectrum); l++) {
        FrequencySpectrum =
          *(double *)List_Pointer(DefineQuantity_P->FrequencySpectrum, l);

        iHar = -1;
        for(k = 0; k < Current.NbrHar / 2; k++)
          if(fabs(Val_Pulsation[k] - TWO_PI * FrequencySpectrum) <=
             1e-10 * Val_Pulsation[k]) {
            iHar = 2 * k;
            break;
          }
        if(iHar >= 0) {
          FunctionSpace_P = (struct FunctionSpace *)List_Pointer(
            Problem_S.FunctionSpace, DefineQuantity_P->FunctionSpaceIndex);

          for(k = 0; k < List_Nbr(FunctionSpace_P->BasisFunction); k++) {
            BasisFunction_P = (struct BasisFunction *)List_Pointer(
              FunctionSpace_P->BasisFunction, k);
            iNum = ((struct BasisFunction *)BasisFunction_P)->Num;
            ii = iit = 0;
            for(int d = 0; d < List_Nbr(DofData_P->DofList); d++) {
              Dof_P = (struct Dof *)List_Pointer(DofData_P->DofList, d);
              if(Dof_P->Type == DOF_UNKNOWN && Dof_P->NumType == iNum) {
                iit++;
                if(Dof_P->Harmonic == iHar || Dof_P->Harmonic == iHar + 1) {
                  DummyDof[Dof_P->Case.Unknown.NumDof - 1] =
                    (Dof_P->Harmonic == iHar) ? 1 : 2;
                  ii++;
                }
              }
            }
            if(ii)
              Message::Info(
                "Freq %4lg (%d/%d) Formulation %s Quantity %s "
                "(BF %d)  #DofsNotInFreqSpectrum %d/%d",
                Val_Pulsation[iHar / 2] / TWO_PI, iHar / 2, Current.NbrHar / 2,
                Formulation_P->Name, DefineQuantity_P->Name,
                ((struct BasisFunction *)BasisFunction_P)->Num, ii, iit);
          }

          for(k = 0; k < List_Nbr(FunctionSpace_P->GlobalQuantity); k++) {
            GlobalQuantity_P = (struct GlobalQuantity *)List_Pointer(
              FunctionSpace_P->GlobalQuantity, k);
            iNum = ((struct GlobalQuantity *)GlobalQuantity_P)->Num;
            ii = iit = 0;
            for(int d = 0; d < List_Nbr(DofData_P->DofList); d++) {
              Dof_P = (struct Dof *)List_Pointer(DofData_P->DofList, d);
              if(Dof_P->Type == DOF_UNKNOWN && Dof_P->NumType == iNum) {
                iit++;
                if(Dof_P->Harmonic == iHar || Dof_P->Harmonic == iHar + 1) {
                  DummyDof[Dof_P->Case.Unknown.NumDof - 1] =
                    (Dof_P->Harmonic == iHar) ? 1 : 2;
                  ii++;
                }
              }
            }
            if(ii)
              Message::Info(
                "Freq %4lg (%d/%d) Formulation %s  GlobalQuantity %s "
                "(BF %d)  #DofsNotInFrequencySpectrum %d/%d",
                Val_Pulsation[iHar / 2] / TWO_PI, iHar / 2, Current.NbrHar / 2,
                Formulation_P->Name, GlobalQuantity_P->Name,
                ((struct GlobalQuantity *)GlobalQuantity_P)->Num, ii, iit);
          }
        } // end FrequencySpectrum in DofData
      } // end FrequencySpectrum in Quantity
    } // end Quantity
  } // end Formulation

  i = 0;
  for(iDof = 0; iDof < DofData_P->NbrDof; iDof++) {
    if(DummyDof[iDof]) i++;

    if(Message::GetVerbosity() == 99) {
      Dof_P = (struct Dof *)List_Pointer(DofData_P->DofList, (int)iDof);
      Message::Debug("Dof Num iHar, Entity %lld %d %d %lld", iDof,
                     Dof_P->NumType, Dof_P->Harmonic, Dof_P->Entity);
    }
  }

  Message::Info("N: %lld - N with FrequencySpectrum: %d", DofData_P->NbrDof, i);
}

void Dof_GetOnlyMatrix(struct DofData *DofData_P, int k, gMatrix **A,
                       gVector **b)
{
  switch(k) {
  case 1: *A = &DofData_P->A1; *b = &DofData_P->b1; break;
  case 2: *A = &DofData_P->A2; *b = &DofData_P->b2; break;
  default: *A = &DofData_P->A3; *b = &DofData_P->b3; break;
  }
}

// (by DofData Id, then by block)
static std::map<int, std::map<int, int> > BlockRoles;

void Dof_SetBlockRole(struct DofData *DofData_P, int k, int role)
{
  std::map<int, int> &roles = BlockRoles[DofData_P->Id];
  for(auto &r : roles) r.second &= ~role;
  roles[k] |= role;
}

int Dof_GetBlockRoles(struct DofData *DofData_P, int k)
{
  auto it = BlockRoles.find(DofData_P->Id);
  if(it == BlockRoles.end()) return 0;
  auto r = it->second.find(k);
  return r == it->second.end() ? 0 : r->second;
}

int Dof_GetBlockWithRole(struct DofData *DofData_P, int role)
{
  auto it = BlockRoles.find(DofData_P->Id);
  if(it == BlockRoles.end()) return 0;
  for(auto &r : it->second)
    if(r.second & role) return r.first;
  return 0;
}
