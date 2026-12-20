#include "xbf/game/util/Variable.h"

#include <unordered_map>

namespace xbf::game {

namespace {
std::unordered_map<std::string, VarValue>& store() {
    static std::unordered_map<std::string, VarValue> s;
    return s;
}
} // namespace

std::optional<VarValue> variable(std::string const& name) {
    auto it = store().find(name);
    if (it == store().end()) return std::nullopt;
    return it->second;
}

void clearVariable(std::string const& name) { store().erase(name); }
void resetVariables() { store().clear(); }

void setVariable(std::string const& name, bool value) { store()[name] = value; }
void setVariable(std::string const& name, std::string value) { store()[name] = std::move(value); }
void setVariable(std::string const& name, char const* value) { store()[name] = std::string(value); }
void detail::setVariableNumber(std::string const& name, double value) { store()[name] = value; }

double variableNumber(std::string const& name, double fallback) {
    auto v = variable(name);
    if (!v) return fallback;
    if (auto* d = std::get_if<double>(&*v)) return *d == 0.0 ? fallback : *d; // JS `variable(k) || fallback`
    return fallback;
}

bool variableBool(std::string const& name, bool fallback) {
    auto v = variable(name);
    if (!v) return fallback;
    if (auto* b = std::get_if<bool>(&*v)) return *b;
    return fallback;
}

std::string variableString(std::string const& name, std::string const& fallback) {
    auto v = variable(name);
    if (!v) return fallback;
    if (auto* s = std::get_if<std::string>(&*v)) return *s;
    return fallback;
}

} // namespace xbf::game
