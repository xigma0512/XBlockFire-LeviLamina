#pragma once

#include <optional>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <variant>

namespace xbf::game {

using VarValue = std::variant<double, bool, std::string>;

// In-memory string-keyed store; one per room.
class Variables {
public:
    [[nodiscard]] std::optional<VarValue> get(std::string const& name) const;
    void                                  reset() { mValues.clear(); }

    void set(std::string const& name, bool value) { mValues[name] = value; }
    void set(std::string const& name, std::string value) { mValues[name] = std::move(value); }
    void set(std::string const& name, char const* value) { mValues[name] = std::string(value); }
    template <class T>
        requires(std::is_arithmetic_v<T> && !std::is_same_v<T, bool>)
    void set(std::string const& name, T value) {
        mValues[name] = static_cast<double>(value);
    }

    // Typed readers mirroring `get(k) || fallback` / `as string`.
    [[nodiscard]] double      number(std::string const& name, double fallback = 0.0) const;
    [[nodiscard]] bool        boolean(std::string const& name, bool fallback = false) const;
    [[nodiscard]] std::string text(std::string const& name, std::string const& fallback = {}) const;

private:
    std::unordered_map<std::string, VarValue> mValues;
};

} // namespace xbf::game
