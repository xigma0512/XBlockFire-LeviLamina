"""match_summary.py 的測試：python -m unittest discover scripts"""

import contextlib
import io
import json
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import match_summary


def person(number, team, bot=False):
    return {"id": f"p{number}", "team": team, "bot": bot, "pos": [0, 0, 0]}


ANN, BOB = person(1, "Attacker"), person(2, "Attacker")
CID, BOT = person(3, "Defender"), person(4, "Defender", True)


def kill(number, weapon, killer, victim, distance, headshot=False, **more):
    return {"type": "kill", "round": number, "t": 1, "weapon": weapon, "headshot": headshot, "distance": distance,
            "killer": killer, "victim": victim, **more}


def started(number, *players):
    return {"type": "round", "round": number, "t": 0, "players": list(players)}


def ended(number, winner, reason):
    return {"type": "round_end", "round": number, "t": 9, "winner": winner, "reason": reason}


def match(mode="BombPlant", version="1.0.3", day="2026-12-25"):
    return {"type": "match", "format": 1, "version": version, "time": f"{day}T12:00:00+0800", "mode": mode, "map": 2}


BOMB_PLANT = [
    match(),
    started(1, ANN, BOB, CID),
    kill(1, "ak47", ANN, CID, 7, True),
    ended(1, "Attacker", "eliminated"),
    kill(1, "ak47", CID, BOB, 7.01, decided=True),  # 爆破模式仍然計入
    started(2, ANN, BOB, CID),
    {"type": "plant", "round": 2, "t": 3, "player": ANN},
    kill(2, "c4", None, CID, None),
    kill(2, "fragmentation", ANN, ANN, 0),
    kill(2, "fragmentation", ANN, BOB, 3),
    kill(2, "awp", CID, ANN, 20.5),
    ended(2, "Attacker", "exploded"),
    started(3, ANN, CID, BOT),
    kill(3, "ak47", ANN, BOT, 50),
    ended(3, "Attacker", "eliminated"),
    started(4, ANN, CID),
    ended(4, "Defender", "time"),
    started(5, ANN, CID),  # 強制停止：沒有結果
    {"type": "end", "result": "stopped", "winner": None, "attackerScore": 3, "defenderScore": 1},
]
DEATHMATCH = [
    match("Deathmatch", "1.0.4", "2026-12-26"),
    started(1, ANN, CID),
    kill(1, "ak47", ANN, CID, 20),
    kill(1, "ak47", ANN, CID, 20, decided=True),
    {"type": "end", "result": "finished", "winner": "Attacker", "attackerScore": 1, "defenderScore": 0},
]


class MatchSummaryTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = Path(folder.name)
        self.write("a.jsonl", BOMB_PLANT)
        self.write("b.jsonl", DEATHMATCH)

    def write(self, name, lines, rest=""):
        text = "".join(json.dumps(line) + "\n" for line in lines)
        (self.folder / name).write_text(text + rest, encoding="utf-8")

    def run_summary(self, *args):
        out, err = io.TextIOWrapper(io.BytesIO(), encoding="utf-8"), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = match_summary.main([str(self.folder), *args])
        out.seek(0)
        rows = [line.split() for line in out.read().splitlines()]
        return code, {row[0]: row[1:] for row in rows if row}, rows, err.getvalue()

    def test_weapons(self):
        _, table, rows, _ = self.run_summary()
        self.assertEqual(rows[0][0], "2")
        self.assertEqual(rows[0][1], "場比賽，5")  # 爆破 4 個沒有機器人的回合，加上一場死鬥
        # 7、7.01、20 格；死鬥分出勝負後的不計
        self.assertEqual(table["ak47"], ["3", "75%", "33%", "33%", "67%", "0%"])
        self.assertEqual(table["awp"], ["1", "25%", "0%", "0%", "0%", "100%"])
        self.assertNotIn("fragmentation", table)
        self.assertNotIn("c4", table)

    def test_maps(self):
        _, _, rows, _ = self.run_summary()
        dust = next(row for row in rows if row and row[0] == "Dust")
        # 3 回合有結果：進攻方 2 勝，安裝 1 次，全滅、時間到與爆炸各 1 次
        self.assertEqual(dust[3:], ["3", "67%", "33%", "33%", "33%", "33%", "33%", "0%", "0%"])

    def test_bots(self):
        _, _, rows, _ = self.run_summary()
        self.assertEqual(rows[1][:2], ["不計", "1"])
        _, table, _, _ = self.run_summary("--bots")
        self.assertEqual(table["ak47"][0], "4")

    def test_filters(self):
        for args in (["--mode", "deathmatch"], ["--version", "1.0.4"], ["--since", "2026-12-26"]):
            _, table, rows, _ = self.run_summary(*args)
            self.assertEqual(rows[0][0], "1", args)
            self.assertEqual(table["ak47"][0], "1", args)
        _, table, _, _ = self.run_summary("--until", "2026-12-25")
        self.assertEqual(table["ak47"][0], "2")
        _, table, _, _ = self.run_summary("--map", "3")
        self.assertNotIn("ak47", table)

    def test_incomplete_file(self):
        self.write("b.jsonl", DEATHMATCH[:3], '{"type":"kill","rou')
        code, table, _, err = self.run_summary()
        self.assertEqual(code, 0)
        self.assertEqual(table["ak47"][0], "3")
        self.assertIn("b.jsonl：1 行不完整", err)

    def test_other_files(self):
        self.write("c.jsonl", [], "")
        self.write("d.jsonl", [match() | {"format": 2}])
        code, _, rows, err = self.run_summary()
        self.assertEqual((code, rows[0][0]), (0, "2"))
        self.assertIn("c.jsonl", err)
        self.assertIn("d.jsonl", err)

    def test_nothing_there(self):
        for file in self.folder.iterdir():
            file.unlink()
        self.assertEqual(self.run_summary()[0], 1)


if __name__ == "__main__":
    unittest.main()
