#include "xbf/game/ui/form/admin/SettingsForm.h"

#include "xbf/api/Output.h"
#include "xbf/game/core/AdminSettings.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"

#include "ll/api/form/CustomForm.h"
#include "mc/world/actor/player/Player.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>
#include <variant>

namespace xbf::game::SettingsForm {

namespace {
constexpr char const* DEFAULTS = "defaults";

using MatchSettings::Config;
using Values = ll::form::CustomFormResult::value_type;

std::string nameOfField(std::size_t index) { return "f" + std::to_string(index); }

// The slider has only its steps, the file may have a value in between.
int onSlider(Field const& field, int value) {
    int min   = field.range.min / field.unit, max = field.range.max / field.unit;
    int steps = (int)std::lround(((double)value / field.unit - min) / field.step);
    return std::clamp(min + steps * field.step, min, max);
}

// What the client sent. nullopt: not what the form asked for.
std::optional<double> sent(Values const& values, std::string const& name) {
    auto it = values.find(name);
    if (it == values.end()) return std::nullopt;
    if (auto const* number = std::get_if<double>(&it->second)) return std::isfinite(*number) ? std::optional{*number} : std::nullopt;
    if (auto const* number = std::get_if<uint64>(&it->second)) return (double)*number;
    return std::nullopt;
}

// Only what was changed on this page: another admin may have changed the rest in the meantime, and a value between two
// steps of its slider stays.
std::vector<std::function<void(Config&)>> changesOf(Page const& page, Config shown, Values const& values) {
    std::vector<std::function<void(Config&)>> changes;
    if (sent(values, DEFAULTS).value_or(0) != 0) {
        changes.push_back([reset = page.reset](Config& config) { reset(config, Config{}); });
        return changes;
    }
    for (std::size_t i = 0; i < page.fields.size(); ++i) {
        auto const& field = page.fields[i];
        auto        value = sent(values, nameOfField(i));
        if (!value) continue;
        if (field.flag) {
            bool on = *value != 0;
            if (on != field.flag(shown)) changes.push_back([flag = field.flag, on](Config& config) { flag(config) = on; });
            continue;
        }
        int chosen = (int)std::lround(std::clamp<double>(*value, field.range.min / field.unit, field.range.max / field.unit));
        if (chosen == onSlider(field, field.number(shown))) continue;
        changes.push_back([number = field.number, used = chosen * field.unit](Config& config) { number(config) = used; });
    }
    return changes;
}

// The server closes the forms when a match begins, when a round begins and when a player dies. That looks as if the
// player had closed it, but then no other page should come up.
struct Moment {
    std::string phase;
    bool        fighting;
    bool        operator==(Moment const&) const = default;
};
Moment momentOf(Player& player) {
    return {std::string(PhaseManager::getPhase().phaseId()) + (PhaseManager::isPhaseTransitioning() ? "+" : ""), MemberManager::isFighting(player)};
}

void submit(Player& player, Page const& page, Config const& shown, Values const& values) {
    auto changes = changesOf(page, shown, values);
    if (changes.empty()) {
        page.back(player, L::translate("setting.unchanged"));
        return;
    }
    auto result = AdminSettings::change(player, [&](Config& config) {
        for (auto const& change : changes) change(config);
    });
    auto text = cat(result.ok ? FC::Green : FC::Red, result.text);
    sendMessage(player, cat(FC::Gray, page.title, ": ", text));
    for (auto const& note : result.notes) sendMessage(player, cat(FC::Yellow, note));
    if (result.ok) page.back(player, text);
}
} // namespace

void open(Player& player, Page page) {
    if (!isOperator(player)) {
        sendMessage(player, cat(FC::Red, L::translate("menu.no_permission")));
        return;
    }
    Config shown = MatchSettings::get();

    ll::form::CustomForm form{page.title};
    auto note = L::translate(AdminSettings::countsNow() ? "setting.note.now" : "setting.note.next_match");
    form.appendLabel(page.note.empty() ? note : note + "\n" + page.note);
    for (std::size_t i = 0; i < page.fields.size(); ++i) {
        auto const& field = page.fields[i];
        if (field.flag) {
            form.appendToggle(nameOfField(i), field.label, field.flag(shown));
            continue;
        }
        form.appendSlider(
            nameOfField(i),
            field.label,
            field.range.min / field.unit,
            field.range.max / field.unit,
            field.step,
            onSlider(field, field.number(shown))
        );
    }
    form.appendToggle(DEFAULTS, L::translate("setting.defaults"), false);
    form.setSubmitButton(L::translate("setting.save"));
    form.sendTo(
        player,
        [page = std::move(page), shown = std::move(shown), opened = momentOf(player)](
            Player& p, ll::form::CustomFormResult const& values, ll::form::FormCancelReason reason
        ) {
            if (values) submit(p, page, shown, *values);
            else if (reason == ModalFormCancelReason::UserClosed && momentOf(p) == opened) page.back(p, "");
        }
    );
}

} // namespace xbf::game::SettingsForm
