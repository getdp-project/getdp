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

extern char *Name_Generic, *Name_Path;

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
    char tmp[256];
    sprintf(tmp, Operation_P->Case.ReadTable.FileName, Value.Val[0]);
    Read_Table(tmp, Operation_P->Case.ReadTable.TableName);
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

/*  -->  P r i n t / W r i t e                  */
/*  ------------------------------------------  */
void Operation_Print(struct Resolution *Resolution_P,
                     struct Operation *Operation_P,
                     struct DofData *DofData_P0,
                     struct GeoData *GeoData_P0,
                     struct Resolution *Resolution2_P,
                     struct DofData *DofData2_P0)
{
  int Flag_Binary = (Operation_P->Type == OPERATION_WRITE);
  char FileName[256];
  gScalar tmp;
  FILE *fp = stdout;
  struct DefineSystem *DefineSystem_P;
  struct DofData *DofData_P;
  struct Solution *Solution_P;
  struct Value Value;

  if(Operation_P->Case.Print.FileOut) {
    strcpy(FileName,
           Fix_RelativePath(Operation_P->Case.Print.FileOut, Name_Path)
             .c_str());
    if(!(fp = FOpen(FileName, "ab"))) {
      Message::Error("Unable to open file '%s'", FileName);
      return;
    }
    Message::Info("Print -> '%s'", FileName);
  }
  else {
    fp = stdout;
    Message::Info("Print");
  }

