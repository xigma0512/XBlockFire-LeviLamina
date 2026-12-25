#include "xbf/game/settings/lang/zh_TW.h"

namespace xbf::game {

std::unordered_map<std::string, std::string> const& zh_TW() {
    static const std::unordered_map<std::string, std::string> dict = {
        {"system.name", "XBlockFire"},

        {"c4.dropped", "C4 已掉落"},
        {"c4.pickup.broadcast", "玩家 %1 撿起了 C4。"},
        {"c4.planted.title", "C4已被安裝"},
        {"c4.defuse.no_range", "範圍內沒有 C4 可以拆除"},
        {"c4.defuse.not_defender", "只有防守方能夠拆除C4"},
        {"c4.defuse.busy", "隊友正在拆除 C4"},
        {"c4.defuse.interrupted", "離開了 C4 的範圍，拆除中斷"},
        {"c4.planting.not_attacker", "只有進攻方能夠安裝C4"},
        {"c4.planting.outside_range", "此處無法安裝C4"},

        {"game.assigned.attacker", "你已被分配到 §6進攻方 (Attacker)"},
        {"game.assigned.defender", "你已被分配到 §b防守方 (Defender)"},
        {"game.wait_teams", "兩隊都需要有人才能開始"},
        {"game.wait_human", "只有機器人，需要真人加入才能開始"},
        {"game.switch_side.title", "攻守互換"},
        {"game.decider.switch", "決勝局：抽籤結果攻守互換"},
        {"game.decider.keep", "決勝局：抽籤結果攻守不變"},

        // Kill feed
        {"killfeed.knife", "刀"},
        {"killfeed.kill", "%1 §f擊殺 %2"},
        {"killfeed.suicide", "%1 §7被自己的投擲物擊殺"},

        // Player chat
        {"chat.format", "%1[%2] %3§r§7: §f%4"},

        {"round.buying", "購買階段"},
        {"round.start", "回合開始"},
        {"round.end.win", "回合勝利"},
        {"round.end.loss", "回合失敗"},

        // Game Over Messages
        {"game.over.win", "遊戲勝利"},
        {"game.over.loss", "遊戲失敗"},
        {"game.over.spectator", "遊戲結束"},

        {"hud.waiting", "等待更多玩家加入遊戲 (%1/%2)"},
        {"hud.start_in", "遊戲將在 %1 秒後開始。"},
        {"hud.buying.subtitle", "<手持羽毛右鍵來打開商店>"},
        {"hud.sidebar.map", "地圖: %1"},
        {"hud.sidebar.mode", "模式: %1"},
        {"hud.sidebar.players", "房間人數: %1"},

        {"member.join", "%1 加入了房間。"},
        {"member.leave", "%1 離開了房間。"},
        {"member.spectating", "比賽進行中，你正在觀戰，結束後會回到大廳。要中途加入請輸入 /xblockfire:select_team attacker 或 defender"},
        {"member.watching", "比賽進行中，你正在觀戰，結束後會回到大廳。"},
        {"member.back.next_round", "你已回到%1，下一回合上場。"},
        {"member.back.respawn", "你已回到%1，倒數結束後上場。"},
        {"command.join_team", "%1 加入了 [%2]"},
        {"command.team_next_match", "已記住你的選擇，下一場比賽生效"},
        {"command.unknown_mode", "未知的遊戲模式"},
        {"command.mode_in_match", "比賽進行中不能切換遊戲模式，請等比賽結束"},
        {"command.mode_changed", "遊戲模式 - §a%1"},
        {"command.mode_set", "設定遊戲模式為 §a%1"},
        {"command.unknown_map", "未知的地圖編號"},
        {"command.map_in_match", "比賽進行中不能切換地圖，請等比賽結束"},
        {"command.map_changed", "遊戲地圖 - §a%1"},
        {"command.map_set", "設定遊戲地圖為 §a%1"},
        {"command.transitioning", "正在切換階段，請再試一次"},
        {"command.no_match", "目前沒有進行中的比賽"},
        {"command.force_started", "遊戲已強制開始"},
        {"command.force_start", "強制開始"},
        {"command.force_restarted", "比賽已重新開始"},
        {"command.force_restart", "重新開始比賽"},
        {"command.force_stopped", "遊戲已強制停止"},
        {"command.force_stop", "強制停止"},
        {"command.players_only", "請用玩家身分執行指令"},
        {"command.no_player", "找不到符合的玩家"},
        {"command.unknown_team", "未知的隊伍名稱"},
        // an admin moves somebody who is fighting: told to the player
        {"command.moved.next_round", "管理員把你調到%1，下一回合生效"},
        {"command.moved.next_respawn", "管理員把你調到%1，下次重生時生效"},
        {"command.moved.stays", "管理員讓你留在%1"},
        // the answer to the admin; %1 = names
        {"command.admin_team.now", "%1 已設為%2"},
        {"command.admin_team.next_round", "%1 下一回合換到%2"},
        {"command.admin_team.next_respawn", "%1 下次重生時換到%2"},
        {"command.admin_team.stays", "%1 留在%2"},
        {"command.admin_team.next_match", "%1 設為%2，下一場比賽生效"},

        {"shop.title", "商店"},
        {"shop.points", "§7剩餘點數 §e%1§7 / %2"},
        {"shop.card.refund", "%1 · 退還"},
        {"shop.card.throwables_full", "最多帶 %1 個"},
        {"shop.card.default", "預設手槍"},
        {"shop.card.selected", "使用中"},
        {"shop.card.free", "免費"},
        {"shop.role.balanced", "均衡"},
        {"shop.role.near", "近距離"},
        {"shop.role.far", "遠距離"},
        {"shop.deathmatch.header", "§7點選要使用的武器"},
        {"shop.error.no_points", "裝備點數不足"},
        {"shop.error.item_limit_reached", "已達到該裝備上限"},
        {"shop.error.throwable_total_limit_reached", "已達到投擲物總上限"},
        {"shop.error.product_not_found", "找不到該商品"},
        {"shop.error.not_buying", "現在不能使用商店"},
        {"shop.loadout.reset", "上一回合配置超出本回合點數上限，已重置部分裝備。"},

        {"deathmatch.sudden_death", "驟死賽開始，下一個有效擊殺決定勝負"},
        {"deathmatch.respawn_in", "> 重生倒數 %1 秒 <"},
        {"deathmatch.shop_closed", "商店已關閉，下次重生後可以再使用"},

        // Lobby menu
        {"team.Attacker", "進攻方"},
        {"team.Defender", "防守方"},
        {"team.Spectator", "觀戰"},
        {"mode.BombPlant", "爆破模式"},
        {"mode.Deathmatch", "團隊死鬥"},
        {"menu.title", "遊戲選單"},
        {"team.auto", "自動分配"},
        {"menu.team.auto.sub", "開始時分配"},
        {"menu.team.members", "%1 人"},
        {"menu.map.author", "作者 %1"},
        {"menu.back", "返回"},
        {"menu.next", "下一頁"},
        {"menu.no_permission", "你沒有權限執行這個操作"},
        // the players' page; %1 = map, with its author
        {"menu.info", "§f%1\n§7%2\n\n§f未選擇 %3 人\n§7開始時會平均分配到兩隊"},
        // the admins' page
        {"menu.teams", "§6進攻方 %1  §b防守方 %2  §7觀戰 %3  §f未選擇 %4"},
        {"menu.force_start", "強制開始"},
        {"menu.force_start.sub", "跳過等待"},
        {"menu.players", "玩家隊伍"},
        {"menu.players.body", "§7點選玩家來調整隊伍"},
        {"menu.player.body", "§7選擇 §f%1 §7的隊伍"},
        {"menu.player.gone", "玩家 %1 已離開"},
        {"menu.bots", "測試機器人"},
        {"menu.bots.count", "%1 個"},
        {"menu.bots.body", "§7點選機器人即可移除"},
        {"menu.bots.active", "參與比賽"},
        {"menu.bots.active.on", "會移動與開槍"},
        {"menu.bots.active.off", "站著不動"},
        {"menu.bots.add", "新增機器人"},
        {"menu.bots.clear", "全部移除"},
        {"menu.weapons", "測試武器"},
        {"menu.weapons.sub", "比賽外試用"},
        {"menu.weapons.body", "§7備彈無限，比賽開始時收回"},
        {"menu.weapons.give", "取得"},
        {"menu.weapons.clear", "收回武器"},

        // Start of a match
        {"match.map", "§e本場地圖 §a%1"},
        {"match.next_map", "§e下一張地圖 §a%1"},
        {"match.loading", "等待玩家載入地圖 %1/%2"},
        {"match.map.author", "  §7作者 §f%1"},

        // Debug weapons
        {"debug.in_match", "比賽進行中，只能在比賽外取得測試武器"},
        {"debug.no_player", "找不到玩家"},
        {"debug.given", "已給予 %1：%2"},
        {"debug.cleared", "已收回 %1 的測試武器"},

        // Match results
        {"results.title", "比賽結算"},
        {"results.win", "勝利"},
        {"results.lose", "落敗"},
        {"results.draw", "平手"},
        {"results.attacker_win", "進攻方獲勝"},
        {"results.defender_win", "防守方獲勝"},
        {"results.attacker", "進攻方"},
        {"results.defender", "防守方"},
        {"results.kills", "擊殺"},
        {"results.deaths", "死亡"},
        {"results.assists", "助攻"},
        {"results.damage", "傷害"},
        {"results.headshot", "爆頭率"},
        {"results.plants", "裝包"},
        {"results.defuses", "拆包"},

        // Test bots
        {"bot.too_many", "一次最多新增 %1 個機器人"},
        {"bot.add_failed", "無法產生機器人"},
        {"bot.added", "已新增 %1 個%2機器人：%3"},
        {"bot.not_found", "找不到機器人 %1"},
        {"bot.removed", "已移除機器人 %1"},
        {"bot.cleared", "已移除 %1 個機器人"},
        {"bot.active", "機器人會移動、開槍、安裝與拆除 C4"},
        {"bot.passive", "機器人站著不動"},
        {"bot.list_empty", "目前沒有機器人"},
        {"bot.list_header", "機器人（%1 個）："},
    };
    return dict;
}

} // namespace xbf::game
