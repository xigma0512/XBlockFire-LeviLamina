#pragma once

#include <string>
#include <unordered_map>

namespace xbf::game {

// settings/lang/zh_TW.ts. Array values (shop.body) are stored already joined with '\n'.
std::unordered_map<std::string, std::string> const& zh_TW();

} // namespace xbf::game