  if(Operation_P->Case.Print.Expressions) {
    List_T *list = 0;
    int r = Message::GetCommRank();
    if(Operation_P->Case.Print.FormatString)
      list = List_Create(10, 10, sizeof(double));
    for(int i = 0; i < List_Nbr(Operation_P->Case.Print.Expressions); i++) {
      int j;
      List_Read(Operation_P->Case.Print.Expressions, i, &j);
      Get_ValueOfExpressionByIndex(j, NULL, 0., 0., 0., &Value);
      if(list)
        List_Add(list, &Value.Val[0]);
      else
        if(r == 0)
          Print_Value(&Value, fp);
    }
    if(list) {
      std::string buffer;
      Print_ListOfDouble(Operation_P->Case.Print.FormatString, list,
                         buffer);
      Message::Direct(3, buffer.c_str());
      if(fp != stdout && r == 0) fprintf(fp, "%s\n", buffer.c_str());
      List_Delete(list);
    }
  }
  else if(Operation_P->Case.Print.DofNumber) {
    DofData_P = DofData_P0 + Operation_P->DefineSystemIndex;
    for(int i = 0; i < List_Nbr(Operation_P->Case.Print.DofNumber); i++) {
      int j = *(int *)List_Pointer(Operation_P->Case.Print.DofNumber, i);
      if(j >= 0 && j < DofData_P->NbrDof) {
        if(Operation_P->Case.Print.TimeStep)
          for(int k = 0; k < List_Nbr(Operation_P->Case.Print.TimeStep);
              k++) {
            int l =
              *(int *)List_Pointer(Operation_P->Case.Print.TimeStep, k);
            if(l >= 0 && l < List_Nbr(DofData_P->Solutions)) {
              Solution_P =
                (struct Solution *)List_Pointer(DofData_P->Solutions, l);
              LinAlg_GetScalarInVector(&tmp, &Solution_P->x, j);
              if(Flag_Binary) { LinAlg_WriteScalar(fp, &tmp); }
              else {
                LinAlg_PrintScalar(fp, &tmp);
                fprintf(fp, " ");
              }
            }
            else
              Message::Warning("Print of Dof out of TimeStep range [0,%d]",
                               List_Nbr(DofData_P->Solutions) - 1);
          }
        else {
          LinAlg_GetScalarInVector(&tmp, &DofData_P->CurrentSolution->x, j);
          if(Flag_Binary) { LinAlg_WriteScalar(fp, &tmp); }
          else {
            LinAlg_PrintScalar(fp, &tmp);
            fprintf(fp, " ");
          }
        }
      }
      else
        Message::Warning(
          "Wrong number of Dof to Print (%d is out of [0,%d])", j,
          DofData_P->NbrDof - 1);
    }
    fprintf(fp, "\n");
  }
  else {
    DofData_P = DofData_P0 + Operation_P->DefineSystemIndex;
    if(Flag_Binary) {
      LinAlg_WriteMatrix(fp, &DofData_P->A);
      LinAlg_WriteVector(fp, &DofData_P->b);
    }
    else {
      // use matlab format if available
      DefineSystem_P = (struct DefineSystem *)List_Pointer(
        Resolution_P->DefineSystem, Operation_P->DefineSystemIndex);
      std::string path(Name_Path), file("file_");
      std::string mat("mat_"), vec("vec_"), sol("sol_");
      std::string jac("jac_"), res("res_"), dx("dx_");
      std::string name(DefineSystem_P->Name);
      if(Operation_P->Case.Print.FileOut) {
        // prefix the base name only, keeping the (already fixed) directory
        std::string full(FileName);
        std::string::size_type i = full.find_last_of("/\\");
        path = (i == std::string::npos) ? "" : full.substr(0, i + 1);
        name = (i == std::string::npos) ? full : full.substr(i + 1);
      }
      if(DofData_P->Flag_Init[1] || DofData_P->Flag_Init[2] ||
         DofData_P->Flag_Init[3] || DofData_P->Flag_Init[4] ||
         DofData_P->Flag_Init[5] || DofData_P->Flag_Init[6] ||
         DofData_P->Flag_Init[7]) {
        if(DofData_P->Flag_Init[1]) {
          std::string name1 = name + "1";
          LinAlg_PrintMatrix(fp, &DofData_P->M1, true,
                             (path + file + mat + name1 + ".m").c_str(),
                             (mat + name).c_str());
          LinAlg_PrintVector(fp, &DofData_P->m1, true,
                             (path + file + vec + name1 + ".m").c_str(),
                             (vec + name1).c_str());
        }
        if(DofData_P->Flag_Init[2]) {
          std::string name1 = name + "2";
          LinAlg_PrintMatrix(fp, &DofData_P->M2, true,
                             (path + file + mat + name1 + ".m").c_str(),
                             (mat + name1).c_str());
          LinAlg_PrintVector(fp, &DofData_P->m2, true,
                             (path + file + vec + name1 + ".m").c_str(),
                             (vec + name1).c_str());
        }
        if(DofData_P->Flag_Init[3]) {
          std::string name1 = name + "3";
          LinAlg_PrintMatrix(fp, &DofData_P->M3, true,
                             (path + file + mat + name1 + ".m").c_str(),
                             (mat + name1).c_str());
          LinAlg_PrintVector(fp, &DofData_P->m3, true,
                             (path + file + vec + name1 + ".m").c_str(),
                             (vec + name1).c_str());
        }
        if(DofData_P->Flag_Init[4]) {
          std::string name1 = name + "4";
          LinAlg_PrintMatrix(fp, &DofData_P->M4, true,
                             (path + file + mat + name1 + ".m").c_str(),
                             (mat + name1).c_str());
          LinAlg_PrintVector(fp, &DofData_P->m4, true,
                             (path + file + vec + name1 + ".m").c_str(),
                             (vec + name1).c_str());
        }
        if(DofData_P->Flag_Init[5]) {
          std::string name1 = name + "5";
          LinAlg_PrintMatrix(fp, &DofData_P->M5, true,
                             (path + file + mat + name1 + ".m").c_str(),
                             (mat + name1).c_str());
          LinAlg_PrintVector(fp, &DofData_P->m5, true,
                             (path + file + vec + name1 + ".m").c_str(),
                             (vec + name1).c_str());
        }
        if(DofData_P->Flag_Init[6]) {
          std::string name1 = name + "6";
          LinAlg_PrintMatrix(fp, &DofData_P->M6, true,
                             (path + file + mat + name1 + ".m").c_str(),
                             (mat + name1).c_str());
          LinAlg_PrintVector(fp, &DofData_P->m6, true,
                             (path + file + vec + name1 + ".m").c_str(),
                             (vec + name1).c_str());
        }
        if(DofData_P->Flag_Init[7]) {
          std::string name1 = name + "7";
          LinAlg_PrintMatrix(fp, &DofData_P->M7, true,
                             (path + file + mat + name1 + ".m").c_str(),
                             (mat + name1).c_str());
          LinAlg_PrintVector(fp, &DofData_P->m7, true,
                             (path + file + vec + name1 + ".m").c_str(),
                             (vec + name1).c_str());
        }
      }
      else {
        if(DofData_P->Flag_Init[0]) {
          LinAlg_PrintMatrix(fp, &DofData_P->A, true,
                             (path + file + mat + name + ".m").c_str(),
                             (mat + name).c_str());
          LinAlg_PrintVector(fp, &DofData_P->b, true,
                             (path + file + vec + name + ".m").c_str(),
                             (vec + name).c_str());
        }
        if(DofData_P->Flag_Init[0] == 2) {
          LinAlg_PrintMatrix(fp, &DofData_P->Jac, true,
                             (path + file + jac + name + ".m").c_str(),
                             (jac + name).c_str());
          LinAlg_PrintVector(fp, &DofData_P->res, true,
                             (path + file + res + name + ".m").c_str(),
                             (res + name).c_str());
          LinAlg_PrintVector(fp, &DofData_P->dx, true,
                             (path + file + dx + name + ".m").c_str(),
                             (dx + name).c_str());
        }
      }
      if(DofData_P->CurrentSolution)
        LinAlg_PrintVector(fp, &DofData_P->CurrentSolution->x, true,
                           (path + file + sol + name + ".m").c_str(),
                           (sol + name).c_str());
    }
  }
  fflush(fp);
  if(Operation_P->Case.Print.FileOut) {
    fclose(fp);
    fp = stdout;
  }
  Flag_Binary = 0;
}
