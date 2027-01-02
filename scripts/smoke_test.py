"""伺服器煙霧測試：在測試用的伺服器上部署、啟動，用機器人把兩種模式各跑一遍，再關閉。

用法：
  python scripts/smoke_test.py --prepare <來源伺服器> <測試目錄>   從關閉中的伺服器建立測試用的副本
  python scripts/smoke_test.py [--no-deploy] <測試目錄>            部署 bin/ 與 packs/ 後測試

只在 --prepare 建立的目錄上執行。結束碼：0 通過，1 沒通過，2 沒有開始。
"""

import argparse
import json
import re
import shutil
import subprocess
import sys
import threading
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MARKER = ".xbf-smoke"
EXE = "bedrock_server_mod.exe"
PROPERTIES = {
    # 不和正式伺服器搶埠，也不讓別人看到或連進來
    "server-port": "19232",
    "server-portv6": "19233",
    "enable-lan-visibility": "false",
    "allow-list": "true",
    "emit-server-telemetry": "false",
    "content-log-console-output-enabled": "true",
}
NOT_COPIED = shutil.ignore_patterns("*.bak", "logs", "worlds", "scratchpad", "*.log", "allowlist.json", "permissions.json")

# 1.0.4 開發途中的檔案，換邊回合與加時賽分數後來改成自動計算
OLD_MATCH_JSON = {
    "version": 1,
    "bombPlant": {"winningScore": 13, "switchSidesAfter": 4, "overtimeLead": 3, "overtimeMaxScore": 40},
    # 沒有真人，機器人由下面的指令加；小大廳與自動建房照預設開著
    "rooms": {"autoBots": False},
}
RULES = {"winningScore": 13, "switchSidesAfter": 12, "overtimeLead": 2, "overtimeMaxScore": 18}

DEATHMATCH_RESPAWN = 5  # 秒，記錄裡沒有訊息

ANSI = re.compile(r"\x1b\[[0-9;?]*[A-Za-z]")
ERROR = re.compile(r"^\S+ (ERR|ERROR|FTL|FATAL) ")
# 指令的回答也會寫成 ERR，由送出指令的地方判斷
ANSWER = re.compile(r"\[Server\] (>> |No targets matched selector)")


class NotStarted(Exception):
    """還沒啟動伺服器就發現不能測試。"""


class Failed(Exception):
    """測試沒通過。"""


# ---- 建立副本 ----


def read_properties(server):
    lines = (server / "server.properties").read_text(encoding="utf-8").splitlines()
    return dict(line.split("=", 1) for line in lines if "=" in line and not line.startswith("#"))


def require_stopped(server):
    """Windows 不讓別人寫入執行中的程式與開啟中的世界；開啟檔案本身不會改變內容。"""
    for file in [server / EXE, *server.glob("worlds/*/db/LOCK")]:
        try:
            file.open("ab").close()
        except PermissionError:
            raise NotStarted(f"{file} 使用中：先關閉那個伺服器") from None


def prepare(source, target):
    if not (source / EXE).is_file() or not (source / "server.properties").is_file():
        raise NotStarted(f"{source} 不是裝好 LeviLamina 的伺服器")
    if target.exists() and any(target.iterdir()):
        raise NotStarted(f"{target} 已經有內容")
    if target.resolve().is_relative_to(source.resolve()):
        raise NotStarted("測試目錄不能放在來源伺服器裡面")
    require_stopped(source)

    print(f"複製 {source} → {target} ...")
    shutil.copytree(source, target, ignore=NOT_COPIED, dirs_exist_ok=True)
    world = read_properties(source)["level-name"].strip()
    shutil.copytree(source / "worlds" / world, target / "worlds" / world)
    for name in ("allowlist.json", "permissions.json"):
        (target / name).write_text("[]\n", encoding="utf-8")

    lines = (target / "server.properties").read_text(encoding="utf-8").splitlines()
    kept = [line for line in lines if line.split("=", 1)[0].strip() not in PROPERTIES]
    kept += [f"{key}={value}" for key, value in PROPERTIES.items()]
    (target / "server.properties").write_text("\n".join(kept) + "\n", encoding="utf-8")
    # 最後才寫：複製到一半的目錄不能拿來測試
    (target / MARKER).write_text("scripts/smoke_test.py 建立的測試用副本，可以整個刪除。\n", encoding="utf-8")
    print("完成")


# ---- 伺服器 ----


