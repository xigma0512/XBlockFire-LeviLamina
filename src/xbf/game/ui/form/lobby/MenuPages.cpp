#include "xbf/game/ui/form/lobby/MenuPages.h"

#include "xbf/game/command/handlers/Rooms.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/form/common/CardText.h"
#include "xbf/game/ui/form/lobby/TeamLists.h"
#include "xbf/game/util/Lang.h"

#include "ll/api/form/SimpleForm.h"
#include "mc/world/actor/player/Player.h"

#include <array>

namespace xbf::game::MenuPages {

namespace {

// ---- must match tools/rp/gen_shop_form.py ----
constexpr char const* TITLE_MARKER = "§s§h§o§p§2§r";
constexpr char        COLUMN       = 'E';

constexpr char const* ICON_SPECTATOR = "textures/items/ender_eye";
constexpr char const* ICON_DEFENDER  = "textures/items/defuser";

constexpr std::array<TeamEnum, 3> kAllTeams = {TeamEnum::Attacker, TeamEnum::Defender, TeamEnum::Spectator};

} // namespace

void show(
    Player&                         player,
    std::string const&              title,
    std::string const&              body,
    std::vector<Card> const&        cards,
    std::vector<std::string> const& texts
) {
    ll::form::SimpleForm form{TITLE_MARKER + title, body};
    for (auto const& card : cards) {
        auto state = card.current ? CardState::Owned : CardState::Available;
        form.appendButton(cardText(COLUMN, state, card.name, card.detail, card.nameColor, FC::Gray), card.icon, "path");
    }
    for (auto const& text : texts) form.appendButton(text);
    form.sendTo(player, [cards](Player& p, int selection, ll::form::FormCancelReason) {
        if (selection >= 0 && (std::size_t)selection < cards.size()) cards[(std::size_t)selection].onClick(p);
    });
}

char const* teamIcon(TeamEnum team) {
    switch (team) {
    case TeamEnum::Attacker: return ICON_ATTACKER;
    case TeamEnum::Defender: return ICON_DEFENDER;
    case TeamEnum::Spectator: return ICON_SPECTATOR;
    }
    return ICON_SPECTATOR;
}

std::string teamName(TeamEnum team) { return L::translate(std::string("team.") + toString(team)); }

std::optional<TeamEnum> shownTeam(Player& player) {
    if (Rooms::of(player).phases().inLobby()) return MemberManager::chosenTeam(player);
    if (!MemberManager::includePlayer(player)) return std::nullopt;
    return MemberManager::getPlayerTeam(player);
}

TeamCounts countTeams(Room& room) {
    auto names = TeamLists::collect(room);
    return {names.attackers.size(), names.defenders.size(), names.spectators.size(), names.undecided.size()};
}

std::vector<Card> teamCards(
    std::optional<TeamEnum>                          current,
    std::optional<TeamCounts>                        counts,
    std::function<void(Player&, std::string const&)> choose
) {
    std::vector<Card> cards;
    for (auto team : kAllTeams) {
        cards.push_back(
            {teamName(team),
             counts ? L::translate("menu.team.members", counts->of(team)) : std::string(),
             teamIcon(team),
             [choose, name = std::string(toString(team))](Player& p) { choose(p, name); },
             current == team,
             teamColor(team)}
        );
    }
    cards.push_back(
        {L::translate("team.auto"),
         L::translate("menu.team.auto.sub"),
         ICON_AUTO,
         [choose](Player& p) { choose(p, RoomCommand::AUTO_TEAM); },
         !current}
    );
    return cards;
}

} // namespace xbf::game::MenuPages
