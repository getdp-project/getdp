// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#include <math.h>
#include <algorithm>
#include <deque>
#include <map>
#include <set>
#include <vector>
#include "ProData.h"
#include "ProDefine.h"
#include "GeoData.h"
#include "DofData.h"
#include "F.h"
#include "GF.h"
#include "Cal_Quantity.h"
#include "Cal_Value.h"
#include "Cal_IntegralQuantity.h"
#include "Get_Geometry.h"
#include "Get_DofOfElement.h"
#include "Get_ElementSource.h"
#include "Message.h"

// The integral of an expression that contains a kernel, a function of the
// point of the field and of the point of the source only (e.g. BiotSavart[] or
// GradLaplace[]), whose other parts only depend on the point of the source
// (e.g. a given current density, the local quantities of a solution, or, in an
// integral quantity with Dof, the field of the Dof with the solution), e.g.
// [ e /\ BiotSavart[]{3} ] or [ mu[] * Cross[GradLaplace[]{3}, e] ]: the
// values of these parts at the integration points of the source are the same
// for all the points of the field. They are computed once, in a table, and the
// integral at a point of the field is a sum over the table, where only the
// kernel and the operators and functions that apply to it are evaluated, with
// their own functions (as in the expression).
//
// Three safeguards make sure that the table gives the integral of the
// expression: the parts in the table may only contain what is known not to
// depend on the point of the field (constants, operators, local quantities,
// the coordinates of the source, $Time and a list of mathematical functions,
// and user functions of these), and the kernel may only be under operators
// and functions of that list: anything else is computed in the general way;
// the parts are evaluated with the coordinates of the point of the field set
// to NaN (a non-finite value rejects the table); and the integral at the first
// point is computed in both ways, which must agree (to the rounding errors of
// the sums) for the table to be used at the other points.
//
// There is a table for each mesh, time, time step and solution (the time steps
// can be printed one after the other at each point), in an operation. It is
// made at the second point: it would cost more than it saves for a single one.

namespace {
  typedef void (*UnaryOperator)(struct Value *);
  typedef void (*BinaryOperator)(struct Value *, struct Value *,
                                 struct Value *);
  typedef void (*BuiltInFunction)(struct Function *, struct Value *,
                                  struct Value *);

  // The expressions that can be computed from a table

  // the functions whose value only depends on their arguments (and on the
  // point of the source, the time or the number of harmonics)
  const std::set<void (*)()> &SourceOnlyFunctions()
  {
    static const std::set<void (*)()> Functions = {
      (void (*)())F_Exp,          (void (*)())F_Log,
      (void (*)())F_Log10,        (void (*)())F_Sqrt,
      (void (*)())F_Sin,          (void (*)())F_Asin,
      (void (*)())F_Cos,          (void (*)())F_Acos,
      (void (*)())F_Tan,          (void (*)())F_Atan,
      (void (*)())F_Sinh,         (void (*)())F_Cosh,
      (void (*)())F_Tanh,         (void (*)())F_Atanh,
      (void (*)())F_Fabs,         (void (*)())F_Abs,
      (void (*)())F_Floor,        (void (*)())F_Ceil,
      (void (*)())F_Atan2,        (void (*)())F_Fmod,
      (void (*)())F_Sign,         (void (*)())F_Min,
      (void (*)())F_Max,          (void (*)())F_Hypot,
      (void (*)())F_Norm,         (void (*)())F_SquNorm,
      (void (*)())F_Unit,         (void (*)())F_Cos_wt_p,
      (void (*)())F_Sin_wt_p,     (void (*)())F_Complex,
      (void (*)())F_Re,           (void (*)())F_Im,
      (void (*)())F_Vector,       (void (*)())F_Comp,
      (void (*)())F_CompX,        (void (*)())F_CompY,
      (void (*)())F_CompZ,        (void (*)())F_UnitVectorX,
      (void (*)())F_UnitVectorY,  (void (*)())F_UnitVectorZ,
      (void (*)())F_CoordXS,      (void (*)())F_CoordYS,
      (void (*)())F_CoordZS,      (void (*)())F_CoordXYZS,
      (void (*)())F_NormalSource, (void (*)())F_TangentSource};
    return Functions;
  }

  // the kernels that only depend on the points of the field and of the source
  // (Current.x, y, z and xs, ys, zs), on their parameters and on the number
  // of harmonics
  bool IsPointKernel(struct WholeQuantity *WQ_P)
  {
    static const std::set<void (*)()> Kernels = {
      (void (*)())F_BiotSavart, (void (*)())GF_Laplace,
      (void (*)())GF_GradLaplace, (void (*)())GF_Helmholtz,
      (void (*)())GF_GradHelmholtz};
    return WQ_P->Type == WQ_BUILTINFUNCTION &&
           WQ_P->Case.Function.NbrArguments == 0 &&
           Kernels.count(WQ_P->Case.Function.Fct);
  }

