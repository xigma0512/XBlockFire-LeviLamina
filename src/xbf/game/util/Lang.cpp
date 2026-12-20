#include "xbf/game/util/Lang.h"

#include "xbf/game/settings/lang/zh_TW.h"

#include <cstdio>

namespace xbf::game::Lang::detail {

std::string numberToString(double v) {
    if (std::isnan(v)) return "NaN";
    if (std::isinf(v)) return v < 0 ? "-Infinity" : "Infinity";
    if (v == std::floor(v) && std::fabs(v) < 1e15) return std::to_string(static_cast<long long>(v));
    char buf[64];
    for (int prec = 1; prec <= 17; ++prec) {
        std::snprintf(buf, sizeof(buf), "%.*g", prec, v);
        if (std::strtod(buf, nullptr) == v) break;
    }
    return buf;
}

std::string translateImpl(std::string_view key, std::vector<std::string> const& args) {
    auto const& dict = zh_TW();
    auto        it   = dict.find(std::string(key));
    if (it == dict.end() || it->second.empty()) return std::string(key);

    std::string text = it->second;
    for (size_t i = 0; i < args.size(); ++i) {
        std::string const token = "%" + std::to_string(i + 1);
        size_t            pos   = 0;
        while ((pos = text.find(token, pos)) != std::string::npos) {
            text.replace(pos, token.size(), args[i]);
            pos += args[i].size();
        }
    }
    return text;
}

} // namespace xbf::game::Lang::detail
