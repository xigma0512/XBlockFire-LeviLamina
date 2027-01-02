// The admin menu: what every button does, who may click it, and what became outdated while the page was open.

#include "GameTest.h"
#include "fake/FakeForm.h"

#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/players/BotManager.h"
#include "xbf/game/core/players/TeamSelection.h"
#include "xbf/game/core/shop/ShopCatalog.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/settings/MatchSettings.h"
#include "xbf/game/util/Property.h"
#include "xbf/game/ui/form/admin/AdminMenu.h"

#include <algorithm>
#include <functional>
#include <map>
#include <string>
#include <vector>

using namespace xbf;
using namespace xbf::game;
using namespace check;

namespace {

using MatchSettings::Config;

fake::Actor& joinAdmin(std::string const& name) {
    auto& admin = fake::join(name);
    admin.op    = true;
    return admin;
}

// With the choice made in the lobby, as the compass does it.
fake::Actor& joinTeam(std::string const& name, TeamEnum team) {
    auto& player = fake::join(name);
    TeamSelection::apply(player, team, false);
    return player;
}

// A button without the marks of the resource pack and the colours; the second line follows after '|'.
struct Button {
    char        place, state;
    std::string text;
    int         index;
    bool        isText; // drawn, but cannot be clicked
};
std::vector<Button> buttons(fake::Actor const& player) {
    std::vector<Button> all;
    if (!player.form) return all;
    for (int i = 0; auto const& raw : player.form->buttons) {
        std::string text;
        for (std::size_t at = raw.find(':') + 1; at < raw.size(); ++at) {
            if (raw.compare(at, 2, "§") == 0) at += 2; // and the letter
            else text += raw[at] == '\n' ? '|' : raw[at];
        }
        all.push_back({raw[2], raw[3], text, i++, raw.starts_with("xt")});
    }
    return all;
}

// The states of the cards in one place, by their text up to the end or to '|'.
std::map<std::string, char> cards(fake::Actor const& player, char place) {
    std::map<std::string, char> found;
    for (auto const& button : buttons(player))
        if (!button.isText && button.place == place) found[button.text] = button.state;
    return found;
}
std::vector<std::string> names(fake::Actor const& player, char place) {
    std::vector<std::string> found;
    for (auto const& button : buttons(player))
        if (!button.isText && button.place == place) found.push_back(button.text);
    return found;
}
std::string heading(fake::Actor const& player, char place) {
    for (auto const& button : buttons(player))
        if (button.isText && button.place == place) return button.text;
    return "(none)";
}

// Clicks the one button in this place whose text begins like this, on `page`: an older one, if the test kept it.
bool clickOn(fake::Actor& player, std::shared_ptr<fake::Form> page, char place, std::string const& text) {
    auto now    = std::exchange(player.form, page);
    auto all    = buttons(player);
    player.form = now;
    std::erase_if(all, [&](auto const& b) { return b.isText || b.place != place || !b.text.starts_with(text); });
    if (all.size() != 1) {
        std::cout << "    " << all.size() << " buttons \"" << text << "\"\n";
        return false;
    }
    player.form = nullptr;
    page->onButton(player, all[0].index, std::nullopt);
    return true;
}
bool click(fake::Actor& player, char place, std::string const& text) { return clickOn(player, player.form, place, text); }

// Sends a settings form, with some values changed: by the beginning of their label.
bool save(fake::Actor& player, std::map<std::string, double> const& changes) {
    auto                                                             form = std::exchange(player.form, nullptr);
    std::unordered_map<std::string, ll::form::CustomFormElementResult> values;
    std::size_t                                                      used = 0;
    if (!form || !form->onValues) return false;
    for (auto const& field : form->fields) {
        double value = field.value;
        for (auto const& [label, to] : changes)
            if (field.text.starts_with(label)) value = to, ++used;
        bool isSwitch = field.min == 0 && field.max == 1;
        if (isSwitch) values[field.name] = (std::uint64_t)value;
        else values[field.name] = value;
    }
    form->onValues(player, values, std::nullopt);
    return used == changes.size();
}

void openTeams(fake::Actor& admin) {
    AdminMenu::open(admin);
    click(admin, 'N', "隊伍");
}

void openWeapons(fake::Actor& admin) {
    AdminMenu::open(admin);
    click(admin, 'N', "測試");
}
// The gun in a slot of the hotbar, "" without one.
std::string gunIn(fake::Actor const& player, int slot) {
    auto gun = ActorManager::getActor(player.inventory[(std::size_t)slot]);
    return gun ? gun->config.id : std::string();
}

bool told(fake::Actor const& player, std::string const& text) {
    return std::ranges::any_of(player.messages, [&](auto const& message) { return message.contains(text); });
}

constexpr char const* NO_PERMISSION = "你沒有權限執行這個操作";

} // namespace