  bool IsSourceOnly(List_T *WholeQuantity_L, int First, int Last);

  bool IsSourceOnly(struct Expression *Expression_P)
  {
    switch(Expression_P->Type) {
    case CONSTANT: return true;
    case WHOLEQUANTITY:
      return IsSourceOnly(Expression_P->Case.WholeQuantity, 0,
                          List_Nbr(Expression_P->Case.WholeQuantity));
    case PIECEWISEFUNCTION: {
      // (evaluated in the region of the source)
      auto &Piecewise = Expression_P->Case.PieceWiseFunction;
      if(Piecewise.ExpressionIndex_Default >= 0 &&
         !IsSourceOnly((struct Expression *)List_Pointer(
           Problem_S.Expression, Piecewise.ExpressionIndex_Default)))
        return false;
      for(int i = 0; i < List_Nbr(Piecewise.ExpressionPerRegion); i++) {
        struct ExpressionPerRegion *PerRegion_P =
          (struct ExpressionPerRegion *)List_Pointer(
            Piecewise.ExpressionPerRegion, i);
        if(!IsSourceOnly((struct Expression *)List_Pointer(
             Problem_S.Expression, PerRegion_P->ExpressionIndex)))
          return false;
      }
      return true;
    }
    default: return false;
    }
  }

  // whether the items First to Last - 1 of an expression (in postfix order)
  // are an expression by themselves that only depends on the point of the
  // source
  bool IsSourceOnly(List_T *WholeQuantity_L, int First, int Last)
  {
    int Depth = 0; // (the number of values on the stack)
    for(int i = First; i < Last; i++) {
      struct WholeQuantity *WQ_P =
        (struct WholeQuantity *)List_Pointer(WholeQuantity_L, i);
      int NbrArguments = 0;
      switch(WQ_P->Type) {
      case WQ_CONSTANT:
      case WQ_ARGUMENT: break;
      case WQ_OPERATORANDQUANTITY:
        if(WQ_P->Case.OperatorAndQuantity.TypeQuantity != QUANTITY_SIMPLE)
          return false;
        break;
      case WQ_CURRENTVALUE: {
        const double *Value = WQ_P->Case.CurrentValue.Value;
        if(Value != &Current.Time && Value != &Current.xs &&
           Value != &Current.ys && Value != &Current.zs)
          return false;
      } break;
      case WQ_UNARYOPERATOR: NbrArguments = 1; break;
      case WQ_BINARYOPERATOR: NbrArguments = 2; break;
      case WQ_BUILTINFUNCTION:
        if(!SourceOnlyFunctions().count(WQ_P->Case.Function.Fct)) return false;
        NbrArguments = WQ_P->Case.Function.NbrArguments;
        break;
      case WQ_EXPRESSION:
        if(!IsSourceOnly((struct Expression *)List_Pointer(
             Problem_S.Expression, WQ_P->Case.Expression.Index)))
          return false;
        NbrArguments = WQ_P->Case.Expression.NbrArguments;
        break;
      default: return false;
      }
      if(NbrArguments < 0 || Depth < NbrArguments) return false;
      Depth += 1 - NbrArguments;
    }
    return Depth == 1;
  }

  // a step of the evaluation of the expression at a pair of points (in postfix
  // order): a value is pushed on the stack (a part from the table, or the
  // kernel), or an operator or a function is applied to the last ones
  enum StepType { PART, KERNEL, UNARY_OPERATOR, BINARY_OPERATOR, FUNCTION };
  struct Step {
    StepType Type;
    int Part = -1;
    void (*Operator)() = nullptr;
    struct Function *Function = nullptr; // (of the kernel, or the function)
    Step(StepType type) : Type(type) {}
  };

  // The expression of an integral quantity, as the steps of its evaluation and
  // the parts that only depend on the source, each one as an expression
  class SourceExpression {
  private:
    List_T *_items; // (the expression, where the Dof is its field)
    bool _valid;

