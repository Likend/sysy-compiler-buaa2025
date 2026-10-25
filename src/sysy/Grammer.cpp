#include "Grammer.hpp"

#include <cstdint>
#include <memory>
#include <ostream>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "sysy/Error.hpp"
#include "sysy/Lexer.hpp"
#include "sysy/Token.hpp"
#include "util/assert.hpp"
#include "util/lambda_overload.hpp"

using namespace sysy;

const Token* CSTNode::firstToken() const {
    if (empty()) return nullptr;

    auto visitor =
        overloaded{[](const Token& token) { return &token; },
                   [](const CstNodePtr& node) { return node->firstToken(); }};

    return std::visit(visitor, *begin());
}

[[nodiscard]] std::string_view sysy::CSTNode_type_name(CSTNode::Type type) {
    switch (type) {
        case CSTNode::Type::COMP_UNIT:
            return "CompUnit";
        case CSTNode::Type::DECL:
            return "Decl";
        case CSTNode::Type::CONST_DECL:
            return "ConstDecl";
        case CSTNode::Type::CONST_DEF:
            return "ConstDef";
        case CSTNode::Type::CONST_INIT_VAL:
            return "ConstInitVal";
        case CSTNode::Type::VAR_DECL:
            return "VarDecl";
        case CSTNode::Type::VAR_DEF:
            return "VarDef";
        case CSTNode::Type::INIT_VAL:
            return "InitVal";
        case CSTNode::Type::FUNC_DEF:
            return "FuncDef";
        case CSTNode::Type::MAIN_FUNC_DEF:
            return "MainFuncDef";
        case CSTNode::Type::FUNC_TYPE:
            return "FuncType";
        case CSTNode::Type::FUNC_PARAMS:
            return "FuncFParams";
        case CSTNode::Type::FUNC_PARAM:
            return "FuncFParam";
        case CSTNode::Type::BLOCK:
            return "Block";
        case CSTNode::Type::STMT:
            return "Stmt";
        // case CSTNode::Type::FOR_STMT:
        //     return "ForStmt";
        case CSTNode::Type::EXP:
            return "Exp";
        case CSTNode::Type::COND:
            return "Cond";
        case CSTNode::Type::L_VAL:
            return "LVal";
        case CSTNode::Type::PRIMARY_EXP:
            return "PrimaryExp";
        case CSTNode::Type::NUMBER:
            return "Number";
        case CSTNode::Type::UNARY_EXP:
            return "UnaryExp";
        case CSTNode::Type::UNARY_OP:
            return "UnaryOp";
        case CSTNode::Type::FUNC_RPARAMS:
            return "FuncRParams";
        case CSTNode::Type::MUL_EXP:
            return "MulExp";
        case CSTNode::Type::ADD_EXP:
            return "AddExp";
        case CSTNode::Type::REL_EXP:
            return "RelExp";
        case CSTNode::Type::EQ_EXP:
            return "EqExp";
        case CSTNode::Type::LAND_EXP:
            return "LAndExp";
        case CSTNode::Type::LOR_EXP:
            return "LOrExp";
        case CSTNode::Type::CONST_EXP:
            return "ConstExp";
        case CSTNode::Type::BTYPE:
            return "BType";
        case CSTNode::Type::CASE_STMT:
            return "CaseStmt";
    }
    UNREACHABLE();
}

std::ostream& sysy::operator<<(std::ostream& os, CSTNode::Type type) {
    os << CSTNode_type_name(type);
    return os;
}

std::ostream& sysy::operator<<(std::ostream& os, const CSTNode& node) {
    auto visitor = overloaded{
        [&os](const Token& token) {
            os << token.type << ' ' << token.content << std::endl;
        },
        [&os](const std::unique_ptr<CSTNode>& ast_node) { os << *ast_node; }};

#ifdef NDEBUG
    switch (node.type) {
        // binary operations
        case CSTNode::Type::MUL_EXP:
        case CSTNode::Type::ADD_EXP:
        case CSTNode::Type::REL_EXP:
        case CSTNode::Type::EQ_EXP:
        case CSTNode::Type::LAND_EXP:
        case CSTNode::Type::LOR_EXP: {
            bool odd_flag = true;
            for (const auto& i : node) {
                std::visit(visitor, i);
                if (odd_flag) os << '<' << node.type << '>' << std::endl;

                odd_flag = !odd_flag;
            }
            break;
        }
        default:
            for (const auto& i : node) {
                std::visit(visitor, i);
            }
            os << '<' << node.type << '>' << std::endl;
    }
    return os;
#else
    static uint32_t ident = 0;
    os << '<' << node.type << '>' << std::endl;
    ident++;
    for (const auto& i : node) {
        for (std::size_t i = 0; i < ident; i++) {
            os << '\t';
        }
        std::visit(visitor, i);
    }
    ident--;
    return os;
#endif
}

