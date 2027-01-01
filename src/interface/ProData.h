// GetDP - Copyright (C) 1997-2027 P. Dular and C. Geuzaine, University of Liège
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#ifndef PRO_DATA_H
#define PRO_DATA_H

#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <map>
#include <unordered_map>
#include <vector>
#include "GetDPConfig.h"
#include "ListUtils.h"
#include "TreeUtils.h"

#define DIM_0D 0
#define DIM_1D 1
#define DIM_2D 2
#define DIM_3D 3
#define DIM_ALL 4
#define DIM_AXI 5

#define STATUS_PRE 1 // pre-processing
#define STATUS_CAL 2 // processing
#define STATUS_POS 3 // post-processing
#define STATUS_CST 5 // update constraint

#define TIME_STATIC 1
#define TIME_THETA 2
#define TIME_NEWMARK 3
#define TIME_GEAR 4

#define ASSEMBLY_AGGREGATE 1
#define ASSEMBLY_SEPARATE 2

// Value

#define MAX_DIM 9 // second-rank tensor of order 3 : 3^2 = 9

// the size of the buffers that hold the name of a file with its path (the
// longest path of the operating systems is 4096 characters, on Linux)
#define GETDP_MAX_PATH 4097

// - NBR_MAX_HARMONIC controls the size of a 'Value' ; keep this small by
// default for efficient operations in recursive expression evaluation and
// post-processing
//
// - MAX_STACK_SIZE controls the size of the stack used in the evaluation of
// expressions ; keep this large enough by default to allow for complex
// expressions

// - MAX_STACK_SIZE0 controls the size of the stack used in the evaluation of
// expressions; equals 8 by default (tensors), reduced to 2 in multiharmonic
// case for allowing to go up in the number of harmonics... Put back to 8 if you
// need tensors!

#if defined(HAVE_SMALL_STACK)
#define NBR_MAX_HARMONIC 2
#define MAX_STACK_SIZE0 8
#define MAX_STACK_SIZE 20
#elif defined(HAVE_MULTIHARMONIC)
#define NBR_MAX_HARMONIC 200
#define MAX_STACK_SIZE0 2
#define MAX_STACK_SIZE 40
#else
#define NBR_MAX_HARMONIC 2
#define MAX_STACK_SIZE0 8
#define MAX_STACK_SIZE 40
#endif

// Hereafter, values used for NL circuit + homog (a bit too much for other
// cases) #define NBR_MAX_HARMONIC  202 #define MAX_STACK_SIZE0     2 #define
// MAX_STACK_SIZE    202

// A value: its components (1 for a scalar, 3 for a vector, ... 9 for a
// tensor) for each harmonic of the current system (Current.NbrHar), the
// component c of the harmonic h being Val[MAX_DIM * h + c]. A real system has
// one harmonic; a harmonic system has the real (h = 2 m) and imaginary (h = 2 m
// + 1) parts of each frequency m (pulsation Current.DofData->Val_Pulsation[m]),
// the value in time being the sum over m of Re[(Val_2m + j Val_2m+1) exp(j w_m
// t)]. A real constant is the same at each frequency (see
// Cal_SetHarmonicValue), and the operators act on each frequency (products of
// phasors): the functions of the time signals of multi-harmonic values are
// computed with MHFromTime and MHCouplingFromTime (see F_MultiHar.cpp).
struct Value {
  int Type;
  double Val[NBR_MAX_HARMONIC * MAX_DIM];
};

struct TwoInt {
  int Int1, Int2;
};

// (two numbers of entities of the mesh, or the number of an entity and an
// integer: in 64 bits)
struct TwoNum {
  long long Num1, Num2;
};

// Problem

struct Problem {
  List_T *Group, *Expression;
  List_T *FunctionSpace, *Constraint, *Formulation;
  List_T *JacobianMethod, *IntegrationMethod;
  List_T *Resolution, *PostProcessing, *PostOperation;

  // is a discrete quantity evaluated at given coordinates ({u}[x, y, z])?
  bool HasQuantityAtCoordinates;

  // maps used only in the parser, to speed up queries by name
  std::map<std::string, int> GroupIndices, ExpressionIndices;
};

// The problem that is read from the .pro file
extern struct Problem Problem_S;

// Group

class GeoElementRTree;

struct Group {
  char *Name;
  int Num, Type, FunctionType, SuppListType, SuppListType2;
  // for a SubdomainBoundary group, the part of the boundary of the subdomains
  // that its elements are on (WithConstant X: 1, Y: 2, Z: 4), 0 for the whole
  // boundary; for the ends of a part on another one, 8 times the other part is
  // added, and 64 times a third one for the ends of these ends (see
  // Geo_GetPartsOfSubdomainBoundaryOfThisRank)
  int BoundaryParts = 0;
  List_T *InitialList, *InitialSuppList, *InitialSuppList2;
  List_T *ExtendedList, *ExtendedSuppList, *ExtendedSuppList2;
  int InitialListGroupIndex, InitialSuppListGroupIndex,
    InitialSuppList2GroupIndex;
  // TODO we might want to move to std::unordered_multimap
  std::multimap<long long, TwoNum> ExtendedListForSearch;
  struct MovingBand2D *MovingBand2D;
  GeoElementRTree *ElementRTree;
  // the mesh (struct GeoData) whose entities are in the extended lists
  const void *ExtendedGeoData = nullptr;
};

struct MovingBand2D {
  List_T *InitialList1, *InitialList2;
  List_T *ExtendedList1, *ExtendedList2;
  int NbrNodes1, NbrNodes2;
  long long *NumNodes1, *NumNodes2;
  double *x1, *y1, *z1, *x2, *y2, *z2, Area;
  int Period2, ntr1, ntr2, Closed1, Closed2;
  int PhysNum, StartIndexTr;
  long long StartNumTr;
  int *b1_p1, *b1_p2, *b1_p3, *b2_p1, *b2_p2, *b2_p3;
};

// Group.Type
#define REGIONLIST 1
#define ELEMENTLIST 2
#define MOVINGBAND2D 3

// Group.FunctionType
#define REGION 1

#define NODESOF 2
#define EDGESOF 3
#define FACETSOF 4
#define VOLUMESOF 5
#define ELEMENTSOF 6

#define GLOBAL 7

#define GROUPSOFNODESOF 11
#define GROUPSOFEDGESOF 12
#define GROUPSOFFACETSOF 13
#define GROUPSOFEDGESONNODESOF 14
#define GROUPOFREGIONSOF 15

#define EDGESOFTREEIN 21
#define FACETSOFTREEIN 22

// the overlap of the subdomains of the overlapping domain decomposition, and
// their boundary
#define OVERLAP 49
#define SUBDOMAINBOUNDARY 50

// Group.SuppListType
#define SUPPLIST_NONE 0
#define SUPPLIST_NOT 1
#define SUPPLIST_STARTINGON 2
#define SUPPLIST_ONONESIDEOF 3
#define SUPPLIST_ONPOSITIVESIDEOF 4
#define SUPPLIST_ONNEGATIVESIDEOF 5
#define SUPPLIST_INSUPPORT 6
#define SUPPLIST_CONNECTEDTO 7
#define SUPPLIST_DISJOINTOF 8

// Expression

struct Expression {
  char *Name;
  int Type;
  union {
    double Constant;
    List_T *WholeQuantity;
    struct {
      List_T *ExpressionPerRegion;
      int ExpressionIndex_Default;
      int NumLastRegion;
      struct Expression *ExpressionForLastRegion;
    } PieceWiseFunction;
    struct {
      List_T *ExpressionPerRegion;
      int ExpressionIndex_Default;
      int NumLastRegion[2];
      struct Expression *ExpressionForLastRegion;
    } PieceWiseFunction2;
  } Case;
};

struct ExpressionPerRegion {
  int RegionIndex, ExpressionIndex;
};

struct ExpressionPerRegion2 {
  int RegionIndex[2], ExpressionIndex;
};

// Expression.Type
#define UNDEFINED_EXP 0
#define CONSTANT 1
#define WHOLEQUANTITY 2
#define PIECEWISEFUNCTION 3
#define PIECEWISEFUNCTION2 4

// Constraint

struct Constraint {
  char *Name;
  int Type;
  List_T *ConstraintPerRegion;
  List_T *MultiConstraintPerRegion;
};

struct ConstraintPerRegion {
  int Type, RegionIndex, SubRegionIndex, SubRegion2Index, TimeFunctionIndex;
  union {
    struct {
      int ExpressionIndex, ExpressionIndex2;
    } Fixed;
    struct {
      char *ResolutionName;
    } Solve;
    struct {
      int Node1, Node2;
    } Network;
    struct {
      int RegionRefIndex, SubRegionRefIndex;
      int FilterIndex, CoefIndex, FunctionIndex, FunctionRefIndex;
      int FilterIndex2, CoefIndex2, FunctionIndex2;
      double ToleranceFactor;
    } Link;
  } Case;
};

struct MultiConstraintPerRegion {
  char *Name;
  List_T *ConstraintPerRegion;
  struct ConstraintActive *Active;
};

struct ConstraintActive {
  int TimeStep, SubTimeStep;
  union {
    struct {
      int NbrNode, NbrBranch, NbrLoop;
      int **MatNode, **MatLoop;
    } Network;
    struct {
      List_T *Couples;
    } Link;
  } Case;
};

// Constraint.Type & ConstraintPerRegion.Type
#define NONE 0
#define ASSIGN 1
#define INIT 2
#define ASSIGNFROMRESOLUTION 3
#define INITFROMRESOLUTION 4
#define NETWORK 5
#define CST_LINK 6
#define CST_LINKCPLX 7

// JacobianMethod

struct JacobianMethod {
  char *Name;
  List_T *JacobianCase;
};

struct JacobianCase {
  int RegionIndex, TypeJacobian;
  int NbrParameters;
  double *Para;
  int CoefficientIndex;
};

// JacobianCase.TypeJacobian
// WARNING! The numbering is important (boundary operator -> -1)

#define JACOBIAN_LIN 1
#define JACOBIAN_SUR 2
#define JACOBIAN_VOL 3
// Vol, Sur or Lin according to the dimension of the element and of the mesh
// (Jacobian Auto)
#define JACOBIAN_AUTO 200

#define JACOBIAN_SUR_AXI 10
#define JACOBIAN_VOL_AXI 11