    // the items First to Last - 1 of the expression as a part
    Step _part(int First, int Last)
    {
      if(!IsSourceOnly(_items, First, Last)) _valid = false;
      List_T *L = List_Create(Last - First, 1, sizeof(struct WholeQuantity));
      for(int i = First; i < Last; i++) List_Add(L, List_Pointer(_items, i));
      Step s(PART);
      s.Part = (int)Parts.size();
      Parts.push_back(L);
      return s;
    }
    // the step of an operator or a function applied to the kernel
    Step _apply(struct WholeQuantity *WQ_P)
    {
      Step s(FUNCTION);
      if(WQ_P->Type == WQ_UNARYOPERATOR || WQ_P->Type == WQ_BINARYOPERATOR) {
        s.Type = (WQ_P->Type == WQ_UNARYOPERATOR) ? UNARY_OPERATOR :
                                                    BINARY_OPERATOR;
        s.Operator = WQ_P->Case.Operator.Function;
      }
      else if(WQ_P->Type == WQ_BUILTINFUNCTION &&
              SourceOnlyFunctions().count(WQ_P->Case.Function.Fct))
        s.Function = &WQ_P->Case.Function;
      else
        _valid = false;
      return s;
    }
    bool _analyze(List_T *WholeQuantity_L);

  public:
    std::vector<Step> Steps;
    std::vector<List_T *> Parts;

    SourceExpression(List_T *WholeQuantity_L)
    {
      _items = List_Create(List_Nbr(WholeQuantity_L) + 1, 1,
                           sizeof(struct WholeQuantity));
      _valid = true;
      _valid = _analyze(WholeQuantity_L) && _valid;
    }
    ~SourceExpression()
    {
      for(auto L : Parts) List_Delete(L);
      List_Delete(_items);
    }
    SourceExpression(const SourceExpression &) = delete;
    SourceExpression &operator=(const SourceExpression &) = delete;
    // whether it has a single kernel, and otherwise only what is known not to
    // depend on the point of the field
    bool valid() const { return _valid; }
  };

  bool SourceExpression::_analyze(List_T *WholeQuantity_L)
  {
    // the values on the stack: their first item, and whether they contain the
    // kernel
    struct Operand {
      int First;
      bool Kernel;
    };
    std::vector<Operand> Stack;

    for(int i = 0; i < List_Nbr(WholeQuantity_L); i++) {
      struct WholeQuantity *WQ_P =
        (struct WholeQuantity *)List_Pointer(WholeQuantity_L, i);
      // (the integral of the functions of the Dof times their values is that
      // of the field)
      struct WholeQuantity Item = *WQ_P;
      if(Item.Type == WQ_OPERATORANDQUANTITY &&
         Item.Case.OperatorAndQuantity.TypeQuantity == QUANTITY_DOF)
        Item.Case.OperatorAndQuantity.TypeQuantity = QUANTITY_SIMPLE;
      List_Add(_items, &Item);

      if(IsPointKernel(WQ_P)) {
        if(!Steps.empty()) return false; // (more than one)
        Steps.push_back(Step(KERNEL));
        Steps.back().Function = &WQ_P->Case.Function;
        Stack.push_back({i, true});
        continue;
      }

      int n = 0; // (the number of arguments)
      switch(WQ_P->Type) {
      case WQ_CONSTANT:
      case WQ_ARGUMENT:
      case WQ_OPERATORANDQUANTITY:
      case WQ_CURRENTVALUE: break;
      case WQ_UNARYOPERATOR: n = 1; break;
      case WQ_BINARYOPERATOR: n = 2; break;
      case WQ_BUILTINFUNCTION: n = WQ_P->Case.Function.NbrArguments; break;
      case WQ_EXPRESSION: n = WQ_P->Case.Expression.NbrArguments; break;
      default: return false;
      }
      if(n < 0 || n > (int)Stack.size()) return false;
      const std::vector<Operand> Arguments(Stack.end() - n, Stack.end());
      Stack.resize(Stack.size() - n);

      int iKernel = 0;
      while(iKernel < n && !Arguments[iKernel].Kernel) iKernel++;
      if(iKernel < n) {
        // the arguments without the kernel are parts in the table
        auto part = [&](int k) {
          return _part(Arguments[k].First,
                       (k + 1 < n) ? Arguments[k + 1].First : i);
        };
        for(int k = 0; k < iKernel; k++)
          Steps.insert(Steps.begin() + k, part(k));
        for(int k = iKernel + 1; k < n; k++) Steps.push_back(part(k));
        Steps.push_back(_apply(WQ_P));
      }
      Stack.push_back({n ? Arguments[0].First : i, iKernel < n});
    }
    return Stack.size() == 1 && Stack[0].Kernel;
  }

  // The tables

  // what a table is for
  struct TableKey {
    struct GeoData *GeoData;
    std::size_t GeometryVersion;
    struct DofData *DofData;
    int NbrHar;
    double Time, TimeStep;
    std::vector<void *> Solutions;
    bool operator==(const TableKey &o) const
    {
      return GeoData == o.GeoData && GeometryVersion == o.GeometryVersion &&
             DofData == o.DofData && NbrHar == o.NbrHar && Time == o.Time &&
             TimeStep == o.TimeStep && Solutions == o.Solutions;
    }
  };

