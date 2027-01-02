#include "xbf/game/util/Variable.h"

namespace xbf::game {

std::optional<VarValue> Variables::get(std::string const& name) const {
    auto it = mValues.find(name);
    if (it == mValues.end()) return std::nullopt;
    return it->second;
}

double Variables::number(std::string const& name, double fallback) const {
    auto v = get(name);
    if (!v) return fallback;
    if (auto* d = std::get_if<double>(&*v)) return *d == 0.0 ? fallback : *d; // 0 counts as unset
    return fallback;
}

bool Variables::boolean(std::string const& name, bool fallback) const {
    auto v = get(name);
    if (!v) return fallback;
    if (auto* b = std::get_if<bool>(&*v)) return *b;
    return fallback;
}

std::string Variables::text(std::string const& name, std::string const& fallback) const {
    auto v = get(name);
    if (!v) return fallback;
    if (auto* s = std::get_if<std::string>(&*v)) return *s;
    return fallback;
}

} // namespace xbf::game
