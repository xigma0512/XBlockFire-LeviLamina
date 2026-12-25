#include "xbf/game/ui/form/watch/TeammateList.h"

#include "xbf/api/Server.h"
#include "xbf/game/core/players/TeammateView.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Lifetime.h"

#include "ll/api/form/SimpleForm.h"
#include "mc/world/actor/player/Player.h"

#include <cstddef>
#include <utility>
#include <vector>

namespace xbf::game::TeammateList {

namespace {
Subs gSubs;

void show(Player& player) {
    ll::form::SimpleForm  form{L::translate("watch.list")};
    std::vector<PlayerId> ids;
    for (auto* mate : TeammateView::choices(player)) {
        ids.push_back(idOf(*mate));
        form.appendButton(nameOf(*mate));
    }
    form.sendTo(player, [ids = std::move(ids)](Player& p, int selection, ll::form::FormCancelReason) {
        TeammateView::listClosed(p);
        if (selection >= 0 && (std::size_t)selection < ids.size()) TeammateView::choose(p, ids[(std::size_t)selection]);
    });
}
} // namespace

void init() { gSubs.add(gameEvents::teammateListRequested(), show); }

void shutdown() { gSubs.clear(); }

} // namespace xbf::game::TeammateList
