"""檢查不需要建置就能發現的錯誤：分層、插件與包兩邊重複的數值、包的版本、tools/rp/ 產生的檔案是不是最新的。

用法：python scripts/check.py
不會改到儲存庫：產生的檔案在暫存目錄重新產生後比對。最後一行列出沒檢查的項目與原因（例如沒有安裝 Pillow 或 numpy）。
結束碼：0 通過，1 有任何一項沒通過。
"""

import ast
import importlib.util
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "src/xbf/game"
TOOLS = ROOT / "tools/rp"
BEHAVIOR = ROOT / "packs/behavior_pack"
RESOURCE = ROOT / "packs/resource_pack"

# 依執行順序（docs/DEVELOPMENT.md）：工具與需要的套件
GENERATORS = {
    "gen_rp": ["PIL"],
    "gen_guns": ["PIL", "numpy"],
    "gen_item_models": ["PIL"],
    "gen_gun_anim": ["PIL"],
    "gen_shop_form": [],
    "gen_glyphs": ["PIL"],
    "gen_grenade_particles": ["PIL", "numpy"],
    "gen_dropped_gun": ["PIL"],
}
NOT_REPEATABLE = {
    "gen_minimap": "需要世界存檔",
    "gen_sounds": "錄音不在儲存庫中，只比對長度",
}
PACKAGES = {"PIL": "Pillow"}  # 安裝時的名稱和 import 不同的

UNIT = 50  # tools/rp/ 的 GUNS 以 50 毫秒為單位
RELOAD_SOUND_LONGER = 100  # 毫秒，gen_sounds.py 在換彈時間之後留的尾音
PLANTING_SOUND_SHORTER = 100  # 毫秒，安裝的聲音在完成前結束
SMOKE_SOUND_SHORTER = 1000  # 毫秒，煙霧的聲音在消失前淡出


# ---- 讀取 ----


def read(path):
    return path.read_text(encoding="utf-8")


def find(path, pattern):
    match = re.search(pattern, read(path), re.S)
    if not match:
        raise ValueError(f"{path.relative_to(ROOT).as_posix()} 裡找不到 /{pattern}/")
    return match


def assigned(tool, name):
    """工具裡 name = ... 右邊的語法樹；不執行工具，所以不需要它用到的套件。"""
    path = TOOLS / f"{tool}.py"
    for node in ast.parse(read(path)).body:
        if isinstance(node, ast.Assign) and any(isinstance(t, ast.Name) and t.id == name for t in node.targets):
            return node.value
    raise ValueError(f"{path.name} 裡找不到 {name}")


def constant(tool, name):
    return ast.literal_eval(assigned(tool, name))


def gun_configs():
    """GunConfigs.cpp 的每把槍：{參數名稱: 原文}，包含建立之後另外設定的欄位。"""
    path = SRC / "combat/weapon/config/gun/GunConfigs.cpp"
    code = re.sub(r"//[^\n]*", "", read(path))
    names = [part.split()[-1] for part in find(path, r"GunConfigType make\((.*?)\)\s*\{")[1].split(",")]
    guns = {}
    for gun, args in re.findall(r'm\["(\w+)"\]\s*=\s*make\((.*?)\);', code, re.S):
        values = [value.strip() for value in re.split(r",(?![^{]*\})", args)]
        guns[gun] = dict(zip(names, values, strict=True))
    for gun, field, value in re.findall(r'm\["(\w+)"\]\.([\w.]+)\s*=\s*([^;]+);', code):
        guns[gun][field.split(".")[-1]] = value
    if not guns:
        raise ValueError(f"{path.name} 裡找不到槍")
    return guns


def sound_ms(name):
    """ogg 的長度：最後一頁的取樣位置除以取樣率。"""
    data = (RESOURCE / "sounds" / f"{name}.ogg").read_bytes()
    rate_at, samples_at = data.index(b"\x01vorbis") + 12, data.rindex(b"OggS") + 6
    rate = int.from_bytes(data[rate_at:rate_at + 4], "little")
    samples = int.from_bytes(data[samples_at:samples_at + 8], "little")
    return round(samples / rate * 1000)


# ---- 檢查：回傳發現的問題 ----


def differences(what, *sides):
    """sides：(出處, 數值)，第一個是插件的。"""
    (source, expected), *others = sides
    return [f"{what}：{source} 是 {expected}，{other} 是 {value}" for other, value in others if value != expected]


def check_layers():
    result = subprocess.run(
        [sys.executable, "-B", str(ROOT / "scripts/include_graph.py"), "-v"], capture_output=True, encoding="utf-8"
    )
    return (result.stdout + result.stderr).splitlines() if result.returncode else []