TEST("admin menu: the clock and the command open it, for admins only") {
    Game  game;
    auto& ann = joinAdmin("Ann");
    auto& bob = fake::join("Bob");
    fake::ticks(2 * SECOND);

    int clock = -1;
    for (int i = 0; i < 9; ++i)
        if (typeOf(ann.inventory[(std::size_t)i]) == ItemIds::AdminMenu) clock = i;
    CHECK(clock >= 0);
    fake::select(ann, clock);
    fake::click(ann);
    fake::ticks(2);
    CHECK((names(ann, 'N') == std::vector<std::string>{"房間", "對局", "隊伍", "測試"}));

    ann.form = nullptr;
    gameEvents::adminMenuRequested().emit(ann);
    fake::ticks(2);
    CHECK(ann.form != nullptr);

    AdminMenu::open(bob);
    CHECK(bob.form == nullptr);
    CHECK(told(bob, NO_PERMISSION));
}

TEST("admin menu: the first page in the lobby, and nothing but what was agreed on") {
    Game  game;
    auto& ann = joinAdmin("Ann");
    AdminMenu::open(ann);
    CHECK((names(ann, 'W') == std::vector<std::string>{"強制開始"}));
    CHECK((names(ann, 'M') == std::vector<std::string>{"爆破模式", "團隊死鬥"}));
    CHECK_EQ(names(ann, 'G').size(), 5u);
    CHECK_EQ(names(ann, 'K').size(), 5u);
    CHECK((names(ann, 'L') == std::vector<std::string>{"勝負與加時|先贏 5 回合，有加時賽"}));
    CHECK((names(ann, 'R') == std::vector<std::string>{"自動開始|人數足夠時開始"}));
    CHECK_EQ(cards(ann, 'M')["爆破模式"], 'O');
    CHECK_EQ(cards(ann, 'M')["團隊死鬥"], 'N');
    CHECK_EQ(heading(ann, 'L'), "規則");
    CHECK_EQ(heading(ann, 'Q'), "(none)");
    CHECK_EQ(ann.form->buttons.size(), 4u + 1 + 2 + 5 + 5 + 2 + 5); // tabs, start, mode, map, rotation, rules, headings
}

TEST("admin menu: mode and map, then the rules of that mode") {
    Game  game;
    auto& ann = joinAdmin("Ann");
    AdminMenu::open(ann);
    CHECK(click(ann, 'M', "團隊死鬥"));
    CHECK(gameroom().gameMode() == GameModeEnum::Deathmatch);
    CHECK_EQ(cards(ann, 'M')["團隊死鬥"], 'O');
    CHECK((names(ann, 'L') == std::vector<std::string>{"死鬥規則|先達 50 殺，10 分鐘"}));

    CHECK(click(ann, 'G', "Mirage"));
    CHECK_EQ(gameroom().gameMapId(), 4);
    CHECK(gameroom().gameMode() == GameModeEnum::Deathmatch);
    for (auto const& [text, state] : cards(ann, 'G')) CHECK_EQ(state, text.starts_with("Mirage") ? 'O' : 'N');
}