#define JACOBIAN_SUR_AXI_SQU 20
#define JACOBIAN_VOL_AXI_SQU 21

#define JACOBIAN_SUR_SPH_SHELL 30
#define JACOBIAN_VOL_SPH_SHELL 31
#define JACOBIAN_VOL_CYL_SHELL 32

#define JACOBIAN_SUR_AXI_SPH_SHELL 40
#define JACOBIAN_VOL_AXI_SPH_SHELL 41

#define JACOBIAN_SUR_AXI_SQU_SPH_SHELL 50
#define JACOBIAN_VOL_AXI_SQU_SPH_SHELL 51

#define JACOBIAN_SUR_RECT_SHELL 60
#define JACOBIAN_VOL_RECT_SHELL 61

#define JACOBIAN_SUR_AXI_RECT_SHELL 70
#define JACOBIAN_VOL_AXI_RECT_SHELL 71

#define JACOBIAN_SUR_AXI_SQU_RECT_SHELL 80
#define JACOBIAN_VOL_AXI_SQU_RECT_SHELL 81

#define JACOBIAN_VOL_UNI_DIR_SHELL 82

#define JACOBIAN_VOL_PLPD_X 90

#define JACOBIAN_VOL_AXI_PLPD_X 100

// type of transformation
#define JACOBIAN_SPH 0
#define JACOBIAN_RECT 1

// Integration Method

struct IntegrationMethod {
  char *Name;
  List_T *IntegrationCase;
  int CriterionIndex;
};

struct IntegrationCase {
  int Type, SubType;
  List_T *Case;
  // the quadrature is chosen for each element from the degree of the
  // integrand (Integration Auto), plus AutoExtra
  int Auto, AutoExtra;
  // or from a given degree, for the elements of all types (-1 if there is
  // none)
  int Degree;
};

// IntegrationCase.Type
#define ANALYTIC 1
#define GAUSS 2
#define GAUSSLEGENDRE 3
#define COLLOCATION 4

// IntegrationCase.SubType
#define STANDARD 1
#define SINGULAR 2

struct Quadrature {
  int ElementType;
  int NumberOfPoints;
  void (*Function)();
};

// Function Space

struct FunctionSpace {
  char *Name;
  int Type;
  List_T *BasisFunction, *SubSpace, *GlobalQuantity, *Constraint;

  struct DofData *DofData, *MainDofData;

  // the mesh for which the periodic nodes of the links of the constraints
  // have been generated (see Generate_PeriodicNodes)
  struct GeoData *PeriodicNodesGeoData;
};

struct BasisFunction {
  char *Name, *NameOfCoef;
  List_T *GlobalBasisFunction;
  int Dimension, Num;
  void (*Function)();
  void (*dFunction)();
  void (*dInvFunction)();
  void (*dPlusFunction)();
  List_T *SubFunction;
  int SupportIndex, EntityIndex;
  double Order;
  int ElementType;
  int Orient;
  // the entities of an element bearing the function, among those of the type
  // of the function (ENTITYFILTER_)
  int EntityFilter;
  // for the basis functions standing for all the functions of a space of a
  // given order (the Legendre functions): the index of the first one (-1 for
  // the other basis functions), and whether the function is not one of the
  // functions of lowest order of the space
  int Parent, HigherOrder;
  // for a Legendre function: its index (plus one; 0 for the other basis
  // functions) and whether it is the derivative. Its Function, dFunction and
  // dInvFunction are only set when it is first borne by an element (see
  // BF_SetLegendreFunction)
  int Legendre = 0, LegendreDerivative = 0;
  // whether the support of the function is not limited to the elements
  // around one entity: the functions of a region, of a global quantity or of
  // a group of entities (their Dofs belong to no partition of the mesh)
  bool ExtendedSupport = false;
};

// BasisFunction.EntityFilter: all the entities, the vertices of the element
// (not its high order nodes) for a function of the nodes, or the triangular or
// quadrangular facets for a function of the facets
#define ENTITYFILTER_NONE 0
#define ENTITYFILTER_VERTICES 1
#define ENTITYFILTER_TRIANGLES 3
#define ENTITYFILTER_QUADRANGLES 4

struct GlobalBasisFunction {
  int EntityIndex; // Must be the first element of the structure
  int FormulationIndex, DefineQuantityIndex, ResolutionIndex;
  struct QuantityStorage *QuantityStorage;
};

// BasisFunction.Type
// WARNING! The numbering is important (exterior derivative -> +1)
#define FORM0 0
#define FORM1 1
#define FORM2 2
#define FORM3 3

#define FORM0S 4
#define FORM1S 5
#define FORM2S 6
#define FORM3S 7

#define FORM0P 10
#define FORM1P 11
#define FORM2P 12
#define FORM3P 13

#define SCALAR 20
#define VECTOR 21
#define TENSOR 22 // second-rank tensor of order 3
#define TENSOR_SYM 23
#define TENSOR_DIAG 24


// VECTOR  TENSOR_DIAG  TENSOR_SYM  TENSOR
// |0|     |0    |      |0 1 2|     |0 1 2|
// |1|     |  1  |      |s 3 4|     |3 4 5|
// |2|     |    2|      |s s 5|     |6 7 8|

#define VECTORP 31

struct SubSpace {
  char *Name;
  List_T *BasisFunction;
};

struct GlobalQuantity {
  char *Name;
  int Num, Type, ReferenceIndex;
};

// GlobalQuantity.Type
#define ALIASOF 1
#define ASSOCIATEDWITH 2

struct ConstraintInFS {
  int QuantityType, ReferenceIndex, EntityIndex;
  // the value of an Assign or Init constraint is replaced by zero (for the
  // higher order functions of a space)
  int ZeroValue;
  struct ConstraintPerRegion *ConstraintPerRegion;
  struct {
    int ResolutionIndex;
    struct ConstraintActive *Active;
  } Active; // to be moved when necessary
};

// ConstraintInFS.QuantityType
#define LOCALQUANTITY 1
#define GLOBALQUANTITY 2
#define INTEGRALQUANTITY 3
#define NODOF 4

// Function

struct Function {
  void (*Fct)(); // ANSI C++ forbids data member `Function' with
                 // same name as enclosing class
  int NbrArguments, NbrParameters;
  double *Para;
  char *String;
  struct FunctionActive *Active;
};

struct FunctionActive {
  union {
    struct {
      int NbrPoint;
      double *x, *y, *xc, *yc;
      double *mi, *bi, *ci, *di; // Akima
    } Interpolation;
    struct {
      int RegionCurrent;
      double Value;
    } Measure; // SurfaceArea and GetVolume
    struct {
      int Value;
    } GetNumElements;
    struct {
      List_T *Table;
    } ValueFromIndex;
    struct {
      int NbrLines, NbrColumns;
      double *x, *y;
      double *data;
    } ListMatrix;
    struct {
      int NbrLinesX, NbrLinesY, NbrLinesZ;
      double *x, *y, *z;
      double *data;
    } ListMatrix3D;
  } Case;
};

// Formulation

struct Formulation {
  char *Name;
  int Type;
  List_T *DefineQuantity, *Equation;

  std::unordered_map<int, std::vector<int>> *RegionToEquationTermIDs;
  int RegionToEquationTermIDsIsInit = 0;

  std::vector<int> ElementListEquationTermIDs;
  int ElementListEquationTermIDsIsInit = 0;
};

// Formulation.Type
#define FEMEQUATION 1
#define BEMEQUATION 2
#define GLOBALEQUATION 3

struct IntegralQuantity {
  List_T *WholeQuantity;
  int DofIndexInWholeQuantity;

  int TypeOperatorDof, DefineQuantityIndexDof;
  int DefineQuantityIndexNoDof;

  int NbrQuantityIndex, *QuantityIndexTable;
  int *QuantityTraceGroupIndexTable;

  int InIndex;
  int IntegrationMethodIndex, JacobianMethodIndex;
  int Symmetry;

  int CanonicalWholeQuantity, ExpressionIndexForCanonical;
  struct Function FunctionForCanonical, AnyFunction;
};

struct IntegralQuantityActive {
  int Type_FormDof, Type_ValueDof;

  List_T *IntegrationCase_L;
  struct IntegrationCase *IntegrationCase_P;
  int CriterionIndex;
  void (*Get_IntPoint)();
  int Nbr_IntPoints;

  List_T *JacobianCase_L;
  double (*Get_Jacobian)();
  int Type_Dimension;
  void (*xChangeOfCoordinates)();
};

struct DefineQuantity {
  char *Name;
  int Type;
  int FunctionSpaceIndex;

  // for subspaces
  List_T *IndexInFunctionSpace;

  // for MH calculation - possibly reduced frequency spectrum for some
  // quantities
  List_T *FrequencySpectrum;

  // for multiple DofData vs. one FunctionSpace
  int DofDataIndex;
  struct DofData *DofData;

  // for integral quantities
  struct IntegralQuantity IntegralQuantity;
};

// The number of basis functions of a quantity in an element is not limited:
// the tables indexed by these functions are on the stack up to this number of
// functions (the usual elements), and on the heap beyond
#define NBR_BASISFUNCTIONS_ON_STACK 32

// A table of n values of type T, on the stack as long as n is at most N and
// on the heap beyond; the values are not initialized
template <class T, int N> class StackArray {
public:
  StackArray() : _data(_stack) {}
  StackArray(const StackArray &) = delete;
  StackArray &operator=(const StackArray &) = delete;
  ~StackArray()
  {
    if(_data != _stack) delete[] _data;
  }
  // get room for n values; the values are lost
  void resize(int n)
  {
    if(n <= _size) return;
    if(_data != _stack) delete[] _data;
    _data = new T[n];
    _size = n;
  }
  T *data() { return _data; }
  operator T *() { return _data; }

private:
  T _stack[N];
  T *_data;
  int _size = N;
};

// the data of a basis function of a quantity in an element
struct QuantityStorageBasisFunction {
  struct Dof *Dof;
  int NumEntityInElement;
  int CodeBasisFunction;
  long long CodeEntity; // (the number of an entity of the mesh, in 64 bits)
  int CodeAssociateBasisFunction;
  int Constraint;
  double Value[NBR_MAX_HARMONIC];
  double Value2[NBR_MAX_HARMONIC]; // for two-step INIT
  int TimeFunctionIndex;
  long long CodeEntity_Link;
  struct BasisFunction *BasisFunction;
};

