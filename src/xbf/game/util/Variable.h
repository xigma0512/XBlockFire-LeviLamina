#pragma once

#include <optional>
#include <string>
#include <type_traits>
#include <variant>

namespace xbf::game {

// utils/Variable.ts: global in-memory string-keyed store.
using VarValue = std::variant<double, bool, std::string>;

std::optional<VarValue> variable(std::string const& name);
void                    clearVariable(std::string const& name);
void                    resetVariables();

void setVariable(std::string const& name, bool value);
void setVariable(std::string const& name, std::string value);
void setVariable(std::string const& name, char const* value);
template <class T>
    requires(std::is_arithmetic_v<T> && !std::is_same_v<T, bool>)
void setVariable(std::string const& name, T value);

// Typed readers mirroring `variable(k) || fallback` / `as string`.
double      variableNumber(std::string const& name, double fallback = 0.0);
bool        variableBool(std::string const& name, bool fallback = false);
std::string variableString(std::string const& name, std::string const& fallback = {});

namespace detail {
void setVariableNumber(std::string const& name, double value);
}

template <class T>
    requires(std::is_arithmetic_v<T> && !std::is_same_v<T, bool>)
void setVariable(std::string const& name, T value) {
    detail::setVariableNumber(name, static_cast<double>(value));
}

} // namespace xbf::game