def check_gun_lists():
    guns = list(gun_configs())
    order = re.findall(r'"(\w+)"', find(SRC / "core/drops/DroppedWeapons.cpp", r"kGunOrder\{(.*?)\}")[1])
    entity = json.loads(read(BEHAVIOR / "entities/weapons/dropped_gun.json"))["minecraft:entity"]["description"]
    lists = {
        "DroppedWeapons.cpp 的 kGunOrder": order,
        "gen_gun_anim.py 的 GUNS": constant("gen_gun_anim", "GUNS"),
        "gen_rp.py 的 GUNS": constant("gen_rp", "GUNS"),
        "gen_sounds.py 的 RELOAD": reload_sounds(),
    }
    problems = [
        f"{name} 和 GunConfigs.cpp 的槍不同：{'、'.join(sorted(set(guns) ^ set(listed)))}"
        for name, listed in lists.items()
        if set(listed) != set(guns)
    ]
    model_order = list(constant("gen_dropped_gun", "ORDER"))
    for i in range(max(len(order), len(model_order))):
        ours, theirs = (names[i] if i < len(names) else "（沒有）" for names in (order, model_order))
        problems += differences(f"地上的第 {i + 1} 把槍", ("DroppedWeapons.cpp", ours), ("gen_dropped_gun.py 的 ORDER", theirs))
    limit = entity["properties"]["xblockfire:gun_index"]["range"]
    return problems + differences(
        "地上的槍的編號範圍", ("DroppedWeapons.cpp", [0, len(order)]), ("行為包 dropped_gun.json 的 gun_index", limit)
    )


def reload_sounds():
    table = assigned("gen_sounds", "RELOAD")
    return {ast.literal_eval(gun): ast.literal_eval(entry.elts[0]) for gun, entry in zip(table.keys, table.values)}


def check_gun_times():
    animations, fire, sounds = constant("gen_gun_anim", "GUNS"), constant("gen_rp", "GUNS"), reload_sounds()
    slowest_tap = int(find(SRC / "combat/weapon/systems/gun/FirePrediction.cpp", r"kSlowestTap = (\d+)")[1])
    problems, predicted = [], {"none"}
    for gun, config in gun_configs().items():
        if gun not in animations or gun not in fire or gun not in sounds:
            continue  # check_gun_lists 會列出
        raised, reloaded, rate = (int(config[key]) for key in ("raiseTime", "reloadTime", "rate"))
        burst = config["mode"] == "FireModeEnum::Burst"
        _, shown_raise, shown_reload, shown_rate, _ = animations[gun]
        mode, predicted_rate = fire[gun]
        ours = "GunConfigs.cpp"
        problems += differences(f"{gun} 的舉槍毫秒數", (ours, raised), ("gen_gun_anim.py", round(shown_raise * UNIT)))
        problems += differences(
            f"{gun} 的換彈毫秒數", (ours, reloaded), ("gen_gun_anim.py", round(shown_reload * UNIT)), ("gen_sounds.py", sounds[gun]),
            ("音效檔", sound_ms(f"gun/reload/{gun}") - RELOAD_SOUND_LONGER),
        )
        # 點放的槍：動畫跟著每一發，按下之間的間隔只在 gen_rp.py
        shot = int(config["burstInterval"]) if burst else rate
        problems += differences(f"{gun} 每發的間隔毫秒數", (ours, shot), ("gen_gun_anim.py", round(shown_rate * UNIT)))
        problems += differences(f"{gun} 的射速毫秒數", (ours, rate), ("gen_rp.py", round(predicted_rate * UNIT)))

        # 和 FirePrediction.cpp 的 fireableGun() 相同
        if config["releaseToFire"] == "true":
            expected = "release"
        elif config["mode"] == "FireModeEnum::FullyAuto":
            expected = "auto"
        else:
            expected = "semi" if rate > slowest_tap else "server"
        problems += differences(f"{gun} 的射擊模式", (ours, expected), ("gen_rp.py", mode))
        if expected in ("auto", "semi"):
            predicted.add(gun)

    player = json.loads(read(BEHAVIOR / "entities/player.json"))["minecraft:entity"]["description"]
    allowed = set(player["properties"]["player:predict_gun"]["values"])
    if allowed != predicted:
        problems.append(f"行為包 player.json 的 predict_gun 和客戶端預測的槍不同：{'、'.join(sorted(allowed ^ predicted))}")
    return problems