struct QuantityStorage {
  struct DefineQuantity *DefineQuantity;

  // What is computed once for all the terms on an element, and for which
  // element it was computed (its number): the basis functions below (for a
  // global quantity, those of a region, and the number of the region), and,
  // in the pre-processing, the Dofs and the equations of the quantity (see
  // Pre_TermOfFemEquation.cpp); 0 if nothing was computed
  long long BasisFunctionsFor;
  long long DofsDefinedFor;
  long long EquationsDefinedFor;

  struct FunctionSpace *FunctionSpace;

  int NbrElementaryBasisFunction;
  int TypeQuantity;

  // The basis functions of the quantity in the element: a table that grows
  // with QuantityStorage_Reserve(), and that the structure owns. The structure
  // cannot be copied; the lists of QuantityStorage (copied byte by byte from a
  // structure without table, and not destroyed) free the tables of their items
  // with QuantityStorage_Free(), and a structure got with Malloc() sets
  // BasisFunction and NbrMaxBasisFunction to zero.
  struct QuantityStorageBasisFunction *BasisFunction = nullptr;
  int NbrMaxBasisFunction = 0;

  QuantityStorage() = default;
  QuantityStorage(const QuantityStorage &) = delete;
  QuantityStorage &operator=(const QuantityStorage &) = delete;
  ~QuantityStorage()
  {
    if(BasisFunction) free(BasisFunction);
  }
};

// get room for n basis functions, keeping those already there
inline void QuantityStorage_Reserve(struct QuantityStorage *QuantityStorage_P,
                                    int n)
{
  if(n <= QuantityStorage_P->NbrMaxBasisFunction) return;
  int max = 2 * QuantityStorage_P->NbrMaxBasisFunction;
  if(max < 8) max = 8;
  if(max < n) max = n;
  QuantityStorage_P->BasisFunction = (struct QuantityStorageBasisFunction *)
    realloc(QuantityStorage_P->BasisFunction,
            max * sizeof(struct QuantityStorageBasisFunction));
  if(!QuantityStorage_P->BasisFunction) {
    fprintf(stderr, "Out of memory for %d basis functions\n", max);
    exit(1);
  }
  QuantityStorage_P->NbrMaxBasisFunction = max;
}

inline void QuantityStorage_Free(struct QuantityStorage *QuantityStorage_P)
{
  if(QuantityStorage_P->BasisFunction) free(QuantityStorage_P->BasisFunction);
  QuantityStorage_P->BasisFunction = nullptr;
  QuantityStorage_P->NbrMaxBasisFunction = 0;
}

// DefineQuantity.Type
// LOCALQUANTITY
// GLOBALQUANTITY
// INTEGRALQUANTITY

struct EquationTerm {
  int Type;

  union {
    struct FemLocalTerm {
      struct {
        int TypeTimeDerivative;

        List_T *WholeQuantity;
        int DofIndexInWholeQuantity;
        int CanonicalWholeQuantity, ExpressionIndexForCanonical;
        struct Function FunctionForCanonical;
        int CanonicalWholeQuantity_Equ, ExpressionIndexForCanonical_Equ,
          OperatorTypeForCanonical_Equ;
        void (*BuiltInFunction_Equ)();

        int NbrQuantityIndex, *QuantityIndexTable;
        int *QuantityTraceGroupIndexTable;

        int TypeOperatorEqu, DefineQuantityIndexEqu;
        int TypeOperatorDof, DefineQuantityIndexDof;
        int DefineQuantityIndexNoDof, DofInTrace;
      } Term;

      int InIndex, SubRegion;
      int IntegrationMethodIndex, JacobianMethodIndex;

      int MatrixIndex; // block of the system (-1 if not given, see GenerateOnly)
      struct FemLocalTermActive *Active;
    } LocalTerm;

    struct FemGlobalTerm {
      int TypeTimeDerivative;
      int DefineQuantityIndex;

      struct {
        int TypeTimeDerivative;

        List_T *WholeQuantity;
        int DofIndexInWholeQuantity;
        int CanonicalWholeQuantity, ExpressionIndexForCanonical;

        int NbrQuantityIndex, *QuantityIndexTable;
        int *QuantityTraceGroupIndexTable;

        int TypeOperatorEqu, DefineQuantityIndexEqu;
        int TypeOperatorDof, DefineQuantityIndexDof;
        int DefineQuantityIndexNoDof;
      } Term;
      int InIndex;
      int SubType;
      struct FemGlobalTermActive *Active;
    } GlobalTerm;

    struct GlobalEquation {
      int Type, ConstraintIndex;
      List_T *GlobalEquationTerm;
    } GlobalEquation;
  } Case;
};

struct FemLocalTermActive {
  struct QuantityStorage *QuantityStorageEqu_P;
  struct QuantityStorage *QuantityStorageDof_P;
  struct Dof *DofForNoDof_P;

  int Type_FormEqu, Type_FormDof, Type_ValueDof;
  int Type_DefineQuantityDof;
  int SymmetricalMatrix;

  List_T *IntegrationCase_L, *JacobianCase_L;
  int CriterionIndex;
  struct JacobianCase *JacobianCase_P0;
  int NbrJacobianCase, Flag_ChangeCoord;
  double CoefJac;

  void (*xChangeOfCoordinatesEqu)(struct Element *, double *, double *);
  void (*xChangeOfCoordinatesDof)(struct Element *, double *, double *);
  // the same changes of coordinates, as CHANGEOFCOORD_ values
  int Type_ChangeOfCoordinatesEqu, Type_ChangeOfCoordinatesDof;
  double (*Cal_Productx)();
  // the components of the functions that Cal_Productx multiplies: NbrComp
  // components from FirstComp
  int FirstCompProduct, NbrCompProduct;
  void (*Function_AssembleTerm)(struct Dof *, struct Dof *, double *);

  struct IntegralQuantityActive IntegralQuantityActive;

  int MHBilinear, MHBilinear_Index, MHBilinear_NbrPointsX, MHBilinear_HarOffSet;
  int MHBilinear_JacNL;
  List_T *MHBilinear_WholeQuantity_L;
  double **MHBilinear_H, *MHBilinear_t, *MHBilinear_w;
};

struct FemGlobalTermActive {
  struct QuantityStorage *QuantityStorageEqu_P;
  struct QuantityStorage *QuantityStorageDof_P;
  int flag_Dof;
};

struct GlobalQuantityStorage {
  int NumDof;

  int CodeAssociateBasisFunction;

  int CodeEntity;
  int Constraint;
  double Value[NBR_MAX_HARMONIC];
  int TimeFunctionIndex;
};

struct GlobalEquationTerm {
  int DefineQuantityIndexNode, DefineQuantityIndexLoop;
  int DefineQuantityIndexEqu;
  int InIndex;
};

// EquationTerm.Type
#define GALERKIN 1
#define GLOBALTERM 2
#define GLOBALEQUATION 3
#define DERHAM 4

// EquationTerm.SubType
#define EQ_ST_SELF 1
#define EQ_ST_MUTUAL 2
#define EQ_ST_SELFANDMUTUAL 3

// Term.TypeOfTimeDerivative
#define NODT_ 0
#define DT_ 1
#define DTDOF_ 2
#define DTDT_ 3
#define DTDTDOF_ 4
#define DTDTDTDOF_ 5
#define DTDTDTDTDOF_ 6
#define DTDTDTDTDTDOF_ 7
#define JACNL_ 10
#define NEVERDT_ 11
#define DTDOFJACNL_ 13
#define EIG_ 14
#define NLEIG1DOF_ 20
#define NLEIG2DOF_ 21
#define NLEIG3DOF_ 22
#define NLEIG4DOF_ 23
#define NLEIG5DOF_ 24
#define NLEIG6DOF_ 25

// Term.TypeOperator
#define NOOP 0

#define EXTDER 1
#define GRAD 2
#define CURL 3
#define DIV 4

#define EXTDERINV 5
#define GRADINV 6
#define CURLINV 7
#define DIVINV 8

#define OP_D1 21
#define OP_D2 22
#define OP_D3 23

// CanonicalWholeQuantity
#define CWQ_NONE 0
#define CWQ_DOF 1
#define CWQ_EXP_TIME_DOF 2
#define CWQ_FCT_TIME_DOF 3
#define CWQ_FCT_PVEC_DOF 4
#define CWQ_FCT_DOF 20

#define CWQ_GF 5
#define CWQ_GF_PSCA_DOF 6
#define CWQ_GF_PSCA_EXP 7
#define CWQ_GF_PVEC_DOF 8
#define CWQ_DOF_PVEC_GF 9
#define CWQ_GF_PVEC_EXP 10
#define CWQ_EXP_PVEC_GF 11

#define CWQ_EXP_TIME_GF_PSCA_DOF 12
#define CWQ_EXP_TIME_GF_PVEC_DOF 13
#define CWQ_EXP_PVEC_GF_PSCA_DOF 14
#define CWQ_EXP_PVEC_GF_PVEC_DOF 15
#define CWQ_FCT_TIME_GF_PSCA_DOF 16
#define CWQ_FCT_TIME_GF_PVEC_DOF 17
#define CWQ_FCT_PVEC_GF_PSCA_DOF 18
#define CWQ_FCT_PVEC_GF_PVEC_DOF 19

// WholeQuantity

struct WholeQuantity {
  int Type;

  union {
    double Constant;
    struct Function Function;
    struct {
      int TypeOperator, Index, NbrArguments;
      int TypeQuantity;
    } OperatorAndQuantity;
    struct {
      int Index, NbrArguments;
    } Expression;
    struct {
      List_T *WholeQuantity;
    } TimeDerivative;
    struct {
      List_T *WholeQuantity;
      int TimeStep;
    } AtAnteriorTimeStep;
    struct {
      List_T *WholeQuantity;
      double TimeInit;
      double TimeFinal;
    } MaxOverTime;
    struct {
      List_T *WholeQuantity;
      double TimeInit;
      double TimeFinal;
      int NbrFrequency;
      double Exponent_f;
      double Exponent_b;
    } FourierSteinmetz;
    struct {
      double *Value;
    } CurrentValue;
    struct {
      char *Name;
    } NamedValue;
    struct {
      int Index;
    } Argument;
    struct {
      List_T *WholeQuantity_True, *WholeQuantity_False;
    } Test;
    struct {
      int Index;
    } SaveValue;
    struct {
      int Index;
    } ShowValue;
    struct {
      int Index;
    } ValueSaved;
    struct {
      int TypeOperator;
      void (*Function)();
    } Operator; // binary or unary
    struct {
      List_T *WholeQuantity;
      int FunctionSpaceIndexForType, NbrHar;
    } Cast;
    struct {
      List_T *WholeQuantity;
    } ChangeCurrentPosition;
    struct {
      List_T *WholeQuantity;
      int InIndex, DofIndexInWholeQuantity;
    } Trace;
    struct {
      int DefineSystemIndex;
      int DofNumber;
    } DofValue;
    struct {
      List_T *WholeQuantity_L;
      int Index, NbrPoints;
    } MHTransform;
    struct {
      List_T *WholeQuantity_L;
      int Index, NbrPoints, FreqOffSet;
    } MHBilinear;
  } Case;
};

