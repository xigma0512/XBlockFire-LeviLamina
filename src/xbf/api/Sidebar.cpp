#include "xbf/api/Sidebar.h"

#include "xbf/api/Server.h"

#include "mc/network/MinecraftPacketIds.h"
#include "mc/network/MinecraftPackets.h"
#include "mc/network/packet/RemoveObjectivePacket.h"
#include "mc/network/packet/SetDisplayObjectivePacket.h"
#include "mc/network/packet/SetScorePacket.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/level/Level.h"
#include "mc/world/scores/Objective.h"
#include "mc/world/scores/ObjectiveSortOrder.h"
#include "mc/world/scores/Scoreboard.h"
#include "mc/world/scores/ScoreboardId.h"

#include <memory>
#include <optional>

namespace xbf {

namespace {
constexpr char const*  OBJECTIVE = "xblockfire_own_sidebar"; // only the clients know it
constexpr std::int64_t FIRST_ID  = 2'000'000'000;            // clear of the server's scoreboard and of setPlayerList()
constexpr int          TOP_SCORE = 100;                      // the score sorts the rows

template <class Packet>
std::shared_ptr<Packet> make(MinecraftPacketIds id) {
    return std::static_pointer_cast<Packet>(MinecraftPackets::createPacket(id));
}

// Whether the client has this row at this place already.
bool has(std::vector<ListRow> const& rows, std::size_t at, std::int64_t id) { return at < rows.size() && rows[at].id == id; }

void setId(ScoreboardId& to, ListRow const& row) {
    to.mRawID       = FIRST_ID + row.id;
    to.mIdentityDef = nullptr;
}
} // namespace

void setSidebar(Player& player, std::string const& title, std::vector<ListRow> const& before, std::vector<ListRow> const& rows) {
    if (before.empty() || rows.empty()) {
        auto remove            = make<RemoveObjectivePacket>(MinecraftPacketIds::RemoveObjective);
        remove->mObjectiveName = OBJECTIVE;
        remove->sendTo(player);
        if (rows.empty()) return;

        auto show                   = make<SetDisplayObjectivePacket>(MinecraftPacketIds::SetDisplayObjective);
        show->mDisplaySlotName      = "sidebar";
        show->mObjectiveName        = OBJECTIVE;
        show->mObjectiveDisplayName = title;
        show->mCriteriaName         = "dummy";
        show->mSortOrder            = ObjectiveSortOrder::Descending;
        show->sendTo(player);
    } else {
        auto gone = make<SetScorePacket>(MinecraftPacketIds::SetScore);
        for (std::size_t i = 0; i < before.size(); ++i) {
            if (has(rows, i, before[i].id)) continue;
            RemoveScore entry;
            setId(*entry.mScoreboardId, before[i]);
            entry.mObjectiveName = std::optional<std::string>(OBJECTIVE);
            gone->mScoreInfo->push_back(entry);
        }
        if (!gone->mScoreInfo->empty()) gone->sendTo(player);
    }

    auto added = make<SetScorePacket>(MinecraftPacketIds::SetScore);
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (has(before, i, rows[i].id)) continue;
        ChangeFakePlayerScore entry;
        setId(*entry.mScoreboardId, rows[i]);
        entry.mObjectiveName  = OBJECTIVE;
        entry.mScoreValue     = TOP_SCORE - (int)i;
        entry.mFakePlayerName = rows[i].text;
        added->mScoreInfo->push_back(entry);
    }
    if (!added->mScoreInfo->empty()) added->sendTo(player);
}

void removeSavedSidebar() {
    auto* lv = level();
    if (!lv) return;
    auto& scoreboard = lv->getScoreboard();
    if (auto* objective = scoreboard.getObjective("xblockfire_sidebar")) scoreboard.removeObjective(objective);
}

} // namespace xbf