  // the solutions that the quantities of the expression read
  std::vector<void *> SolutionsOf(struct QuantityStorage *QuantityStorage_P0,
                                  struct IntegralQuantity *IQ_P)
  {
    std::vector<void *> Solutions;
    std::vector<int> Indices(IQ_P->QuantityIndexTable,
                             IQ_P->QuantityIndexTable + IQ_P->NbrQuantityIndex);
    if(IQ_P->DefineQuantityIndexDof >= 0)
      Indices.push_back(IQ_P->DefineQuantityIndexDof);
    for(int Index : Indices) {
      struct DefineQuantity *DQ_P =
        (QuantityStorage_P0 + Index)->DefineQuantity;
      struct FunctionSpace *FS_P = (struct FunctionSpace *)List_Pointer(
        Problem_S.FunctionSpace, DQ_P->FunctionSpaceIndex);
      Solutions.push_back(DQ_P->DofData ? DQ_P->DofData->CurrentSolution :
                                          nullptr);
      Solutions.push_back((FS_P && FS_P->DofData) ?
                            FS_P->DofData->CurrentSolution :
                            nullptr);
    }
    return Solutions;
  }

  struct SourceTable {
    TableKey Key;
    enum { EMPTY, USED, TOO_LARGE } State = EMPTY;

    // the integral computed in the general way at the first point, to check
    // the table: the point, the type of the value (-1 if there is none yet)
    // and its components
    struct {
      double x = 0., y = 0., z = 0.;
      int Type = -1;
      std::vector<double> Val;
    } First;

    // the points of the source, each one with xs, ys, zs, the weight times the
    // determinant of the Jacobian, and 3 components per harmonic of each part
    std::vector<double> Points;
    std::vector<Step> Steps;
    std::vector<int> PartTypes;

    // [ e op K ] or [ K op e ], where K is BiotSavart[] or GradLaplace[] and
    // op a cross product (e a vector) or a product (e a scalar), possibly
    // times a scalar s, e.g. [ mu[] * Cross[GradLaplace[]{3}, e] ], is computed
    // directly (see SumInline): s e is then the only part of the points, and
    // their weight has the sign of the term
    bool Inline = false, Cross = false, Dim3 = false;

    SourceTable(const TableKey &key) : Key(key) {}
    std::size_t stride() const
    {
      return 4 + 3 * Key.NbrHar * (Inline ? 1 : PartTypes.size());
    }
    void clear()
    {
      State = EMPTY;
      std::vector<double>().swap(Points);
      Steps.clear();
      PartTypes.clear();
      Inline = false;
    }
  };

  // the tables of an integral quantity
  struct SourceTableSet {
    std::deque<SourceTable> Tables;
    std::size_t Last = 0; // (the last one asked for)
    bool Rejected = false; // (the expression cannot be computed in this way)
  };
  std::map<struct IntegralQuantity *, SourceTableSet> SourceTables;

  // the number of doubles in all the tables, and its limit: the other ones are
  // computed in the general way
  std::size_t SourceTablesSize = 0;
  const std::size_t MaxSourceTablesSize = 25000000;

  // The computation of a table

  // Sets the point of the field to NaN, on which nothing in a table depends,
  // and gives it back at the end of the scope
  class NoFieldPoint {
  private:
    double _x, _y, _z, _u, _v, _w;
    int _region;

  public:
    NoFieldPoint()
      : _x(Current.x), _y(Current.y), _z(Current.z), _u(Current.u),
        _v(Current.v), _w(Current.w), _region(Current.Region)
    {
      Current.x = Current.y = Current.z = NAN;
      Current.u = Current.v = Current.w = NAN;
    }
    ~NoFieldPoint()
    {
      Current.x = _x;
      Current.y = _y;
      Current.z = _z;
      Current.u = _u;
      Current.v = _v;
      Current.w = _w;
      Current.Region = _region;
    }
  };

  // The indices of the quantities of the expression, the one of the Dof
  // included; returns false if they are not all local quantities
  bool GetQuantities(struct IntegralQuantity *IQ_P,
                     struct QuantityStorage *QuantityStorage_P0,
                     std::vector<int> &Quantities)
  {
    for(int i = 0; i < IQ_P->NbrQuantityIndex; i++) {
      if(IQ_P->QuantityTraceGroupIndexTable &&
         IQ_P->QuantityTraceGroupIndexTable[i] >= 0)
        return false;
      Quantities.push_back(IQ_P->QuantityIndexTable[i]);
    }
    if(IQ_P->DefineQuantityIndexDof >= 0)
      Quantities.push_back(IQ_P->DefineQuantityIndexDof);
    for(int Index : Quantities)
      if((QuantityStorage_P0 + Index)->DefineQuantity->Type != LOCALQUANTITY)
        return false;
    return true;
  }