namespace {
using CstNodePtr = std::unique_ptr<CSTNode>;
using Element    = std::variant<CstNodePtr, Token>;
using Map        = CSTNode;

struct ParserContext {
    Lexer::iterator& it;
    Map&             container;
    Token&           last_token;
    bool             strict;

    struct Marker {
        Lexer::iterator  it;
        Map::ScopeMarker map_marker;
        Token            token_packup;
        std::size_t      error_count;
    };

    Marker save_marker() {
        return {it, container.get_scope_marker(), last_token,
                error_infos.size()};
    }

    void reserve_marker(const Marker& marker) {
        it = marker.it;
        container.pop_scope(marker.map_marker);
        last_token = marker.token_packup;
        error_infos.resize(marker.error_count);
    }

    ParserContext update_container(Map& new_container) const {
        return {it, new_container, last_token, strict};
    }

    ParserContext update_strict(bool new_strict) const {
        return {it, container, last_token, new_strict};
    }

    ParserContext update_token(Token& new_token) const {
        return {it, container, new_token, strict};
    }
};

template <CSTNode::Type type>
struct ParseNode {};

template <Token::Type type>
struct ParseToken {
    bool operator()(ParserContext bundle) {
        Token token = *bundle.it;
        if (token.type == type) {
            bundle.container.insert(token);
            ++bundle.it;
            bundle.last_token = token;
            return true;
        }
        if (token.type == Token::Type::ERROR) {
            if ((*token.content.data() == '&' && type == Token::Type::AND) ||
                (*token.content.data() == '|' && type == Token::Type::OR)) {
                reportError(ErrorInfo::Type::ERROR_TOKEN, token, "Error token");
                bundle.container.insert(token);
                ++bundle.it;
                bundle.last_token = token;
                return true;
            }
        }
        return false;
    }
};

template <Token::Type type, ErrorInfo::Type error_type>
struct ParseTokenRequired {
    bool operator()(ParserContext bundle) {
        bool result = ParseToken<type>{}(bundle.update_strict(true));
        if (!result) {
            Token error;
            error.line = bundle.last_token.line;
            error.col =
                bundle.last_token.col + bundle.last_token.content.size();
            error_infos.emplace_back(ErrorInfo{error_type, error, ""});
            bundle.container.insert(Token{type, token_type_name(type), 0, 0});
        }
        return true;
    }
};

template <typename... Parser>
struct Or {
    bool operator()(ParserContext bundle) {
        bundle.strict = true;
        return (Parser{}(bundle) || ...);
    }
};

template <typename... Parser>
struct Concat {
    bool operator()(ParserContext bundle) {
        if (bundle.strict)
            return invoke(bundle, std::true_type{});
        else
            return invoke(bundle, std::false_type{});
    }

   private:
    inline bool invoke(ParserContext bundle, std::true_type) {
        auto marker = bundle.save_marker();
        bool result = invoke(bundle, std::false_type{});
        if (!result) {
            bundle.reserve_marker(marker);
        }
        return result;
    }

