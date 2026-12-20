// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include <string.h>
#include <string>
#include <vector>
#include "GetDPConfig.h"
#include "ProData.h"
#include "ProParser.h"
#include "GeoData.h"
#include "DofData.h"
#include "Cal_AssembleTerm.h"
#include "Cal_Quantity.h"
#include "Cal_Value.h"
#include "SolvingOperations.h"
#include "OS.h"
#include "Message.h"

// The operations that print values and read tables.

void Operation_ReadTable(struct Resolution *Resolution_P,
                         struct Operation *Operation_P,
                         struct DofData *DofData_P0,
                         struct GeoData *GeoData_P0,
                         struct Resolution *Resolution2_P,
                         struct DofData *DofData2_P0)
{
  struct Value Value;

  if(Operation_P->Case.ReadTable.ExprIndex >= 0) {
    // TODO: it would be nice to have a mechanism to build strings at
    // run-time for all the operations that use e.g. filenames (SaveMesh,
    // CreateDirectory, DeleteFile, ...) - the ad-hoc solution for ReadTable
    // and SaveMesh is not great; idem for the AppendExpressionToFileName in
    // PostOperations
    Get_ValueOfExpressionByIndex(Operation_P->Case.ReadTable.ExprIndex, NULL,
                                 0., 0., 0., &Value);
    Read_Table(Format_FileName(Operation_P->Case.ReadTable.FileName,
                               Value.Val[0])
                 .c_str(),
               Operation_P->Case.ReadTable.TableName);
  }
  else {
    Read_Table(Operation_P->Case.ReadTable.FileName,
               Operation_P->Case.ReadTable.TableName);
  }
}

void Operation_ClearVariables(struct Resolution *Resolution_P,
                              struct Operation *Operation_P,
                              struct DofData *DofData_P0,
                              struct GeoData *GeoData_P0,
                              struct Resolution *Resolution2_P,
                              struct DofData *DofData2_P0)
{
  Message::Info("ClearVariables ...");

  if(List_Nbr(Operation_P->Case.ClearVariables.Names) == 0) {
    Message::Info("ClearVariables: Clear All Run-time Variables");
    Get_AllValueSaved().clear();
  }
  else {
    std::map<std::string, struct Value> &values = Get_AllValueSaved();
    for(int i = 0; i < List_Nbr(Operation_P->Case.ClearVariables.Names);
        i++) {
      char *s;
      List_Read(Operation_P->Case.ClearVariables.Names, i, &s);
      if(values.find(s) != values.end()) {
        Message::Info("ClearVariables: Clear Run-time Variable %s", s);
        values.erase(s);
      }
      else
        Message::Info("ClearVariables: Unknown Run-time Variable %s", s);
    }
  }
}

// Print/Write

// The values of the expressions, with the format string if any (by the
// first rank)
static void Print_Expressions(struct Operation *Operation_P, FILE *fp)
{
  auto &Print = Operation_P->Case.Print;
  const bool root = (Message::GetCommRank() == 0);
  std::vector<double> values;
  for(int i = 0; i < List_Nbr(Print.Expressions); i++) {
    int j;
    List_Read(Print.Expressions, i, &j);
    struct Value Value;
    Get_ValueOfExpressionByIndex(j, NULL, 0., 0., 0., &Value);
    if(Print.FormatString)
      values.push_back(Value.Val[0]);
    else if(root)
      Print_Value(&Value, fp);
  }
  if(Print.FormatString) {
    List_T *list = List_Create(10, 10, sizeof(double));
    for(double v : values) List_Add(list, &v);
    std::string buffer;
    Print_ListOfDouble(Print.FormatString, list, buffer);
    Message::Direct(3, "%s", buffer.c_str());
    if(fp != stdout && root) fprintf(fp, "%s\n", buffer.c_str());
    List_Delete(list);
  }
}

// The values of some Dofs of the system, in the current solution or in the
// solutions of some time steps
static void Print_Dofs(struct Operation *Operation_P, struct DofData *DofData_P,
                       FILE *fp, bool Binary)
{
  auto &Print = Operation_P->Case.Print;
  // (written by the first rank only, as the expressions)
  const bool root = (Message::GetCommRank() == 0);
  auto printValue = [&](gVector *x, int j) {
    gScalar tmp;
    LinAlg_GetScalarInVector(&tmp, x, j);
    if(!root) return;
    if(Binary) { LinAlg_WriteScalar(fp, &tmp); }
    else {
      LinAlg_PrintScalar(fp, &tmp);
      fprintf(fp, " ");
    }
  };
  for(int i = 0; i < List_Nbr(Print.DofNumber); i++) {
    int j = *(int *)List_Pointer(Print.DofNumber, i);
    if(j < 0 || j >= DofData_P->NbrDof) {
      Message::Warning("Wrong number of Dof to Print (%d is out of [0,%d])", j,
                       DofData_P->NbrDof - 1);
      continue;
    }
    if(!Print.TimeStep) {
      struct Solution *Solution_P = DofData_P->CurrentSolution;
      if(Solution_P && Solution_P->SolutionExist)
        printValue(&Solution_P->x, j);
      else
        Message::Warning("No solution for the Print of Dof %d", j);
      continue;
    }
    for(int k = 0; k < List_Nbr(Print.TimeStep); k++) {
      int l = *(int *)List_Pointer(Print.TimeStep, k);
      struct Solution *Solution_P =
        (l >= 0 && l < List_Nbr(DofData_P->Solutions)) ?
          (struct Solution *)List_Pointer(DofData_P->Solutions, l) :
          NULL;
      if(!Solution_P)
        Message::Warning("Print of Dof out of TimeStep range [0,%d]",
                         List_Nbr(DofData_P->Solutions) - 1);
      // (the solutions that a time loop has freed are not kept)
      else if(!Solution_P->SolutionExist)
        Message::Warning("The solution of TimeStep %d is not kept", l);
      else
        printValue(&Solution_P->x, j);
    }
  }
  if(root) fprintf(fp, "\n");
}