  // Adds the values of the parts at the current point of the source to the
  // table; returns false if they cannot be in it
  bool AddParts(SourceTable &T, const SourceExpression &Expression,
                struct Element *ES, struct QuantityStorage *QuantityStorage_P0)
  {
    for(std::size_t i = 0; i < Expression.Parts.size(); i++) {
      struct Value V;
      Cal_WholeQuantity(ES, QuantityStorage_P0, Expression.Parts[i],
                        Current.us, Current.vs, Current.ws, -1, 1, &V);
      if(T.PartTypes[i] < 0) T.PartTypes[i] = V.Type;
      if(V.Type != T.PartTypes[i] || (V.Type != SCALAR && V.Type != VECTOR))
        return false;
      const int NbrComp = (V.Type == SCALAR) ? 1 : 3;
      for(int k = 0; k < T.Key.NbrHar; k++)
        for(int c = 0; c < 3; c++) {
          const double v = (c < NbrComp) ? V.Val[MAX_DIM * k + c] : 0.;
          if(!std::isfinite(v)) return false;
          T.Points.push_back(v);
        }
    }
    return true;
  }

  // Computes the points of the table, with at most MaxSize values (TooLarge is
  // set otherwise); returns false if it is not possible
  bool ComputePoints(SourceTable &T, const SourceExpression &Expression,
                     const std::vector<int> &Quantities,
                     struct Element *Element,
                     struct IntegralQuantityActive *IQA,
                     struct QuantityStorage *QuantityStorage_P0,
                     struct QuantityStorage *QuantityStorage_P,
                     std::size_t MaxSize, bool *TooLarge)
  {
    NoFieldPoint noFieldPoint;
    Get_InitElementSource(
      Element, QuantityStorage_P->DefineQuantity->IntegralQuantity.InIndex);
    struct Element *ES = Element->ElementSource;
    while(Get_NextElementSource(ES)) {
      if(T.Points.size() > MaxSize) {
        *TooLarge = true;
        return false;
      }
      Get_NodesCoordinatesOfElement(ES);
      for(int Index : Quantities) {
        struct QuantityStorage *QS_P = QuantityStorage_P0 + Index;
        Get_DofOfElement(ES, QS_P->FunctionSpace, QS_P,
                         QS_P->DefineQuantity->IndexInFunctionSpace);
      }
      IQA->Type_FormDof = VECTOR; // (as in Pos_IntegralInterpolation)
      Cal_InitIntegralQuantity(Element, IQA, QuantityStorage_P);
      if(IQA->IntegrationCase_P->Type == ANALYTIC) return false;

      Current.Element = Element;
      Current.ElementSource = ES;
      Current.Region = ES->Region;
      for(int i = 0; i < IQA->Nbr_IntPoints; i++) {
        const double weight = Cal_SourcePoint(ES, IQA, i);
        T.Points.push_back(Current.xs);
        T.Points.push_back(Current.ys);
        T.Points.push_back(Current.zs);
        T.Points.push_back(weight * fabs(ES->DetJac));
        if(!AddParts(T, Expression, ES, QuantityStorage_P0)) return false;
      }
    }
    return !T.Points.empty();
  }

