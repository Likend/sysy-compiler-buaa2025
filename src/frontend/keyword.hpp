#pragma once
#include <tao/pegtl.hpp>

#include "frontend/pad.hpp"

namespace frontend {
using namespace tao::pegtl;
// clang-format off
struct KeyConst    : pad<TAO_PEGTL_KEYWORD("const"   )> {};
struct KeyInt      : pad<TAO_PEGTL_KEYWORD("int"     )> {};
struct KeyChar     : pad<TAO_PEGTL_KEYWORD("char"    )> {};
struct KeyVoid     : pad<TAO_PEGTL_KEYWORD("void"    )> {};
struct KeyStatic   : pad<TAO_PEGTL_KEYWORD("static"  )> {};
struct KeyMain     : pad<TAO_PEGTL_KEYWORD("main"    )> {};
struct KeyIf       : pad<TAO_PEGTL_KEYWORD("if"      )> {};
struct KeyElse     : pad<TAO_PEGTL_KEYWORD("else"    )> {};
struct KeyWhile    : pad<TAO_PEGTL_KEYWORD("while"   )> {};
struct KeySwitch   : pad<TAO_PEGTL_KEYWORD("switch"  )> {};
struct KeyCase     : pad<TAO_PEGTL_KEYWORD("case"    )> {};
struct KeyDefault  : pad<TAO_PEGTL_KEYWORD("default" )> {};
struct KeyBreak    : pad<TAO_PEGTL_KEYWORD("break"   )> {};
struct KeyContinue : pad<TAO_PEGTL_KEYWORD("continue")> {};
struct KeyReturn   : pad<TAO_PEGTL_KEYWORD("return"  )> {};
struct KeyPrintf   : pad<TAO_PEGTL_KEYWORD("printf"  )> {};
// clang-format on
}  // namespace frontend
