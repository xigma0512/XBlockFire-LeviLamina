"""check.py 的測試：python -m unittest discover scripts"""

import json
import shutil
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).parent))
import check

ITEM = "packs/behavior_pack/items/guns/ak47.json"
ICON = "packs/resource_pack/textures/items/gun/ak47.png"
ATTACHABLE = "packs/resource_pack/attachables/gun/ak47.json"
OLD_ATTACHABLE = "packs/resource_pack/attachables/gun/old_gun.json"
PLAYER = "packs/resource_pack/entity/player.entity.json"
SOUNDS = "packs/resource_pack/sounds/sound_definitions.json"


class PackContents(unittest.TestCase):
    """在暫存的副本上每次弄壞一個地方，check_contents() 要指出是哪個檔案。"""

    @classmethod
    def setUpClass(cls):
        directory = tempfile.TemporaryDirectory(prefix="xbf-test-")
        cls.addClassCleanup(directory.cleanup)
        cls.root = Path(directory.name)
        for folder in ("packs", "src/xbf/game"):
            shutil.copytree(check.ROOT / folder, cls.root / folder)
        places = {"ROOT": "", "SRC": "src/xbf/game", "BEHAVIOR": "packs/behavior_pack", "RESOURCE": "packs/resource_pack"}
        patch = mock.patch.multiple(check, **{name: cls.root / path for name, path in places.items()})
        patch.start()
        cls.addClassCleanup(patch.stop)

    def put(self, file, data):
        """換掉檔案的內容，測試結束後還原；None 是刪除。"""
        path = self.root / file
        before = path.read_bytes() if path.exists() else None

        def write(content):
            if content is None:
                path.unlink()
            else:
                path.write_bytes(content)

        self.addCleanup(write, before)
        write(data)

    def replace(self, file, old, new):
        text = check.read(self.root / file)
        self.assertIn(old, text)
        self.put(file, text.replace(old, new, 1).encode())

    def assert_reported(self, *parts):
        problems = check.check_contents()
        self.assertTrue(any(all(part in problem for part in parts) for problem in problems), problems)

    def test_unchanged(self):
        self.assertEqual(check.check_contents(), [])

    def test_broken_json(self):
        self.put(ITEM, b"{")
        self.assert_reported(ITEM, "JSON")

    def test_missing_icon(self):
        self.put(ICON, None)
        self.assert_reported("item_texture.json", "textures/items/gun/ak47")

    def test_misspelled_geometry(self):
        self.replace(ATTACHABLE, "geometry.ak47", "geometry.ak74")
        self.assert_reported(ATTACHABLE, "geometry.ak74")

    def test_misspelled_animation(self):
        self.replace(ATTACHABLE, "animation.ak47.fpp_hold", "animation.ak47.fpp_hodl")
        self.assert_reported(ATTACHABLE, "animation.ak47.fpp_hodl")

    def test_misspelled_sound(self):
        self.replace(SOUNDS, "sounds/game/kill", "sounds/game/kil")
        self.assert_reported(SOUNDS, "sounds/game/kil ")

    def test_misspelled_particle(self):
        file = "src/xbf/game/combat/weapon/systems/grenade/handlers/Flashbang.cpp"
        self.replace(file, "xblockfire:flash_burst", "xblockfire:flash_brust")
        self.assert_reported(file, "xblockfire:flash_brust")

    def test_player_mixes_vanilla_and_ours(self):
        self.replace(PLAYER, "textures/entity/xbf_xray/ally", "textures/entity/xbf_xray/aly")
        self.assert_reported(PLAYER, "textures/entity/xbf_xray/aly")
        self.replace(PLAYER, "animation.skeleton.attack", "animation.zombie.attack")
        self.assertFalse(any("animation.zombie.attack" in problem for problem in check.check_contents()))

    def test_leftover_attachable(self):
        text = check.read(self.root / ATTACHABLE)
        self.put(OLD_ATTACHABLE, text.encode())
        self.assert_reported(OLD_ATTACHABLE, "已經有了")
        self.put(OLD_ATTACHABLE, text.replace("xblockfire:ak47", "xblockfire:old_gun").encode())
        self.assert_reported(OLD_ATTACHABLE, "xblockfire:old_gun")

    def test_leftover_image(self):
        file = "packs/resource_pack/textures/models/gun/old_gun.png"
        self.put(file, b"")
        self.assert_reported(file, "沒有用到")