// WholeQuantity.Type
#define WQ_OPERATORANDQUANTITY 1
#define WQ_OPERATORANDQUANTITYEVAL 2
#define WQ_BINARYOPERATOR 3
#define WQ_UNARYOPERATOR 4
#define WQ_EXPRESSION 5
#define WQ_BUILTINFUNCTION 6
#define WQ_EXTERNBUILTINFUNCTION 7
#define WQ_CONSTANT 8
#define WQ_CURRENTVALUE 9
#define WQ_ARGUMENT 10
#define WQ_TIMEDERIVATIVE 11
#define WQ_CAST 12
#define WQ_TEST 13
#define WQ_SAVEVALUE 14
#define WQ_VALUESAVED 15
#define WQ_SOLIDANGLE 16
#define WQ_TRACE 17
#define WQ_ORDER 18
#define WQ_MHTRANSFORM 20
#define WQ_SHOWVALUE 21
#define WQ_MHBILINEAR 23
#define WQ_ATANTERIORTIMESTEP 25
#define WQ_CHANGECURRENTPOSITION 26
#define WQ_MAXOVERTIME 27
#define WQ_FOURIERSTEINMETZ 28
#define WQ_SAVENAMEDVALUE 29
#define WQ_NAMEDVALUESAVED 30

// TypeOperator
#define OP_PLUS 1
#define OP_MINUS 2
#define OP_TIME 3
#define OP_DIVIDE 4
#define OP_MODULO 5
#define OP_POWER 6
#define OP_CROSSPRODUCT 7
#define OP_LESS 8
#define OP_GREATER 9
#define OP_LESSOREQUAL 10
#define OP_GREATEROREQUAL 11
#define OP_EQUAL 12
#define OP_NOTEQUAL 13
#define OP_APPROXEQUAL 14
#define OP_AND 15
#define OP_OR 16
#define OP_NEG 17
#define OP_NOT 18

// OperatorAndQuantity.TypeQuantity

#define QUANTITY_SIMPLE 1
#define QUANTITY_DOF 2
#define QUANTITY_NODOF 3
#define QUANTITY_BF 4

// Resolution

struct Resolution {
  char *Name;
  bool Hidden;
  List_T *DefineSystem, *Operation;
};

struct DefineSystem {
  char *Name;
  int Type;
  List_T *FormulationIndex, *FrequencyValue;
  char *SolverDataFileName;

  char *MeshName, *AdaptName;
  List_T *OriginSystemIndex;
  char *DestinationSystemName;
  int DestinationSystemIndex;
};

// DefineSystem.Type
#define VAL_REAL 1
#define VAL_COMPLEX 2

struct Operation {
  int Type, DefineSystemIndex, Flag;

  union {
    struct {
      List_T *MatrixIndex_L;
    } GenerateOnly;
    struct {
      int DefineSystemIndex;
    } SolveAgainWithOther;
    struct {
      char *String;
    } SystemCommand;
    struct {
      char *String;
    } Error;
    struct {
      char *FileName, *RunTimeVar;
      int ViewTag, ExprIndex;
    } GmshRead;
    struct {
      char *FileName;
    } DeleteFile;
    struct {
      char *OldFileName, *NewFileName;
    } RenameFile;
    struct {
      char *DirName;
    } CreateDir;
    struct {
      char *FileName;
      char *TableName;
      int ExprIndex;
    } ReadTable;
    struct {
      int ExpressionIndex;
    } SetTime;
    struct {
      int ExpressionIndex;
    } Sleep;
    struct {
      int ExpressionIndex;
    } Update;
    struct {
      int GroupIndex, Type;
    } UpdateConstraint;
    struct {
      char *VariableName;
      int NormType;
    } GetNorm;
    struct {
      int CopyFromTimeStep;
    } CreateSolution;
    struct {
      int ExpressionIndex;
    } SetFrequency;
    struct {
      List_T *Frequency;
      int DefineSystemIndex[2];
    } FourierTransform;
    struct {
      int NumEigenvalues;
      double Shift_r, Shift_i;
      int FilterExpressionIndex;
      List_T *RationalCoefsNum, *RationalCoefsDen;
      List_T *ApplyResolventRealFreqs;
      int DefineOtherSystemIndex;
    } EigenSolve;
    struct {
      List_T *Expressions;
    } Evaluate;
    struct {
      int Iteration;
    } SelectCorrection;
    struct {
      double Alpha;
    } AddCorrection;
    struct {
      double Alpha;
    } MultiplySolution;
    struct {
      double Time0, TimeMax;
      int DTimeIndex, ThetaIndex;
      int Midpoint; // (TimeLoopMidpoint: the generalised midpoint rule)
      List_T *Operation;
    } TimeLoopTheta;
    struct {
      double Time0, TimeMax;
      int DTimeIndex, Order;
      List_T *Operation;
    } TimeLoopBDF;
    struct {
      double Time0, TimeMax, Beta, Gamma;
      int DTimeIndex;
      List_T *Operation;
    } TimeLoopNewmark;
    struct {
      double Time0, TimeMax;
      List_T *ButcherA, *ButcherB, *ButcherC;
      int DTimeIndex;
    } TimeLoopRungeKutta;
    struct {
      double Time0, TimeMax, DTimeInit, DTimeMin, DTimeMax;
      double LTEtarget, DTimeMaxScal, DTimeScal_NotConverged;
      char *Scheme;
      List_T *Breakpoints_L;
      List_T *TimeLoopAdaptiveSystems_L;
      List_T *TimeLoopAdaptivePOs_L;
      List_T *Operation, *OperationEnd;
    } TimeLoopAdaptive;
    struct {
      double Criterion;
      int NbrMaxIteration, RelaxationFactorIndex, Flag;
      List_T *IterativeLoopSystems_L;
      List_T *IterativeLoopPOs_L;
      List_T *Operation;
      // IterativeLoopAdvanced: the relative tolerance of the iterative linear
      // solvers (LinearSolverTolerance), fixed (1 value) or adaptive between a
      // maximum and a minimum (2 values), or none (0 values)
      int NbrLinearSolverTolerance;
      double LinearSolverTolerance[2];
      // IterativeLoopAdvanced: the smallest factor of the Newton increment of
      // the line search of SolveJac (LineSearch), or 0 (no line search)
      double LineSearch;
    } IterativeLoop;
    struct {
      double Criterion, DivisionCoefficient;
      int NbrMaxIteration, Flag;
      List_T *ChangeOfState;
      List_T *Operation, *OperationEnd;
    } IterativeTimeReduction;
    struct {
      char *OpMatMult;
      char *Type;
      double Tolerance;
      int MaxIter;
      int Restart;
      List_T *MyFieldTag;
      List_T *NeighborFieldTag;
      List_T *DeflationIndices;
      List_T *Operations_Ax, *Operations_Mx;
    } IterativeLinearSolver;
    struct {
      int ExpressionIndex;
      List_T *Operation_True, *Operation_False;
    } Test;
    struct {
      int ExpressionIndex;
      List_T *Operation;
    } While;
    struct {
      List_T *DofNumber, *TimeStep, *Expressions;
      char *FileOut, *FormatString;
    } Print;
    struct {
      int GroupIndex, ExpressionIndex;
      long long NumNode;
      int ExpressionIndex2;
    } ChangeOfCoordinates;
    struct {
      int CheckAll;
      List_T *Factor_L;
    } SolveJac_AdaptRelax;
    struct {
      int GroupIndex;
      bool SaveFixed;
    } SaveSolutionWithEntityNum;
    struct {
      int NbrFreq;
      char *ResFile;
    } SaveSolutionExtendedMH;
    struct {
      List_T *Time;
      char *ResFile;
    } SaveSolutionMHtoTime;
    struct {
      List_T *PostOperations;
    } PostOperation;
    struct {
      int GroupIndex;
    } Init_MovingBand2D;
    struct {
      int GroupIndex;
    } Mesh_MovingBand2D;
    struct {
      int GroupIndex;
      double Period;
      int NbrStep;
      List_T *Operation;
    } Generate_MH_Moving;
    struct {
      int GroupIndex;
      double Period;
      int NbrStep;
      List_T *Operation;
    } Generate_MH_Moving_S;
    struct {
      int GroupIndex;
      int NumListOfRHS;
    } Generate;
    struct {
      int GroupIndex;
      char *FileName;
      int ExprIndex;
    } SaveMesh;
    struct {
      char *Quantity, *Quantity2, *Quantity3;
      char *Name_MshFile;
      int GeoDataIndex;
      double Factor;
      int GroupIndex;
    } DeformMesh;
    struct {
      char *String;
    } SetSolverOptions;
    struct {
      int MatrixIndex, Role;
    } SetSolverMatrix;
    struct {
      List_T *ViewTags;
    } BroadcastFields;
    struct {
      int from;
      List_T *Names;
      List_T *id;
    } BroadcastVariables;
    struct {
      int to;
      List_T *Names;
      List_T *id;
    } GatherVariables;
    struct {
      int from;
      List_T *Names;
      List_T *id;
    } ScatterVariables;
    struct {
      int from;
      List_T *Names;
      List_T *id;
    } CheckVariables;
    struct {
      List_T *Names;
    } ClearVariables;
    struct {
      List_T *Names;
    } ClearVectors;
    struct {
      int useList;
      char *from, *to, *SendToServer;
    } Copy;
    struct {
      int alphaIndex, betaIndex;
      char *v1, *v2, *v3; // v3=alpha*v1+beta*v2
    } AddVector;
    struct {
      char *algorithm;
      char *currentPoint; // input and ouput
      List_T *currentPointLowerBounds, *currentPointUpperBounds;
      char *objective, *objectiveSensitivity; // input
      List_T *constraints, *constraintsSensitivity; // input
    } OptimizerInitialize;
    struct {
      char *residual;
    } OptimizerUpdate;
    struct {
      int order;
    } SetExtrapolationOrder;
  } Case;
};

