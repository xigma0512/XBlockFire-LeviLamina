#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/settings/MatchSettings.h"

#include <functional>
#include <string>
#include <vector>

// A page of match.json as a form with switches and sliders.
namespace xbf::game::SettingsForm {

// Either a number (slider) or a flag (switch).
struct Field {
    std::string                                 label;
    std::function<int&(MatchSettings::Config&)>  number;
    MatchSettings::Range                        range{};
    int                                         step = 1;
    int                                         unit = 1; // what one on the slider is in the file: 60 = minutes for seconds
    std::function<bool&(MatchSettings::Config&)> flag;
};

struct Page {
    std::string        title;
    std::string        note; // may be empty
    std::vector<Field> fields;
    // Puts the defaults in, from a config that has all of them.
    std::function<void(MatchSettings::Config& config, MatchSettings::Config const& defaults)> reset;
    // Where the page came from; `result` is to be shown there, empty when nothing was changed.
    std::function<void(Player&, std::string const& result)> back;
};

void open(Player& player, Page page);

} // namespace xbf::game::SettingsForm
