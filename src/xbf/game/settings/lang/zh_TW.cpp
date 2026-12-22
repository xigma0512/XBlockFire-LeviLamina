#include "xbf/game/settings/lang/zh_TW.h"

namespace xbf::game {

std::unordered_map<std::string, std::string> const& zh_TW() {
    static const std::unordered_map<std::string, std::string> dict = {
        {"system.name", "XBlockFire"},

        {"c4.dropped", "C4 已掉落"},
        {"c4.pickup.broadcast", "玩家 %1 撿起了 C4。"},
        {"c4.planted.title", "C4已被安裝"},
        {"c4.defuse.no_range", "範圍內沒有 C4 可以拆除"},
        {"c4.planting.not_attacker", "只有進攻方能夠安裝C4"},
        {"c4.planting.not_raised", "C4 還沒拿好，請放開再按一次"},
        {"c4.planting.outside_range", "此處無法安裝C4"},

        {"game.assigned.attacker", "你已被分配到 §6進攻方 (Attacker)"},
        {"game.assigned.defender", "你已被分配到 §b防守方 (Defender)"},
        {"game.wait_players", "玩家人數不足，正在等待更多玩家..."},
        {"game.wait_teams", "兩隊都需要有人才能開始"},
        {"game.switch_side.title", "攻守互換"},
        {"game.decider.switch", "決勝局：抽籤結果攻守互換"},
        {"game.decider.keep", "決勝局：抽籤結果攻守不變"},
        {"game.killed_you", "%1 擊殺了你"},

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

        {"hud.waiting", "等待更多玩家加入遊戲"},
        {"hud.start_in", "遊戲將在 %1 秒後開始。"},
        {"hud.buying.subtitle", "<手持羽毛右鍵來打開商店>"},
        {"hud.sidebar.map", "地圖: %1"},
        {"hud.sidebar.mode", "模式: %1"},
        {"hud.sidebar.players", "房間人數: %1"},

        {"member.join", "%1 加入了房間。"},
        {"member.leave", "%1 離開了房間。"},
        {"command.join_team", "%1 加入了 [%2]"},
        {"command.team_next_match", "已記住你的選擇，下一場比賽生效"},

        {"prestart.suggest_settings", "* 建議設定"},
        {"prestart.camera_shake", "* 設定->視訊->相機晃動%1(開啟)"},
        {"prestart.fov_adjust", "* 設定->視訊->視野可透過遊戲控制調整%1(關閉)"},

        {"shop.title", "商店"},
        {"shop.points", "§7剩餘點數 §e%1§7 / %2"},
        {"shop.card.refund", "%1 · 再點退還"},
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

        // Lobby menu
        {"team.Attacker", "進攻方"},
        {"team.Defender", "防守方"},
        {"team.Spectator", "觀戰"},
        {"mode.BombPlant", "爆破模式"},
        {"mode.Deathmatch", "團隊死鬥"},
        {"menu.title", "遊戲選單"},
        {"team.auto", "自動分配"},
        {"menu.tab.team", "隊伍"},
        {"menu.tab.map", "地圖"},
        {"menu.tab.mode", "模式"},
        {"menu.tab.admin", "管理"},
        {"menu.tab.bot", "機器人"},
        {"menu.tab.debug", "測試武器"},
        {"menu.current", "目前"},
        {"menu.team.unselected", "未選擇（開始時自動分配）"},
        {"menu.team.auto.sub", "開始時分配"},
        {"menu.back", "返回"},
        {"menu.no_permission", "你沒有權限執行這個操作"},
        {"menu.admin_only", "（僅管理員可變更）"},
        {"menu.team.body", "目前隊伍：%1\n§6進攻方 %2 人  §b防守方 %3 人  §7觀戰 %4 人\n§f%5 人未選擇，開始時會平均分配到兩隊"},
        {"menu.team.members", "%1 人"},
        {"menu.map.body", "目前地圖：%1\n§7%2"},
        {"menu.mode.body", "目前模式：%1"},
        {"menu.admin.body", "強制開始遊戲，或點選玩家調整他的隊伍。"},
        {"menu.admin.force_start", "強制開始"},
        {"menu.admin.force_start.sub", "跳過等待"},
        {"menu.player.title", "設定玩家隊伍"},
        {"menu.player.body", "玩家：%1\n目前隊伍：%2"},
        {"menu.player.gone", "玩家 %1 已離開"},
        {"menu.bot.body", "測試用機器人：只有實體、不會行動，可被擊殺並自動重生。\n目前 %1 個，點選機器人即可移除。"},
        {"menu.bot.add", "新增機器人"},
        {"menu.bot.clear", "全部移除"},

        {"menu.debug.body", "在比賽外取得武器來測試，備彈無限。\n主武器與手槍各帶一把，比賽開始時會收回。"},
        {"menu.debug.give", "取得"},
        {"menu.debug.clear", "收回武器"},
        {"menu.debug.clear.sub", "清除測試武器"},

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
        {"bot.list_empty", "目前沒有機器人"},
        {"bot.list_header", "機器人（%1 個）："},

        // Lag measurement
        {"lagtest.not_in_match", "只能在沒有比賽時測量"},
        {"lagtest.no_room", "前方要有 3 格的空曠平地，請換個位置或方向"},
        {"lagtest.started", "開始測量。站著不動，用左鍵點擊面前來回走的機器人，去程與回程各 %1 下；什麼時候點都可以。再輸入一次指令可提早結束"},
        {"lagtest.turned", "機器人剛轉向，這下不算"},
        {"lagtest.missed", "位置對不上，這下不算（請站著不動；ping 超過 200 ms 時無法測量）"},
        {"lagtest.hit", "去程 %1、回程 %2（各需要 %3 下）"},
        {"lagtest.too_few", "有效的點擊太少，去程與回程至少各要 %1 下"},
        {"lagtest.result", "你的客戶端平滑時間是 %1 ms；目前所有人使用的設定是 %2 ms"},
    };
    return dict;
}

} // namespace xbf::game