struct ChangeOfState {
  int Type;
  int QuantityIndex, InIndex, FormulationIndex;
  double Criterion;
  double *ActiveList[2];
  int ExpressionIndex, ExpressionIndex2, FlagIndex;
};

struct TimeLoopAdaptiveSystem {
  int SystemIndex;
  double SystemLTEreltol;
  double SystemLTEabstol;
  int NormType;
  char *NormTypeString;
};

struct LoopErrorPostOperation {
  char *PostOperationName;
  int PostOperationIndex;
  double PostOperationReltol;
  double PostOperationAbstol;
  int NormType;
  char *NormTypeString;
  List_T *Save_Format_L, *Save_LastTimeStepOnly_L;
  List_T *Save_FileOut_L;
};

struct IterativeLoopSystem {
  int SystemIndex;
  double SystemILreltol;
  double SystemILabstol;
  int NormType;
  char *NormTypeString;
  int NormOf;
  char *NormOfString;
};

// Operation.Type
#define OPERATION_NONE 0

#define OPERATION_ADDCORRECTION 1
#define OPERATION_ADDOPPOSITEFULLSOLUTION 2
#define OPERATION_ADDMHMOVING 3
#define OPERATION_APPLY 4
#define OPERATION_BARRIER 5
#define OPERATION_BREAK 6
#define OPERATION_BROADCASTFIELDS 7
#define OPERATION_CHANGEOFCOORDINATES 8
#define OPERATION_CREATEDIR 10
#define OPERATION_DEFORMMESH 11
#define OPERATION_DELETEFILE 12
#define OPERATION_DOFSFREQUENCYSPECTRUM 13
#define OPERATION_EIGENSOLVE 14
#define OPERATION_EIGENSOLVEJAC 15
#define OPERATION_EVALUATE 16
#define OPERATION_FOURIERTRANSFORM 17
#define OPERATION_GENERATE 19
#define OPERATION_GENERATEJAC 20
#define OPERATION_GENERATEJAC_CUMULATIVE 21
#define OPERATION_GENERATEONLY 22
#define OPERATION_GENERATEONLYJAC 23
#define OPERATION_GENERATERHS 24
#define OPERATION_GENERATERHS_CUMULATIVE 25
#define OPERATION_GENERATESEPARATE 26
#define OPERATION_GENERATE_CUMULATIVE 27
#define OPERATION_GENERATE_MH_MOVING 28
#define OPERATION_GENERATE_MH_MOVING_S 29
#define OPERATION_GMSHCLEARALL 30
#define OPERATION_GMSHMERGE 31
#define OPERATION_GMSHOPEN 32
#define OPERATION_GMSHREAD 33
#define OPERATION_GMSHWRITE 34
#define OPERATION_INITCORRECTION 35
#define OPERATION_INITSOLUTION 36
#define OPERATION_INITSOLUTION1 37
#define OPERATION_INIT_MOVINGBAND2D 38
#define OPERATION_ITERATIVELINEARSOLVER 39
#define OPERATION_ITERATIVELOOP 40
#define OPERATION_ITERATIVELOOPADVANCED 41
#define OPERATION_ITERATIVETIMEREDUCTION 42
#define OPERATION_MESH_MOVINGBAND2D 44
#define OPERATION_MULTIPLYSOLUTION 45
#define OPERATION_POSTOPERATION 47
#define OPERATION_PRINT 48
#define OPERATION_READSOLUTION 50
#define OPERATION_SAVEMESH 51
#define OPERATION_SAVESOLUTION 52
#define OPERATION_SAVESOLUTIONEXTENDEDMH 53
#define OPERATION_SAVESOLUTIONMHTOTIME 54
#define OPERATION_SAVESOLUTIONS 55
#define OPERATION_SAVESOLUTION_WITH_ENTITY_NUM 56
#define OPERATION_SELECTCORRECTION 58
#define OPERATION_SETCOMMSELF 59
#define OPERATION_SETCOMMWORLD 60
#define OPERATION_SETCURRENTSYSTEM 61
#define OPERATION_SETFREQUENCY 62
#define OPERATION_SETSOLVEROPTIONS 63
#define OPERATION_SETRHSASSOLUTION 64
#define OPERATION_SETSOLUTIONASRHS 65
#define OPERATION_SETTIME 66
#define OPERATION_SOLVE 67
#define OPERATION_SOLVEAGAIN 68
#define OPERATION_SOLVEAGAINWITHOTHER 69
#define OPERATION_SOLVEJAC 70
#define OPERATION_SOLVEJACADAPTRELAX 71
#define OPERATION_SOLVEJACAGAIN 72
#define OPERATION_SOLVENL 73
#define OPERATION_SYSTEMCOMMAND 74
#define OPERATION_TEST 75
#define OPERATION_TIMELOOPADAPTIVE 76
#define OPERATION_TIMELOOPNEWMARK 77
#define OPERATION_TIMELOOPRUNGEKUTTA 78
#define OPERATION_TIMELOOPTHETA 79
#define OPERATION_TRANSFERSOLUTION 80
#define OPERATION_UPDATE 81
#define OPERATION_UPDATECONSTRAINT 82
#define OPERATION_GETRESIDUAL 84
#define OPERATION_RENAMEFILE 85
#define OPERATION_WHILE 86
#define OPERATION_SETTIMESTEP 87
#define OPERATION_ERROR 88
#define OPERATION_SLEEP 89
#define OPERATION_SWAPSOLUTIONANDRHS 90
#define OPERATION_SWAPSOLUTIONANDRESIDUAL 91
#define OPERATION_CREATESOLUTION 92
#define OPERATION_SETDTIME 93
#define OPERATION_REMOVELASTSOLUTION 94
#define OPERATION_COPYSOLUTION 95
#define OPERATION_COPYRHS 96
#define OPERATION_COPYRESIDUAL 97
#define OPERATION_COPYINCREMENT 98
#define OPERATION_COPYDOFS 99
#define OPERATION_GETNORMSOLUTION 100
#define OPERATION_GETNORMRHS 101
#define OPERATION_GETNORMRESIDUAL 102
#define OPERATION_GETNORMINCREMENT 103
#define OPERATION_BROADCASTVARIABLES 105
#define OPERATION_DEBUG 106
#define OPERATION_OPTIMIZER_INITIALIZE 107
#define OPERATION_OPTIMIZER_UPDATE 108
#define OPERATION_OPTIMIZER_FINALIZE 109
#define OPERATION_SETEXTRAPOLATIONORDER 110
#define OPERATION_SETINCREMENTASSOLUTION 111
#define OPERATION_ADDVECTOR 112
#define OPERATION_CLEARVARIABLES 113
#define OPERATION_CHECKVARIABLES 114
#define OPERATION_CLEARVECTORS 115
#define OPERATION_GATHERVARIABLES 116
#define OPERATION_SCATTERVARIABLES 117
#define OPERATION_EXIT 118
#define OPERATION_GENERATELISTOFRHS 119
#define OPERATION_READTABLE 120
#define OPERATION_SETSOLVERMATRIX 121
#define OPERATION_TIMELOOPBDF 122
#define OPERATION_SOLVELISTOFRHS 123

// The roles of the blocks of a system given by SetSolverMatrix
#define SOLVERMATRIX_GENEO 1 // right-hand side of the GenEO eigenproblems
#define SOLVERMATRIX_NEUMANN 2 // left-hand side (local Neumann matrices)

// ChangeOfState.Type
#define CHANGEOFSTATE_NOCHANGE 0
#define CHANGEOFSTATE_CHANGESIGN 1
#define CHANGEOFSTATE_CHANGELEVEL 2
#define CHANGEOFSTATE_CHANGEREFERENCE 3
#define CHANGEOFSTATE_CHANGEREFERENCE2 4

// TimeLoopAdaptiveSystem.NormType
#define LINFNORM 1
#define L1NORM 2
#define MEANL1NORM 3
#define L2NORM 4
#define MEANL2NORM 5

// IterativeLoopSystem.NormOf
#define SOLUTION 1
#define RESIDUAL 2
#define RECALCRESIDUAL 3

// PreResolutionInfo

struct PreResolutionInfo {
  int Index, Type;
};

// Type PreResolution

#define PR_CONSTRAINT 1
#define PR_GLOBALBASISFUNCTION 2

// PostProcessing

struct PostProcessing {
  char *Name;
  int FormulationIndex;
  List_T *OriginSystemIndex;
  char *NameOfSystem;
  List_T *PostQuantity;
};

struct PostQuantity {
  char *Name;
  List_T *PostQuantityTerm;
};

struct PostQuantityTerm {
  int Type, EvaluationType;

  int TypeTimeDerivative;
  List_T *WholeQuantity;
  int NbrQuantityIndex, *QuantityIndexTable;
  int *QuantityTraceGroupIndexTable;
  int InIndex, SubRegion, JacobianMethodIndex, IntegrationMethodIndex;
};

// PostQuantityTerm.Type
// LOCALQUANTITY
// GLOBALQUANTITY
// INTEGRALQUANTITY

// PostQuantityTerm.EvaluationType
#define LOCAL 1
#define INTEGRAL 2

// PostOperation

struct PostOperation {
  char *Name, *Comma;
  bool Hidden;
  int PostProcessingIndex, Format;
  List_T *PostSubOperation;
  double ResampleTimeStart, ResampleTimeStop, ResampleTimeStep;
  bool ResampleTime;
  List_T *TimeValue_L, *TimeImagValue_L;
  int LastTimeStepOnly, OverrideTimeStepValue, NoMesh, CatFile;
  int AppendTimeStepToFileName;
  bool SingleProcess;
};

