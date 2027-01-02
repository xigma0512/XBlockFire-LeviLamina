#include "xbf/game/ui/hud/components/KillFeed.h"

#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/Server.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/shop/ShopCatalog.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"

#include <algorithm>
#include <deque>
#include <map>
#include <string_view>

namespace xbf::game::KillFeed {

namespace {
constexpr int    LINE_TICKS = 10 * 20;
constexpr size_t MAX_LINES  = 5; // FEED_LINES in tools/rp/gen_rp.py
// The last 2.5 seconds of a line: it fades out in steps.
constexpr int FADE_STEPS = 10;
constexpr int STEP_TICKS = 5;
// font/glyph_E2.png of the resource pack, drawn by tools/rp/gen_glyphs.py
constexpr const char* C4_ICON        = "\xEE\x88\x80"; // \uE200
constexpr const char* EXPLOSION_ICON = "\xEE\x88\x81"; // \uE201

// The weapons as icons, instead of their names: the first code in font/glyph_E2.png and the number of parts side by side, which
// join into one picture. Must match WEAPON_ICONS in tools/rp/gen_glyphs.py (scripts/check.py).
struct FeedIcon {
    std::string_view weapon;
    char32_t         first;
    int              parts;
};
constexpr FeedIcon kFeedIcons[]{
    {"glock17", 0xE210, 2},
    {"usp_s", 0xE212, 3},
    {"deagle", 0xE215, 2},
    {"skorpion", 0xE217, 2},
    {"ump45", 0xE219, 2},
    {"p90", 0xE21B, 3},
    {"sawed_off", 0xE21E, 3},
    {"ak47", 0xE221, 3},
    {"m4a4", 0xE224, 3},
    {"mdr", 0xE227, 3},
    {"sg200", 0xE22A, 3},
    {"m249", 0xE22D, 3},
    {"ssg08", 0xE230, 3},
    {"awp", 0xE233, 3},
    {"knife", 0xE236, 2},
    {"fragmentation", 0xE238, 1},
    {"incendiary_grenade", 0xE239, 1},
    {"flashbang", 0xE23A, 1},
    {"smoke_grenade", 0xE23B, 1},
};

// The weapon as the feed shows it: its icon, or for what has none the name.
std::string feedWeapon(std::string const& weapon) {
    auto const* icon = std::ranges::find(kFeedIcons, weapon, &FeedIcon::weapon);
    if (icon == std::end(kFeedIcons)) return cat(FC::Gray, weaponName(weapon));
    std::string text = FC::White; // the color of the text would tint the picture
    for (char32_t code = icon->first; code < icon->first + icon->parts; ++code) { // three bytes of UTF-8
        text += (char)0xEE;
        text += (char)(0x80 | ((code >> 6) & 0x3F));
        text += (char)(0x80 | (code & 0x3F));
    }
    return text;
}

struct Line {
    std::string             text;
    PlayerId                victim;
    std::optional<PlayerId> killer;
    std::uint64_t           expireTick;
};
struct Feed {
    std::deque<Line> lines;
    std::string      shownLevels; // of all lines, as the players have them
    std::uint64_t    sendTick = 0; // the last tick that asked for a send()
};
std::map<RoomId, Feed> feeds; // what happens in one room is not told in another

// 0 = solid ... FADE_STEPS - 1 = nearly gone, one digit per line.
std::string fadeLevels(Feed const& feed) {
    std::string levels;
    for (auto const& line : feed.lines) {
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
std::string textFor(Feed const& feed, PlayerId id, size_t first) {
    std::string hidden, text;
    for (size_t i = first; i < feed.lines.size(); ++i) {
        hidden += markers(i - first, feed.shownLevels[i], feed.lines[i].victim == id || feed.lines[i].killer == id);
        if (!text.empty()) text += cat("\n\n", FC::Reset); // the resource pack counts on the empty line
        text += feed.lines[i].text;
    }
    return hidden + text;
}

// As many of the newest lines as the client accepts.
std::string textFor(Feed const& feed, PlayerId id) {
    size_t first = 0;
    auto   text  = textFor(feed, id, first);
    while (characters(text) > BOSS_BAR_TEXT_MAX) text = textFor(feed, id, ++first);
    return text;
}

// `fadeOnly`: the lines are the same as before.
void send(RoomId room, bool fadeOnly) {
    auto& feed       = feeds[room];
    feed.shownLevels = fadeLevels(feed);
    for (auto* player : Rooms::get(room).present()) {
        auto text = textFor(feed, idOf(*player));
        if (fadeOnly) changeBossBarText(*player, text);
        else setBossBarText(*player, text);
    }
}

void update(RoomId room) {
    auto&  feed   = feeds[room];
    size_t before = feed.lines.size();
    while (!feed.lines.empty() && feed.lines.front().expireTick <= scheduler().currentTick()) feed.lines.pop_front();
    bool fadeOnly = feed.lines.size() == before;
    if (!fadeOnly || fadeLevels(feed) != feed.shownLevels) send(room, fadeOnly);
}

void push(std::string const& line, PlayerId victim, std::optional<PlayerId> killer = std::nullopt) {
    RoomId room = MemberManager::roomOf(victim);
    auto&  feed = feeds[room];
    if (feed.lines.size() >= MAX_LINES) feed.lines.pop_front();
    feed.lines.push_back(Line{line, victim, killer, scheduler().currentTick() + LINE_TICKS});
    // A grenade kills several players in one tick: once for all of them, the clients build the bar anew each time.
    if (auto now = scheduler().currentTick(); feed.sendTick != now) {
        feed.sendTick = now;
        scheduler().run([room] { send(room, false); });
    }
    for (int step = 0; step < FADE_STEPS; ++step) scheduler().runTimeout([room] { update(room); }, LINE_TICKS - step * STEP_TICKS);
}

std::string coloredName(Player& player) {
    return cat(teamColor(MemberManager::getPlayerTeam(player)), nameOf(player));
}

// "attacker (weapon skull) victim", without a weapon "attacker kills victim"; the skull marks a headshot
void pushKill(Player& deadPlayer, Player& attacker, DeathCountedEvent const& ev) {
    std::string line;
    if (&attacker == &deadPlayer) {
        line = L::translate("killfeed.suicide", coloredName(deadPlayer));
        if (!ev.weapon.empty()) line += cat("  ", feedWeapon(ev.weapon));
    } else if (ev.weapon.empty()) {
        line = L::translate("killfeed.kill", coloredName(attacker), coloredName(deadPlayer));
    } else {
        auto headshot = ev.headshot ? cat(" ", HEADSHOT_ICON) : std::string(); // white like the icon before it
        line = cat(coloredName(attacker), "  ", feedWeapon(ev.weapon), headshot, "  ", coloredName(deadPlayer));
    }
    push(line, idOf(deadPlayer), idOf(attacker));
}

// "(weapon) victim": the thrower has left, or is not known
void pushUncreditedDeath(Player& deadPlayer, std::string const& weapon) {
    push(cat(feedWeapon(weapon), "  ", coloredName(deadPlayer)), idOf(deadPlayer));
}

// "(C4 explosion) victim": nobody is credited with the kills of the C4
void pushC4Death(Player& deadPlayer) {
    push(cat(FC::White, C4_ICON, EXPLOSION_ICON, "  ", coloredName(deadPlayer)), idOf(deadPlayer));
}
} // namespace

std::string weaponName(std::string const& weapon) {
    if (auto const* product = ShopCatalogLookup::getProduct(weapon)) return product->name;
    // U+E203 of font/glyph_E2.png (tools/rp/gen_glyphs.py)
    return weapon == "knife" ? cat(FC::White, "\xEE\x88\x83", FC::Gray) : weapon;
}

void pushDeath(DeathCountedEvent const& ev) {
    if (ev.attacker) pushKill(ev.dead, *ev.attacker, ev);
    else if (ev.weapon == "c4") pushC4Death(ev.dead);
    else if (!ev.weapon.empty()) pushUncreditedDeath(ev.dead, ev.weapon);
}

void leave(Player& player) { setBossBarText(player, ""); }

void shutdown() {
    for (auto& [room, feed] : feeds) {
        if (feed.lines.empty()) continue;
        feed.lines.clear();
        send(room, false);
    }
}

} // namespace xbf::game::KillFeed
