#include "xbf/game/ui/hud/components/KillFeed.h"

#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/Server.h"
#include "xbf/game/core/shop/ShopCatalog.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"

#include <algorithm>
#include <deque>

namespace xbf::game::KillFeed {

namespace {
constexpr int    LINE_TICKS = 10 * 20;
constexpr size_t MAX_LINES  = 5; // FEED_LINES in tools/rp/gen_rp.py, which puts the sidebar right below
// The last 2.5 seconds of a line: it fades out in steps.
constexpr int FADE_STEPS = 10;
constexpr int STEP_TICKS = 5;
// font/glyph_E2.png of the resource pack, drawn by tools/rp/gen_glyphs.py
constexpr const char* C4_ICON        = "\xEE\x88\x80"; // \uE200
constexpr const char* EXPLOSION_ICON = "\xEE\x88\x81"; // \uE201
constexpr const char* HEADSHOT_ICON  = "\xEE\x88\x82"; // \uE202

struct Line {
    std::string             text;
    PlayerId                victim;
    std::optional<PlayerId> killer;
    std::uint64_t           expireTick;
};
std::deque<Line> lines;
std::string      shownLevels; // of all lines, as the players have them
std::uint64_t    sendTick = 0; // the last tick that asked for a send()

// 0 = solid ... FADE_STEPS - 1 = nearly gone, one digit per line.
std::string fadeLevels() {
    std::string levels;
    for (auto const& line : lines) {
        int steps  = ((int)(line.expireTick - scheduler().currentTick()) + STEP_TICKS - 1) / STEP_TICKS; // left to go
        levels    += std::to_string(FADE_STEPS - std::clamp(steps, 1, FADE_STEPS));
    }
    return levels;
}

// Tells the resource pack how to draw line `index`. Format codes only: nothing of it is drawn. Must match feed_level_marker
// and feed_own_marker in tools/rp/gen_rp.py.
std::string markers(size_t index, char level, bool own) {
    auto line = cat("§", std::to_string(index));
    return cat("§1", line, "§", std::string(1, level), FC::Reset, own ? cat("§a", line, FC::Reset) : std::string());
}

size_t characters(std::string const& text) {
    return (size_t)std::ranges::count_if(text, [](char c) { return (c & 0xC0) != 0x80; }); // UTF-8
}

// The lines from `first` on, as this player sees them.
std::string textFor(PlayerId id, size_t first) {
    std::string hidden, text;
    for (size_t i = first; i < lines.size(); ++i) {
        hidden += markers(i - first, shownLevels[i], lines[i].victim == id || lines[i].killer == id);
        if (!text.empty()) text += cat("\n\n", FC::Reset); // the resource pack counts on the empty line
        text += lines[i].text;
    }
    return hidden + text;
}

// As many of the newest lines as the client accepts.
std::string textFor(PlayerId id) {
    size_t first = 0;
    auto   text  = textFor(id, first);
    while (characters(text) > BOSS_BAR_TEXT_MAX) text = textFor(id, ++first);
    return text;
}

// `fadeOnly`: the lines are the same as before.
void send(bool fadeOnly) {
    shownLevels = fadeLevels();
    for (auto* player : allPlayers()) {
        auto text = textFor(idOf(*player));
        if (fadeOnly) changeBossBarText(*player, text);
        else setBossBarText(*player, text);
    }
}

void update() {
    size_t before = lines.size();
    while (!lines.empty() && lines.front().expireTick <= scheduler().currentTick()) lines.pop_front();
    bool fadeOnly = lines.size() == before;
    if (!fadeOnly || fadeLevels() != shownLevels) send(fadeOnly);
}

void push(std::string const& line, PlayerId victim, std::optional<PlayerId> killer = std::nullopt) {
    if (lines.size() >= MAX_LINES) lines.pop_front();
    lines.push_back(Line{line, victim, killer, scheduler().currentTick() + LINE_TICKS});
    // A grenade kills several players in one tick: once for all of them, the clients build the bar anew each time.
    if (auto now = scheduler().currentTick(); sendTick != now) {
        sendTick = now;
        scheduler().run([] { send(false); });
    }
    for (int step = 0; step < FADE_STEPS; ++step) scheduler().runTimeout(update, LINE_TICKS - step * STEP_TICKS);
}

std::string coloredName(Player& player) {
    return cat(teamColor(MemberManager::getPlayerTeam(player)), nameOf(player));
}

std::string weaponName(std::string const& weapon) {
    if (auto const* product = ShopCatalogLookup::getProduct(weapon)) return product->name;
    // U+E203 of font/glyph_E2.png (tools/rp/gen_glyphs.py)
    return weapon == "knife" ? cat(FC::White, "\xEE\x88\x83", FC::Gray) : weapon;
}

// "attacker kills victim (weapon skull)"; the skull marks a headshot
void pushKill(Player& deadPlayer, Player& attacker, DeathCountedEvent const& ev) {
    auto line = &attacker == &deadPlayer ? L::translate("killfeed.suicide", coloredName(deadPlayer))
                                         : L::translate("killfeed.kill", coloredName(attacker), coloredName(deadPlayer));
    if (!ev.weapon.empty()) {
        auto headshot = ev.headshot ? cat(" ", FC::White, HEADSHOT_ICON, FC::Gray) : std::string();
        line += cat(" ", FC::Gray, "(", weaponName(ev.weapon), headshot, ")");
    }
    push(line, idOf(deadPlayer), idOf(attacker));
}

// "victim (weapon)": the thrower has left, or is not known
void pushUncreditedDeath(Player& deadPlayer, std::string const& weapon) {
    push(cat(coloredName(deadPlayer), " ", FC::Gray, "(", weaponName(weapon), ")"), idOf(deadPlayer));
}

// "victim (C4 explosion)": nobody is credited with the kills of the C4
void pushC4Death(Player& deadPlayer) {
    push(cat(coloredName(deadPlayer), " ", FC::Gray, "(", FC::White, C4_ICON, EXPLOSION_ICON, FC::Gray, ")"), idOf(deadPlayer));
}
} // namespace

void pushDeath(DeathCountedEvent const& ev) {
    if (ev.attacker) pushKill(ev.dead, *ev.attacker, ev);
    else if (ev.weapon == "c4") pushC4Death(ev.dead);
    else if (!ev.weapon.empty()) pushUncreditedDeath(ev.dead, ev.weapon);
}

void shutdown() {
    if (lines.empty()) return;
    lines.clear();
    send(false);
}

} // namespace xbf::game::KillFeed
