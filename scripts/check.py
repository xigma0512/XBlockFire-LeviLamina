"""檢查不需要建置就能發現的錯誤：分層、插件與包兩邊重複的數值、包的內容與版本、更新紀錄的長度、tools/rp/ 產生的檔案是不是最新的。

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
from collections import defaultdict
from pathlib import Path, PurePosixPath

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
    "gen_pause": [],
    "gen_glyphs": ["PIL"],
    "gen_grenade_particles": ["PIL", "numpy"],
    "gen_dropped_gun": ["PIL", "numpy"],
    "gen_health_pack": ["PIL"],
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

# 更新紀錄最新的版本（docs/DEVELOPMENT.md「更新紀錄與 release note」）
CHANGELOG_ENTRIES = 12
CHANGELOG_LENGTH = 70  # 字，不算粗體與反引號的符號

# 包用到的名稱都要在包裡找得到，包裡有的也都要用到，除了這些原版的名稱（原版的檔案不在儲存庫中）
VANILLA = {
    "entity_alphatest", "entity_alphatest_glint", "entity_alphablend", "entity_emissive", "particles_add", "particles_alpha", "particles_blend",
    "textures/misc/enchanted_item_glint",
    "controller.render.default", "controller.render.item_default",
    "sounds/armor/equip_chain1", "sounds/armor/equip_chain3", "sounds/armor/equip_chain5",
    "spyglass",  # 圖示：AWP 是原版的望遠鏡
}
# 由原版的檔案改成，或同時使用原版資源的程式：只有名稱看得出是專案的（is_ours）才要找得到
MIXED = (
    "packs/resource_pack/entity/player.entity.json", "packs/resource_pack/attachables/leather_leggings.player.json",
    "packs/resource_pack/ui/", "src/",
)
SHARED_FOLDERS = {"textures/items", "textures/ui"}  # 原版也有的資料夾；其他放了圖片的資料夾都是專案的
LOADED_BY_GAME = ["pack_icon", "font/glyph_E2"]  # 遊戲依檔名讀取的圖片，沒有檔案會提到

# 只有 default 字型讀得到 font/glyph_E2.png：用到圖示字元的原始碼 -> ui/hud_screen.json 裡畫出這些文字的控制項
GLYPH_TEXTS = {
    "ui/hud/components/KillFeed.cpp": "xbf_kill_feed",
    "ui/hud/components/KillFeed.h": "xbf_kill_feed",
    "ui/hud/components/WatchHud.cpp": "xbf_watch",
    "settings/lang/zh_TW.cpp": "xbf_watch",
}
GLYPH_LINES = {"hud.buying.subtitle"}  # zh_TW.cpp 裡有圖示字元、畫在上面那個控制項的文字


# ---- 讀取 ----


def read(path):
    return path.read_text(encoding="utf-8")


def read_json(path):
    """包的 JSON 可以有註解；註解換成同樣行數的空白，錯誤的行數才正確。"""
    tokens = r'"(?:\\.|[^"\\])*"|//[^\n]*|/\*.*?\*/'
    return json.loads(re.sub(tokens, lambda m: m[0] if m[0][0] == '"' else re.sub(r"[^\n]", " ", m[0]), read(path), flags=re.S))


def strings(value):
    """值裡面所有的字串，不包含鍵。"""
    if isinstance(value, str):
        return [value]
    parts = value.values() if isinstance(value, dict) else value if isinstance(value, list) else []
    return [text for part in parts for text in strings(part)]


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
    order = re.findall(r'"(\w+)"', find(SRC / "combat/weapon/config/gun/GunConfigs.h", r"kGunOrder\{(.*?)\}")[1])
    entity = json.loads(read(BEHAVIOR / "entities/weapons/dropped_gun.json"))["minecraft:entity"]["description"]
    lists = {
        "GunConfigs.h 的 kGunOrder": order,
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
        # 第一人稱的掏槍動畫（gen_gun_anim.py）也用 ORDER 認自己的編號
        problems += differences(f"第 {i + 1} 把槍", ("GunConfigs.h", ours), ("gen_dropped_gun.py 的 ORDER", theirs))
    limit = entity["properties"]["xblockfire:gun_index"]["range"]
    player = json.loads(read(BEHAVIOR / "entities/player.json"))["minecraft:entity"]["description"]["properties"]
    problems += differences(
        "掏槍編號的上限（編號 × 16 + 15 以內）", ("GunConfigs.h", True), ("player.json 的 player:raise_seq", player["player:raise_seq"]["range"][1] >= len(order) * 16 + 15)
    )
    return problems + differences(
        "地上的槍的編號範圍", ("GunConfigs.h", [0, len(order)]), ("行為包 dropped_gun.json 的 gun_index", limit)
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


def check_walking():
    problems = []
    for gun, config in gun_configs().items():
        if "FullyAuto" not in config["mode"]:
            continue
        item = read_json(BEHAVIOR / f"items/guns/{gun}.json")["minecraft:item"]
        pack = item["components"]["minecraft:use_modifiers"].get("movement_modifier", 1)
        problems += differences(f"{gun} 按住扳機時的速度", ("GunConfigs.cpp", float(config.get("walkWhenHeld", 1))), (f"{gun}.json", pack))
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


def check_feed_icons():
    """擊殺訊息的武器圖示：插件的表和字型圖一致，每把槍與每種投擲物都有。"""
    table = find(SRC / "ui/hud/components/KillFeed.cpp", r"kFeedIcons\[\]\{(.*?)\};")[1]
    plugin = {name: (int(code, 16), int(parts)) for name, code, parts in re.findall(r'\{"(\w+)",\s*0x(\w+),\s*(\d+)\}', table)}
    pack = constant("gen_glyphs", "WEAPON_ICONS")
    problems = [
        problem
        for name in sorted({*plugin, *pack})
        for problem in differences(f"{name} 的圖示（字元、格數）", ("KillFeed.cpp", plugin.get(name)), ("gen_glyphs.py", pack.get(name)))
    ]
    needed = {*gun_configs(), "knife", *(path.stem for path in (BEHAVIOR / "entities/grenades").glob("*.json"))}
    return problems + [f"{name} 在擊殺訊息沒有圖示（KillFeed.cpp 的 kFeedIcons）" for name in sorted(needed - plugin.keys())]


def nodes(value, name=""):
    """JSON UI 裡每一個物件和它的鍵名。"""
    if isinstance(value, dict):
        yield name, value
        for key, part in value.items():
            yield from nodes(part, key)
    elif isinstance(value, list):
        for part in value:
            yield from nodes(part, name)


def check_glyph_fonts():
    """圖示字元（U+E200–E2FF）只能畫在 font_type 是 default 的文字裡，其他字型顯示成缺字的方框。"""
    glyph = "[\ue200-\ue2ff]"
    in_source = rf"{glyph}|\\xEE\\x[89AB][0-9A-F]|\\uE2[0-9A-F]{{2}}|\b0xE2[0-9A-F]{{2}}\b|\bHEADSHOT_ICON\b|\bweaponName\("
    using = set()
    for path in [*SRC.rglob("*.cpp"), *SRC.rglob("*.h")]:
        # 字串保留，註解拿掉
        code = re.sub(r'("(?:\\.|[^"\\\n])*")|//[^\n]*|/\*.*?\*/', lambda m: m[1] or " ", read(path), flags=re.S)
        if re.search(in_source, code, re.I):
            using.add(path.relative_to(SRC).as_posix())
    problems = [
        f"{file} 用了圖示字元：把它和畫出文字的控制項加進 check.py 的 GLYPH_TEXTS（那些文字的 font_type 要是 default）"
        for file in sorted(using - GLYPH_TEXTS.keys())
    ]
    problems += [f"check.py 的 GLYPH_TEXTS 裡的 {file} 沒有用到圖示字元，要拿掉" for file in sorted(GLYPH_TEXTS.keys() - using)]

    lines = re.findall(rf'\{{"([\w.]+)",\s*"(?:\\.|[^"\\])*?(?:{glyph}|\\uE2[0-9A-F]{{2}})', read(SRC / "settings/lang/zh_TW.cpp"), re.I)
    problems += [f"zh_TW.cpp 的 {key} 用了圖示字元：確認畫它的文字是 default 字型，再加進 check.py 的 GLYPH_LINES" for key in lines if key not in GLYPH_LINES]

    documents = {path.name: read_json(path) for path in sorted((RESOURCE / "ui").glob("*.json"))}
    for control in sorted(set(GLYPH_TEXTS.values())):
        labels = [
            (name, node)
            for key, value in nodes(documents["hud_screen.json"])
            if key.split("@")[0] == control
            for name, node in nodes(value, key)
            if node.get("type") == "label"
        ]
        if not labels:
            problems.append(f"ui/hud_screen.json 裡找不到 {control}，或裡面沒有文字（check.py 的 GLYPH_TEXTS）")
        problems += [
            f"ui/hud_screen.json 的 {control} 裡，{name} 畫圖示字元，font_type 要是 default（現在是 {node.get('font_type')}）"
            for name, node in labels
            if node.get("font_type") != "default"
        ]
    problems += [
        f"ui/{file} 的 {name} 文字裡有圖示字元，font_type 要是 default（現在是 {node.get('font_type')}）"
        for file, document in documents.items()
        for name, node in nodes(document)
        if isinstance(node.get("text"), str) and re.search(glyph, node["text"]) and node.get("font_type") != "default"
    ]
    return list(dict.fromkeys(problems))


def check_ping_row():
    """側邊欄的訊號格：資源包依「白色 + 延遲的顏色」認出延遲列，代碼要和插件相同。"""
    codes = dict(re.findall(r'\b(\w+)\s*=\s*"(§\w)"', read(SRC / "util/FormatCode.h")))
    colors = re.findall(r"FC::(\w+)", find(SRC / "ui/hud/components/PingText.h", r"color\(int ping\) \{(.*?)\}")[1])
    pack = sorted(re.findall(r"#row - '(§\w§\w)'", read(RESOURCE / "ui/scoreboards.json")))
    return differences("延遲列的顏色代碼", ("PingText.h", sorted(codes["White"] + codes[color] for color in colors)), ("scoreboards.json", pack))


def check_c4_progress():
    header = SRC / "ui/hud/components/C4Progress.h"
    plugin = [int(find(header, rf"{name}\s*=\s*(\d+)")[1]) for name in ("LEAD", "STEP_BITS")]
    pack = [int(n) for n in find(ROOT / "tools/rp/gen_rp.py", r'C4_LEAD, C4_HEAD, C4_OWN_HEAD, C4_BITS = (\d+), "[^"]+", "[^"]+", (\d+)').groups()]
    plugin.append(find(header, r"FILLER\s*=\s*'(.)'")[1])
    pack.append(constant("gen_rp", "C4_FILLER"))
    return differences("安裝與拆除的進度（長度、位元數、補位的字元）", ("C4Progress.h", plugin), ("gen_rp.py 的 C4_LEAD、C4_BITS、C4_FILLER", pack))


def pack_names(file, doc):
    """包的一個檔案：(定義的 [(種類, 名稱)], 用到的 [(種類, 名稱)])。"""
    _, pack, folder, *_ = PurePosixPath(file).parts
    defined, used = [], []

    def define(kind, names):
        defined.extend((kind, name) for name in names)

    def use(kind, names):
        used.extend((kind, name) for name in names)

    if pack == "behavior_pack":
        use("音效", re.findall(r"xblockfire\.[\w.]+", " ".join(strings(doc))))  # /playsound
        if folder == "items":
            item = doc["minecraft:item"]
            define("物品", [item["description"]["identifier"]])
            use("圖示", strings(item["components"].get("minecraft:icon")))
        elif folder == "entities":
            entity = doc["minecraft:entity"]["description"]
            define("實體", [entity["identifier"]])
            use("行為包動畫控制器", strings(entity.get("animations")))
        elif folder == "animation_controllers":
            define("行為包動畫控制器", doc["animation_controllers"])
    elif folder in ("attachables", "entity"):
        key, kind = ("minecraft:attachable", "物品") if folder == "attachables" else ("minecraft:client_entity", "實體")
        shown = doc[key]["description"]
        define(f"{kind}的外觀", [shown["identifier"]])
        if shown["identifier"].startswith("xblockfire:"):
            use(kind, [shown["identifier"]])
        for field, kind in (
            ("materials", "材質"), ("textures", "貼圖"), ("geometry", "模型"), ("animations", "動畫"), ("animation_controllers", "動畫"),
            ("particle_effects", "粒子"), ("sound_effects", "音效"),
        ):
            use(kind, strings(shown.get(field)))
        for controller in shown["render_controllers"]:  # 名稱，或 {名稱: 條件}
            use("渲染控制器", [controller] if isinstance(controller, str) else controller)
    elif folder == "models":
        define("模型", [model["description"]["identifier"] for model in doc["minecraft:geometry"]])
    elif folder in ("animations", "animation_controllers"):
        define("動畫", doc[folder])
    elif folder == "render_controllers":
        define("渲染控制器", doc[folder])
    elif folder == "materials":
        for material in doc["materials"].keys() - {"version"}:  # 名稱:繼承的材質
            name, *parent = material.split(":")
            define("材質", [name])
            use("材質", parent)
    elif folder == "particles":
        particle = doc["particle_effect"]["description"]
        define("粒子", [particle["identifier"]])
        use("貼圖", [particle["basic_render_parameters"]["texture"]])
        use("材質", [particle["basic_render_parameters"]["material"]])
    elif folder == "sounds":
        define("音效", doc["sound_definitions"])
        for sound in doc["sound_definitions"].values():
            use("音效檔", [entry if isinstance(entry, str) else entry["name"] for entry in sound["sounds"]])
    elif folder == "textures" and PurePosixPath(file).name == "item_texture.json":
        define("圖示", doc["texture_data"])
        use("貼圖", strings(doc["texture_data"]))
    elif folder == "ui":
        use("貼圖", re.findall(r"textures/[\w/.]+", "\n".join(strings(doc))))
    return defined, used


def source_names(sounds):
    """插件用到的 [(種類, 名稱, 檔案)]。sounds：定義了的音效，用來展開 "xblockfire.fire." + 槍的名稱。"""
    guns, used = gun_configs(), []
    for path in sorted([*SRC.rglob("*.cpp"), *SRC.rglob("*.h")]):
        file, code = path.relative_to(ROOT).as_posix(), read(path)
        used += [("貼圖", name, file) for name in re.findall(r'"(textures/[\w/.]*\w)"', code)]
        for name in re.findall(r'"(xblockfire\.[\w.]+)"', code):
            built = [sound for sound in sounds if sound.removeprefix(name).removesuffix(".3d") in guns] if name.endswith(".") else []
            used += [("音效", sound, file) for sound in built or [name]]
        if path.relative_to(SRC).parts[0] in ("combat", "core"):  # 其他資料夾還有指令與標籤的名稱
            used += [(None, name, file) for name in re.findall(r'"(xblockfire:\w+)"', code)]
        else:
            used += [("粒子", name, file) for name in re.findall(r'spawnParticle\w*\([^;]*?"(xblockfire:\w+)"', code)]
    return used


def check_contents():
    documents, problems = {}, []
    for path in sorted([*BEHAVIOR.rglob("*"), *RESOURCE.rglob("*")]):
        if path.suffix in (".json", ".material"):
            file = path.relative_to(ROOT).as_posix()
            try:
                documents[file] = read_json(path)
            except ValueError as error:
                problems.append(f"{file} 不是正確的 JSON：{error}")
    if problems:
        return problems  # 不知道這些檔案用到什麼，其他的結果會是錯的

    defined, used = defaultdict(dict), [("貼圖", name, "check.py 的 LOADED_BY_GAME") for name in LOADED_BY_GAME]
    for kind, folder, suffixes in (("貼圖", RESOURCE, (".png", ".tga", ".jpg")), ("音效檔", RESOURCE / "sounds", (".ogg", ".wav", ".fsb"))):
        for path in sorted(folder.rglob("*")):
            if path.suffix in suffixes:
                defined[kind][path.relative_to(RESOURCE).with_suffix("").as_posix()] = path.relative_to(ROOT).as_posix()
    for file, doc in documents.items():
        try:
            defines, uses = pack_names(file, doc)
        except (LookupError, TypeError, AttributeError, ValueError) as error:
            problems.append(f"{file} 的格式和預期的不同：{type(error).__name__}: {error}")
            continue
        for kind, name in defines:
            if name in defined[kind]:
                problems.append(f"{file} 的{kind} {name} 在 {defined[kind][name]} 已經有了")
            defined[kind].setdefault(name, file)
        used += [(kind, name, file) for kind, name in uses]
    behavior = json.dumps([doc for file, doc in documents.items() if file.startswith("packs/behavior_pack/")])
    in_behavior = set(re.findall(r"xblockfire:\w+", behavior))
    for kind, name, file in source_names(list(defined["音效"])):
        if kind or name not in in_behavior:
            used.append((kind or "粒子", name, file))

    folders = {str(PurePosixPath(name).parent) for name in defined["貼圖"]} - SHARED_FOLDERS

    def is_ours(kind, name):
        return "xbf" in name or "xblockfire" in name or kind == "貼圖" and str(PurePosixPath(name).parent) in folders

    needed = set()
    for kind, name, file in used:
        if kind == "貼圖":
            name = re.sub(r"\.(png|tga|jpg)$", "", name)
        if name not in defined[kind] and name not in VANILLA and (not file.startswith(MIXED) or is_ours(kind, name)):
            problems.append(f"{file} 用到的{kind} {name} 不存在（原版的要加進 check.py 的 VANILLA）")
        needed.add((kind, name))
    for kind in ("圖示", "貼圖", "模型", "材質", "動畫", "行為包動畫控制器", "渲染控制器", "粒子", "音效", "音效檔"):
        problems += [
            f"{file} 的{kind} {name} 沒有用到（取代原版的要加進 check.py 的 VANILLA）"
            for name, file in defined[kind].items()
            if (kind, name) not in needed and name not in VANILLA
        ]
    return list(dict.fromkeys(problems))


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


def check_changelog():
    latest = find(ROOT / "CHANGELOG.md", r"(?ms)^## [^\n]*\n(.*?)(?=^## |\Z)")[1]
    entries = [line.lstrip()[2:] for line in latest.splitlines() if line.lstrip().startswith("- ")]
    problems = []
    if len(entries) > CHANGELOG_ENTRIES:
        problems.append(f"最新的版本有 {len(entries)} 條，最多 {CHANGELOG_ENTRIES} 條：把同一個主題的合併")
    for entry in entries:
        length = len(re.sub(r"\*\*|`", "", entry))
        if length > CHANGELOG_LENGTH:
            problems.append(f"有 {length} 字，最多 {CHANGELOG_LENGTH} 字：{entry[:20]}…")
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
        "按住扳機時的減速": check_walking,
        "C4、投擲物與刀的時間": check_other_times,
        "頭頂資訊": check_overhead_tags,
        "隊友的 C4 進度": check_c4_progress,
        "擊殺訊息的圖示": check_feed_icons,
        "圖示字元的字型": check_glyph_fonts,
        "延遲的訊號格": check_ping_row,
        "包的內容": check_contents,
        "包的版本": lambda: check_versions(skipped),
        "更新紀錄的長度": check_changelog,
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
