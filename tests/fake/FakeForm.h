#pragma once

#include "FakeApi.h"

#include "mc/network/packet/ModalFormCancelReason.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

namespace ll::form {
using FormCancelReason        = std::optional<ModalFormCancelReason>;
using CustomFormElementResult = std::variant<std::monostate, std::uint64_t, double, std::string>;
using CustomFormResult        = std::optional<std::unordered_map<std::string, CustomFormElementResult>>;
} // namespace ll::form

namespace fake {

// The last form a player was sent, see Actor::form.
struct Form {
    struct Field { // a slider, or a switch from 0 to 1
        std::string name, text;
        double      min, max, step, value;
    };
    std::string              title, content;
    std::vector<std::string> buttons;
    std::vector<Field>       fields;

    std::function<void(Player&, int, ll::form::FormCancelReason)>                               onButton;
    std::function<void(Player&, ll::form::CustomFormResult const&, ll::form::FormCancelReason)> onValues;
};

} // namespace fake