TEST("admin menu: the rotation, a click takes a map out or puts it at the end") {
    Game  game;
    auto& ann = joinAdmin("Ann");
    AdminMenu::open(ann);
    CHECK(names(ann, 'K')[1].ends_with("|第 2 張"));
    CHECK(click(ann, 'K', "Dust II"));
    CHECK((MatchSettings::get().mapRotation == std::vector{0, 3, 4, 5}));
    CHECK(names(ann, 'K')[1].ends_with("|不輪替"));
    CHECK(names(ann, 'K')[2].ends_with("|第 2 張"));
    CHECK(ann.form->content.contains("已儲存，立即生效"));
    CHECK(click(ann, 'K', "Dust II"));
    CHECK((MatchSettings::get().mapRotation == std::vector{0, 3, 4, 5, 2}));

    // Two admins see it in the rotation and take it out: it does not come back.
    auto& bob = joinAdmin("Bob");
    AdminMenu::open(bob);
    CHECK(click(ann, 'K', "Dust II"));
    CHECK(click(bob, 'K', "Dust II"));
    CHECK((MatchSettings::get().mapRotation == std::vector{0, 3, 4, 5}));
}

TEST("admin menu: the automatic start, on and off with one click") {
    Game  game;
    auto& ann = joinAdmin("Ann");
    auto& bob = joinAdmin("Bob");
    AdminMenu::open(ann);
    AdminMenu::open(bob);
    CHECK(click(ann, 'R', "自動開始"));
    CHECK(!MatchSettings::get().autoStart);
    CHECK_EQ(cards(ann, 'R')["自動開始|已關閉，由管理員開始"], 'N');
    CHECK(click(bob, 'R', "自動開始")); // still showed it on: means off, too
    CHECK(!MatchSettings::get().autoStart);
    CHECK(click(bob, 'R', "自動開始"));
    CHECK(MatchSettings::get().autoStart);
    CHECK_EQ(cards(bob, 'R')["自動開始|人數足夠時開始"], 'O');
}

TEST("admin menu: the score to win and the overtime, which name the rest of the rules") {
    Game  game;
    auto& ann = joinAdmin("Ann");
    AdminMenu::open(ann);
    CHECK(click(ann, 'L', "勝負與加時"));
    CHECK_EQ(ann.form->fields.size(), 2u);
    CHECK_EQ(ann.form->fields[0].text, "獲勝回合數（預設 5）");
    CHECK_EQ(ann.form->fields[0].value, 5);
    CHECK(ann.form->content.contains("儲存後立即生效"));

    CHECK(save(ann, {{"獲勝回合數", 13}, {"加時賽", 0}}));
    CHECK_EQ(MatchSettings::get().bombPlant.winningScore, 13);
    CHECK_EQ(MatchSettings::get().bombPlant.switchSidesAfter(), 12);
    CHECK_EQ(MatchSettings::get().bombPlant.overtimeMaxScore(), 18);
    CHECK(!MatchSettings::get().bombPlant.overtime);
    CHECK((names(ann, 'L') == std::vector<std::string>{"勝負與加時|先贏 13 回合，沒有加時賽"}));
    CHECK(ann.form->content.contains("已儲存，立即生效"));

    // The default stays the one of the game, not what is set now.
    CHECK(click(ann, 'L', "勝負與加時"));
    CHECK_EQ(ann.form->fields[0].text, "獲勝回合數（預設 5）");
    CHECK_EQ(ann.form->fields[0].value, 13);
    CHECK(save(ann, {}));
    CHECK(ann.form->content.contains("沒有任何改變"));
}

TEST("admin menu: the rules of the deathmatch") {
    Game game;
    game.setMode(GameModeEnum::Deathmatch);
    auto& ann = joinAdmin("Ann");
    AdminMenu::open(ann);
    CHECK(click(ann, 'L', "死鬥規則"));
    CHECK_EQ(ann.form->fields.size(), 4u);
    CHECK_EQ(ann.form->fields[1].text, "比賽分鐘數（預設 10）");
    CHECK(save(ann, {{"獲勝擊殺數", 30}, {"比賽分鐘數", 5}, {"擊殺敵人掉落回血包", 0}, {"回血包幾秒後消失", 25}}));
    auto const& rules = MatchSettings::get().deathmatch;
    CHECK_EQ(rules.winningScore, 30);
    CHECK_EQ(rules.matchSeconds, 300);
    CHECK(!rules.healthPacks);
    CHECK_EQ(rules.healthPackSeconds, 25);
    CHECK_EQ(rules.respawnSeconds, 5);
    CHECK((names(ann, 'L') == std::vector<std::string>{"死鬥規則|先達 30 殺，5 分鐘"}));
}

