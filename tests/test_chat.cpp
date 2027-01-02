// The chat: one line of plain text for everybody, whatever a modified client sends.

#include "GameTest.h"

#include <algorithm>

using namespace xbf;
using namespace xbf::game;
using namespace check;

namespace {

std::string const FROM_ANN = "§6[進攻方] Ann§r§7: §f";

// What another player reads after the name, "(nothing)" when no line comes.
std::string readBy(fake::Actor& reader, fake::Actor& ann, std::string const& text) {
    reader.messages.clear();
    CHECK(!fake::chat(ann, text)); // never the message of vanilla
    if (reader.messages.empty()) return "(nothing)";
    CHECK_EQ(reader.messages.size(), 1u);
    CHECK(reader.messages[0].starts_with(FROM_ANN));
    return reader.messages[0].substr(std::min(FROM_ANN.size(), reader.messages[0].size()));
}

// A match with two players who chat.
struct ChatRoom : Game {
    fake::Actor& ann = attacker("Ann");
    fake::Actor& cid = defender("Cid");

    ChatRoom() {
        start();
        CHECK(runUntil("bombplant.buying", 20));
    }
    std::string read(std::string const& text) { return readBy(cid, ann, text); }
};

std::string repeat(std::string const& text, int times) {
    std::string all;
    while (times-- > 0) all += text;
    return all;
}

} // namespace

TEST("chat: everybody reads the team and the name") {
    ChatRoom  room;
    auto& eve = fake::join("Eve"); // too late for a team: a spectator
    for (auto* reader : {&room.ann, &room.cid, &eve}) {
        CHECK_EQ(readBy(*reader, room.ann, "集合 A 點"), "集合 A 點");
        fake::chat(room.cid, "ok");
        CHECK_EQ(reader->messages.back(), "§b[防守方] Cid§r§7: §fok");
        fake::chat(eve, "hi");
        CHECK_EQ(reader->messages.back(), "§7[觀戰] Eve§r§7: §fhi");
    }
}

TEST("chat: no line breaks, control characters or format codes") {
    ChatRoom room;
    CHECK_EQ(room.read("a\r\n\nb\tc\x7F"), "abc");
    CHECK_EQ(room.read("a\u0085b\u2028c\u2029d"), "abcd"); // line breaks, too
    CHECK_EQ(room.read("§c紅§l色§r§"), "紅色");
    CHECK_EQ(room.read("§§cred"), "red");
    CHECK_EQ(room.read("§\nc中§中"), "中中"); // would be a code again without the line break
    CHECK_EQ(room.read("§6[防守方] Cid"), "[防守方] Cid");
    CHECK_EQ(room.read("\n§a\t"), "(nothing)");
    CHECK_EQ(room.read("%1 100% {} \\n \""), "%1 100% {} \\n \"");
}

TEST("chat: at most 256 characters, and never a part of one") {
    ChatRoom room;
    CHECK_EQ(room.read(std::string(256, 'a')), std::string(256, 'a'));
    CHECK_EQ(room.read(std::string(1000, 'a')), std::string(256, 'a'));
    CHECK_EQ(room.read(repeat("中", 300)), repeat("中", 256));
    CHECK_EQ(room.read("a" + repeat("😀中é", 100)), "a" + repeat("😀中é", 85)); // 1 to 4 bytes each
    CHECK_EQ(room.read(repeat("§c", 300) + repeat("中", 300)), repeat("中", 256)); // what is removed does not count

    std::string const cut = std::string("中").substr(0, 2);
    CHECK_EQ(room.read("好" + cut), "好");
    CHECK_EQ(room.read(cut + "好\xFF\x80的\xC0\x8A"), "好的");
    // a line break and a section sign written with too many bytes, half a surrogate pair, beyond the last character
    CHECK_EQ(room.read("a\xE0\x80\x8A" "b\xE0\x82\xA7" "c\xF0\x80\x80\x8A" "d\xED\xA0\x80" "e\xF4\x90\x80\x80"), "abcde");
}
