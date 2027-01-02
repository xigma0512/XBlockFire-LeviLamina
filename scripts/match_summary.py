"""比賽紀錄的摘要：每把武器與每張地圖的表現，供平衡調整使用。

用法：python scripts/match_summary.py <紀錄檔或資料夾> [篩選]
資料夾通常是 <伺服器目錄>/mods/xblockfire/data/matches。欄位的說明在 docs/TECHNICAL.md。

- 預設不計有機器人參加的回合，--bots 一併計入。
- 自殺與隊友擊殺不計。分出勝負後的擊殺：爆破模式計入，死鬥不計，和結算頁面相同。
- 近、中、遠是 7 格以內、20 格以內、更遠，和武器傷害的分界相同。
"""

import argparse
import json
import sys
from collections import Counter, defaultdict
from pathlib import Path

FORMAT = 1
NEAR, FAR = 7, 20
MAPS = {0: "Melon Map", 2: "Dust II v0.6.2", 3: "Inferno CS2", 4: "Mirage CS2", 5: "Cache CS2"}
REASONS = {
    "eliminated": "全滅",
    "time": "時間到",
    "exploded": "爆炸",
    "defused": "拆除",
    "left": "離開",
}


def read(path):
    """一個檔案的每一行，以及無法讀取的行數（伺服器當掉時，最後一行可能不完整）。"""
    lines, broken = [], 0
    for text in path.read_text(encoding="utf-8", errors="replace").splitlines():
        try:
            line = json.loads(text)
        except json.JSONDecodeError:
            line = None
        if isinstance(line, dict) and "type" in line:
            lines.append(line)
        else:
            broken += 1
    return lines, broken


def rounds_of(lines):
    """依回合分組，第一行是 round。第一行與最後一行（match、end）不屬於任何回合。"""
    groups = defaultdict(list)
    for line in lines:
        if "round" in line:
            groups[line["round"]].append(line)
    return [groups[number] for number in sorted(groups)]


def has_bots(events):
    people = [
        person
        for event in events
        for person in [*event.get("players", ()), event.get("killer"), event.get("victim"), event.get("player")]
        if person
    ]
    return any(person["bot"] for person in people)


def counts(kill, mode):
    """結算頁面算不算這次擊殺。"""
    killer, victim = kill["killer"], kill["victim"]
    if not killer or killer["team"] == victim["team"]:
        return False
    return mode == "BombPlant" or not kill.get("decided")


class Summary:
    def __init__(self):
        self.matches = 0
        self.rounds = 0
        self.bot_rounds = 0
        self.kills = defaultdict(list)  # 武器 -> 擊殺
        self.maps = defaultdict(Counter)  # 地圖 -> 爆破模式的回合數、勝方、原因、安裝

    def add(self, lines, bots=False):
        match = lines[0]
        self.matches += 1
        for events in rounds_of(lines):
            if not bots and has_bots(events):
                self.bot_rounds += 1
                continue
            self.rounds += 1
            for event in events:
                if event["type"] == "kill" and counts(event, match["mode"]):
                    self.kills[event["weapon"]].append(event)
            if match["mode"] == "BombPlant":
                self.add_round(self.maps[match["map"]], events)

    @staticmethod
    def add_round(result, events):
        end = next((event for event in events if event["type"] == "round_end"), None)
        if not end:
            return  # 強制停止或伺服器關閉
        result["rounds"] += 1
        result[end["winner"]] += 1
        result[end["reason"]] += 1
        result["planted"] += any(event["type"] == "plant" for event in events)


def percent(part, whole):
    return f"{100 * part / whole:.0f}%" if whole else "-"


def width(text):
    """全形字佔兩格。"""
    return sum(2 if ord(char) > 0x2E7F else 1 for char in text)


def table(header, rows):
    rows = [[str(cell) for cell in row] for row in [header, *rows]]
    widths = [max(width(row[i]) for row in rows) for i in range(len(header))]
    for row in rows:
        first, *others = (cell + " " * (w - width(cell)) if i == 0 else " " * (w - width(cell)) + cell
                          for i, (cell, w) in enumerate(zip(row, widths)))
        print("  ".join([first, *others]).rstrip())


def weapon_rows(summary):
    total = sum(map(len, summary.kills.values()))
    for weapon, kills in sorted(summary.kills.items(), key=lambda item: (-len(item[1]), item[0])):
        distances = [kill["distance"] for kill in kills if kill["distance"] is not None]
        near = sum(distance <= NEAR for distance in distances)
        far = sum(distance > FAR for distance in distances)
        yield [
            weapon or "（其他）",
            len(kills),
            percent(len(kills), total),
            percent(sum(kill["headshot"] for kill in kills), len(kills)),
            percent(near, len(distances)),
            percent(len(distances) - near - far, len(distances)),
            percent(far, len(distances)),
        ]


def map_rows(summary):
    for number, result in sorted(summary.maps.items()):
        rounds = result["rounds"]
        if rounds:
            yield [
                MAPS.get(number, f"地圖 {number}"),
                rounds,
                percent(result["Attacker"], rounds),
                percent(result["Defender"], rounds),
                percent(result["planted"], rounds),
                *(percent(result[reason], rounds) for reason in REASONS),
            ]


def show(summary):
    print(f"{summary.matches} 場比賽，{summary.rounds} 回合（死鬥一場算一回合）")
    if summary.bot_rounds:
        print(f"不計 {summary.bot_rounds} 個有機器人的回合")
    weapons, maps = list(weapon_rows(summary)), list(map_rows(summary))
    if weapons:
        print("\n武器")
        table(["", "擊殺", "佔比", "爆頭", "近", "中", "遠"], weapons)
    if maps:
        print("\n爆破模式的地圖")
        table(["", "回合", "進攻方勝", "防守方勝", "安裝", *REASONS.values()], maps)


def selected(match, args):
    return (
        (not args.mode or match["mode"].lower() == args.mode)
        and (args.map is None or match["map"] == args.map)
        and (not args.version or match["version"] == args.version)
        and (not args.since or match["time"][:10] >= args.since)
        and (not args.until or match["time"][:10] <= args.until)
    )


def main(argv=None):
    sys.stdout.reconfigure(encoding="utf-8")
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("path", metavar="紀錄檔或資料夾", type=Path)
    parser.add_argument("--mode", choices=["bombplant", "deathmatch"])
    parser.add_argument("--map", type=int, metavar="編號")
    parser.add_argument("--version", metavar="版本", help="插件版本，例如 1.0.3")
    parser.add_argument("--since", metavar="YYYY-MM-DD", help="從這一天起")
    parser.add_argument("--until", metavar="YYYY-MM-DD", help="到這一天為止")
    parser.add_argument("--bots", action="store_true", help="計入有機器人的回合")
    args = parser.parse_args(argv)

    files = sorted(args.path.glob("*.jsonl")) if args.path.is_dir() else [args.path]
    if not files or not files[0].is_file():
        print(f"{args.path} 裡沒有比賽紀錄", file=sys.stderr)
        return 1

    summary = Summary()
    for file in files:
        lines, broken = read(file)
        if broken:
            print(f"{file.name}：{broken} 行不完整，略過", file=sys.stderr)
        if not lines or lines[0]["type"] != "match" or lines[0]["format"] != FORMAT:
            print(f"{file.name}：不是這個版本的比賽紀錄，略過", file=sys.stderr)
        elif selected(lines[0], args):
            summary.add(lines, args.bots)
    show(summary)
    return 0


if __name__ == "__main__":
    sys.exit(main())
