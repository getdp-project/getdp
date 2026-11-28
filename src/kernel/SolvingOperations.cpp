// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.
//
// Contributor(s):
//   Johan Gyselinck
//   Ruth Sabariego
//

#include <string.h>
#include <math.h>
#include <set>
#include <string>
#include <vector>
#include "GetDPConfig.h"
#include "ProData.h"
#include "ProDefine.h"
#include "ProParser.h"
#include "GeoData.h"
#include "DofData.h"
#include "Cal_AssembleTerm.h"
#include "Cal_Quantity.h"
#include "Cal_Value.h"
#include "MovingBand2D.h"
#include "EigenSolve.h"
#include "Treatment_Formulation.h"
#include "SolvingAnalyse.h"
#include "SolvingOperations.h"
#include "MallocUtils.h"
#include "OS.h"
#include "Message.h"

#if defined(HAVE_GMSH)
#include <gmsh/GmshGlobal.h>
#include <gmsh/PView.h>
#endif

extern struct CurrentData Current;
extern char *Name_MshFile;
extern List_T *GeoData_L;

// the state shared by the operations (see SolvingOperations.h)
struct OperationState OpState;

bool Operation_MustStop()
{
  return Message::GetOnelabAction() == "stop" || Message::GetErrorCount();
}

bool Operation_TakeBreak()
{
  if(!OpState.Break) return false;
  OpState.Break = 0;
  return true;
}

void Operation_ReportProgress(const char *Name, double Value)
{
  // (only while a progress meter is shown)
  if(Message::GetProgressMeterStep() > 0 &&
     Message::GetProgressMeterStep() < 100)
    Message::AddOnelabNumberChoice(Message::GetOnelabClientName() + "/" + Name,
                                   std::vector<double>(1, Value));
}

/* ------------------------------------------------------------------------ */
/*  I n i t _ O p e r a t i o n O n S y s t e m                             */
/* ------------------------------------------------------------------------ */

// Makes the system of an operation the current one (with its DofData and its
// GeoData), and prints the name of the operation
void Init_OperationOnSystem(const char *Name, struct Resolution *Resolution_P,
                            struct Operation *Operation_P,
                            struct DofData *DofData_P0,
                            struct GeoData *GeoData_P0,
                            struct DefineSystem **DefineSystem_P,
                            struct DofData **DofData_P,
                            struct Resolution *Resolution2_P)
{
  *DefineSystem_P = (struct DefineSystem *)List_Pointer(
    Resolution_P->DefineSystem, Operation_P->DefineSystemIndex);
  Current.DefineSystem_P = *DefineSystem_P;

  *DofData_P = DofData_P0 + Operation_P->DefineSystemIndex;
  Dof_SetCurrentDofData(Current.DofData = *DofData_P);
  Current.NbrHar = Current.DofData->NbrHar;

  Geo_SetCurrentGeoData(Current.GeoData =
                          GeoData_P0 + (*DofData_P)->GeoDataIndex);

  if((*DefineSystem_P)->DestinationSystemName &&
     (*DefineSystem_P)->DestinationSystemIndex == -1) {
    int i;
    if(Resolution2_P) { // pre-resolution
      if((i = List_ISearchSeq(Resolution2_P->DefineSystem,
                              (*DefineSystem_P)->DestinationSystemName,
                              fcmp_DefineSystem_Name)) < 0) {
        Message::Error("Unknown DestinationSystem (%s) in System (%s)",
                       (*DefineSystem_P)->DestinationSystemName,
                       (*DefineSystem_P)->Name);
        return;
      }
      (*DefineSystem_P)->DestinationSystemIndex = i;
      Dof_DefineUnknownDofFromSolveOrInitDof(DofData_P);
    }
    else {
      if((i = List_ISearchSeq(Resolution_P->DefineSystem,
                              (*DefineSystem_P)->DestinationSystemName,
                              fcmp_DefineSystem_Name)) < 0) {
        Message::Error("Unknown DestinationSystem (%s) in System (%s)",
                       (*DefineSystem_P)->DestinationSystemName,
                       (*DefineSystem_P)->Name);
        return;
      }
      (*DefineSystem_P)->DestinationSystemIndex = i;
    }
  }

