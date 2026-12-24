// The parts of the plugin that are nothing but engine and client: commands, forms, the x-ray.

#include "xbf/game/command/CommandRegistry.h"
#include "xbf/game/ui/Ui.h"
#include "xbf/game/ui/form/results/MatchResults.h"
#include "xbf/xray/TeamXray.h"

namespace xbf::game::CommandRegistry {
void init() {}
void shutdown() {}
} // namespace xbf::game::CommandRegistry

namespace xbf::game::Ui {
void init() {}
void shutdown() {}
} // namespace xbf::game::Ui

namespace xbf::game::MatchResults {
void show(MatchFinishedEvent const&) {}
} // namespace xbf::game::MatchResults

namespace xbf::xray {
void init(std::function<Team(Player&)>, std::function<bool(Player&)>, std::function<std::vector<Actor*>(Player&)>) {}
void shutdown() {}
} // namespace xbf::xray