def check_other_times():
    planting = int(find(SRC / "core/c4/states/Planting.h", r"PLANTING_TIME = (\d+);")[1]) * 50 - PLANTING_SOUND_SHORTER
    sound = float(find(TOOLS / "gen_sounds.py", r"def planting\(\):.*?np\.zeros\(int\(([\d.]+) \* RATE\)\)")[1])
    problems = differences(
        "安裝 C4 的聲音毫秒數", (f"Planting.h（減 {PLANTING_SOUND_SHORTER}）", planting), ("gen_sounds.py", round(sound * 1000)),
        ("音效檔", sound_ms("c4/planting")),
    )

    smoke = find(SRC / "combat/weapon/systems/grenade/handlers/SmokeGrenade.cpp", r"DURATION = (\d+) \* 20;")
    sound = find(TOOLS / "gen_sounds.py", r"def smoke_explode\(\):.*?length = ([\d.]+) \* DEEP")
    problems += differences(
        "煙霧彈的聲音毫秒數", (f"SmokeGrenade.cpp（減 {SMOKE_SOUND_SHORTER}）", int(smoke[1]) * 1000 - SMOKE_SOUND_SHORTER),
        ("gen_sounds.py", round(float(sound[1]) * 1000)), ("音效檔", sound_ms("grenade/smoke_explode")),
    )

    raised = int(find(SRC / "combat/weapon/systems/ItemRaise.cpp", r"RAISE_MS\s*= (\d+);")[1])
    animations = {
        name: animation["animation_length"]
        for item in ("grenade", "knife")
        for name, animation in json.loads(read(RESOURCE / f"animations/xbf_{item}.animation.json"))["animations"].items()
        if "animation_length" in animation
    }
    draws = {name: length for name, length in animations.items() if name.endswith(".draw")}
    if not {"animation.xbf.flashbang.draw", "animation.xbf.knife.draw"} <= draws.keys():
        problems.append("沒有舉起投擲物或刀的動畫")
    for name, length in draws.items():
        problems += differences("投擲物與刀的舉起毫秒數", ("ItemRaise.cpp", raised), (name, round(length * 1000)))

    flight = read(SRC / "combat/weapon/systems/grenade/GrenadeFlight.h")
    speed, gravity = (float(re.search(rf"\b{name}\s*= ([\d.]+);", flight)[1]) for name in ("SPEED", "GRAVITY"))
    for path in sorted((BEHAVIOR / "entities/grenades").glob("*.json")):
        thrown = json.loads(read(path))["minecraft:entity"]["component_groups"]["overhand_throw"]["minecraft:projectile"]
        problems += differences(
            f"{path.stem} 的初速、重力與阻力", ("GrenadeFlight.h", (speed, gravity, 1)),
            (path.name, (thrown["power"], thrown["gravity"], thrown["inertia"])),
        )

    per_second = float(find(SRC / "combat/weapon/systems/gun/WeaponSettings.h", r"attacksPerSecond\s*= ([\d.]+);")[1])
    problems += differences(
        "揮刀的間隔秒數", ("WeaponSettings.h", 1 / per_second), ("gen_gun_anim.py 的 KNIFE_PERIOD", constant("gen_gun_anim", "KNIFE_PERIOD"))
    )
    slashes = {name: length for name, length in animations.items() if ".slash_" in name}
    slashes["gen_rp.py 的 KNIFE_SLASH_SECONDS"] = constant("gen_rp", "KNIFE_SLASH_SECONDS")
    combo = int(find(SRC / "combat/weapon/systems/knife/KnifeSystem.cpp", r"COMBO_MS = (\d+);")[1])
    # 下一刀可以打斷收刀，但不能打斷揮砍本身；伺服器隔 COMBO_MS 才會再用同一種揮砍，之前一定要播完
    problems += [f"揮刀的動畫太長：{name}（{length} 秒）" for name, length in slashes.items() if length * 1000 >= combo]
    if constant("gen_gun_anim", "SLASH_SECONDS") >= 1 / per_second:
        problems.append("揮砍本身（gen_gun_anim.py 的 SLASH_SECONDS）比揮刀的間隔長")
    return problems + differences(
        "揮刀從第一種重新開始的毫秒數", ("KnifeSystem.cpp", combo),
        ("gen_gun_anim.py 的 COMBO_SECONDS", round(constant("gen_gun_anim", "COMBO_SECONDS") * 1000)),
    )


def check_overhead_tags():
    plugin = int(find(SRC / "ui/hud/components/OverheadTags.cpp", r"WITH_C4\s*=\s*(\d+)")[1])
    return differences("攜帶 C4 的標記", ("OverheadTags.cpp", plugin), ("gen_rp.py 的 TAG_C4", constant("gen_rp", "TAG_C4")))


def git(*args):
    """不是 git 儲存庫或沒有安裝 git 時是 None。"""
    try:
        result = subprocess.run(["git", "--no-optional-locks", "-C", str(ROOT), *args], capture_output=True, encoding="utf-8")
    except FileNotFoundError:
        return None
    return result.stdout if result.returncode == 0 else None