  const char *str =
    Name ? Name : Get_StringForDefine(Operation_Type, Operation_P->Type);
  Message::Info("%s[%s]", str, (*DefineSystem_P)->Name);
  Message::ProgressMeter(0, 0, "Processing (%s)", str);
  if(Message::GetInfoCpu()) {
    char key[256];
    sprintf(key, "%s[%s]", str, (*DefineSystem_P)->Name);
    Message::MarkOperationCpu(key);
  }
}

/* ------------------------------------------------------------------------ */
/*  O p e r a t i o n _ S e t C u r r e n t S y s t e m                     */
/* ------------------------------------------------------------------------ */

void Operation_SetCurrentSystem(struct Resolution *Resolution_P,
                                struct Operation *Operation_P,
                                struct DofData *DofData_P0,
                                struct GeoData *GeoData_P0,
                                struct Resolution *Resolution2_P,
                                struct DofData *DofData2_P0)
{
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;

  Init_OperationOnSystem("SetCurrentSystem", Resolution_P, Operation_P,
                         DofData_P0, GeoData_P0, &DefineSystem_P, &DofData_P,
                         Resolution2_P);
}

/* ------------------------------------------------------------------------ */
/*  T r e a t m e n t _ O p e r a t i o n                                   */
/* ------------------------------------------------------------------------ */

// Performs the operations of a list, one after the other: the operations of a
// resolution, or those of the body of a loop or of a test, for which the
// operation calls this function again.
void Treatment_Operation(struct Resolution *Resolution_P, List_T *Operation_L,
                         struct DofData *DofData_P0, struct GeoData *GeoData_P0,
                         struct Resolution *Resolution2_P,
                         struct DofData *DofData2_P0)
{
  int Nbr_Operation = List_Nbr(Operation_L);