struct PostSubOperation {
  // the quantity of a Print, and the group on which it is integrated (-1 for
  // a quantity that is not integrated over a support)
  int PostQuantityIndex, PostQuantitySupport;
  int Type, SubType;
  int Depth, Skin, Smoothing, Dimension, HarmonicToTime, CatFile;
  // the order of the elements on which the field is exported, as given by
  // the Order option (0 if not given, -1 for Auto), and the one that is used
  // for the current Print (0 for none, see Pos_SetExportOrder)
  int RequestedExportOrder, ExportOrder;
  // whether the field is exported on the elements of the mesh with the values
  // at the nodes of the Lagrange elements of that order and their shape
  // functions (an interpolation scheme), instead of on new elements with new
  // nodes
  int InterpolationScheme;
  char *Comma;
  int TimeToHarmonic;
  int FourierTransform;
  int Format, Sort, Iso, NoNewLine, NoTitle, DecomposeInSimplex;
  int NewCoordinates;
  char *NewCoordinatesFile;
  int ValueIndex;
  int ChangeOfCoordinates[3], LastTimeStepOnly, AppendTimeStepToFileName;
  // done by a single process; -1 while parsing if not given, for the value of
  // the post-operation
  int SingleProcess;
  int AppendExpressionToFileName;
  char *AppendStringToFileName, *AppendExpressionFormat;
  int OverrideTimeStepValue, NoMesh;
  char *StoreInVariable;
  int StoreInRegister, StoreMinInRegister, StoreMinXinRegister;
  int StoreMinYinRegister, StoreMinZinRegister, StoreMaxInRegister;
  int StoreMaxXinRegister, StoreMaxYinRegister, StoreMaxZinRegister;
  char *SendToServer, *Color, *Units;
  bool Visible, Closed;
  List_T *SendToServerList;
  int StoreInField, StoreInMeshBasedField;
  int Legend, FrozenTimeStepList;
  double LegendPosition[3];
  char *ValueName, *Label;
  char *FileOut;
  List_T *TimeStep_L, *Iso_L;
  List_T *TimeValue_L, *TimeImagValue_L;
  int TimeInterval_Flag;
  double TimeInterval[2];
  List_T *ChangeOfValues;
  int Gauss;
  union {
    struct {
      int RegionIndex;
    } OnRegion;
    struct {
      double x[4], y[4], z[4];
      int n[3];
    } OnGrid;
    struct {
      int ExpressionIndex[3];
      List_T *ParameterValue[3];
    } OnParamGrid;
    struct {
      double x[3], y[3], z[3];
    } OnSection;
    struct {
      int RegionIndex, ArgumentIndex;
      double x[2];
      int n;
    } WithArgument;
    struct {
      int ExtendedGroupIndex, GroupIndex;
    } Group;
    struct {
      char *String;
      char *String2;
      List_T *Expressions;
    } Expression;
  } Case;
};

struct PostOpSolutions {
  PostOperation *PostOperation_P;
  List_T *Solutions_L;
};

// PostOperation.Type
#define POP_NONE 0
#define POP_PRINT 1
#define POP_GROUP 2
#define POP_EXPRESSION 4
#define POP_MERGE 5
#define POP_DELETEFILE 6
#define POP_CREATEDIR 7

// PostOperation.SubType
#define PRINT_ONREGION 1
#define PRINT_ONELEMENTSOF 2
#define PRINT_ONSECTION_2D 4
#define PRINT_ONGRID 5
#define PRINT_ONGRID_0D 6
#define PRINT_ONGRID_1D 7
#define PRINT_ONGRID_2D 8
#define PRINT_ONGRID_3D 9
#define PRINT_ONGRID_PARAM 10
#define PRINT_WITHARGUMENT 11

// Unsuccessful search results
#define NO_ELEMENT -999
#define NO_REGION -999

// PostSubOperation.Format
#define FORMAT_SPACE_TABLE 1
#define FORMAT_TIME_TABLE 2
#define FORMAT_SIMPLE_SPACE_TABLE 3
#define FORMAT_FREQUENCY_TABLE 4
#define FORMAT_VALUE_ONLY 5
#define FORMAT_GMSH 10
#define FORMAT_GMSH_PARSED 11
#define FORMAT_GNUPLOT 15
#define FORMAT_REGION_TABLE 16
#define FORMAT_REGION_VALUE 17
#define FORMAT_FREQUENCY_REGION_VALUE 18
#define FORMAT_NXUNV 19
#define FORMAT_NODE_TABLE 20
#define FORMAT_LOOP_ERROR 21
#define FORMAT_GETDP 22
#define FORMAT_ELEMENT_TABLE 23
#define FORMAT_NODE_VTU 24
#define FORMAT_NODE_VTU_COMPONENT 25
#define FORMAT_ELEMENT_VTU 26

// PostSubOperation.Sort
#define SORT_BY_POSITION 1
#define SORT_BY_CONNECTIVITY 2

// PostSubOperation.Legend
#define LEGEND_NONE 0
#define LEGEND_TIME 1
#define LEGEND_FREQUENCY 2
#define LEGEND_EIGENVALUES 3

// Options

// What the user asked for on the command line. These are global variables,
// gathered in this single structure, Opt: they are set when the command line
// is read (Get_Options in MainKernel.cpp) and do not change afterwards; what
// the run derives from them and then modifies is in Run. They are reset at the
// end of each run.
struct Options {
  // --- Names

  // the generic name of the files of the run (-name; by default the name of
  // the .pro file without its extension) and its directory, with the final
  // separator
  std::string Name, Path;

  // --- What to do

  // the stages to perform (-pre, -cal, -pos; -solve is -pre and -cal)
  bool Pre = false, Cal = false, Pos = false;
  // the name of the resolution (-pre, -solve) and of the post-operations
  // (-pos)
  std::string Resolution;
  std::vector<std::string> PostOperations;
  // whether the processing resumes from the solutions of the .res files
  // (-restart)
  bool Restart = false;

  // --- Input

  // the mesh (-msh; by default the generic name with the extension .msh), the
  // factor by which its coordinates are multiplied (-msh_scaling) and the file
  // of the adaptation constraints (-adapt)
  std::string MshFile, AdaptFile;
  double MshScaling = 1.;
  // the files of solutions to read (-res; by default the generic name with
  // the extension .res)
  std::vector<std::string> ResFiles;
  // the Gmsh post-processing files to merge (-gmshread), and the tags given
  // to their views (-gmshtag)
  std::vector<std::string> GmshReadFiles;
  std::vector<int> GmshReadTags;

  // --- Discretization and solvers

  // the maximum interpolation order of the basis functions (-order; negative
  // if it is not restricted)
  double Order = -1.;
  // in parallel, whether each rank defines the Dofs of its mesh partition
  // only (the default) or all the Dofs (-all-dofs)
  bool LocalDofs = true;
  // whether Arpack is used as eigensolver instead of SLEPc, when both are
  // available (-arpack)
  bool Arpack = false;
  // whether nothing is kept from one point to the next for the integral
  // quantities: no table, no geometry of the source (-no-integral-cache)
  bool NoIntegralCache = false;
  // whether the network computations are cached to disk (-cache)
  bool NetworkCache = false;
  // whether the subdomains of the ranks are those of the mesh partitions, with
  // their boundaries (SubdomainBoundary groups) and their own matrices: with
  // any of the two options below
  bool MeshSubdomains = false;
  // whether the overlap of the mesh partitions (gmsh -part n -overlap k) is
  // read, to extend the partitions of the ranks to it (PETSc option
  // -getdp_mesh_overlap, see LinAlg_InitializeSolver); the subdomains are the
  // partitions otherwise, whatever the mesh file has
  bool MeshOverlap = false;
  // whether the system is solved by the substructured solver, on unknowns on
  // the interfaces of the partitions (PETSc option -getdp_substructured, see
  // LinAlg_PETSC_OSM.cpp)
  bool Substructured = false;

  // --- Output

  // whether the output files are binary (-bin)
  bool Binary = false;
  // whether each solution is saved in a separate .res file (-split)
  bool Split = false;
  // whether the .pre file and the .res file are not written (-no-pre-res): for
  // a run that does the pre-processing, the processing and the post-processing
  // at once, which reads neither of them
  bool NoPreRes = false;
  // whether the Gmsh output files are list-based instead of mesh-based
  // (-list-based)
  bool GmshListBased = false;
  // whether the edges and the facets of the mesh are saved in the .pre file

  // --- Embedding

  // set when GetDP is called as a library by a program that runs the ONELAB
  // server (the mobile and web apps); unlike the other options it is kept from
  // one run to the next
  bool CalledWithOnelabServer = false;
};

extern struct Options Opt;

// RunState

// The state of a run: the stage it has reached, the meshes, and what the
// operations of a resolution share with each other and with the assembly.
// These are global variables: they are gathered in this single structure, Run,
// so that each of them is declared and described in one place, and so that
// every use of shared state is visible in the code as "Run.". It is reset at
// the beginning and at the end of each run (Init_ProblemStructure).
//
// Run complements the two other shared structures: Opt, what the user asked
// for on the command line, which does not change during a run; and Current,
// the context in which expressions are evaluated (the system, the element,
// the point, and the values of the language like $Time).
struct RunState {
  // --- Stages and meshes

  // the stage of the run: the pre-processing (STATUS_PRE), which defines the
  // Dofs, the processing (STATUS_CAL), the post-processing (STATUS_POS) or the
  // update of the constraints during the processing (STATUS_CST); 0 before
  int Status = 0;
  // the meshes of the run (struct GeoData)
  List_T *GeoData_L = NULL;
  // whether the processing still has to resume from the solutions that were
  // read (Opt.Restart, until the time loop has caught up with them)
  bool Restart = false;
  // in parallel, whether each rank defines the Dofs of its mesh partition
  // only (Opt.LocalDofs, unless the problem needs all the Dofs on all the
  // ranks)
  bool LocalDofs = true;
  // in parallel with rank-local Dofs: whether the first rank gets the Dofs of
  // all the ranks at the end of the pre-processing (the problem has something
  // that needs them there; see WhatNeedsAllDofsOnFirstRank), whether the
  // post-processing is done by the first rank alone, with the Dofs of all the
  // ranks, and whether the Dofs of the system being pre-processed that are
  // computed by a previous resolution are unknowns of that resolution
  bool AllDofsOnFirstRank = true, PostOnRootOnly = false;
  bool SolveDofsAreUnknowns = false;
  // whether the treatment of the formulations of a system defines the
  // auxiliary unknowns of the subdomain of the rank (see
  // Treatment_SubdomainTerms and DofData.AuxiliaryDofs)
  bool DefineAuxiliaryDofs = false;
  // the maximum interpolation order of the basis functions (Opt.Order, or
  // the largest order of the adaptation file; negative if it is not
  // restricted)
  double MaxOrder = -1.;
  // the resolutions that must be pre-processed before the one that is asked
  // for, because its constraints are computed by them (struct
  // PreResolutionInfo)
  List_T *PreResolutionIndex_L = NULL;

