#pragma once

#include <cmath>
#include <initializer_list>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace xbf::game {

// utils/Language.ts. Usage: L::translate("member.join", name). Alias `L` mirrors the TS import.
namespace Lang {

namespace detail {
std::string translateImpl(std::string_view key, std::vector<std::string> const& args);
std::string numberToString(double v); // JS Number.prototype.toString for the common cases

inline std::string toArg(std::string const& s) { return s; }
inline std::string toArg(std::string_view s) { return std::string(s); }
inline std::string toArg(char const* s) { return std::string(s); }
template <class T>
    requires(std::is_arithmetic_v<T> && !std::is_same_v<T, bool>)
std::string toArg(T v) {
    if constexpr (std::is_integral_v<T>) return std::to_string(v);
    else return numberToString(static_cast<double>(v));
}
} // namespace detail

// Returns the translated string with %1, %2, ... replaced sequentially (global replace per index).
// Unknown key => the key itself.
template <class... Args>
std::string translate(std::string_view key, Args const&... args) {
    return detail::translateImpl(key, std::vector<std::string>{detail::toArg(args)...});
}

} // namespace Lang

namespace L = Lang;

} // namespace xbf::game