  // Uses the direct computation of the expression if it has one of its forms
  // (see SourceTable)
  void SetInline(SourceTable &T)
  {
    const std::vector<Step> &S = T.Steps;
    auto is = [&](int i, void (*Operator)()) {
      return S[i].Type == BINARY_OPERATOR && S[i].Operator == Operator;
    };
    void (*Product)() = (void (*)())Cal_ProductValue;

    // the first step of [ e op K ] or [ K op e ], and that of the scalar s
    int i = 0, iScalar = -1;
    if(T.Key.NbrHar > 2 || (S.size() != 3 && S.size() != 5)) return;
    if(S.size() == 5) {
      if(!is(4, Product)) return;
      if(S[3].Type == PART)
        iScalar = 3; // [ (e op K) * s ]
      else if(S[0].Type == PART)
        iScalar = 0, i = 1; // [ s * (e op K) ]
      if(iScalar < 0 || T.PartTypes[S[iScalar].Part] != SCALAR) return;
    }
    const bool KernelFirst = (S[i].Type == KERNEL);
    const Step &K = S[KernelFirst ? i : i + 1], &E = S[KernelFirst ? i + 1 : i];
    if(K.Type != KERNEL || E.Type != PART) return;

    // (GradLaplace[] is minus BiotSavart[])
    double Sign = 1.;
    if(K.Function->Fct == (void (*)())GF_GradLaplace)
      Sign = -1.;
    else if(K.Function->Fct != (void (*)())F_BiotSavart)
      return;
    const int Dim = (int)K.Function->Para[0];
    if(Dim != DIM_2D && Dim != DIM_3D) return;

    const int Type = T.PartTypes[E.Part];
    const bool Cross = is(i + 2, (void (*)())Cal_CrossProductValue);
    if(!(Cross && Type == VECTOR) && !(is(i + 2, Product) && Type == SCALAR))
      return;
    if(Cross && KernelFirst) Sign = -Sign; // (K x e = - e x K)

    const int h = T.Key.NbrHar;
    const std::size_t Stride = T.stride();
    std::vector<double> Points;
    Points.reserve(T.Points.size() / Stride * (4 + 3 * h));
    for(std::size_t j = 0; j < T.Points.size(); j += Stride) {
      const double *p = &T.Points[j], *e = p + 4 + 3 * h * E.Part;
      // s e, as Cal_ProductValue, with the real and the imaginary parts
      const double *s =
        (iScalar >= 0) ? p + 4 + 3 * h * S[iScalar].Part : nullptr;
      const double re = s ? s[0] : 1., im = (s && h == 2) ? s[3] : 0.;
      Points.insert(Points.end(), {p[0], p[1], p[2], Sign * p[3]});
      for(int c = 0; c < 3; c++)
        Points.push_back(h == 1 ? re * e[c] : re * e[c] - im * e[3 + c]);
      if(h == 2)
        for(int c = 0; c < 3; c++) Points.push_back(re * e[3 + c] + im * e[c]);
    }
    T.Points.swap(Points);
    T.Inline = true;
    T.Cross = Cross;
    T.Dim3 = (Dim == DIM_3D);
  }

  // The integral from a table, at the point of the field Current.x, y, z

  // a component of the sum, and the sum of the absolute values
  struct TableSum {
    double Val[NBR_MAX_HARMONIC * MAX_DIM] = {0.}, Abs = 0.;
    void add(int i, double v)
    {
      Val[i] += v;
      Abs += fabs(v);
    }
  };

  // The expressions of BiotSavart[] and GradLaplace[] (see SourceTable): the
  // kernel and the product, as GetDP's functions compute them (this is checked
  // at the first point, against the general way)
  void SumInline(const SourceTable &T, TableSum &Sum)
  {
    const double c = T.Dim3 ? 7.9577471545947668E-02 : // 1/(4 pi)
                       1.5915494309189534E-01; // 1/(2 pi)
    const int NbrHar = T.Key.NbrHar;
    const std::size_t Stride = T.stride(), n = T.Points.size();
    // (in local variables: most of the time is spent here)
    double Val[2][3] = {{0.}}, Abs = 0.;
    for(std::size_t i = 0; i < n; i += Stride) {
      const double *p = &T.Points[i];
      const double dx = Current.x - p[0], dy = Current.y - p[1];
      const double dz = T.Dim3 ? Current.z - p[2] : 0.;
      const double r2 = dx * dx + dy * dy + dz * dz;
      if(!r2) Message::Error("1/0 in the kernel of an integral quantity");
      const double f = p[3] * c / (T.Dim3 ? r2 * sqrt(r2) : r2);
      const double K[3] = {f * dx, f * dy, f * dz};
      for(int k = 0; k < NbrHar; k++) {
        const double *e = p + 4 + 3 * k;
        double R[3];
        if(T.Cross) {
          R[0] = e[1] * K[2] - e[2] * K[1];
          R[1] = e[2] * K[0] - e[0] * K[2];
          R[2] = e[0] * K[1] - e[1] * K[0];
        }
        else {
          R[0] = e[0] * K[0];
          R[1] = e[0] * K[1];
          R[2] = e[0] * K[2];
        }
        for(int m = 0; m < 3; m++) {
          Val[k][m] += R[m];
          Abs += fabs(R[m]);
        }
      }
    }
    for(int k = 0; k < NbrHar; k++)
      for(int m = 0; m < 3; m++) Sum.Val[MAX_DIM * k + m] = Val[k][m];
    Sum.Abs = Abs;
  }