  // --- Time stepping

  // the time scheme of the terms that are assembled (TIME_STATIC, TIME_THETA,
  // TIME_NEWMARK, TIME_GEAR)
  int TypeTime = 0;
  // the sub-step of IterativeTimeReduction
  int SubTimeStep = 0;
  // the order and the coefficients of the predictor and of the corrector of
  // TimeLoopAdaptive
  int PredOrder = 0, CorrOrder = 0;
  double aPredCoeff[7] = {0.}, aCorrCoeff[6] = {0.}, bCorrCoeff = 0.;
  double PredErrorConst = 0., CorrErrorConst = 0.;
  // set while the operations of a TimeLoopAdaptive are performed
  bool InTimeLoopAdaptive = false;
  // set by TimeLoopRungeKutta: the solutions of all the time steps are kept
  // (see Free_UnusedSolutions)
  bool KeepSolutions = false;
  // set by IterativeTimeReduction for the next step of TimeLoopTheta: 1 if
  // Theta is fixed, 2 if the time step is fixed as well
  int NextThetaFixed = 0;
  // the order of the polynomial extrapolation of the previous solutions that
  // gives the initial guess of a new time step (SetExtrapolationOrder; 0 for
  // the previous solution)
  int ExtrapolationOrder = 0;

  // --- Loops

  // set by the operation Break: the innermost loop that is running
  // (TimeLoopTheta, IterativeLoop, While, ...) stops and resets it
  int Break = 0;
  // the Flag given to IterativeLoop (experimental: a non-zero value selects
  // another way of accepting the iterates in SolveJac)
  int IterativeLoopFlag = 0;
  // whether the last IterativeLoop, IterativeLoopAdvanced or SolveNL has
  // converged; read by TimeLoopAdaptive to accept or reject a time step
  int IterativeLoopConverged = 1;
  // set while the operations of an IterativeLoopAdvanced are performed:
  // SolveJac then leaves the measure of the error to the loop
  int IterativeLoopAdvanced = 0;
  // the LinearSolverTolerance of the running IterativeLoopAdvanced (see
  // struct Operation), and the number of the loops started so far (each solve
  // of a new loop starts again from the maximum tolerance)
  int NbrLinearSolverTolerance = 0;
  double LinearSolverTolerance[2] = {0., 0.};
  int LinearSolverToleranceLoop = 0;
  // the LineSearch of the running IterativeLoopAdvanced (0 if none), and the
  // number of the loops with a line search started so far (the line search of
  // SolveJac only goes back to the increment of the previous iteration of the
  // same loop)
  double LineSearch = 0.;
  int LineSearchLoop = 0;
  // set by SolveJac when the line search finds no decrease of the residual
  // down to the smallest factor: the loop then stops, as not converged
  int LineSearchFailed = 0;
  // the solutions of the post-operations that measure the error of
  // TimeLoopAdaptive and IterativeLoopAdvanced (struct PostOpSolutions), and
  // the index of the one that is being computed (-1 if none)
  List_T *PostOpData_L = NULL;
  int PostOpDataIndex = 0;

  // --- Generation of the systems

  // whether the terms are assembled in the matrix and the right-hand side of
  // the system (ASSEMBLY_AGGREGATE) or in separate matrices and vectors, one
  // per time derivative (ASSEMBLY_SEPARATE)
  int TypeAssembly = 0;
  // in parallel, whether all the entries are added to the matrices and the
  // vectors, whoever owns their row (in the element loop, where each element
  // is assembled by a single rank), or only those of the rows owned by the rank
  bool AddAllRows = false;
  // the group to which the current Generate is restricted (the elements of
  // the other regions are skipped by the assembly), or NULL
  struct Group *GenerateGroup = NULL;
  // a group whose elements are skipped by the assembly, or NULL: the moving
  // band of a multi-harmonic system that is generated again (see
  // ReGenerate_System)
  struct Group *ExcludeGroup = NULL;
  // set while SolveJacAdaptRelax generates the system again for its residual
  // only: the JacNL terms, which only go in the Jacobian matrix, which does not
  // change, are then skipped
  int OnlyRHS = 0;
  // the past time step whose terms the assembly is adding to the right-hand
  // side of the theta or Newmark scheme (see Assemble_PastSteps): 1 for the
  // previous time step, 2 for the one before, 0 when the current time step is
  // assembled; and the weights of its terms without time derivative and of
  // its Dt terms
  int PastStep = 0;
  double PastStepWeight = 0., PastStepDtWeight = 0.;
  // incremented when a solution is created and when a time loop starts: the
  // vectors of the past time steps that the systems keep are then assembled
  // again
  int PastStepsEpoch = 0;
  // set by TimeLoopMidpoint: the theta scheme is the generalised midpoint
  // rule; and set while the terms of its current time step are assembled
  // (AtMidpoint, with the time of the step in StepTime): the quantities and
  // the time are then those of the point of the scheme (see MidpointRule)
  int Midpoint = 0, AtMidpoint = 0;
  double StepTime = 0.;
  // the solutions of the past time steps in the right-hand side of the terms
  // of the blocks of GenerateOnly, which is kept from one generation to the
  // next: 1 while they are left out (the terms of the blocks are assembled in
  // their matrices), 2 while they are assembled alone, at each time step, in
  // the vector of the past time steps (see Assemble_PastSteps)
  int BlockPastSolutions = 0;
  // the terms of the blocks of GenerateOnly at the past time steps (see
  // Assemble_PastSteps): SkipKeptBlocks leaves them out, for the cumulative
  // generations, and KeptBlocksOnly leaves out the other terms, in an element
  // that is not in the group of GenerateGroup
  int SkipKeptBlocks = 0;
  int KeptBlocksOnly = 0;
  // set while the rows of the equations with a time derivative are marked,
  // before the terms of a time step are assembled (see Assemble_PastSteps)
  int MarkDtRows = 0;
  // the maximum order of TimeLoopBDF (0 outside it): the coefficients of the
  // backward differentiation formula (aCorrCoeff, bCorrCoeff, CorrOrder) are
  // then those of the solutions of the system that is generated (see
  // Cal_BDFCoefficients)
  int BDF = 0;

  // --- Files

  // the time step for which the header of the .res file was last written
  // (-1 if it was never written)
  int ResHeaderStep = -1;
  // with -split: whether the header of the file of SaveSolutions, which holds
  // all the time steps, was written
  bool ResHeaderAll = false;

  // --- Multi-harmonic moving band

  // 1 while GenerateMHMoving and GenerateMHMovingSeparate assemble the terms
  // of the moving band (in A_MH_moving and b_MH_moving)
  int MHMovingAssemblyType = 0;
  // the matrix that couples the harmonics for the current position of the
  // moving band
  double **MHMovingMatrix = NULL;
};

extern struct RunState Run;

// CurrentData

// The context in which the expressions are evaluated: the system, the element
// and the point, and the values that the language gives access to ($Time, $X,
// ...). These are global variables, gathered in this single structure,
// Current: the functions that evaluate a term, a quantity or a function read
// it, and those that loop on the systems, the elements and the points set it.
// It is reset at the beginning and at the end of each run
// (Init_ProblemStructure). See also Opt (the options of the command line) and
// Run (the state of the run).
struct CurrentData {
  // --- The system

  // the systems of the resolution and their number
  struct DofData *DofData_P0 = NULL;
  int NbrSystem = 0;
  // the system of the operation, the formulation or the quantity that is
  // treated: its definition, its Dofs and its mesh
  struct DefineSystem *DefineSystem_P = NULL;
  struct DofData *DofData = NULL;
  struct GeoData *GeoData = NULL;
  // its number of harmonics (1, or 2 for a complex-valued system)
  int NbrHar = 0;

  // --- The element

  // the element in which the expressions are evaluated, and the source
  // element of an integral quantity (NULL if none)
  struct Element *Element = NULL;
  struct Element *ElementSource = NULL;
  // the region of the element, and a second region for the functions defined
  // on pairs of regions and for the global quantities (-1 if none)
  int Region = 0, SubRegion = 0;
  // the index of the groups on which the term and the integral quantity that
  // are treated are integrated
  int IntegrationSupportIndex = 0, SourceIntegrationSupportIndex = 0;
  // the entity (node, edge, facet, region) whose constraint or value is
  // computed, and its index in the element
  long long NumEntity = 0; // (the number of an entity of the mesh)
  int NumEntityInElement = 0;
  // the quantity whose basis functions are the arguments of a function of
  // the Dof (for NumEntity)
  struct QuantityStorage *QuantityStorageDof = NULL;
  // Set while a Galerkin term is evaluated by the functions that ask for only
  // a part of its elementary matrix to be assembled: 1 for its diagonal
  // (VirtualWork[], NodeForceDensity[], Felec[], AssDiag[1]), 2 for ones on
  // the diagonal (AssDiag[]); 0 otherwise (see Cal_GalerkinTermOfFemEquation)
  int flagAssDiag = 0;

  // --- The values of the language (all the values below must be double)

  // the point: its coordinates ($X, $Y, $Z) and its coordinates in the
  // reference element
  double x = 0., y = 0., z = 0.;
  double u = 0., v = 0., w = 0.;
  // the source point of an integral quantity ($XS, $YS, $ZS), and its
  // coordinates in the reference source element
  double xs = 0., ys = 0., zs = 0.;
  double us = 0., vs = 0., ws = 0.;
  // the parameters of a Print OnGrid ($A, $B, $C) and the point of the grid
  // ($XP, $YP, $ZP)
  double a = 0., b = 0., c = 0.;
  double xp = 0., yp = 0., zp = 0.;
  // the reference coordinates of the point in the element of the trace of a
  // quantity
  double ut = 0., vt = 0., wt = 0.;
  // the value that is being printed ($Val0, ..., $Val8)
  double Val[NBR_MAX_HARMONIC * MAX_DIM] = {0.};
  // the index of the integration point ($QuadraturePointIndex)
  double QuadraturePointIndex = 0.;

