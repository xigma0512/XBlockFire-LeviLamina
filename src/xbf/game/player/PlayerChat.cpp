#include "xbf/game/player/PlayerChat.h"

#include "xbf/api/Events.h"
#include "xbf/api/Output.h"
#include "xbf/api/Server.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Lifetime.h"

#include <cctype>
#include <string>
#include <string_view>

namespace xbf::game::PlayerChat {

namespace {
Subs gSubs;

constexpr int MAX_LENGTH = 256; // characters

// Bytes of the UTF-8 character at `at`, 0 when there is no valid one.
size_t characterSize(std::string const& text, size_t at) {
    auto   lead = (unsigned char)text[at];
    size_t size = lead < 0x80 ? 1 : lead < 0xC2 ? 0 : lead < 0xE0 ? 2 : lead < 0xF0 ? 3 : lead < 0xF5 ? 4 : 0;
    if (at + size > text.size()) return 0;
    for (size_t i = 1; i < size; ++i) {
        if (((unsigned char)text[at + i] & 0xC0) != 0x80) return 0;
    }
    if (size > 2) { // written with too many bytes, half a surrogate pair, beyond U+10FFFF
        auto second = (unsigned char)text[at + 1];
        if ((lead == 0xE0 && second < 0xA0) || (lead == 0xED && second > 0x9F)) return 0;
        if ((lead == 0xF0 && second < 0x90) || (lead == 0xF4 && second > 0x8F)) return 0;
    }
    return size;
}

bool isControl(std::string_view character) {
    auto lead = (unsigned char)character[0];
    if (lead < 0x20 || lead == 0x7F) return true;
    if (lead == 0xC2) return (unsigned char)character[1] < 0xA0; // U+0080..9F
    return character == "\u2028" || character == "\u2029";       // line and paragraph separator
}

// A message is one line of plain text: a modified client could otherwise write lines that look like those of the plugin.
std::string sanitize(std::string const& message) {
    std::string out;
    bool        afterSection = false; // the next character is a format code
    int         length       = 0;
    for (size_t at = 0; at < message.size() && length < MAX_LENGTH;) {
        size_t size = characterSize(message, at);
        if (size == 0) {
            ++at;
            continue;
        }
        std::string_view character{message.data() + at, size};
        at += size;
        if (isControl(character)) continue;
        if (character == "§") {
            afterSection = true;
            continue;
        }
        bool isCode  = afterSection && size == 1 && std::isalnum((unsigned char)character[0]);
        afterSection = false;
        if (isCode) continue;
        out += character;
        ++length;
    }
    return out;
}
} // namespace

void init() {
    gSubs.add(events::playerChat(), [](events::PlayerChat& ev) {
        ev.cancel    = true;
        auto message = sanitize(ev.message);
        if (message.empty()) return;

        auto team = MemberManager::getPlayerTeam(ev.player);
        auto line = MemberManager::roomOf(ev.player) == kLobbyRoom
                      ? L::translate("chat.lobby", nameOf(ev.player), message)
                      : L::translate("chat.format", teamColor(team), L::translate(cat("team.", toString(team))), nameOf(ev.player), message);
        for (auto* player : MemberManager::getPlayers(MemberManager::roomOf(ev.player))) sendMessage(*player, line);
    });
}

void shutdown() { gSubs.clear(); }

} // namespace xbf::game::PlayerChat