TEST("admin menu: two admins save the same form, each only what was changed there") {
    Game  game;
    auto& ann = joinAdmin("Ann");
    auto& bob = joinAdmin("Bob");
    for (auto* admin : {&ann, &bob}) {
        AdminMenu::open(*admin);
        CHECK(click(*admin, 'L', "勝負與加時"));
    }
    CHECK(save(ann, {{"獲勝回合數", 8}}));
    CHECK(save(bob, {{"加時賽", 0}}));
    CHECK_EQ(MatchSettings::get().bombPlant.winningScore, 8);
    CHECK(!MatchSettings::get().bombPlant.overtime);
}

TEST("admin menu: a form that is closed leads back, unless a match has begun") {
    Game  game;
    auto& ann = joinAdmin("Ann");
    game.defender("Bob");
    auto close = [&] {
        auto form = std::exchange(ann.form, nullptr);
        form->onValues(ann, std::nullopt, ModalFormCancelReason::UserClosed);
    };
    AdminMenu::open(ann);
    CHECK(click(ann, 'L', "勝負與加時"));
    close();
    CHECK((names(ann, 'W') == std::vector<std::string>{"強制開始"}));

    CHECK(click(ann, 'L', "勝負與加時"));
    game.start();
    CHECK(runUntil("bombplant.buying", 20 * SECOND));
    close();
    CHECK(ann.form == nullptr);
}

TEST("admin menu: start and stop, and a page from before does not start the match over") {
    Game  game;
    auto& ann = joinAdmin("Ann");
    game.defender("Bob");
    AdminMenu::open(ann);
    auto old = ann.form;
    CHECK(click(ann, 'W', "強制開始"));
    CHECK(ann.form == nullptr);
    CHECK(runUntil("bombplant.action", 60 * SECOND));

    CHECK(clickOn(ann, old, 'W', "強制開始"));
    CHECK(told(ann, "比賽已經開始"));
    fake::ticks(5);
    CHECK_EQ(phase(), "bombplant.action");
    // nor does it change the mode or the map
    CHECK(clickOn(ann, old, 'M', "團隊死鬥"));
    CHECK(clickOn(ann, old, 'G', "Mirage"));
    CHECK(gameroom().gameMode() == GameModeEnum::BombPlant);
    CHECK_EQ(gameroom().gameMapId(), 0);

    AdminMenu::open(ann);
    CHECK((names(ann, 'W') == std::vector<std::string>{"強制停止|全員回大廳"}));
    CHECK_EQ(cards(ann, 'W')["強制停止|全員回大廳"], 'D');
    CHECK(heading(ann, 'Q').starts_with("爆破模式 · "));
    CHECK(heading(ann, 'Q').ends_with("|進攻方 0 : 0 防守方"));
    CHECK(click(ann, 'W', "強制停止"));
    CHECK_EQ(heading(ann, 'L'), "確定要強制停止比賽？");
    CHECK_EQ(phase(), "bombplant.action");
    CHECK(click(ann, 'R', "取消"));
    CHECK((names(ann, 'W') == std::vector<std::string>{"強制停止|全員回大廳"}));
    CHECK(click(ann, 'W', "強制停止"));
    CHECK(click(ann, 'L', "強制停止"));
    CHECK(ann.form == nullptr);
    fake::ticks(5 * SECOND);
    CHECK(PhaseManager::inLobby());
}

TEST("admin menu: in a match, the score, and rules that count from the next one on") {
    Game  game;
    auto& ann = joinAdmin("Ann");
    game.defender("Bob");
    game.start();
    CHECK(runUntil("bombplant.action", 60 * SECOND));
    setVariable("attacker_score", 3);
    setVariable("defender_score", 2);
    AdminMenu::open(ann);
    CHECK(heading(ann, 'Q').ends_with("|進攻方 3 : 2 防守方"));
    CHECK_EQ(heading(ann, 'L'), "規則（下一場生效）");
    // the rotation, five maps side by side in three columns
    CHECK_EQ(names(ann, 'M').size(), 2u);
    CHECK_EQ(names(ann, 'G').size(), 2u);
    CHECK_EQ(names(ann, 'K').size(), 1u);
    CHECK(click(ann, 'G', "Dust II"));
    CHECK((MatchSettings::get().mapRotation == std::vector{0, 3, 4, 5}));

    CHECK(click(ann, 'L', "勝負與加時"));
    CHECK(ann.form->content.contains("從下一場開始生效"));
    CHECK(save(ann, {{"獲勝回合數", 13}}));
    CHECK(ann.form->content.contains("下一場比賽生效"));
    CHECK_EQ(MatchSettings::get().bombPlant.winningScore, 13);
    CHECK_EQ(MatchSettings::ofMatch().bombPlant.winningScore, 5);
}