  // The value of the expression at the point p of the table, on the Stack
  const struct Value &EvaluateSteps(const SourceTable &T, const double *p,
                                    std::vector<struct Value> &Stack)
  {
    const int NbrHar = T.Key.NbrHar;
    Current.xs = p[0];
    Current.ys = p[1];
    Current.zs = p[2];
    struct Value *Top = &Stack[0]; // (after the last value)
    for(const Step &S : T.Steps) {
      switch(S.Type) {
      case PART: {
        const double *v = p + 4 + 3 * NbrHar * S.Part;
        Top->Type = T.PartTypes[S.Part];
        for(int k = 0; k < NbrHar; k++)
          for(int c = 0; c < 3; c++) Top->Val[MAX_DIM * k + c] = v[3 * k + c];
        Top++;
      } break;
      case KERNEL:
        // (the kernels set the first two harmonics)
        if(NbrHar > 2) std::fill_n(Top->Val, NbrHar * MAX_DIM, 0.);
        ((BuiltInFunction)S.Function->Fct)(S.Function, Top, Top);
        Top++;
        break;
      case UNARY_OPERATOR: ((UnaryOperator)S.Operator)(Top - 1); break;
      case BINARY_OPERATOR:
        ((BinaryOperator)S.Operator)(Top - 2, Top - 1, Top - 2);
        Top--;
        break;
      case FUNCTION:
        Top -= S.Function->NbrArguments;
        ((BuiltInFunction)S.Function->Fct)(S.Function, Top, Top);
        Top++;
        break;
      }
    }
    return Stack[0];
  }

  // The integral in Val; Scale is the sum of the absolute values of the terms.
  // Returns the type of the value, or -1 if the table cannot give it.
  int SumSourceTable(const SourceTable &T, double Val[], double *Scale)
  {
    const int NbrHar = T.Key.NbrHar;
    TableSum Sum;
    int Type = -1;
    if(T.Inline) {
      SumInline(T, Sum);
      Type = VECTOR;
    }
    else {
      // (at most one value per step)
      static std::vector<struct Value> Stack;
      if(Stack.size() < T.Steps.size()) Stack.resize(T.Steps.size());
      const std::size_t Stride = T.stride();
      for(std::size_t i = 0; i < T.Points.size(); i += Stride) {
        const double *p = &T.Points[i];
        const struct Value &V = EvaluateSteps(T, p, Stack);
        if(Type < 0) Type = V.Type;
        if(V.Type != Type || (Type != SCALAR && Type != VECTOR)) return -1;
        const int NbrComp = (Type == SCALAR) ? 1 : 3;
        for(int k = 0; k < NbrHar; k++)
          for(int c = 0; c < NbrComp; c++)
            Sum.add(MAX_DIM * k + c, p[3] * V.Val[MAX_DIM * k + c]);
      }
    }
    std::copy_n(Sum.Val, NbrHar * MAX_DIM, Val);
    *Scale = Sum.Abs;
    return Type;
  }

  // Whether the table gives the integral computed in the general way at the
  // first point
  bool CheckFirstPoint(const SourceTable &T)
  {
    const double x = Current.x, y = Current.y, z = Current.z;
    Current.x = T.First.x;
    Current.y = T.First.y;
    Current.z = T.First.z;
    double Val[NBR_MAX_HARMONIC * MAX_DIM], Scale = 0.;
    const int Type = SumSourceTable(T, Val, &Scale);
    Current.x = x;
    Current.y = y;
    Current.z = z;
    if(Type != T.First.Type) return false;
    const int NbrComp = (Type == SCALAR) ? 1 : 3;
    for(int k = 0; k < T.Key.NbrHar; k++)
      for(int c = 0; c < NbrComp; c++) {
        const int i = MAX_DIM * k + c;
        // (also false for NaN)
        if(!(fabs(Val[i] - T.First.Val[i]) <= 1e-9 * Scale)) return false;
      }
    return true;
  }

  // Makes the table of an integral quantity, with at most MaxSize values
  // (TooLarge is set otherwise); returns false if its expression cannot be
  // computed in this way
  bool MakeSourceTable(SourceTable &T, struct Element *Element,
                       struct IntegralQuantityActive *IQA,
                       struct QuantityStorage *QuantityStorage_P0,
                       struct QuantityStorage *QuantityStorage_P,
                       std::size_t MaxSize, bool *TooLarge)
  {
    *TooLarge = false;
    T.clear();
    struct DefineQuantity *DQ_P = QuantityStorage_P->DefineQuantity;
    struct IntegralQuantity *IQ_P = &DQ_P->IntegralQuantity;
    std::vector<int> Quantities;
    if(IQA->CriterionIndex >= 0 || IQ_P->Symmetry ||
       !GetQuantities(IQ_P, QuantityStorage_P0, Quantities))
      return false;
    const SourceExpression Expression(IQ_P->WholeQuantity);
    if(!Expression.valid()) return false;

    T.Steps = Expression.Steps;
    T.PartTypes.assign(Expression.Parts.size(), -1);
    const bool Valid =
      ComputePoints(T, Expression, Quantities, Element, IQA,
                    QuantityStorage_P0, QuantityStorage_P, MaxSize, TooLarge);
    // (the quantities hold the basis functions of an element of the source)
    for(int Index : Quantities)
      Cal_RestoreQuantityOfElement(Element, QuantityStorage_P0 + Index);
    if(!Valid) {
      T.clear();
      return false;
    }
    SetInline(T);
    T.Points.shrink_to_fit();

    if(!CheckFirstPoint(T)) {
      // (once for the quantity in this operation, see Rejected)
      Message::Warning("Integral quantity '%s': its sources cannot be "
                       "tabulated (the values differ), computed in the "
                       "general way", DQ_P->Name);
      T.clear();
      return false;
    }
    T.State = SourceTable::USED;
    SourceTablesSize += T.Points.size();
    Message::Debug("Integral quantity '%s': computed from the table of its "
                   "source (%d parts, %d values)", DQ_P->Name,
                   (int)T.PartTypes.size(), (int)T.Points.size());
    return true;
  }

