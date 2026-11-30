// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#ifndef PRO_DEFINE_H
#define PRO_DEFINE_H

#include "ProData.h"

struct StringXDefine {
  const char *string;
  int define;
};

struct StringXDefine1Nbr {
  const char *string;
  int define, Nbr1;
};

struct StringXPointer {
  const char *string;
  void *Pointer;
};

struct StringX3Function3Nbr {
  const char *string;
  void (*Function1)();
  void (*Function2)();
  void (*Function3)();
  double Nbr1;
  int Nbr2;
  int Nbr3;
};

struct DefineXFunction {
  int define;
  void (*Function)();
};

struct StringXFunction2Nbr {
  const char *string;
  void (*Function)();
  int Nbr1, Nbr2;
};

struct FunctionXFunction {
  void (*Function1)();
  void (*Function2)();
};

extern const struct StringXDefine Mesh_Format[];
extern const struct StringXDefine Field_Type[];
extern const struct StringXDefine FunctionForGroup_Type[];
extern const struct StringXDefine FunctionForGroup_SuppList[];
extern const struct StringXDefine1Nbr Jacobian_Type[];
extern const struct StringXDefine Integration_Type[];
extern const struct StringXDefine Integration_SubType[];
extern const struct StringXDefine Element_Type[];
extern const struct StringXDefine GlobalQuantity_Type[];
extern const struct StringXDefine Constraint_Type[];
extern const struct StringXDefine Formulation_Type[];
extern const struct StringXDefine Equation_SubType[];
extern const struct StringXDefine DefineQuantity_Type[];
extern const struct StringXDefine Operator_Type[];
extern const struct StringXDefine QuantityFromFS_Type[];
extern const struct StringXDefine DefineSystem_Type[];
extern const struct StringXDefine Operation_Type[];
extern const struct StringXDefine ChangeOfState_Type[];
extern const struct StringXDefine PostQuantityTerm_EvaluationType[];
extern const struct StringXDefine PostSubOperation_Format[];
extern const struct StringXDefine PostSubOperation_FormatTag[];
extern const struct StringXDefine PostSubOperation_SortType[];

extern const struct StringXPointer Current_Value[];

extern const struct DefineXFunction FunctionForGauss[];
extern const struct DefineXFunction FunctionForGaussLegendre[];
extern const struct DefineXFunction FunctionForSingularGauss[];
extern const struct DefineXFunction FunctionForCollocation[];

extern const struct StringX3Function3Nbr BF_Function[];
extern const struct StringXFunction2Nbr F_Function[];
extern const struct FunctionXFunction GF_Function[];

const char *Get_StringForDefine(const struct StringXDefine SXD[], int define);
int Get_DefineForString(const struct StringXDefine SXD[], const char *string,
                        int *FlagError);

const char *Get_StringForDefine1Nbr(const struct StringXDefine1Nbr SXD[],
                                    int define);
int Get_Define1NbrForString(const struct StringXDefine1Nbr SXD[],
                            const char *string, int *FlagError, int *Nbr1);

const char *Get_StringForPointer(const struct StringXPointer SXF[],
                                 void *Pointer);
void Get_PointerForString(const struct StringXPointer SXF[], const char *string,
                          int *FlagError, void **Pointer);

const char *Get_StringFor3Function3Nbr(const struct StringX3Function3Nbr SXF[],
                                       void (*Function1)());
void Get_3Function3NbrForString(const struct StringX3Function3Nbr SXF[],
                                const char *string, int *FlagError,
                                void (**Function1)(), void (**Function2)(),
                                void (**Function3)(), double *Nbr1, int *Nbr2,
                                int *Nbr3);

void Get_FunctionForDefine(const struct DefineXFunction DXF[], int define,
                           int *FlagError, void (**Function)());

void Get_Function2NbrForString(const struct StringXFunction2Nbr SXF[],
                               const char *string, int *FlagError,
                               void (**Function)(), int *Nbr1, int *Nbr2);

void Get_FunctionForFunction(const struct FunctionXFunction FXF[],
                             void (*Function1)(), int *FlagError,
                             void (**Function2)());

const char *Get_StringForFunction2Nbr(const struct StringXFunction2Nbr SXF[],
                                      void (*Function)());

void Get_Valid_SXD(const char *value, const struct StringXDefine V[]);
void Get_Valid_SXD1N(const char *value, const struct StringXDefine1Nbr V[]);
void Get_Valid_SXP(const char *value, const struct StringXPointer V[]);
void Get_Valid_SX3F3N(const char *value, const struct StringX3Function3Nbr V[]);
void Get_Valid_SXF2N(const char *value, const struct StringXFunction2Nbr V[]);

int Gmsh2GetDP(int type);
int GetDP2Gmsh(int type);

#endif