  for(int i_Operation = 0; i_Operation < Nbr_Operation; i_Operation++) {
    struct Operation *Operation_P =
      (struct Operation *)List_Pointer(Operation_L, i_Operation);

    if(Operation_MustStop()) break;

    // all ranks are here: update the entries that the ranks read from each
    // other in the distributed vectors that the previous operations changed,
    // before this one reads any of them
    LinAlg_UpdateGhosts();

    switch(Operation_P->Type) {
    case OPERATION_SYSTEMCOMMAND:
      BlockingSystemCall(Operation_P->Case.SystemCommand.String);
      break;
    case OPERATION_ERROR: Message::Error(Operation_P->Case.Error.String); break;
    case OPERATION_GENERATELISTOFRHS:
      Operation_GenerateListOfRHS(Resolution_P, Operation_P, DofData_P0,
                                  GeoData_P0, Resolution2_P, DofData2_P0);
      break;
    case OPERATION_GENERATEJAC:
    case OPERATION_GENERATEJAC_CUMULATIVE:
    case OPERATION_GENERATERHS:
    case OPERATION_GENERATERHS_CUMULATIVE:
    case OPERATION_GENERATE:
    case OPERATION_GENERATE_CUMULATIVE:
      Operation_Generate(Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                         Resolution2_P, DofData2_P0);
      break;
    case OPERATION_GENERATESEPARATE:
      Operation_GenerateSeparate(Resolution_P, Operation_P, DofData_P0,
                                 GeoData_P0, Resolution2_P, DofData2_P0);
      break;
    case OPERATION_GENERATEONLYJAC:
    case OPERATION_GENERATEONLY:
      Operation_GenerateOnly(Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                             Resolution2_P, DofData2_P0);
      break;
    case OPERATION_UPDATE: {
      struct DefineSystem *DefineSystem_P;
      struct DofData *DofData_P;
      Init_OperationOnSystem("Update", Resolution_P, Operation_P, DofData_P0,
                             GeoData_P0, &DefineSystem_P, &DofData_P,
                             Resolution2_P);
      Operation_Update(DefineSystem_P, DofData_P, DofData_P0,
                       Operation_P->Case.Update.ExpressionIndex);
    } break;
    case OPERATION_UPDATECONSTRAINT:
      Operation_UpdateConstraint(Resolution_P, Operation_P, DofData_P0,
                                 GeoData_P0, Resolution2_P, DofData2_P0);
      break;
    case OPERATION_SELECTCORRECTION:
      Operation_SelectCorrection(Resolution_P, Operation_P, DofData_P0,
                                 GeoData_P0, Resolution2_P, DofData2_P0);
      break;
    case OPERATION_ADDCORRECTION:
      Operation_AddCorrection(Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                              Resolution2_P, DofData2_P0);
      break;
    case OPERATION_INITCORRECTION:
      Operation_InitCorrection(Resolution_P, Operation_P, DofData_P0,
                               GeoData_P0, Resolution2_P, DofData2_P0);
      break;
    case OPERATION_MULTIPLYSOLUTION:
      Operation_MultiplySolution(Resolution_P, Operation_P, DofData_P0,
                                 GeoData_P0, Resolution2_P, DofData2_P0);
      break;
    case OPERATION_ADDOPPOSITEFULLSOLUTION:
      Operation_AddOppositeFullSolution(Resolution_P, Operation_P, DofData_P0,
                                        GeoData_P0, Resolution2_P, DofData2_P0);
      break;
    case OPERATION_SETRHSASSOLUTION:
      Operation_SetRHSAsSolution(Resolution_P, Operation_P, DofData_P0,
                                 GeoData_P0, Resolution2_P, DofData2_P0);
      break;
    case OPERATION_SETSOLUTIONASRHS:
      Operation_SetSolutionAsRHS(Resolution_P, Operation_P, DofData_P0,
                                 GeoData_P0, Resolution2_P, DofData2_P0);
      break;
    case OPERATION_SETINCREMENTASSOLUTION:
      Operation_SetIncrementAsSolution(Resolution_P, Operation_P, DofData_P0,
                                       GeoData_P0, Resolution2_P, DofData2_P0);
      break;
    case OPERATION_SWAPSOLUTIONANDRHS:
      Operation_SwapSolutionAndRHS(Resolution_P, Operation_P, DofData_P0,
                                   GeoData_P0, Resolution2_P, DofData2_P0);
      break;
    case OPERATION_SWAPSOLUTIONANDRESIDUAL:
      Operation_SwapSolutionAndResidual(Resolution_P, Operation_P, DofData_P0,
                                        GeoData_P0, Resolution2_P, DofData2_P0);
      break;
    case OPERATION_COPYSOLUTION:
    case OPERATION_COPYRHS:
    case OPERATION_COPYRESIDUAL:
    case OPERATION_COPYINCREMENT: {
      struct DefineSystem *DefineSystem_P;
      struct DofData *DofData_P;
      Init_OperationOnSystem(
        (Operation_P->Type == OPERATION_COPYSOLUTION) ? "CopySolution" :
        (Operation_P->Type == OPERATION_COPYRHS)      ? "CopyRightHandSide" :
        (Operation_P->Type == OPERATION_COPYRESIDUAL) ? "CopyResidual" :
                                                        "CopyIncrement",
        Resolution_P, Operation_P, DofData_P0, GeoData_P0, &DefineSystem_P,
        &DofData_P, Resolution2_P);
      Operation_CopyVector(Operation_P, DofData_P);
    } break;
    case OPERATION_ADDVECTOR: {
      struct DefineSystem *DefineSystem_P;
      struct DofData *DofData_P;
      Init_OperationOnSystem("AddVector", Resolution_P, Operation_P, DofData_P0,
                             GeoData_P0, &DefineSystem_P, &DofData_P,
                             Resolution2_P);
      Operation_AddVector(Operation_P, DofData_P);
    } break;
    case OPERATION_COPYDOFS:
      Operation_CopyDofs(Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                         Resolution2_P, DofData2_P0);
      break;
    case OPERATION_GETNORMSOLUTION:
    case OPERATION_GETNORMRHS:
    case OPERATION_GETNORMRESIDUAL:
    case OPERATION_GETNORMINCREMENT:
      Operation_GetNorm(Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                        Resolution2_P, DofData2_P0);
      break;
    case OPERATION_GETRESIDUAL:
      Operation_GetResidual(Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                            Resolution2_P, DofData2_P0);
      break;
    case OPERATION_APPLY:
      Operation_Apply(Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                      Resolution2_P, DofData2_P0);
      break;
    case OPERATION_SETGLOBALSOLVEROPTIONS:
      Operation_SetGlobalSolverOptions(Resolution_P, Operation_P, DofData_P0,
                                       GeoData_P0, Resolution2_P, DofData2_P0);
      break;
    case OPERATION_SOLVEAGAINWITHOTHER:
    case OPERATION_SOLVEAGAIN:
    case OPERATION_SOLVE:
      Operation_Solve(Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                      Resolution2_P, DofData2_P0);
      break;
    case OPERATION_SOLVENL:
      Operation_SolveNL(Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                        Resolution2_P, DofData2_P0);
      break;
    case OPERATION_SOLVEJACAGAIN:
    case OPERATION_SOLVEJAC:
      Operation_SolveJac(Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                         Resolution2_P, DofData2_P0);
      break;
    case OPERATION_SOLVEJACADAPTRELAX:
      Operation_SolveJacAdaptRelax(Resolution_P, Operation_P, DofData_P0,
                                   GeoData_P0, Resolution2_P, DofData2_P0);
      break;
    case OPERATION_EIGENSOLVE:
      Operation_EigenSolve(Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                           Resolution2_P, DofData2_P0);
      break;
    case OPERATION_EIGENSOLVEJAC:
      Operation_EigenSolveJac(Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                              Resolution2_P, DofData2_P0);
      break;
    case OPERATION_SETCURRENTSYSTEM:
      Operation_SetCurrentSystem(Resolution_P, Operation_P, DofData_P0,
                                 GeoData_P0, Resolution2_P, DofData2_P0);
      break;
    case OPERATION_CREATESOLUTION:
      Operation_CreateSolution(Resolution_P, Operation_P, DofData_P0,
                               GeoData_P0, Resolution2_P, DofData2_P0);
      break;
    case OPERATION_INITSOLUTION:
    case OPERATION_INITSOLUTION1:
      Operation_InitSolution(Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                             Resolution2_P, DofData2_P0);
      break;
    case OPERATION_SAVESOLUTION:
      Operation_SaveSolution(Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                             Resolution2_P, DofData2_P0);
      break;
    case OPERATION_SAVESOLUTION_WITH_ENTITY_NUM:
      Operation_SaveSolutionWithEntityNum(Resolution_P, Operation_P, DofData_P0,
                                          GeoData_P0, Resolution2_P,
                                          DofData2_P0);
      break;
    case OPERATION_SAVESOLUTIONS:
      Operation_SaveSolutions(Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                              Resolution2_P, DofData2_P0);
      break;
    case OPERATION_INIT_MOVINGBAND2D:
      Operation_InitMovingBand2D(Resolution_P, Operation_P, DofData_P0,
                                 GeoData_P0, Resolution2_P, DofData2_P0);
      break;
    case OPERATION_MESH_MOVINGBAND2D:
      Operation_MeshMovingBand2D(Resolution_P, Operation_P, DofData_P0,
                                 GeoData_P0, Resolution2_P, DofData2_P0);
      break;
    case OPERATION_GENERATE_MH_MOVING:
      Operation_GenerateMHMoving(Resolution_P, Operation_P, DofData_P0,
                                 GeoData_P0, Resolution2_P, DofData2_P0);
      break;
    case OPERATION_GENERATE_MH_MOVING_S:
      Operation_GenerateMHMovingSeparate(Resolution_P, Operation_P, DofData_P0,
                                         GeoData_P0, Resolution2_P,
                                         DofData2_P0);
      break;
    case OPERATION_DOFSFREQUENCYSPECTRUM:
      // finds the Dofs of the harmonics that are not considered in a region
      // (e.g. when the rotor and the stator have different spectra)
      Dof_GetDummies(Current.DefineSystem_P, Current.DofData);
      Message::Info("DofsFrequencySpectrum... DummyDofs");
      break;
    case OPERATION_ADDMHMOVING:
      // (could be merged with GenerateMHMovingSeparate)
      OpState.AddMHMoving = 1;
      Message::Info("AddMHMoving: contribution of moving band precalculated");
      break;
    case OPERATION_SAVESOLUTIONEXTENDEDMH:
      Operation_SaveSolutionExtendedMH(Resolution_P, Operation_P, DofData_P0,
                                       GeoData_P0, Resolution2_P, DofData2_P0);
      break;
    case OPERATION_SAVESOLUTIONMHTOTIME:
      Operation_SaveSolutionMHToTime(Resolution_P, Operation_P, DofData_P0,
                                     GeoData_P0, Resolution2_P, DofData2_P0);
      break;
    case OPERATION_READSOLUTION:
      Operation_ReadSolution(Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                             Resolution2_P, DofData2_P0);
      break;
    case OPERATION_READTABLE:
      Operation_ReadTable(Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                          Resolution2_P, DofData2_P0);
      break;
    case OPERATION_GMSHREAD:
      Operation_GmshRead(Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                         Resolution2_P, DofData2_P0);
      break;
    case OPERATION_GMSHMERGE:
      Operation_GmshMerge(Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                          Resolution2_P, DofData2_P0);
      break;
    case OPERATION_GMSHOPEN:
      Operation_GmshOpen(Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                         Resolution2_P, DofData2_P0);
      break;
    case OPERATION_GMSHCLEARALL:
      Operation_GmshClearAll(Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                             Resolution2_P, DofData2_P0);
      break;
    case OPERATION_GMSHWRITE:
      Operation_GmshWrite(Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                          Resolution2_P, DofData2_P0);
      break;
    case OPERATION_SAVEMESH:
      Operation_SaveMesh(Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                         Resolution2_P, DofData2_P0);
      break;
    case OPERATION_TRANSFERSOLUTION:
      Operation_TransferSolution(Resolution_P, Operation_P, DofData_P0,
                                 GeoData_P0, Resolution2_P, DofData2_P0);
      break;
    case OPERATION_REMOVELASTSOLUTION:
      Operation_RemoveLastSolution(Resolution_P, Operation_P, DofData_P0,
                                   GeoData_P0, Resolution2_P, DofData2_P0);
      break;
    case OPERATION_EVALUATE:
      Operation_Evaluate(Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                         Resolution2_P, DofData2_P0);
      break;
    case OPERATION_SETTIME:
      Operation_SetTime(Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                        Resolution2_P, DofData2_P0);
      break;
    case OPERATION_SETDTIME:
      Operation_SetDTime(Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                         Resolution2_P, DofData2_P0);
      break;
    case OPERATION_SETTIMESTEP:
      Operation_SetTimeStep(Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                            Resolution2_P, DofData2_P0);
      break;
    case OPERATION_SETFREQUENCY:
      Operation_SetFrequency(Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                             Resolution2_P, DofData2_P0);
      break;
    case OPERATION_TIMELOOPTHETA:
      Operation_TimeLoopTheta(Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                              Resolution2_P, DofData2_P0);
      break;
    case OPERATION_TIMELOOPNEWMARK:
      Operation_TimeLoopNewmark(Resolution_P, Operation_P, DofData_P0,
                                GeoData_P0, Resolution2_P, DofData2_P0);
      break;
    case OPERATION_ITERATIVELOOP:
      Operation_IterativeLoop(Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                              Resolution2_P, DofData2_P0);
      break;
    case OPERATION_ITERATIVELINEARSOLVER:
      Message::Info("IterativeLinearSolver ...");
      Operation_IterativeLinearSolver(Resolution_P, Operation_P, DofData_P0,
                                      GeoData_P0);
      break;
    case OPERATION_BROADCASTFIELDS:
      Message::Info("BroadcastFields ...");
      Operation_BroadcastFields(Resolution_P, Operation_P, DofData_P0,
                                GeoData_P0);
      break;
    case OPERATION_BROADCASTVARIABLES:
      Message::Info("BroadcastVariables ...");
      Operation_BroadcastVariables(Resolution_P, Operation_P, DofData_P0,
                                   GeoData_P0);
      break;
    case OPERATION_GATHERVARIABLES:
      Message::Info("GatherVariables ...");
      Operation_GatherVariables(Resolution_P, Operation_P, DofData_P0,
                                GeoData_P0);
      break;
    case OPERATION_SCATTERVARIABLES:
      Message::Info("ScatterVariables ...");
      Operation_ScatterVariables(Resolution_P, Operation_P, DofData_P0,
                                 GeoData_P0);
      break;
    case OPERATION_CLEARVARIABLES:
      Operation_ClearVariables(Resolution_P, Operation_P, DofData_P0,
                               GeoData_P0, Resolution2_P, DofData2_P0);
      break;
    case OPERATION_CHECKVARIABLES:
      Message::Info("CheckVariables ...");
      Operation_CheckVariables(Resolution_P, Operation_P, DofData_P0,
                               GeoData_P0);
      break;
    case OPERATION_CLEARVECTORS: {
      Message::Info("ClearVectors ...");
      Operation_ClearVectors(Operation_P, Current.DofData);
    } break;
    case OPERATION_ITERATIVETIMEREDUCTION:
      Message::Info("IterativeTimeReduction ...");
      Operation_IterativeTimeReduction(Resolution_P, Operation_P, DofData_P0,
                                       GeoData_P0);
      break;
    case OPERATION_TEST:
      Operation_Test(Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                     Resolution2_P, DofData2_P0);
      break;
    case OPERATION_WHILE:
      Operation_While(Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                      Resolution2_P, DofData2_P0);
      break;
    case OPERATION_FOURIERTRANSFORM2:
      Operation_FourierTransform2(Resolution_P, Operation_P, DofData_P0,
                                  GeoData_P0, Resolution2_P, DofData2_P0);
      break;
    case OPERATION_FOURIERTRANSFORM:
      Operation_FourierTransform(Resolution_P, Operation_P, DofData_P0,
                                 GeoData_P0, Resolution2_P, DofData2_P0);
      break;
    case OPERATION_WRITE:
    case OPERATION_PRINT:
      Operation_Print(Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                      Resolution2_P, DofData2_P0);
      break;
    case OPERATION_DEBUG: {
      struct DefineSystem *DefineSystem_P;
      struct DofData *DofData_P;
      Init_OperationOnSystem("Debug", Resolution_P, Operation_P, DofData_P0,
                             GeoData_P0, &DefineSystem_P, &DofData_P,
                             Resolution2_P);
      Operation_Debug(Operation_P, DofData_P);
    } break;
    case OPERATION_CHANGEOFCOORDINATES:
      if(Message::GetVerbosity() == 10) Message::Info("ChangeOfCoordinates");
      Operation_ChangeOfCoordinates(Resolution_P, Operation_P, DofData_P0,
                                    GeoData_P0);
      break;
    case OPERATION_DEFORMMESH: {
      if(Operation_P->Case.DeformMesh.Name_MshFile == NULL)
        Operation_P->Case.DeformMesh.Name_MshFile = Name_MshFile;
      Message::Info(
        "DeformMesh[%s, %s, '%s']",
        ((struct DefineSystem *)List_Pointer(Resolution_P->DefineSystem,
                                             Operation_P->DefineSystemIndex))
          ->Name,
        Operation_P->Case.DeformMesh.Quantity,
        Operation_P->Case.DeformMesh.Name_MshFile);
      int i;
      if((i = List_ISearchSeq(GeoData_L,
                              Operation_P->Case.DeformMesh.Name_MshFile,
                              fcmp_GeoData_Name)) < 0) {
        Message::Error("DeformMesh: Wrong NameOfMeshFile %s",
                       Operation_P->Case.DeformMesh.Name_MshFile);
        break;
      }
      Operation_P->Case.DeformMesh.GeoDataIndex = i;
      Operation_DeformMesh(Resolution_P, Operation_P, DofData_P0, GeoData_P0);
    } break;
    case OPERATION_POSTOPERATION:
      Message::Info("PostOperation");
      Operation_PostOperation(Resolution_P, DofData_P0, GeoData_P0,
                              Operation_P->Case.PostOperation.PostOperations);
      break;
    case OPERATION_DELETEFILE:
      Message::Info("DeleteFile[%s]", Operation_P->Case.DeleteFile.FileName);
      RemoveFile(Operation_P->Case.DeleteFile.FileName);
      break;
    case OPERATION_RENAMEFILE:
      Message::Info("RenameFile[%s, %s]",
                    Operation_P->Case.RenameFile.OldFileName,
                    Operation_P->Case.RenameFile.NewFileName);
      RenameFile(Operation_P->Case.RenameFile.OldFileName,
                 Operation_P->Case.RenameFile.NewFileName);
      break;
    case OPERATION_CREATEDIR:
      Message::Info("CreateDir[%s]", Operation_P->Case.CreateDir.DirName);
      CreateDirs(Operation_P->Case.CreateDir.DirName);
      break;
    case OPERATION_TIMELOOPADAPTIVE: {
      int Save_TypeTime;
      double Save_DTime;
      Message::Info("TimeLoopAdaptive ...");
      Save_TypeTime = Current.TypeTime;
      Save_DTime = Current.DTime;
      Operation_TimeLoopAdaptive(Resolution_P, Operation_P, DofData_P0,
                                 GeoData_P0);
      Current.TypeTime = Save_TypeTime;
      Current.DTime = Save_DTime;
    } break;
    case OPERATION_ITERATIVELOOPADVANCED: {
      double Save_Iteration;
      Message::Info("IterativeLoopAdvanced ...");
      Save_Iteration = Current.Iteration;
      Operation_IterativeLoopAdvanced(Resolution_P, Operation_P, DofData_P0,
                                      GeoData_P0, Resolution2_P, DofData2_P0);
      Current.Iteration = Save_Iteration;
    } break;
    case OPERATION_SETEXTRAPOLATIONORDER:
      Operation_SetExtrapolationOrder(Resolution_P, Operation_P, DofData_P0,
                                      GeoData_P0, Resolution2_P, DofData2_P0);
      break;
    case OPERATION_TIMELOOPRUNGEKUTTA:
      Operation_TimeLoopRungeKutta(Resolution_P, Operation_P, DofData_P0,
                                   GeoData_P0, Resolution2_P, DofData2_P0);
      break;
    case OPERATION_BREAK: OpState.Break = 1; break;
    case OPERATION_EXIT: Message::Exit(0); break;
    case OPERATION_SLEEP:
      Operation_Sleep(Resolution_P, Operation_P, DofData_P0, GeoData_P0,
                      Resolution2_P, DofData2_P0);
      break;
    case OPERATION_SETCOMMSELF: LinAlg_SetCommSelf(); break;
    case OPERATION_SETCOMMWORLD: LinAlg_SetCommWorld(); break;
    case OPERATION_BARRIER:
#if defined(HAVE_PETSC)
      Message::Info("Barrier: waiting");
      MPI_Barrier(PETSC_COMM_WORLD);
      Message::Info("Barrier: let's continue");
#endif
      break;
    case OPERATION_OPTIMIZER_INITIALIZE:
      Operation_OptimizerInitialize(Operation_P);
      break;
    case OPERATION_OPTIMIZER_UPDATE:
      Operation_OptimizerUpdate(Operation_P);
      break;
    case OPERATION_OPTIMIZER_FINALIZE:
      Operation_OptimizerFinalize(Operation_P);
      break;
    case OPERATION_LANCZOS:
      Message::Error("Lanczos is not available: use EigenSolve");
      break;
    default: Message::Warning(""); break;
    }
  }

  // for the post-processing that follows the resolution
  LinAlg_UpdateGhosts();

  Message::Barrier();
}
