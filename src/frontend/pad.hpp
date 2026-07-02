#pragma once
#include <tao/pegtl.hpp>

namespace frontend {
using namespace tao::pegtl;
// 空白字符与注释
struct ws : space {};
struct line_comment : seq<string<'/', '/'>, until<eolf>> {};
struct block_comment : seq<string<'/', '*'>, until<string<'*', '/'>>> {};
struct seps : star<sor<ws, line_comment, block_comment>> {};

template <typename Rule>
using pad = seq<Rule, seps>;
}  // namespace frontend