TEST("admin menu: the teams in the lobby, and a player is put into another one") {
    Game  game;
    auto& ann = joinAdmin("Ann");
    auto& bob = joinTeam("Bob", TeamEnum::Attacker);
    fake::join("Cid");
    openTeams(ann);
    CHECK(ann.form->title.contains("§3§r")); // the layout with the lists
    CHECK((names(ann, 'I') == std::vector<std::string>{"進攻方 1", "Bob", "+ 機器人"}));
    CHECK((names(ann, 'J') == std::vector<std::string>{"防守方 0", "+ 機器人"}));
    CHECK((names(ann, 'U') == std::vector<std::string>{"自動分配 2", "Ann", "Cid", "觀戰 0"}));
    CHECK_EQ(cards(ann, 'I')["進攻方 1"], 'H');

    // A heading does nothing.
    CHECK(click(ann, 'I', "進攻方 1"));
    CHECK(ann.form == nullptr);

    openTeams(ann);
    CHECK(click(ann, 'I', "Bob"));
    CHECK_EQ(heading(ann, 'L'), "Bob");
    CHECK((names(ann, 'L') == std::vector<std::string>{"進攻方", "觀戰"}));
    CHECK((names(ann, 'R') == std::vector<std::string>{"防守方", "自動分配"}));
    CHECK_EQ(cards(ann, 'L')["進攻方"], 'O');
    CHECK(click(ann, 'R', "防守方"));
    CHECK(MemberManager::chosenTeam(bob) == TeamEnum::Defender);
    CHECK((names(ann, 'J') == std::vector<std::string>{"防守方 1", "Bob", "+ 機器人"}));
    CHECK(click(ann, 'J', "Bob"));
    CHECK(click(ann, 'L', "觀戰"));
    CHECK(MemberManager::chosenTeam(bob) == TeamEnum::Spectator);
    CHECK(click(ann, 'U', "Bob"));
    CHECK(click(ann, 'R', "自動分配"));
    CHECK(!MemberManager::chosenTeam(bob));

    // Somebody who has left, before the page and before the choice.
    auto lists = ann.form;
    CHECK(click(ann, 'U', "Bob"));
    fake::leave(bob);
    fake::ticks();
    CHECK(click(ann, 'L', "進攻方"));
    CHECK(told(ann, "玩家 Bob 已離開"));
    CHECK((names(ann, 'U') == std::vector<std::string>{"自動分配 2", "Ann", "Cid", "觀戰 0"}));
    CHECK(clickOn(ann, lists, 'U', "Bob"));
    CHECK((names(ann, 'U') == std::vector<std::string>{"自動分配 2", "Ann", "Cid", "觀戰 0"}));
}

TEST("admin menu: a bot is added below its team and removed with one click") {
    Game  game;
    auto& ann = joinAdmin("Ann");
    openTeams(ann);
    CHECK(click(ann, 'I', "+ 機器人"));
    fake::ticks();
    openTeams(ann);
    CHECK(click(ann, 'J', "+ 機器人"));
    fake::ticks();
    auto bots = BotManager::list();
    CHECK_EQ(bots.size(), 2u);
    openTeams(ann);
    CHECK((names(ann, 'I') == std::vector<std::string>{"進攻方 1", bots[0] + "  ×", "+ 機器人"}));
    CHECK((names(ann, 'J') == std::vector<std::string>{"防守方 1", bots[1] + "  ×", "+ 機器人"}));
    CHECK_EQ(cards(ann, 'I')[bots[0] + "  ×"], 'D');

    auto old = ann.form;
    CHECK(click(ann, 'I', bots[0]));
    CHECK((BotManager::list() == std::vector{bots[1]}));
    CHECK((names(ann, 'I') == std::vector<std::string>{"進攻方 0", "+ 機器人"}));
    CHECK(clickOn(ann, old, 'I', bots[0])); // already gone
    CHECK((BotManager::list() == std::vector{bots[1]}));
    CHECK(told(ann, bots[0]));
}