  // the time ($Time), the index of the time step ($TimeStep) and its length
  // ($DTime)
  double Time = 0., TimeStep = 0., DTime = 0.;
  // the eigenvalue of the current eigenvector ($EigenvalueReal,
  // $EigenvalueImag)
  double EigenvalueReal = 0., EigenvalueImag = 0.;
  // the parameters of TimeLoopTheta ($Theta) and TimeLoopNewmark
  double Theta = 0., Beta = 0., Gamma = 0.;
  // the index of the breakpoint that TimeLoopAdaptive has reached
  // ($Breakpoint; -1 if none)
  double Breakpoint = 0.;

  // IterativeLoop: the index of the iteration ($Iteration), the relative
  // difference between two iterates, the relaxation factor, the residual
  // ($Residual), and what SolveJacAdaptRelax reports
  double Iteration = 0., RelativeDifference = 0., RelativeDifferenceOld = 0.;
  double RelaxationFactor = 0., Residual = 0., ResidualN = 0.;
  double Residual_Iter1 = 1.; // (never set: $Residual_Iter1 is always 1)
  double RelaxFac = 0., NbrTestedFac = 0., SolveJacAdaptFailed = 0.;
  // whether the last nonlinear loop that ended (IterativeLoop,
  // IterativeLoopAdvanced or SolveNL) has converged ($NonlinearConverged: 1 or
  // 0; 0 before any)
  double NonlinearConverged = 0.;

  // the iterative linear solvers ($KSPIterations, ...)
  double KSPIterations = 0., KSPIteration = 0., KSPResidual = 0.;
  double KSPSystemSize = 0., KSPConvergedReason = 0.;
};

extern struct CurrentData Current;

// The generalised midpoint rule (TimeLoopMidpoint) evaluates the terms of a
// time step at the point of the scheme: while they are assembled (MidpointRule)
// the time is t_n - (1 - theta) dt and the values of the Dofs are theta x_n +
// (1 - theta) x_n-1 (see Dof_GetDofValue). The evaluations that are those of
// a time step itself (the terms that the scheme does not weight, the values at
// the previous time steps, the time derivatives) are done with AtTimeStep.
struct MidpointRule {
  bool on = false;
  double time = Current.Time;
  MidpointRule(int Flag_Separate)
  {
    if(Flag_Separate || Current.NbrHar != 1 || Run.TypeTime != TIME_THETA ||
       !Run.Midpoint || Current.Theta == 1.)
      return;
    on = true;
    Run.AtMidpoint = 1;
    Run.StepTime = time;
    Current.Time = time - (1. - Current.Theta) * Current.DTime;
  }
  ~MidpointRule()
  {
    if(!on) return;
    Run.AtMidpoint = 0;
    Current.Time = time;
  }
};

struct AtTimeStep {
  bool on;
  double time = 0.;
  AtTimeStep(bool atStep = true) : on(atStep && Run.AtMidpoint)
  {
    if(!on) return;
    time = Current.Time;
    Current.Time = Run.StepTime;
    Run.AtMidpoint = 0;
  }
  ~AtTimeStep()
  {
    if(!on) return;
    Current.Time = time;
    Run.AtMidpoint = 1;
  }
};

// Element

// (the number of nodes of a hexahedron of order 4)
#define NBR_MAX_NODES_IN_ELEMENT 125
#define NBR_MAX_ENTITIES_IN_ELEMENT 60
#define NBR_MAX_SUBENTITIES_IN_ELEMENT 5

// FIXME: this should be made dynamic (with std::vector in Element) ; setting a
// static too large can easily lead to stack overflows
#if defined(HAVE_SMALL_STACK)
#define NBR_MAX_GROUPS_IN_ELEMENT 30
#else
#define NBR_MAX_GROUPS_IN_ELEMENT 200
#endif

struct IntxList {
  int Int;
  List_T *List;
};

struct Matrix3x3 {
  double c11, c12, c13;
  double c21, c22, c23;
  double c31, c32, c33;
};
typedef struct Matrix3x3 MATRIX3x3;

struct Element {
  struct Geo_Element *GeoElement;

  long long Num;
  int Type, Region;

  struct Element *ElementSource, *ElementTrace;

  std::vector<Element *> ElementTraceCandidates;

  // The data below are computed when they are first needed for the element,
  // and the ...For members give the number of the element they were computed
  // for (they are reset to -1 by Get_InitDofOfElement)
  long long NodesCoordinatesFor;
  double x[NBR_MAX_NODES_IN_ELEMENT];
  double y[NBR_MAX_NODES_IN_ELEMENT];
  double z[NBR_MAX_NODES_IN_ELEMENT];

  long long SolidAngleFor;
  double angle[NBR_MAX_NODES_IN_ELEMENT];

  long long SortedNodesByFacetFor;
  struct TwoNum SortedNodesByFacet[6][NBR_MAX_SUBENTITIES_IN_ELEMENT];

  double n[NBR_MAX_NODES_IN_ELEMENT];
  double dndu[NBR_MAX_NODES_IN_ELEMENT][3];

  struct JacobianCase *JacobianCase;
  MATRIX3x3 Jac;
  double DetJac;
  MATRIX3x3 InvJac;

  long long GroupsOfEntitiesFor;
  int NbrGroupsOfEntities;
  // (the numbers of regions, or of nodes for GroupsOfEdgesOnNodesOf)
  long long NumGroupsOfEntities[NBR_MAX_GROUPS_IN_ELEMENT];
  int NbrEntitiesInGroups[NBR_MAX_GROUPS_IN_ELEMENT];
  int NumEntitiesInGroups[NBR_MAX_GROUPS_IN_ELEMENT]
                         [NBR_MAX_ENTITIES_IN_ELEMENT];
  // signed multiplicity of each entity in NumEntitiesInGroups: an entity may be
  // listed several times by the group generator (cohomology cuts encode the
  // cochain coefficient as duplicated Line elements), and it is accumulated
  // here rather than taking one array slot per occurrence
  int CoefEntitiesInGroups[NBR_MAX_GROUPS_IN_ELEMENT]
                          [NBR_MAX_ENTITIES_IN_ELEMENT];
  int NumSubFunction[2][NBR_MAX_GROUPS_IN_ELEMENT];

  struct GlobalBasisFunction *GlobalBasisFunction[NBR_MAX_GROUPS_IN_ELEMENT];
};

// Element.Type
#define POINT_ELEMENT (1 << 0) // POINT is used in the Windows API

#define LINE (1 << 1)
#define TRIANGLE (1 << 2)
#define QUADRANGLE (1 << 3)
#define TETRAHEDRON (1 << 4)
#define HEXAHEDRON (1 << 5)
#define PRISM (1 << 6)
#define PYRAMID (1 << 7)

#define LINE_2 (1 << 8)
#define TRIANGLE_2 (1 << 9)
#define QUADRANGLE_2 (1 << 10)
#define TETRAHEDRON_2 (1 << 11)
#define HEXAHEDRON_2 (1 << 12)
#define PRISM_2 (1 << 13)
#define PYRAMID_2 (1 << 14)

#define QUADRANGLE_2_8N (1 << 15)
#define HEXAHEDRON_2_20N (1 << 16)
#define PRISM_2_15N (1 << 17)
#define PYRAMID_2_13N (1 << 18)

#define LINE_3 (1 << 19)
#define TRIANGLE_3 (1 << 20)
#define QUADRANGLE_3 (1 << 21)
#define TETRAHEDRON_3 (1 << 22)
#define HEXAHEDRON_3 (1 << 23)
#define PRISM_3 (1 << 24)
#define PYRAMID_3 (1 << 25)

#define LINE_4 (1 << 26)
#define TRIANGLE_4 (1 << 27)
#define QUADRANGLE_4 (1 << 28)
#define TETRAHEDRON_4 (1 << 29)
#define HEXAHEDRON_4 (1 << 30)
#define PRISM_4 (1 << 31)

// The numbers of the nodes, edges, facets and elements of the mesh are in 64
// bits: a mesh can have more than 2^31 of them when each rank only reads its
// part of it. They are signed: the sign of the number of an edge or a facet
// of an element is its orientation in the element.
struct Geo_Node {
  long long Num;
  double x, y, z;
};

struct Geo_Element {
  long long Num;
  int Type, Region, ElementaryRegion, Partition;
  int NbrNodes;
  long long *NumNodes;
  int NbrEdges;
  long long *NumEdges;
  int NbrFacets;
  long long *NumFacets;
};

struct Entity2XEntity1 {
  long long Num;
  int NbrEntities;
  long long *NumEntities;
};

// (Index is the number of an element)
struct EntityInTree {
  long long Num, Index;
};

// Interface Functions

int fcmp_Integer(const void *a, const void *b);
int fcmp_Integer2(const void *a, const void *b);
int fcmp_Constant(const void *a, const void *b);
int fcmp_Expression_Name(const void *a, const void *b);
int fcmp_Group_Name(const void *a, const void *b);
int fcmp_Constraint_Name(const void *a, const void *b);
int fcmp_JacobianMethod_Name(const void *a, const void *b);
int fcmp_IntegrationMethod_Name(const void *a, const void *b);
int fcmp_BasisFunction_Name(const void *a, const void *b);
int fcmp_FunctionSpace_Name(const void *a, const void *b);
int fcmp_BasisFunction_NameOfCoef(const void *a, const void *b);
int fcmp_SubSpace_Name(const void *a, const void *b);
int fcmp_GlobalQuantity_Name(const void *a, const void *b);
int fcmp_Formulation_Name(const void *a, const void *b);
int fcmp_DefineQuantity_Name(const void *a, const void *b);
int fcmp_DefineSystem_Name(const void *a, const void *b);
int fcmp_Resolution_Name(const void *a, const void *b);
int fcmp_PostProcessing_Name(const void *a, const void *b);
int fcmp_PostQuantity_Name(const void *a, const void *b);
int fcmp_PostOperation_Name(const void *a, const void *b);

void Init_ProblemStructure();
void Read_ProblemPreamble();
void Read_ProblemStructure(const char *fileName);
void Finalize_ProblemStructure();
void Print_ProblemStructure();
int Print_Object(int ichoice);
void Free_ProblemStructure();

std::string Fix_RelativePath(const char *fileName, const char *reference = 0);
std::string Fix_RelativePathOfFormat(const char *format,
                                     const char *reference = 0);
std::string Escape_Percent(const std::string &s);
std::string Format_FileName(const char *format, double value);

void Print_ListResolution(int choice, int flag_lres, std::string &name);
void Print_ListPostOperation(int choice, int flag_lpos,
                             std::vector<std::string> &names);

#endif