class FeedIcons(unittest.TestCase):
    """在暫存的副本上改 KillFeed.cpp 的表。"""

    def problems(self, old, new):
        path = "ui/hud/components/KillFeed.cpp"
        text = check.read(check.SRC / path)
        self.assertIn(old, text)
        with tempfile.TemporaryDirectory(prefix="xbf-test-") as directory:
            shutil.copytree(check.SRC, directory, dirs_exist_ok=True)
            (Path(directory) / path).write_text(text.replace(old, new, 1), encoding="utf-8")
            with mock.patch.object(check, "SRC", Path(directory)):
                return check.check_feed_icons()

    def test_unchanged(self):
        self.assertEqual(check.check_feed_icons(), [])

    def test_other_code_than_the_picture(self):
        problems = self.problems('{"ak47", 0xE221, 3}', '{"ak47", 0xE221, 2}')
        self.assertEqual(len(problems), 1)
        self.assertIn("ak47", problems[0])

    def test_weapon_without_icon(self):
        problems = self.problems('{"flashbang", 0xE23A, 1},', "")
        self.assertTrue(any("flashbang" in problem and "沒有圖示" in problem for problem in problems), problems)


class GlyphFonts(unittest.TestCase):
    """在暫存的副本上每次弄壞一個地方。"""

    def problems(self, path, change):
        with tempfile.TemporaryDirectory(prefix="xbf-test-") as directory:
            source, resource = Path(directory) / "game", Path(directory) / "resource_pack"
            shutil.copytree(check.SRC, source)
            shutil.copytree(check.RESOURCE / "ui", resource / "ui")
            file = Path(directory) / path
            text = check.read(file)
            changed = change(text)
            self.assertNotEqual(changed, text)
            file.write_text(changed, encoding="utf-8")
            with mock.patch.multiple(check, SRC=source, RESOURCE=resource):
                return check.check_glyph_fonts()

    def test_unchanged(self):
        self.assertEqual(check.check_glyph_fonts(), [])

    def test_glyph_in_another_file(self):
        file = "ui/hud/components/Sidebar.cpp"
        problems = self.problems(f"game/{file}", lambda text: text + 'auto bars = "\\xEE\\x88\\x87";\n')
        self.assertEqual(len(problems), 1, problems)
        self.assertIn(file, problems[0])

    def test_glyph_in_another_line(self):
        problems = self.problems(
            "game/settings/lang/zh_TW.cpp", lambda text: text.replace('{"hud.sidebar.ping", "', '{"hud.sidebar.ping", "\\uE204', 1)
        )
        self.assertEqual(len(problems), 1, problems)
        self.assertIn("hud.sidebar.ping", problems[0])

    def test_watch_label_not_default(self):
        def smooth(text):
            start = text.index('"xbf_watch":')
            return text[:start] + text[start:].replace('"font_type": "default"', '"font_type": "smooth"', 1)

        problems = self.problems("resource_pack/ui/hud_screen.json", smooth)
        self.assertEqual(len(problems), 1, problems)
        self.assertIn("xbf_watch", problems[0])


class PingRow(unittest.TestCase):
    def test_unchanged(self):
        self.assertEqual(check.check_ping_row(), [])

    def test_other_code_in_the_pack(self):
        with tempfile.TemporaryDirectory(prefix="xbf-test-") as directory:
            file = Path(directory) / "ui/scoreboards.json"
            file.parent.mkdir()
            file.write_text(check.read(check.RESOURCE / "ui/scoreboards.json").replace("§f§e", "§f§6"), encoding="utf-8")
            with mock.patch.object(check, "RESOURCE", Path(directory)):
                self.assertTrue(check.check_ping_row())


class ReadJson(unittest.TestCase):
    def read_json(self, text):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "file.json"
            path.write_text(text, encoding="utf-8")
            return check.read_json(path)

    def test_comments(self):
        self.assertEqual(self.read_json('{ // one\n "a": /* two\n lines */ 1 }'), {"a": 1})

    def test_comment_marks_in_strings(self):
        self.assertEqual(self.read_json(r'{"a": "http://x /* \" */ //"}'), {"a": 'http://x /* " */ //'})

    def test_line_of_error(self):
        with self.assertRaises(json.JSONDecodeError) as caught:
            self.read_json('/* one\n two */\n{"a": }')
        self.assertEqual(caught.exception.lineno, 3)


class ChangelogLength(unittest.TestCase):
    def problems(self, entries):
        with tempfile.TemporaryDirectory() as directory:
            text = "# 更新紀錄\n\n## 未發布\n\n" + "\n".join(f"- {entry}" for entry in entries) + "\n\n## 1.0.0\n\n- " + "舊" * 200 + "\n"
            (Path(directory) / "CHANGELOG.md").write_text(text, encoding="utf-8")
            with mock.patch.object(check, "ROOT", Path(directory)):
                return check.check_changelog()

    def test_limits_apply_to_latest_version_only(self):
        longest = "**" + "字" * check.CHANGELOG_LENGTH + "**"
        self.assertEqual(self.problems([longest] * check.CHANGELOG_ENTRIES), [])

    def test_too_many(self):
        self.assertEqual(len(self.problems(["字"] * (check.CHANGELOG_ENTRIES + 1))), 1)

    def test_too_long(self):
        self.assertEqual(len(self.problems(["字" * (check.CHANGELOG_LENGTH + 1)])), 1)


if __name__ == "__main__":
    unittest.main()