class Server:
    def __init__(self, directory):
        self.lines = []
        self.position = 0  # 還沒比對過的第一行
        self.changed = threading.Condition()
        self.closed = False
        self.process = subprocess.Popen(
            [str(directory / EXE)], cwd=directory, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT
        )
        threading.Thread(target=self._read, daemon=True).start()

    def _read(self):
        for raw in self.process.stdout:
            line = ANSI.sub("", raw.decode("utf-8", "replace")).strip()
            with self.changed:
                self.lines.append(line)
                self.changed.notify_all()
        with self.changed:
            self.closed = True
            self.changed.notify_all()

    def find(self, pattern, timeout):
        """等到出現符合的一行，之後從下一行繼續找。逾時、出現錯誤或伺服器結束時是 None。"""
        pattern = re.compile(pattern)
        deadline = time.monotonic() + timeout
        with self.changed:
            at = self.position
            while True:
                for i in range(at, len(self.lines)):
                    if match := pattern.search(self.lines[i]):
                        self.position = i + 1
                        return match
                at = len(self.lines)
                left = deadline - time.monotonic()
                if self.closed or left <= 0 or self.errors():
                    return None
                self.changed.wait(left)

    def watch(self, seconds):
        """讓比賽進行一段時間；這段時間內出現錯誤或伺服器結束就不通過。"""
        with self.changed:
            self.changed.wait_for(lambda: self.closed or self.errors(), seconds)
        if self.errors():
            raise Failed("伺服器記錄出現錯誤")
        if self.closed:
            raise Failed("伺服器自行結束")

    def errors(self):
        return [line for line in self.lines if ERROR.search(line) and not ANSWER.search(line)]

    def expect(self, pattern, timeout, what):
        match = self.find(pattern, timeout)
        if match:
            return match
        if self.errors():
            raise Failed(f"{what}：伺服器記錄出現錯誤")
        raise Failed(f"{what}：{'伺服器結束前' if self.closed else f'{timeout} 秒內'}沒有出現 /{pattern}/")

    def send(self, command):
        try:
            self.process.stdin.write((command + "\n").encode("utf-8"))
            self.process.stdin.flush()
        except OSError:
            raise Failed(f"送不出 {command}：伺服器已結束") from None

    def command(self, command, pattern, timeout=5):
        self.send(command)
        return self.expect(pattern, timeout, command)

    def command_when_ready(self, command, pattern, timeout=15):
        """切換階段的途中不接受指令（不到一秒），被拒絕就再送一次。"""
        deadline = time.monotonic() + timeout
        while True:
            answer = self.command(command, r">> .*")[0]
            if re.search(pattern, answer):
                return
            if time.monotonic() > deadline:
                raise Failed(f"{command}：{answer}")
            time.sleep(0.2)

    def close(self):
        """只結束自己啟動的這一個。"""
        if self.process.poll() is not None:
            return
        try:
            self.send("stop")
            self.process.wait(20)
        except (Failed, subprocess.TimeoutExpired):
            self.process.kill()
            self.process.wait()


# ---- 測試 ----


def expected_versions():
    pack = json.loads((ROOT / "packs/behavior_pack/manifest.json").read_text(encoding="utf-8"))
    plugin = re.search(r'modVersion = "([^"]+)"', (ROOT / "xmake.lua").read_text(encoding="utf-8"))[1]
    return plugin, ".".join(map(str, pack["header"]["version"]))


def check_version(server, what, pattern, expected):
    version = server.expect(pattern, 60, f"載入{what}")[1]
    if version != expected:
        raise Failed(f"{what}的版本是 {version}，應該是 {expected}")
    print(f"  {what} {version}")


def start_match(server, fight=True):
    server.command_when_ready("xblockfire:forcestart", "強制開始|重新開始比賽")
    server.expect(r"Map loaded by (\d+) of \1 players", 70, "載入地圖")
    if fight:
        server.expect(r"Match record: \S+\.jsonl", 30, "進入戰鬥階段")
        server.watch(1)


def play(server, mode, name):
    """比賽中有人陣亡、重新開始、強制停止。"""
    bomb_plant = mode == "bombplant"
    guns = "testfor @e[type=xblockfire:dropped_gun]"

    server.command_when_ready(f"xblockfire:setting.gamemode {mode}", f"設定遊戲模式為 .*{name}")
    start_match(server)
    server.command("kill Bot1", "Killed Bot1")
    server.expect("Bot Bot1 respawned", 5, "機器人重生")
    server.command("testfor @a[name=Bot1,m=spectator]", "Found Bot1")
    if not bomb_plant:
        server.watch(DEATHMATCH_RESPAWN)
        server.command("testfor @a[name=Bot1,m=adventure]", "Found Bot1")
    # 只有爆破模式會留下死者的槍
    server.command(guns, "Found " if bomb_plant else "No targets matched selector")
    start_match(server, fight=False)
    server.command(guns, "No targets matched selector")
    server.command_when_ready("xblockfire:forcestop", "強制停止")
    print(f"  {name}")