// The matrices and the vectors of the system, in Matlab format (each one also
// in a file of its own, named after the variable): the matrices of
// GenerateSeparate if any, the system and its Jacobian otherwise, and the
// current solution
static void Print_System(struct DefineSystem *DefineSystem_P,
                         struct DofData *DofData_P, const char *FileName,
                         FILE *fp)
{
  std::string path(Opt.Path), name(DefineSystem_P->Name);
  if(FileName) {
    // prefix the base name only, keeping the (already fixed) directory
    std::string full(FileName);
    std::string::size_type i = full.find_last_of("/\\");
    path = (i == std::string::npos) ? "" : full.substr(0, i + 1);
    name = (i == std::string::npos) ? full : full.substr(i + 1);
  }
  auto file = [&](const std::string &var) {
    return path + "file_" + var + ".m";
  };
  auto printMatrix = [&](gMatrix *M, const std::string &var,
                         const std::string &fileVar) {
    LinAlg_PrintMatrix(fp, M, true, file(fileVar).c_str(), var.c_str());
  };
  auto printVector = [&](gVector *v, const std::string &var) {
    LinAlg_PrintVector(fp, v, true, file(var).c_str(), var.c_str());
  };

  bool separate = false;
  for(int k = 1; k <= 7; k++) separate = separate || DofData_P->Flag_Init[k];

  if(separate) {
    for(int k = 1; k <= 7; k++) {
      if(!DofData_P->Flag_Init[k]) continue;
      gMatrix *M;
      gVector *m;
      List_T **ms;
      Cal_GetSeparate(DofData_P, k, &M, &m, &ms);
      std::string namek = name + std::to_string(k);
      // (the variable of the first matrix has historically no number)
      printMatrix(M, "mat_" + ((k == 1) ? name : namek), "mat_" + namek);
      printVector(m, "vec_" + namek);
    }
  }
  else {
    if(DofData_P->Flag_Init[0]) {
      printMatrix(&DofData_P->A, "mat_" + name, "mat_" + name);
      printVector(&DofData_P->b, "vec_" + name);
    }
    if(DofData_P->Flag_Init[0] == 2) {
      printMatrix(&DofData_P->Jac, "jac_" + name, "jac_" + name);
      printVector(&DofData_P->res, "res_" + name);
      printVector(&DofData_P->dx, "dx_" + name);
    }
  }
  if(DofData_P->CurrentSolution)
    printVector(&DofData_P->CurrentSolution->x, "sol_" + name);
}

// Print (or Write, in binary): the values of expressions, of some Dofs, or
// the system, on the standard output or in a file
void Operation_Print(struct Resolution *Resolution_P,
                     struct Operation *Operation_P,
                     struct DofData *DofData_P0,
                     struct GeoData *GeoData_P0,
                     struct Resolution *Resolution2_P,
                     struct DofData *DofData2_P0)
{
  auto &Print = Operation_P->Case.Print;
  const bool Binary = (Operation_P->Type == OPERATION_WRITE);
  char FileName[GETDP_MAX_PATH];
  FILE *fp = stdout;

  if(Print.FileOut) {
    strcpy(FileName, Fix_RelativePath(Print.FileOut, Opt.Path.c_str()).c_str());
    if(!(fp = FOpen(FileName, "ab"))) {
      Message::Error("Unable to open file '%s'", FileName);
      return;
    }
    Message::Info("Print -> '%s'", FileName);
  }
  else
    Message::Info("Print");

  struct DofData *DofData_P = DofData_P0 + Operation_P->DefineSystemIndex;
  if(Print.Expressions)
    Print_Expressions(Operation_P, fp);
  else if(Print.DofNumber)
    Print_Dofs(Operation_P, DofData_P, fp, Binary);
  else if(Binary) {
    LinAlg_WriteMatrix(fp, &DofData_P->A);
    LinAlg_WriteVector(fp, &DofData_P->b);
  }
  else
    Print_System((struct DefineSystem *)List_Pointer(
                   Resolution_P->DefineSystem, Operation_P->DefineSystemIndex),
                 DofData_P, Print.FileOut ? FileName : NULL, fp);

  fflush(fp);
  if(Print.FileOut) fclose(fp);
}