def changed_since_raise(pack, version):
    """提高到這個版本之後又改過的檔案；看不出何時提高時是 None。"""
    folder = f"packs/{pack}"
    # 只看主線：合併進來的內容以合併的時候為準
    commits = (git("log", "--first-parent", "--format=%H", "--", f"{folder}/manifest.json") or "").split()
    raised = None
    for commit in commits:
        if json.loads(git("show", f"{commit}:{folder}/manifest.json"))["header"]["version"] != version:
            break
        raised = commit
    else:
        if not commits or git("rev-parse", "--is-shallow-repository") != "false\n":
            return None
    if not raised:
        return []  # 還沒提交的新版本
    changed = git("diff", "--name-only", raised, "--", folder).splitlines()
    return changed + git("ls-files", "--others", "--exclude-standard", "--", folder).splitlines()


def check_versions(skipped):
    problems, versions = [], {}
    for path, name in ((BEHAVIOR, "行為包"), (RESOURCE, "資源包")):
        manifest = json.loads(read(path / "manifest.json"))
        version = manifest["header"]["version"]
        versions[name] = ".".join(map(str, version))
        for module in manifest["modules"]:
            problems += differences(f"{name}的 manifest.json", ("header", version), ("modules", module["version"]))
        changed = changed_since_raise(path.name, version)
        if changed is None:
            skipped.append(f"{name}改過後有沒有提高版本（沒有完整的 git 紀錄）")
        elif changed:
            problems.append(f"{name}提高到 {versions[name]} 之後又改過 {len(changed)} 個檔案，要再提高：{shortened(changed)}")
    noted = find(ROOT / "CHANGELOG.md", r"需求：[^\n]*?行為包 ([\d.]+)、資源包 ([\d.]+\d)")
    for (name, version), written in zip(versions.items(), noted.groups()):
        problems += differences(f"{name}的版本", ("manifest.json", version), ("CHANGELOG.md 最新的「需求」", written))
    return problems


def shortened(names, limit=8):
    return "、".join(names[:limit]) + (" …" if len(names) > limit else "")


def same_file(one, other):
    if one.read_bytes() == other.read_bytes():
        return True
    if one.suffix != ".png":
        return False
    from PIL import Image  # 產生圖片的工具都需要 Pillow，所以一定有

    with Image.open(one) as a, Image.open(other) as b:  # 壓縮的結果會隨 Pillow 的版本改變
        return a.size == b.size and a.convert("RGBA").tobytes() == b.convert("RGBA").tobytes()


def check_generated(skipped):
    problems = [
        f"check.py 沒有列出 {path.name}" for path in sorted(TOOLS.glob("gen_*.py")) if path.stem not in {*GENERATORS, *NOT_REPEATABLE}
    ]
    with tempfile.TemporaryDirectory(prefix="xbf-check-") as directory:
        copy = Path(directory) / "packs/resource_pack"
        shutil.copytree(RESOURCE, copy)
        for tool, needed in GENERATORS.items():
            if missing := [PACKAGES.get(name, name) for name in needed if not importlib.util.find_spec(name)]:
                skipped.append(f"{tool}（沒有安裝 {'、'.join(missing)}）")
                continue
            # -B：不在儲存庫裡留下 __pycache__
            result = subprocess.run(
                [sys.executable, "-B", str(TOOLS / f"{tool}.py"), str(copy)], cwd=directory, capture_output=True, encoding="utf-8",
                env={**os.environ, "PYTHONIOENCODING": "utf-8"},
            )
            if result.returncode:
                return [*problems, f"{tool}.py 執行失敗：", *result.stderr.splitlines()[-5:]]
        for path in sorted(copy.rglob("*")):
            name = path.relative_to(copy)
            if path.is_file() and not ((RESOURCE / name).is_file() and same_file(path, RESOURCE / name)):
                problems.append(f"packs/resource_pack/{name.as_posix()} 和工具產生的不同")
    skipped += [f"{tool}（{reason}）" for tool, reason in NOT_REPEATABLE.items()]
    return problems


def main():
    skipped, failed = [], False
    checks = {
        "分層": check_layers,
        "槍的清單與順序": check_gun_lists,
        "槍的時間與射擊模式": check_gun_times,
        "C4、投擲物與刀的時間": check_other_times,
        "頭頂資訊": check_overhead_tags,
        "包的版本": lambda: check_versions(skipped),
        "產生的檔案": lambda: check_generated(skipped),
    }
    for name, check in checks.items():
        try:
            problems = check()
        except (ValueError, LookupError, OSError, SyntaxError) as error:  # 檔案的寫法變了：不能當作通過
            problems = [f"讀不懂要檢查的內容：{type(error).__name__}: {error}"]
        failed = failed or bool(problems)
        print(f"{name}：{'沒通過' if problems else '通過'}")
        for problem in problems:
            print(f"  {problem}")
    print("沒通過" if failed else "通過")
    print(f"沒檢查：{'；'.join(skipped) or '無'}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8", line_buffering=True)
    sys.exit(main())