TEST("admin menu: whether the bots play") {
    Game  game;
    auto& ann = joinAdmin("Ann");
    BotBrain::setActive(true);
    openTeams(ann);
    CHECK_EQ(cards(ann, 'W')["機器人：參與比賽"], 'O');
    CHECK(click(ann, 'W', "機器人：參與比賽"));
    CHECK(!BotBrain::isActive());
    CHECK_EQ(cards(ann, 'W')["機器人：站著不動"], 'N');
    CHECK(click(ann, 'W', "機器人：站著不動"));
    CHECK(BotBrain::isActive());
}

TEST("admin menu: the teams in a match, where nobody is undecided") {
    Game  game;
    auto& ann = joinAdmin("Ann");
    auto& bob = game.defender("Bob");
    game.attacker("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 60 * SECOND));
    openTeams(ann);
    for (auto const& text : names(ann, 'U')) CHECK(!text.starts_with("自動分配"));
    CHECK(click(ann, 'J', "Bob"));
    CHECK(click(ann, 'L', "觀戰"));
    CHECK(MemberManager::getPlayerTeam(bob) == TeamEnum::Spectator);
    CHECK(std::ranges::contains(names(ann, 'U'), "Bob"));
}

TEST("admin menu: the weapons to try, one click gives one and closes the menu") {
    Game  game;
    auto& ann = joinAdmin("Ann");
    auto& bob = fake::join("Bob");
    openWeapons(ann);
    CHECK_EQ(cards(ann, 'N')["測試"], 'O');
    CHECK(ann.form->title.contains("§3§r")); // the layout with the lists
    CHECK((names(ann, 'W') == std::vector<std::string>{"收回武器"}));
    CHECK_EQ(cards(ann, 'I')["副武器"], 'H');
    CHECK_EQ(names(ann, 'I').size(), 1u + 5);
    CHECK_EQ(names(ann, 'J').size(), 1u + 9);
    CHECK((names(ann, 'U') == std::vector<std::string>{"投擲物", "煙霧彈", "閃光彈", "破片手雷", "燃燒手雷"}));

    CHECK(click(ann, 'J', "AK47"));
    CHECK(ann.form == nullptr);
    CHECK_EQ(gunIn(ann, 0), "ak47");
    CHECK(told(ann, "已給予 Ann：AK47"));

    // Every one of them, a gun in place of the one before.
    for (char list : {'I', 'J', 'U'}) {
        openWeapons(ann);
        auto page = ann.form;
        auto all  = names(ann, list);
        for (std::size_t i = 1; i < all.size(); ++i) {
            ann.messages.clear();
            CHECK(clickOn(ann, page, list, all[i]));
            CHECK(told(ann, "已給予 Ann：" + all[i].substr(0, all[i].find("  "))));
        }
    }
    CHECK_EQ(gunIn(ann, 0), "awp");
    CHECK_EQ(gunIn(ann, 1), "deagle");
    for (int slot : {4, 5, 6, 7}) CHECK(!isEmpty(ann.inventory[(std::size_t)slot]));
    for (int slot : {0, 1}) CHECK_EQ(gunIn(bob, slot), "");

    openWeapons(ann);
    CHECK(click(ann, 'W', "收回武器"));
    CHECK(ann.form == nullptr);
    CHECK(told(ann, "已收回 Ann 的測試武器"));
    for (int slot : {0, 1, 4, 5, 6, 7}) CHECK(isEmpty(ann.inventory[(std::size_t)slot]));
}

TEST("admin menu: the grenades to try never run out, outside a match") {
    Game  game;
    auto& ann = joinAdmin("Ann");
    game.defender("Bob");
    auto held = [&]() -> ItemStack& { return ann.inventory[(std::size_t)ann.slot]; };
    auto toss = [&] {
        fake::click(ann);
        fake::ticks(3);
        setAmount(held(), amountOf(held()) - 1); // what the behavior pack does with every throw
    };
    for (auto const* name : {"煙霧彈", "閃光彈", "破片手雷", "燃燒手雷"}) {
        openWeapons(ann);
        CHECK(click(ann, 'U', name));
        auto const* product = &*std::ranges::find(shopCatalog(), name, &ShopProduct::name);
        fake::select(ann, product->slot);
        fake::ticks(SECOND);
        for (int i = 0; i < 40; ++i) {
            toss();
            CHECK(amountOf(held()) > 1); // the hand is never empty
        }
        CHECK_EQ(typeOf(held()), product->itemStackTypeId);
    }

    // Taken back right after the throw: it stays away.
    fake::click(ann);
    openWeapons(ann);
    CHECK(click(ann, 'W', "收回武器"));
    fake::ticks(SECOND);
    CHECK(isEmpty(held()));

    // Bought ones do.
    game.start();
    CHECK(runUntil("bombplant.action", 60 * SECOND));
    LoadoutManager::addThrowable(ann, "flashbang");
    fake::select(ann, ShopCatalogLookup::getProduct("flashbang")->slot);
    fake::ticks(SECOND);
    CHECK_EQ(amountOf(held()), 1);
    toss();
    fake::ticks(SECOND);
    CHECK(isEmpty(held()));
}

TEST("admin menu: no weapons to try in a match, nor from a page that was open when it began") {
    Game  game;
    auto& ann = joinAdmin("Ann");
    game.defender("Bob");
    AdminMenu::open(ann);
    auto first = ann.form;
    openWeapons(ann);
    auto weapons = ann.form;

    auto refused = [&] {
        auto before = gunIn(ann, 0);
        for (auto const& [place, text] : {std::pair{'J', "AWP"}, std::pair{'W', "收回武器"}}) {
            ann.messages.clear();
            CHECK(clickOn(ann, weapons, place, text));
            CHECK(ann.form == nullptr);
            CHECK(told(ann, "比賽進行中"));
            CHECK_EQ(gunIn(ann, 0), before);
        }
        // The tab of the older page leads to the first one, which says why.
        CHECK(clickOn(ann, first, 'N', "測試"));
        CHECK(ann.form->content.contains("比賽進行中"));
        CHECK((names(ann, 'N') == std::vector<std::string>{"房間", "對局", "隊伍"}));
        CHECK_EQ(cards(ann, 'N')["對局"], 'O');
        openTeams(ann);
        CHECK((names(ann, 'N') == std::vector<std::string>{"房間", "對局", "隊伍"}));
    };
    game.start();
    refused(); // on the way into the match
    CHECK(runUntil("bombplant.action", 60 * SECOND));
    refused();

    game.stop(false);
    fake::ticks(5 * SECOND);
    CHECK(PhaseManager::inLobby());
    openWeapons(ann);
    CHECK(click(ann, 'J', "AWP"));
    CHECK_EQ(gunIn(ann, 0), "awp");
}

TEST("admin menu: a spectator gives the weapons to try back when the match starts, in both modes") {
    for (auto mode : {GameModeEnum::BombPlant, GameModeEnum::Deathmatch}) {
        Game game;
        game.setMode(mode);
        auto& ann = joinAdmin("Ann");
        TeamSelection::apply(ann, TeamEnum::Spectator, false);
        game.attacker("Bob");
        game.defender("Cid");
        openWeapons(ann);
        CHECK(click(ann, 'J', "AK47"));
        openWeapons(ann);
        CHECK(click(ann, 'U', "煙霧彈"));
        CHECK_EQ(gunIn(ann, 0), "ak47");

        game.start();
        CHECK(runUntil(mode == GameModeEnum::Deathmatch ? "deathmatch.action" : "bombplant.action", 60 * SECOND));
        for (auto const& item : ann.inventory) CHECK(isEmpty(item));
        // The buying phase allows it for everybody again.
        if (mode == GameModeEnum::Deathmatch) CHECK(!prop::nativeBool(ann, prop::kCanUseItem).value_or(false));
    }
}

// Whoever has lost the permission while a page was open: every button of every page.
TEST("admin menu: no button works any more for somebody who is no admin any more") {
    Game  game;
    auto& ann = joinAdmin("Ann");
    joinTeam("Bob", TeamEnum::Attacker);
    BotManager::add(TeamEnum::Defender);
    fake::ticks(5);
    openWeapons(ann);
    CHECK(click(ann, 'J', "SSG 08")); // neither replaced nor taken away below

    auto tryAll = [&](std::shared_ptr<fake::Form> const& page) {
        CHECK(page != nullptr);
        if (!page) return;
        auto rotation = MatchSettings::get().mapRotation;
        auto was      = phase();
        for (int i = 0; i < (int)page->buttons.size(); ++i) {
            ann.form = nullptr;
            page->onButton(ann, i, std::nullopt);
            CHECK(ann.form == nullptr);
        }
        fake::ticks(2);
        CHECK(told(ann, NO_PERMISSION));
        CHECK_EQ(phase(), was);
        CHECK(gameroom().gameMode() == GameModeEnum::BombPlant);
        CHECK_EQ(gameroom().gameMapId(), 0);
        CHECK(MatchSettings::get().mapRotation == rotation);
        CHECK(MatchSettings::get().autoStart);
        CHECK(!BotBrain::isActive());
        CHECK_EQ(BotManager::list().size(), 1u);
        CHECK(MemberManager::chosenTeam(*findPlayerByName("Bob")) == TeamEnum::Attacker);
        if (PhaseManager::inLobby()) CHECK_EQ(gunIn(ann, 0), "ssg08");
        ann.messages.clear();
    };
    auto pages = [&](std::vector<std::function<void()>> const& ways) {
        std::vector<std::shared_ptr<fake::Form>> found;
        ann.op = true;
        for (auto const& open : ways) {
            open();
            found.push_back(ann.form);
        }
        ann.op = false;
        return found;
    };
    for (auto const& page : pages({
             [&] { AdminMenu::open(ann); },
             [&] { openTeams(ann); },
             [&] { CHECK(click(ann, 'I', "Bob")); },
             [&] { openWeapons(ann); },
         }))
        tryAll(page);

    auto forms = pages({[&] {
        AdminMenu::open(ann);
        click(ann, 'L', "勝負與加時");
    }});
    ann.form = forms[0];
    CHECK(save(ann, {{"獲勝回合數", 13}}));
    CHECK_EQ(MatchSettings::get().bombPlant.winningScore, 5);
    CHECK(ann.form == nullptr);

    game.start();
    CHECK(runUntil("bombplant.action", 60 * SECOND));
    for (auto const& page : pages({
             [&] { AdminMenu::open(ann); },
             [&] { CHECK(click(ann, 'W', "強制停止")); },
             [&] { openTeams(ann); },
         }))
        tryAll(page);
}

TEST("admin menu: a client cannot click what is not there") {
    Game  game;
    auto& ann = joinAdmin("Ann");
    AdminMenu::open(ann);
    auto page = ann.form;
    ann.form  = nullptr;
    page->onButton(ann, -1, ModalFormCancelReason::UserClosed);
    page->onButton(ann, 1000, std::nullopt);
    CHECK(ann.form == nullptr);
    CHECK(PhaseManager::inLobby());
}

TEST("lobby menu: every player chooses a team, without anything for admins") {
    Game  game;
    auto& bob = fake::join("Bob");
    fake::ticks(2 * SECOND);
    fake::select(bob, 8);
    for (int i = 0; i < 9; ++i)
        if (typeOf(bob.inventory[(std::size_t)i]) == ItemIds::LobbyMenu) fake::select(bob, i);
    fake::click(bob);
    fake::ticks(2);
    CHECK((names(bob, 'E') == std::vector<std::string>{"進攻方|0 人", "防守方|0 人", "觀戰|0 人", "自動分配|開始時分配"}));
    CHECK(click(bob, 'E', "防守方"));
    CHECK(MemberManager::chosenTeam(bob) == TeamEnum::Defender);
    CHECK_EQ(cards(bob, 'E')["防守方|1 人"], 'O');
}
