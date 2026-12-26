#include "xbf/game/ui/form/lobby/MenuPages.h"

#include "xbf/game/command/handlers/Rooms.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/form/common/CardText.h"
#include "xbf/game/ui/form/lobby/TeamLists.h"
#include "xbf/game/util/Lang.h"

#include "ll/api/form/SimpleForm.h"
#include "mc/world/actor/player/Player.h"

#include <array>
#include <iterator>
#include <memory>
#include <utility>

namespace xbf::game::MenuPages {

namespace {

// ---- must match tools/rp/gen_shop_form.py ----
constexpr char const* TITLE_MARKER_TEAM     = "§s§h§o§p§2§r";
constexpr char const* TITLE_MARKER_MENU     = "§s§h§o§p§1§r";
constexpr char const* TITLE_MARKER_HEADINGS = "§3§r"; // after MENU: with the column headings
constexpr char        COLUMNS[]             = {COLUMN_1, COLUMN_2, COLUMN_3, COLUMN_4};
constexpr std::size_t CARD_ROWS             = 5; // Layout::Columns is not split up: at most five cards in a column
constexpr std::size_t PAGE_CARDS            = std::size(COLUMNS) * CARD_ROWS;

constexpr char const* ICON_SPECTATOR = "textures/items/ender_eye";
constexpr char const* ICON_DEFENDER  = "textures/items/defuser";

constexpr std::array<TeamEnum, 3> kAllTeams = {TeamEnum::Attacker, TeamEnum::Defender, TeamEnum::Spectator};

std::string marker(Layout layout) {
    switch (layout) {
    case Layout::Teams: return TITLE_MARKER_TEAM;
    case Layout::Columns: return cat(TITLE_MARKER_MENU, TITLE_MARKER_HEADINGS);
    case Layout::Rows: return TITLE_MARKER_MENU;
    }
    return TITLE_MARKER_MENU;
}

void showList(Player& player, std::shared_ptr<List const> list, std::size_t from) {
    auto        cards = list->fixed;
    std::size_t room  = PAGE_CARDS - cards.size();
    if (list->items.size() > room) {
        --room;
        std::size_t next = from + room < list->items.size() ? from + room : 0;
        cards.push_back({L::translate("menu.next"), "", ICON_BACK, [list, next](Player& p) { showList(p, list, next); }});
    }
    for (std::size_t i = from; i < list->items.size() && i < from + room; ++i) cards.push_back(list->items[i]);
    for (std::size_t i = 0; i < cards.size(); ++i) cards[i].column = COLUMNS[i % std::size(COLUMNS)];
    show(player, Layout::Rows, list->title, list->body, cards);
}

} // namespace

void show(
    Player&                         player,
    Layout                          layout,
    std::string const&              title,
    std::string const&              body,
    std::vector<Card> const&        cards,
    std::vector<std::string> const& texts
) {
    ll::form::SimpleForm form{marker(layout) + title, body};
    for (auto const& card : cards) {
        auto state = card.unavailable ? CardState::Unavailable : card.current ? CardState::Owned : CardState::Available;
        form.appendButton(
            cardText(card.column, state, card.name, card.detail, card.nameColor, card.detailColor), card.icon, "path"
        );
    }
    for (auto const& text : texts) form.appendButton(text);
    form.sendTo(player, [cards](Player& p, int selection, ll::form::FormCancelReason) {
        if (selection >= 0 && (std::size_t)selection < cards.size()) cards[(std::size_t)selection].onClick(p);
    });
}

void show(Player& player, List list) { showList(player, std::make_shared<List const>(std::move(list)), 0); }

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
    if (PhaseManager::inLobby()) return MemberManager::chosenTeam(player);
    if (!MemberManager::includePlayer(player)) return std::nullopt;
    return MemberManager::getPlayerTeam(player);
}

TeamCounts countTeams() {
    auto names = TeamLists::collect();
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