  // The table for the current mesh, time, solutions... in a set: the last one,
  // or the ones after it (the time steps follow each other). Returns false if
  // there was none: a new one is added.
  bool FindSourceTable(SourceTableSet &Set, const TableKey &Key)
  {
    const std::size_t n = Set.Tables.size();
    for(std::size_t i = 0; i < n; i++) {
      const std::size_t j = (Set.Last + i) % n;
      if(Set.Tables[j].Key == Key) {
        Set.Last = j;
        return true;
      }
    }
    Set.Tables.emplace_back(Key);
    Set.Last = n;
    return false;
  }
} // namespace

void Cal_ResetIntegralQuantityTables()
{
  SourceTables.clear();
  SourceTablesSize = 0;
}

int Cal_IntegralQuantityFromTable(struct Element *Element,
                                  struct IntegralQuantityActive *IQA,
                                  struct QuantityStorage *QuantityStorage_P0,
                                  struct QuantityStorage *QuantityStorage_P,
                                  double Val[])
{
  if(Opt.NoIntegralCache) return -1;
  struct IntegralQuantity *IQ_P =
    &QuantityStorage_P->DefineQuantity->IntegralQuantity;
  SourceTableSet &Set = SourceTables[IQ_P];
  if(Set.Rejected || !Current.GeoData) return -1;

  const std::size_t Previous = Set.Last;
  // (the first point is computed in the general way, see
  // Cal_KeepIntegralQuantity)
  if(!FindSourceTable(Set, {Current.GeoData, Current.GeoData->GeometryVersion,
                            Current.DofData, Current.NbrHar, Current.Time,
                            Current.TimeStep,
                            SolutionsOf(QuantityStorage_P0, IQ_P)}))
    return -1;
  SourceTable &T = Set.Tables[Set.Last];

  if(T.State == SourceTable::EMPTY) {
    if(T.First.Type < 0) return -1;
    bool TooLarge;
    auto make = [&]() {
      return MakeSourceTable(T, Element, IQA, QuantityStorage_P0,
                             QuantityStorage_P,
                             MaxSourceTablesSize - SourceTablesSize, &TooLarge);
    };
    bool Valid = make();
    if(TooLarge && Set.Last == Previous && Set.Tables.size() > 1) {
      // twice the same one: the others, not used in turn with it, make room
      for(auto &Other : Set.Tables)
        if(Other.State == SourceTable::USED) {
          SourceTablesSize -= Other.Points.size();
          Other.clear();
        }
      Valid = make();
    }
    if(TooLarge)
      T.State = SourceTable::TOO_LARGE;
    else if(!Valid)
      Set.Rejected = true;
  }
  if(T.State != SourceTable::USED) return -1;

  Cal_SetFieldPoint(Element);
  Current.Element = Element;
  double Scale;
  const int Type = SumSourceTable(T, Val, &Scale);
  if(Type < 0) Set.Rejected = true;
  return Type;
}

void Cal_KeepIntegralQuantity(struct QuantityStorage *QuantityStorage_P,
                              const double Val[], int Type)
{
  auto it =
    SourceTables.find(&QuantityStorage_P->DefineQuantity->IntegralQuantity);
  if(it == SourceTables.end() || it->second.Rejected ||
     it->second.Tables.empty())
    return;
  auto &First = it->second.Tables[it->second.Last].First;
  if(First.Type >= 0) return;
  First.x = Current.x;
  First.y = Current.y;
  First.z = Current.z;
  First.Type = Type;
  First.Val.assign(Val, Val + Current.NbrHar * MAX_DIM);
}