def run(server):
    plugin, behavior_pack = expected_versions()
    check_version(server, "插件", r"\[LeviLamina\] .* xblockfire v(\S+)", plugin)
    check_version(server, "行為包", r"Pack Stack .* XBlockFire \(.* version: ([\d.]+)\)", behavior_pack)
    server.expect("XBlockFire enabled", 60, "啟用插件")

    # 啟用後的第一個 tick 之前還沒有大廳
    server.command_when_ready("xblockfire:setting.gamemode bombplant", "設定遊戲模式為")
    server.command("xblockfire:setting.gamemap 0", "設定.*地圖")  # 上次測試留下的可能是別張
    server.command("xblockfire:bot.active false", "站著不動")  # 只有測試決定誰陣亡
    server.command("xblockfire:bot.add attacker 2", "已新增 2 個")
    server.command("xblockfire:bot.add defender 2", "已新增 2 個")
    play(server, "bombplant", "爆破模式")
    play(server, "deathmatch", "團隊死鬥")

    # 一隊全部離開，比賽就結束
    server.command_when_ready("xblockfire:setting.gamemode bombplant", "設定遊戲模式為")
    start_match(server)
    server.command("xblockfire:debug.hitches", "最近 20 秒.*停頓")
    server.command("xblockfire:bot.remove Bot3", "已移除")
    server.command("xblockfire:bot.remove Bot4", "已移除")
    server.expect("Map rotation: 0 -> 2", 15, "比賽結束後換地圖")
    print("  地圖輪替")

    # 在比賽中關閉，機器人還在
    server.command("xblockfire:bot.add defender 2", "已新增 2 個")
    start_match(server)
    server.command("stop", "Quit correctly", 30)
    try:
        code = server.process.wait(30)
    except subprocess.TimeoutExpired:
        raise Failed("顯示 Quit correctly 之後，30 秒內沒有結束") from None
    if code != 0:
        raise Failed(f"伺服器的結束碼是 {code}")
    print("  比賽中關閉伺服器")
    if server.errors():
        raise Failed("伺服器記錄出現錯誤")


def check_records(files):
    """run() 的每一場比賽都要有完整的紀錄。"""
    results = []
    for file in files:
        text = file.read_text(encoding="utf-8")
        try:
            lines = [json.loads(line) for line in text.splitlines()]
        except json.JSONDecodeError as error:
            raise Failed(f"{file.name} 不是正確的 JSON：{error}") from None
        if "Bot" in text:
            raise Failed(f"{file.name} 裡有玩家名稱")
        rules = lines[0]["rules"]
        if lines[0]["mode"] == "BombPlant" and {key: rules.get(key) for key in RULES} != RULES:
            raise Failed(f"{file.name} 的規則是 {rules}，應該有 {RULES}")
        kills = sum(line["type"] == "kill" for line in lines)
        results.append((lines[0]["mode"], lines[0]["map"], kills, lines[-1].get("result")))
    expected = [
        ("BombPlant", 0, 1, "stopped"),
        ("Deathmatch", 0, 1, "stopped"),
        ("BombPlant", 0, 0, "finished"),
        ("BombPlant", 2, 0, "shutdown"),
    ]
    if results != expected:
        raise Failed(f"比賽紀錄是 {results}，應該是 {expected}")
    print("  比賽紀錄")


def git_bash():
    """PATH 上的 bash 可能是 WSL 的。"""
    core = subprocess.run(["git", "--exec-path"], capture_output=True, text=True, check=True).stdout.strip()
    return Path(core).parents[2] / "bin" / "bash.exe"


def smoke_test(directory, deploy):
    if not (directory / MARKER).is_file():
        raise NotStarted(f"{directory} 不是 --prepare 建立的測試目錄")
    require_stopped(directory)
    if deploy:
        script = [str(git_bash()), str(ROOT / "scripts/deploy.sh"), directory.resolve().as_posix()]
        if subprocess.run(script).returncode != 0:
            raise NotStarted("部署失敗")

    # 測試用預設的設定，不用來源伺服器的；插件會重新產生
    config = directory / "mods/xblockfire/config"
    config.mkdir(parents=True, exist_ok=True)
    for name in ("match.json", "weapon.json", "xray.json"):
        (config / name).unlink(missing_ok=True)
    # 有已經拿掉的欄位也要能讀取，其他的值要留著：check_records()
    (config / "match.json").write_text(json.dumps(OLD_MATCH_JSON), encoding="utf-8")

    log = directory / "smoke_test.log"
    records = directory / "mods/xblockfire/data/matches"
    old = set(records.glob("*.jsonl"))
    server = Server(directory)
    try:
        run(server)
        check_records(sorted(set(records.glob("*.jsonl")) - old))
    except Failed as failure:
        last = server.lines[-10:]
        server.close()
        print(f"沒通過：{failure}")
        for line in server.errors():
            print(f"  {line}")
        print("最後幾行：")
        for line in last:
            print(f"  {line}")
        print(f"完整輸出：{log}")
        return 1
    finally:
        server.close()
        log.write_text("\n".join(server.lines), encoding="utf-8")
    print("通過")
    return 0


def main():
    sys.stdout.reconfigure(encoding="utf-8", line_buffering=True)
    sys.stderr.reconfigure(encoding="utf-8")
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--prepare", metavar="來源伺服器", type=Path, help="從這個關閉中的伺服器建立測試目錄")
    parser.add_argument("--no-deploy", action="store_true", help="測試目錄裡原本的插件")
    parser.add_argument("directory", metavar="測試目錄", type=Path)
    args = parser.parse_args()
    try:
        if args.prepare:
            prepare(args.prepare, args.directory)
            return 0
        return smoke_test(args.directory, not args.no_deploy)
    except NotStarted as reason:
        print(f"沒有開始：{reason}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
