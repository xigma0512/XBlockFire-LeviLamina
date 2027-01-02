#include "xbf/game/ui/hud/components/WatchHud.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/game/combat/weapon/systems/grenade/FlashGlow.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/phase/deathmatch/Action.h"
#include "xbf/game/core/players/TeammateView.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/hud/components/KillFeed.h"
#include "xbf/game/ui/hud/drivers/HudDriver.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Lifetime.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <unordered_map>

namespace xbf::game::WatchHud {

namespace {
// WATCH_... in tools/rp/gen_rp.py. Nothing of them is drawn.
constexpr const char* BAR    = "§u§1§r"; // one line
constexpr const char* KILLER = "§u§2§r"; // below the heading "killer"
constexpr const char* CAUSE  = "§u§3§r"; // below the heading "cause of death"
// The same with a second line, the countdown to the respawn.
constexpr const char* KILLER_2 = "§u§5§r";
constexpr const char* CAUSE_2  = "§u§6§r";
constexpr const char* DARK   = "§u§4§";  // and one of the steps, until the picture is black
constexpr const char* STEPS  = "0123456789abcdef";
constexpr int         STEP   = 2; // ticks
constexpr const char* WHITE       = "§u§7§"; // and two hexadecimal digits: the flash that blinds the teammate
constexpr int         WHITE_STEPS = 32;

constexpr int KEEP = 2; // ticks; sent again every tick

struct Card {
    bool        killer; // or another cause
    std::string text;
};
std::unordered_map<PlayerId, Card> gCards; // of those who have just died
Subs                               gSubs;

std::string coloredName(Player& player) {
    return cat(teamColor(MemberManager::getPlayerTeam(player)), nameOf(player), FC::Reset);
}

Card cardOf(DeathCountedEvent const& ev) {
    auto weapon = KillFeed::weaponName(ev.weapon);
    if (ev.attacker && ev.attacker != &ev.dead) {
        auto text = coloredName(*ev.attacker);
        if (!weapon.empty()) text += cat("  ", FC::Gray, weapon);
        if (ev.headshot) text += cat(" ", FC::White, KillFeed::HEADSHOT_ICON);
        return {true, text};
    }
    if (ev.attacker) return {false, L::translate("hud.death.own", weapon)};
    if (ev.weapon == "c4") return {false, L::translate("hud.death.c4")};
    return {false, weapon.empty() ? L::translate("hud.death.accident") : weapon};
}

std::string darkAfter(int ticks) {
    return cat(DARK, std::string(1, STEPS[std::min(ticks / STEP, 15)]), FC::Reset);
}

std::string whiteOf(Player& mate) {
    int step = (int)std::ceil(WHITE_STEPS * FlashGlow::whiteness(mate)) - 1;
    return step < 0 ? std::string() : cat(WHITE, std::string(1, STEPS[step / 16]), "§", std::string(1, STEPS[step % 16]), FC::Reset);
}

// "" when the player does not come back by themself.
std::string countdownOf(Player& player) {
    auto& phase = Rooms::of(player).phases().getPhase();
    if (phase.phaseId() != DeathmatchPhaseEnum::Action) return {};
    auto ticks = static_cast<DeathmatchActionPhase&>(phase).ticksUntilRespawn(idOf(player));
    return ticks ? L::translate("deathmatch.respawn_in", std::max(1, (*ticks + 19) / 20)) : std::string();
}

std::string panelOf(Player& player, int age) {
    auto const& card      = gCards[idOf(player)];
    auto        countdown = countdownOf(player);
    if (countdown.empty()) return cat(darkAfter(age), card.killer ? KILLER : CAUSE, card.text);
    return cat(darkAfter(age), card.killer ? KILLER_2 : CAUSE_2, card.text, "\n", countdown);
}

std::string barOf(Player& player) {
    auto* mate = TeammateView::watchedBy(player);
    auto  text = cat(mate ? whiteOf(*mate) : "", BAR, mate ? L::translate("hud.watching", coloredName(*mate)) : L::translate("hud.watching.nobody"));
    if (auto countdown = countdownOf(player); !countdown.empty()) text += cat("  ", countdown);
    return text;
}

void show() {
    for (auto* player : allPlayers()) {
        if (!MemberManager::includePlayer(*player)) continue;
        if (!TeammateView::isActive(*player)) continue;
        std::string text;
        if (auto age = TeammateView::deathAge(*player)) {
            text = panelOf(*player, *age);
        } else if (TeammateView::watchedBy(*player) || (gameModeOf(*player) == GameMode::Spectator && hasLivingBody(*player))) {
            text = barOf(*player);
        }
        if (text.empty()) continue;
        HudDriver::pushSubtitle(*player, text, KEEP, "watching");
        HudDriver::sendTitles(*player); // the white screen belongs to the teammate whom the player sees from this tick on
    }
    std::erase_if(gCards, [](auto const& card) {
        auto* player = findPlayer(card.first);
        return !player || !TeammateView::deathAge(*player);
    });
}
} // namespace

void init() {
    gSubs.add(gameEvents::deathCounted(), [](DeathCountedEvent const& ev) { gCards[idOf(ev.dead)] = cardOf(ev); });
    gSubs.add(events::tick(), show); // not phaseTicked(): there is none for some ticks when the phase changes
}

void shutdown() {
    gSubs.clear();
    gCards.clear();
}

} // namespace xbf::game::WatchHud
