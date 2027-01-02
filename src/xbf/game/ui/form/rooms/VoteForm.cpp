#include "xbf/game/ui/form/rooms/VoteForm.h"

#include "xbf/api/Forms.h"
#include "xbf/api/Items.h"
#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/SimulatedPlayers.h"
#include "xbf/game/core/MapVote.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/settings/MatchSettings.h"
#include "xbf/game/ui/form/admin/AdminPage.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/world/MapRegister.h"

#include "mc/world/actor/player/Player.h"
#include "mc/world/item/ItemStack.h"

namespace xbf::game::VoteForm {

namespace {
constexpr int ITEM_SLOT   = 8;
constexpr int RETRY_DELAY = 20; // the client refuses a form while chat or another screen is open

using AdminPage::Place;
} // namespace

void open(Player& player) {
    auto choices = MapVote::choices(player);
    if (choices.empty()) return;

    constexpr Place COLUMNS[] = {Place::Column1, Place::Column2, Place::Column3};
    AdminPage::Page page{.result = L::translate("vote.note"), .title = L::translate("vote.title")};
    for (std::size_t i = 0; i < choices.size() && i < std::size(COLUMNS); ++i) {
        auto const& choice = choices[i];
        page.cards.push_back(
            {.place   = COLUMNS[i],
             .name    = MapRegister::getMap(choice.map).shortName,
             .onClick = [map = choice.map](Player& p) {
                 if (MapVote::cast(p, map)) open(p); // the counts, and the chance to change
             },
             .detail = L::translate(choice.own ? "vote.own" : "vote.count", choice.votes),
             .state  = choice.own ? CardState::Owned : CardState::Available}
        );
    }
    page.onBusy = [](Player& p) {
        scheduler().runTimeout(
            [id = idOf(p)] {
                if (auto* again = findPlayer(id)) open(*again);
            },
            RETRY_DELAY
        );
    };
    AdminPage::show(player, page);
}

void start(RoomId room) {
    for (auto* player : Rooms::get(room).players()) {
        if (isSimulated(*player)) continue;
        closeAllForms(*player); // the results
        setSlot(*player, ITEM_SLOT, makeItem(ItemSpec{
                                        .type     = ItemIds::MapVote,
                                        .nameTag  = L::translate("vote.item"),
                                        .lockMode = ItemLockMode::LockInSlot,
                                    }));
        sendMessage(*player, L::translate("vote.announce", MatchSettings::get().rooms.voteSeconds));
        // Not in the same tick: the client would close the new one with the old.
        scheduler().runTimeout(
            [id = idOf(*player)] {
                if (auto* p = findPlayer(id)) open(*p);
            },
            2
        );
    }
}

void end(RoomId room) {
    for (auto* player : Rooms::get(room).players()) {
        if (isSimulated(*player)) continue;
        closeAllForms(*player);
        clearItemType(*player, ItemIds::MapVote);
    }
}

} // namespace xbf::game::VoteForm
