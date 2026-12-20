#include "xbf/api/Sidebar.h"

#include "xbf/api/Server.h"

#include "mc/world/level/Level.h"
#include "mc/world/scores/Objective.h"
#include "mc/world/scores/ObjectiveCriteria.h"
#include "mc/world/scores/ObjectiveSortOrder.h"
#include "mc/world/scores/PlayerScoreSetFunction.h"
#include "mc/world/scores/ScoreInfo.h"
#include "mc/world/scores/Scoreboard.h"
#include "mc/world/scores/ScoreboardId.h"
#include "mc/world/scores/ScoreboardOperationResult.h"

#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace xbf {

namespace {
std::vector<ScoreboardId> participants(Objective const& obj) {
    std::vector<ScoreboardId> ids;
    for (auto const& [id, score] : *obj.mScores) ids.push_back(id);
    return ids;
}

constexpr const char* kObjective = "xblockfire_sidebar";

Objective* ensureObjective(Scoreboard& sb, std::string const& title) {
    Objective* obj = sb.getObjective(kObjective);
    if (!obj) {
        auto* criteria = sb.getCriteria(Scoreboard::DEFAULT_CRITERIA());
        if (!criteria) return nullptr;
        obj = sb.addObjective(kObjective, title, *criteria);
        if (!obj) return nullptr;
    }
    if (*obj->mDisplayName != title) *obj->mDisplayName = title;
    return obj;
}
} // namespace

void setSidebar(std::string const& title, std::vector<std::string> const& lines) {
    auto* lv = level();
    if (!lv) return;
    auto& sb  = lv->getScoreboard();
    auto* obj = ensureObjective(sb, title);
    if (!obj) return;
    sb.setDisplayObjective(Scoreboard::DISPLAY_SLOT_SIDEBAR(), *obj, ObjectiveSortOrder::Descending);

    // Desired: line text -> score (first line highest). Duplicate lines collapse (later one wins).
    std::unordered_map<std::string, int> desired;
    int                                  score = (int)lines.size();
    for (auto const& line : lines) desired[line] = score--;

    // Remove participants that are no longer present.
    for (auto const& id : participants(*obj)) {
        bool keep = false;
        for (auto const& [text, s] : desired) {
            auto const& lineId = sb.getScoreboardId(text);
            if (lineId == id) {
                keep = true;
                break;
            }
        }
        if (!keep) sb.resetPlayerScore(id, *obj);
    }

    for (auto const& [text, s] : desired) {
        ScoreboardId id = sb.getScoreboardId(text);
        if (id == ScoreboardId::INVALID()) id = sb.createScoreboardId(text);
        auto info = obj->getPlayerScore(id);
        if (info.mValid && info.mValue == s) continue;
        ScoreboardOperationResult result{};
        sb.modifyPlayerScore(result, id, *obj, s, PlayerScoreSetFunction::Set);
    }
}

void clearSidebar() {
    auto* lv = level();
    if (!lv) return;
    auto& sb  = lv->getScoreboard();
    auto* obj = sb.getObjective(kObjective);
    if (!obj) return;
    for (auto const& id : participants(*obj)) sb.resetPlayerScore(id, *obj);
}

} // namespace xbf