    inline bool invoke(ParserContext bundle, std::false_type) {
        return (Parser{}(bundle) && ...);
    }
};

template <typename Parser>
struct Optional {
    bool operator()(ParserContext bundle) {
        bundle.strict = true;
        Parser{}(bundle);
        return true;
    }
};

template <typename Parser>
struct Several {
    bool operator()(ParserContext bundle) {
        bundle.strict = true;
        bool result;
        do {
            result = Parser{}(bundle);
        } while (result);
        return true;
    }
};

template <CSTNode::Type type, typename Parser>
struct Define {
    bool operator()(ParserContext bundle) {
        auto ast_node = std::make_unique<CSTNode>(type);
        bool res      = Parser{}(bundle.update_container(*ast_node));
        if (res) {
            bundle.container.insert(std::move(ast_node));
        }
        return res;
    }
};

#define DEFINE(type, definition)          \
    template <>                           \
    struct ParseNode<CSTNode::Type::type> \
        : Define<CSTNode::Type::type, definition> {}

// NOLINTBEGIN(bugprone-macro-parentheses)
#define ASSIGN(type, definition) \
    template <>                  \
    struct ParseNode<CSTNode::Type::type> : definition {}
// NOLINTEND(bugprone-macro-parentheses)

#define OR(...) Or<__VA_ARGS__>
#define CONCAT(...) Concat<__VA_ARGS__>
#define OPTIONAL(parser) Optional<parser>
#define SEVERAL(parser) Several<parser>
#define t(type) ParseToken<Token::Type::type>
#define tr(type, err) \
    ParseTokenRequired<Token::Type::type, ErrorInfo::Type::err>
#define n(type) ParseNode<CSTNode::Type::type>

ASSIGN(COMP_UNIT, SEVERAL(OR(n(FUNC_DEF), n(MAIN_FUNC_DEF), n(DECL))));
ASSIGN(DECL, OR(n(CONST_DECL), n(VAR_DECL)));
DEFINE(CONST_DECL, CONCAT(t(CONSTTK), n(BTYPE), n(CONST_DEF),
                          SEVERAL(CONCAT(t(COMMA), n(CONST_DEF))),
                          tr(SEMICN, MISSING_SEMICOLON)));
ASSIGN(BTYPE, OR(t(INTTK), t(CHARTK)));
DEFINE(CONST_DEF, CONCAT(t(IDENFR),
                         OPTIONAL(CONCAT(t(LBRACK), n(CONST_EXP),
                                         tr(RBRACK, MISSING_RBRACKET))),
                         t(ASSIGN), n(CONST_INIT_VAL)));
DEFINE(CONST_INIT_VAL,
       OR(n(CONST_EXP),  // 常表达式初值
          CONCAT(t(LBRACE),
                 OPTIONAL(CONCAT(n(CONST_EXP),
                                 SEVERAL(CONCAT(t(COMMA), n(CONST_EXP))))),
                 t(RBRACE)),  // 一维数组初值
          t(STRCON)));        // 字符串初值
DEFINE(VAR_DECL, CONCAT(OPTIONAL(t(STATICTK)), n(BTYPE), n(VAR_DEF),
                        SEVERAL(CONCAT(t(COMMA), n(VAR_DEF))),
                        tr(SEMICN, MISSING_SEMICOLON)));
DEFINE(VAR_DEF, CONCAT(t(IDENFR),
                       OPTIONAL(CONCAT(t(LBRACK), n(CONST_EXP),
                                       tr(RBRACK, MISSING_RBRACKET))),
                       OPTIONAL(CONCAT(t(ASSIGN), n(INIT_VAL)))));
DEFINE(INIT_VAL,
       OR(n(EXP),  // 表达式初值
          CONCAT(t(LBRACE),
                 OPTIONAL(CONCAT(n(EXP), SEVERAL(CONCAT(t(COMMA), n(EXP))))),
                 t(RBRACE)),  // 一维数组初值
          t(STRCON)));        // 字符串初值
DEFINE(FUNC_DEF,
       CONCAT(n(FUNC_TYPE), t(IDENFR), t(LPARENT), OPTIONAL(n(FUNC_PARAMS)),
              tr(RPARENT, MISSING_RPAREN), n(BLOCK)));
DEFINE(MAIN_FUNC_DEF, CONCAT(t(INTTK), t(MAINTK), t(LPARENT),
                             tr(RPARENT, MISSING_RPAREN), n(BLOCK)));
DEFINE(FUNC_TYPE, OR(t(VOIDTK), n(BTYPE)));
DEFINE(FUNC_PARAMS,
       CONCAT(n(FUNC_PARAM), SEVERAL(CONCAT(t(COMMA), n(FUNC_PARAM)))));
DEFINE(FUNC_PARAM,
       CONCAT(n(BTYPE), t(IDENFR),
              OPTIONAL(CONCAT(t(LBRACK), tr(RBRACK, MISSING_RBRACKET)))));
DEFINE(BLOCK, CONCAT(t(LBRACE), SEVERAL(OR(n(DECL), n(STMT))), t(RBRACE)));
DEFINE(STMT,
       OR(CONCAT(n(L_VAL), t(ASSIGN), n(EXP),
                 tr(SEMICN, MISSING_SEMICOLON)),          // 赋值语句
          CONCAT(n(EXP), tr(SEMICN, MISSING_SEMICOLON)),  // Exp ';'
          t(SEMICN),                                      // 包含空语句
          n(BLOCK),                                       // 语句块
          CONCAT(t(IFTK), t(LPARENT), n(COND), tr(RPARENT, MISSING_RPAREN),
                 n(STMT), OPTIONAL(CONCAT(t(ELSETK), n(STMT)))),  // if-else
          // CONCAT(t(FORTK), t(LPARENT), OPTIONAL(n(FOR_STMT)), t(SEMICN),
          //        OPTIONAL(n(COND)), t(SEMICN), OPTIONAL(n(FOR_STMT)),
          //        tr(RPARENT, MISSING_RPAREN), n(STMT)),
          CONCAT(t(WHILETK), t(LPARENT), n(COND), tr(RPARENT, MISSING_RPAREN),
                 n(STMT)),  // while 循环
          CONCAT(t(SWITCHTK), t(LPARENT), n(EXP), tr(RPARENT, MISSING_RPAREN),
                 t(LBRACE), SEVERAL(n(CASE_STMT)), t(RBRACE)),   // switch 语句
          CONCAT(t(BREAKTK), tr(SEMICN, MISSING_SEMICOLON)),     // break
          CONCAT(t(CONTINUETK), tr(SEMICN, MISSING_SEMICOLON)),  // continue
          CONCAT(t(RETURNTK), OPTIONAL(n(EXP)),
                 tr(SEMICN, MISSING_SEMICOLON)),  // return
          CONCAT(t(PRINTFTK), t(LPARENT), t(STRCON),
                 SEVERAL(CONCAT(t(COMMA), n(EXP))), tr(RPARENT, MISSING_RPAREN),
                 tr(SEMICN, MISSING_SEMICOLON))));  // printf
DEFINE(CASE_STMT, OR(CONCAT(t(CASETK), n(NUMBER), t(COLON), SEVERAL(n(STMT))),
                     CONCAT(t(DEFAULTTK), t(COLON), SEVERAL(n(STMT)))));
// DEFINE(FOR_STMT,
//        CONCAT(n(L_VAL), t(ASSIGN), n(EXP),
//               SEVERAL(CONCAT(t(COMMA), n(L_VAL), t(ASSIGN), n(EXP)))));
DEFINE(EXP, n(ADD_EXP));
DEFINE(CONST_EXP, n(ADD_EXP));
DEFINE(COND, n(LOR_EXP));
DEFINE(L_VAL,
       CONCAT(t(IDENFR), OPTIONAL(CONCAT(t(LBRACK), n(EXP),
                                         tr(RBRACK, MISSING_RBRACKET)))));
DEFINE(PRIMARY_EXP, OR(CONCAT(t(LPARENT), n(EXP), tr(RPARENT, MISSING_RPAREN)),
                       n(L_VAL), n(NUMBER)));
DEFINE(NUMBER, OR(t(INTCON), t(CHARCON)));
DEFINE(UNARY_EXP, OR(CONCAT(t(IDENFR), t(LPARENT), OPTIONAL(n(FUNC_RPARAMS)),
                            tr(RPARENT, MISSING_RPAREN)),  // 函数调用
                     n(PRIMARY_EXP),                       // PrimaryExp
                     CONCAT(n(UNARY_OP), n(UNARY_EXP)),    // 一元运算符
                     CONCAT(t(LPARENT), n(BTYPE), tr(RPARENT, MISSING_RPAREN),
                            n(UNARY_EXP))));  // 显式类型转换
DEFINE(UNARY_OP, OR(t(PLUS), t(MINU), t(NOT)));
DEFINE(FUNC_RPARAMS, CONCAT(n(EXP), SEVERAL(CONCAT(t(COMMA), n(EXP)))));

template <CSTNode::Type type, typename UpperParser, typename... OpParser>
struct ParseBinExp {
    // A -> B | A op B
    bool operator()(ParserContext bundle) {
        // parse first B
        bool result = UpperParser{}(bundle);
        if (!result) return false;

        while (true) {
            auto marker = bundle.save_marker();

            result = (OpParser{}(bundle.update_strict(true)) || ...);
            if (!result) break;

            result = UpperParser{}(bundle);

            if (!result) {
                bundle.reserve_marker(marker);
                break;
            }
        }
        return true;
    }
};

#define BINEXP(type, upper_parser, ...) \
    ParseBinExp<CSTNode::Type::type, upper_parser, __VA_ARGS__>

DEFINE(MUL_EXP, BINEXP(MUL_EXP, n(UNARY_EXP), t(MULT), t(DIV), t(MOD)));
DEFINE(ADD_EXP, BINEXP(ADD_EXP, n(MUL_EXP), t(PLUS), t(MINU)));
DEFINE(REL_EXP, BINEXP(REL_EXP, n(ADD_EXP), t(LSS), t(LEQ), t(GRE), t(GEQ)));
DEFINE(EQ_EXP, BINEXP(EQ_EXP, n(REL_EXP), t(EQL), t(NEQ)));
DEFINE(LAND_EXP, BINEXP(LAND_EXP, n(EQ_EXP), t(AND)));
DEFINE(LOR_EXP, BINEXP(LOR_EXP, n(LAND_EXP), t(OR)));
}  // namespace

std::unique_ptr<CSTNode> sysy::parse_grammer(Lexer::iterator& it) {
    auto  compUnit = std::make_unique<CSTNode>(CSTNode::Type::COMP_UNIT);
    Token none;
    bool  result = ParseNode<CSTNode::Type::COMP_UNIT>{}(
        ParserContext{it, *compUnit, none, false});
    if (!result) return {};
    return compUnit;
}
