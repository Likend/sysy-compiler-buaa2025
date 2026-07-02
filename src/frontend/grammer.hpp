#pragma once
#include <tao/pegtl.hpp>

#include "frontend/keyword.hpp"
#include "frontend/pad.hpp"

namespace frontend {
using namespace tao::pegtl;

template <char... Cs>
struct lit : pad<string<Cs...>> {};

struct Ident : pad<identifier> {};

struct nonzero_digit : range<'1', '9'> {};
struct decimal_const : seq<nonzero_digit, star<digit>> {};
struct IntConst : pad<sor<decimal_const, one<'0'>>> {};

struct char_element : sor<seq<one<'\\'>, any>, minus<any, one<'\'', '\\'>>> {};
struct CharConst : pad<seq<one<'\''>, char_element, one<'\''>>> {};

struct string_element : sor<seq<one<'\\'>, any>, minus<any, one<'\"', '\\'>>> {
};
struct StringConst : pad<seq<one<'\"'>, star<string_element>, one<'\"'>>> {};

// 前向声明（解决循环引用）
struct Exp;
struct Cond;
struct Stmt;
struct Decl;
struct Block;

struct Number : sor<IntConst, CharConst> {};
struct BType : sor<KeyInt, KeyChar> {};
struct UnaryOp : sor<lit<'+'>, lit<'-'>, lit<'!'>> {};
struct FuncRParams : list<Exp, lit<','>> {};

struct LVal : seq<Ident, opt<lit<'['>, Exp, lit<']'>>> {};
struct PrimaryExp : sor<seq<one<'('>, Exp, one<')'>>, LVal, Number> {};
struct UnaryExp
    : sor<                                                   //
          seq<Ident, one<'('>, opt<FuncRParams>, one<')'>>,  // 函数调用
          seq<UnaryOp, UnaryExp>,                            //
          seq<one<'('>, BType, one<')'>, UnaryExp>,          // 显式类型转换
          PrimaryExp                                         //
          > {};
struct MulExp : list<UnaryExp, pad<one<'*', '/', '%'>>> {};
struct AddExp : list<MulExp, pad<one<'+', '-'>>> {};
struct RelExp
    : list<AddExp, sor<lit<'<', '='>, lit<'>', '='>, lit<'<'>, lit<'>'>>> {};
struct EqExp : list<RelExp, sor<lit<'=', '='>, lit<'!', '='>>> {};
struct LAndExp : list<EqExp, lit<'&', '&'>> {};
struct LOrExp : list<LAndExp, lit<'|', '|'>> {};

struct ConstExp : AddExp {};
struct Exp : AddExp {};
struct Cond : LOrExp {};

// Statement
struct EmptyStmt : lit<';'> {};
struct NormalStmt : seq<Exp, lit<';'>> {};
struct AssignStmt : seq<LVal, lit<'='>, Exp, lit<';'>> {};
struct IfStmt
    : seq<KeyIf, lit<'('>, Cond, lit<')'>, Stmt, opt<seq<KeyElse, Stmt>>> {};
struct WhileStmt : seq<KeyWhile, lit<'('>, Cond, lit<')'>, Stmt> {};
using case_tag = sor<seq<KeyCase, Number>, KeyDefault>;
struct CaseStmt : seq<case_tag, lit<':'>, star<Stmt>> {};
struct SwitchStmt : seq<KeySwitch, lit<'('>, Exp, lit<')'>, lit<'{'>,
                        star<CaseStmt>, lit<'}'>> {};
struct BreakStmt : seq<KeyBreak, lit<';'>> {};
struct ContinueStmt : seq<KeyContinue, lit<';'>> {};
struct ReturnStmt : seq<KeyReturn, opt<Exp>, lit<';'>> {};
struct PrintfStmt
    : seq<KeyPrintf, lit<'('>, StringConst, star<lit<','>, Exp>, lit<';'>> {};
struct Stmt
    : sor<EmptyStmt, NormalStmt, AssignStmt, IfStmt, WhileStmt, CaseStmt,
          SwitchStmt, BreakStmt, Cond, RelExp, PrintfStmt, Block> {};

struct BlockItem : sor<Decl, Stmt> {};
struct Block : star<BlockItem> {};



}  // namespace frontend
