// The parts of the plugin that are nothing but engine and client: the shop, the results, the x-ray.

#include "FakeApi.h"

#include "xbf/game/command/CommandRegistry.h"
#include "xbf/game/ui/Ui.h"
#include "xbf/game/ui/form/lobby/LobbyMenuListener.h"
#include "xbf/game/ui/form/results/MatchResults.h"
#include "xbf/game/ui/hud/views/WeaponView.h"
#include "xbf/xray/TeamXray.h"

namespace xbf::game::CommandRegistry {
void init() {}
void shutdown() {}
} // namespace xbf::game::CommandRegistry

namespace xbf::game::Ui {
void init() { // without the shop
    LobbyMenuListener::init();
    WeaponView::init();
}
void shutdown() {
    WeaponView::shutdown();
    LobbyMenuListener::shutdown();
}
} // namespace xbf::game::Ui

namespace xbf::game::MatchResults {
void show(MatchFinishedEvent const&) {}
} // namespace xbf::game::MatchResults

namespace {
std::function<xbf::xray::Team(Player&)>       gTeam;
std::function<bool(Player&)>                  gAlive;
std::function<std::vector<::Actor*>(Player&)> gExtra;
xbf::xray::HiddenTest                         gHidden;
xbf::xray::GroupOf                            gGroup;
} // namespace

namespace xbf::xray {
void init(
    std::function<Team(Player&)>                  team,
    std::function<bool(Player&)>                  alive,
    std::function<std::vector<::Actor*>(Player&)> extra,
    HiddenTest                                    hidden,
    GroupOf                                       group
) {
    gTeam   = std::move(team);
    gAlive  = std::move(alive);
    gExtra  = std::move(extra);
    gHidden = std::move(hidden);
    gGroup  = std::move(group);
}
void shutdown() {
    gTeam   = {};
    gAlive  = {};
    gExtra  = {};
    gHidden = {};
    gGroup  = {};
}
} // namespace xbf::xray

namespace fake {
int xrayMark(Player& viewer, Player& target) {
    return gAlive(target) && gGroup(viewer) == gGroup(target) ? xbf::xray::markFor(gTeam(viewer), gTeam(target), false) : 0;
}
bool xrayHidden(Player& viewer, Vec3 const& from, Vec3 const& to) { return gHidden(viewer, from, to); }
std::size_t xrayExtras(Player& viewer) { return gTeam(viewer) == xbf::xray::Team::None ? 0 : gExtra(viewer).size(); }
} // namespace fake
