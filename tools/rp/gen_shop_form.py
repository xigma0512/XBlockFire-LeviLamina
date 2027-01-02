"""Generate the shop (buy menu), the lobby menu and the match results page in packs/resource_pack/ui/server_form.json.

Usage (from the repository root): python tools/rp/gen_shop_form.py [resource_pack_dir]   (default: packs/resource_pack)
Server side: src/xbf/game/ui/form/shop/ShopForm.cpp, lobby/MenuPages.cpp and admin/AdminPage.cpp. Each form is a plain
SimpleForm:
  - the title starts with a marker that selects the layout (and hides the other two form layouts);
  - every button text is "xs" + group letter (GROUPS) + state letter (O owned, N available, X not affordable; more in
    ADMIN_STATE) + ":" + the label. Each group runs the same button factory and only shows its own letter (invisible
    controls take no room in a stack panel).
The lobby menu ("team") has the teams next to the lists of who is in them, the admin menu ("menu") its tabs next to the
page: what a page does not use takes no room, only the lists (teams, weapons to try) have a place of their own.
The results page (src/xbf/game/ui/form/results/ResultsTable.h) is a SimpleForm too: every button is a part of a team's
table, "xr" + team (A D) + kind + ":" + text, drawn as a plain label. H (the team) and T (the title of a column) stay in
place; N (names) and V (values of a column) have one line per player and are scrolled together (common.scrolling_panel).
The lists of the lobby menu (src/xbf/game/ui/form/lobby/TeamLists.h) are buttons of the same kind: "xt" + list (A D U S) +
H (heading) or N (names) + ":" + text. The headings and the score of the admin menu are "xt" + place + "H" + ":" + text.
Only expressions already proven in game are used: '%.Ns' truncation, comparison, and subtracting a literal.
The script replaces its own xbf_shop_* controls and leaves the rest of the file alone; it is idempotent.
"""
import json
import re
import sys
from pathlib import Path

RP = Path(sys.argv[1] if len(sys.argv) > 1 else "packs/resource_pack")
PATH = RP / "ui" / "server_form.json"

SHOP = "§s§h§o§p"
MARKER = {"full": SHOP + "§b§r", "guns": SHOP + "§d§r"}
RESULTS = SHOP + "§e§r"  # these share the prefix: the default form is hidden for them as well
MENU, TEAM = SHOP + "§1§r", SHOP + "§2§r"
MENU_LISTS = "§3§r"  # follows MENU: a page with lists: the teams, the weapons to try

# Must fit the smallest usual GUI space (about 450 x 240 at the default GUI scale).
CARD_H, GAP, HEADER_H, TOP_H, PAD, COL_GAP = 26, 2, 13, 26, 6, 4
COL_W = {"full": 84, "guns": 106}
ICON = 22
MAX_ROWS, MAX_HEADERS = 6, 2  # of one column
HEIGHT = TOP_H + MAX_HEADERS * HEADER_H + MAX_ROWS * (CARD_H + GAP) + PAD
WHITE = "textures/ui/white_background"
GROUPS = "SPCFTA"  # ShopForm.cpp groupLetter; cards of each: 5 4 3 2 5 2 (ShopCatalog.cpp, one per piece of a throwable)
PRIMARIES = [[("P", "主武器 · 均衡"), ("F", "主武器 · 遠距離")], [("C", "主武器 · 近距離")]]
LAYOUTS = {  # columns of (group letter, heading)
    "full": [[("S", "副武器")], *PRIMARIES, [("T", "投擲物")], [("A", "護甲")]],
    "guns": [[("S", "副武器")], *PRIMARIES],
}
TEAM_COLUMN = ("E", "選擇隊伍")
# The longest text is the author of a map, 作者 xigma0512, with 70 of the 75 px a label has.
MENU_COL_W = 106
TEAM_ROWS = 5
HINT = {"full": "點一下購買，再點一次退還", "guns": ""}

SCROLL_W = 8  # the scroll bar and the space around it
TOP_LEFT = {"anchor_from": "top_left", "anchor_to": "top_left"}
BG, HEAD = [0.04, 0.05, 0.07], [0.09, 0.11, 0.14]
STATE = {"O": [0.56, 0.86, 0.36], "N": [0.19, 0.22, 0.27], "X": [0.12, 0.12, 0.14]}
ACCENT = {"O": [0.92, 1.0, 0.72], "N": [0.42, 0.48, 0.56], "X": [0.4, 0.16, 0.16]}


def fill(color, alpha=1.0, layer=1, size=("100%", "100%"), **extra):
    return {"type": "image", "texture": WHITE, "keep_ratio": False, "color": color, "alpha": alpha,
            "size": list(size), "layer": layer, **extra}


def text_binding():
    return {"binding_name": "#form_button_text", "binding_type": "collection", "binding_collection_name": "form_buttons"}


def view(source, target="#visible"):
    return {"binding_type": "view", "source_property_name": source, "target_property_name": target}


def card(cat):
    # a card of the shop is in both layouts, whose columns differ. In the narrow one the text has 53 px and
    # would wrap to a third line, for which there is no room: the longest is 重型護甲(35) with 48 (smooth font: a Chinese
    # character takes about 9 px, a digit 5).
    label_w = MENU_COL_W - ICON - 9 if cat == TEAM_COLUMN[0] else f"100% - {ICON + 9}px"
    is_state = lambda s: [text_binding(), view(f"(('%.4s' * #form_button_text) = 'xs{cat}{s}')")]
    label = "#form_button_text"
    for s in STATE:
        label = f"({label} - 'xs{cat}{s}:')"
    controls = []
    for s in STATE:
        controls.append({f"bg_{s}": fill(STATE[s], 0.95, 1, bindings=is_state(s))})
        controls.append({f"accent_{s}": fill(ACCENT[s], 1.0, 2, (2, "100%"), anchor_from="left_middle",
                                             anchor_to="left_middle", bindings=is_state(s))})
    controls += [
        {"icon": {
            "type": "image", "size": [ICON, ICON], "offset": [4, 0], "layer": 3,
            "anchor_from": "left_middle", "anchor_to": "left_middle",
            "bindings": [
                {"binding_name": "#form_button_texture", "binding_name_override": "#texture",
                 "binding_type": "collection", "binding_collection_name": "form_buttons"},
                {"binding_name": "#form_button_texture_file_system", "binding_name_override": "#texture_file_system",
                 "binding_type": "collection", "binding_collection_name": "form_buttons"},
                view("(not ((#texture = '') or (#texture = 'loading')))"),
            ]}},
        {"dim": fill([0, 0, 0], 0.5, 4, (ICON + 4, "100%"), anchor_from="left_middle", anchor_to="left_middle",
                     offset=[2, 0], bindings=is_state("X"))},
        {"label": {
            "type": "label", "text": "#card_text", "color": [1, 1, 1], "layer": 5, "font_type": "smooth",
            "text_alignment": "left", "line_padding": 0, "size": [label_w, "default"], "offset": [ICON + 8, 0],
            "anchor_from": "left_middle", "anchor_to": "left_middle",
            "bindings": [text_binding(), view(label, "#card_text")]}},
        {"hit@common.button": {
            "$pressed_button_name": "button.form_button_click", "size": ["100%", "100%"], "layer": 6,
            "controls": [
                {"default": {"type": "panel", "size": ["100%", "100%"]}},
                {"hover": fill([1, 1, 1], 0.18)},
                {"pressed": fill([1, 1, 1], 0.34)},
            ],
            "bindings": [{"binding_type": "collection_details", "binding_collection_name": "form_buttons"}]}},
    ]
    return {
        "type": "panel", "size": ["100%", CARD_H + GAP],
        "controls": [{"card": {"type": "panel", "size": ["100%", CARD_H], "anchor_from": "top_left",
                               "anchor_to": "top_left", "controls": controls}}],
        "bindings": [text_binding(), view(f"(('%.3s' * #form_button_text) = 'xs{cat}')")],
    }


def group(control):
    return {
        "type": "stack_panel", "orientation": "vertical", "size": ["100%", "100%c"],
        "anchor_from": "top_left", "anchor_to": "top_left",
        "factory": {"name": "buttons", "control_name": f"server_form.{control}"},
        "collection_name": "form_buttons",
        "bindings": [{"binding_name": "#form_button_length", "binding_name_override": "#collection_length"}],
    }


def heading(text, **extra):
    return {"type": "panel", "size": ["100%", HEADER_H], **extra, "controls": [{"text": {
        "type": "label", "text": text, "color": [0.72, 0.78, 0.86], "font_type": "smooth", "layer": 3,
        "offset": [1, -1], "anchor_from": "left_middle", "anchor_to": "left_middle"}}]}


def column(x, groups, width, **extra):
    controls = []
    for cat, title in groups:
        controls += [{f"heading_{cat}": heading(title, **extra)}, {f"group_{cat}@server_form.xbf_shop_group_{cat}": {}}]
    return {"type": "stack_panel", "orientation": "vertical", "size": [width, "100%c"], "layer": 2,
            "anchor_from": "top_left", "anchor_to": "top_left", "offset": [x, TOP_H], "controls": controls}


def width(layout):
    n = len(LAYOUTS[layout])
    return 2 * PAD + n * COL_W[layout] + (n - 1) * COL_GAP


def panel(layout):
    marker = MARKER[layout]
    return {
        "type": "panel", "size": [width(layout), HEIGHT], "layer": 2,
        "bindings": [{"binding_name": "#title_text"}, view(f"(not ((#title_text - '{marker}') = #title_text))")],
        "controls": [
            {"bg": fill(BG, 0.93)},
            {"top": fill(HEAD, 0.97, 2, ("100%", TOP_H - 4), anchor_from="top_left", anchor_to="top_left")},
            {"title": {
                "type": "label", "text": "#shop_title", "color": [1, 1, 1], "layer": 4, "font_scale_factor": 1.2,
                "offset": [PAD, 5], "anchor_from": "top_left", "anchor_to": "top_left",
                "bindings": [{"binding_name": "#title_text"}, view(f"(#title_text - '{marker}')", "#shop_title")]}},
            {"hint": {
                "type": "label", "text": HINT[layout], "color": [0.55, 0.6, 0.67], "layer": 4, "font_type": "smooth",
                "offset": [PAD + 32, 7], "anchor_from": "top_left", "anchor_to": "top_left"}},
            {"points": {
                "type": "label", "text": "#shop_points", "color": [1, 1, 1], "layer": 4, "font_type": "smooth",
                "text_alignment": "right", "offset": [-26, 7], "anchor_from": "top_right", "anchor_to": "top_right",
                "bindings": [{"binding_name": "#form_text"}, view("#form_text", "#shop_points")]}},
            {"close@common.close_button": {"$close_button_offset": [0, 1], "layer": 10}},
            *[{f"column_{i}": column(PAD + i * (COL_W[layout] + COL_GAP), groups, COL_W[layout])} for i, groups in enumerate(LAYOUTS[layout])],
        ],
    }


# ---- lobby menu ----
def contains(marker):
    return f"(not ((#title_text - '{marker}') = #title_text))"


def frame(marker, size, title, body, columns):
    return {
        "type": "panel", "size": size, "layer": 2,
        "bindings": [{"binding_name": "#title_text"}, view(contains(marker))],
        "controls": [
            {"bg": fill(BG, 0.93)},
            {"top": fill(HEAD, 0.97, 2, ("100%", TOP_H - 4), anchor_from="top_left", anchor_to="top_left")},
            {"title": {
                "type": "label", "text": "#menu_title", "color": [1, 1, 1], "layer": 4, "font_scale_factor": 1.2,
                "offset": [PAD, 5], "anchor_from": "top_left", "anchor_to": "top_left",
                "bindings": [{"binding_name": "#title_text"}, view(title, "#menu_title")]}},
            {"body": {
                "type": "label", "text": "#menu_body", "color": [1, 1, 1], "layer": 4, "font_type": "smooth", **body,
                "bindings": [{"binding_name": "#form_text"}, view("#form_text", "#menu_body")]}},
            {"close@common.close_button": {"$close_button_offset": [0, 1], "layer": 10}},
            *[{f"column_{i}": c} for i, c in enumerate(columns)],
        ],
    }


# ---- admin menu (AdminPage.h) ----
# On one line: the card of a player, and the heading above those of a team.
ADMIN_STATE = {  # background, accent; H: a heading, which cannot be clicked
    "O": (STATE["O"], ACCENT["O"]), "N": (STATE["N"], ACCENT["N"]),
    "S": ([0.18, 0.49, 0.2], ACCENT["O"]),  # start
    "D": (STATE["N"], [1.0, 0.33, 0.33]),   # stops or removes something
    "P": ([0.09, 0.11, 0.14], [0.27, 0.32, 0.39]),  # adds something
    "H": None,
}
TAB_W, COLUMN_W, LINE_H, SCORE_H = 76, 114, 16, 30
COLUMN_CARD_H = 22  # of the three columns, which have a card per map; still room for two lines
CONTENT_X, CONTENT_W = PAD + TAB_W + 6, 3 * COLUMN_W + 2 * COL_GAP
HALF_W = (CONTENT_W - COL_GAP) // 2
ADMIN_CARDS = {  # letter: width, height, centered
    "N": (TAB_W, CARD_H, False), "W": (CONTENT_W, CARD_H, True),
    **{letter: (COLUMN_W, COLUMN_CARD_H, False) for letter in "MGK"},
    **{letter: (HALF_W, CARD_H, False) for letter in "LR"},
    **{letter: (COLUMN_W, LINE_H, False) for letter in "IJU"},
}
ADMIN_HEADINGS = "MGKLR"
MENU_H = 234  # with five maps, the first page takes all of it; a sixth map needs a scrolling page
LISTS_Y = TOP_H + CARD_H + 2 * GAP  # below the one wide card
LISTS_H = MENU_H - LISTS_Y - PAD


def admin_card(letter):
    card_w, card_h, centered = ADMIN_CARDS[letter]
    is_state = lambda s: f"(('%.4s' * #form_button_text) = 'xs{letter}{s}')"
    text = "#form_button_text"
    for s in ADMIN_STATE:
        text = f"({text} - 'xs{letter}{s}:')"
    controls = []
    for s, colors in ADMIN_STATE.items():
        if colors is None:
            continue
        shown = [text_binding(), view(is_state(s))]
        controls.append({f"bg_{s}": fill(colors[0], 0.95, 1, bindings=shown)})
        controls.append({f"accent_{s}": fill(colors[1], 1.0, 2, (2, "100%"), anchor_from="left_middle",
                                             anchor_to="left_middle", bindings=shown)})
    # A line that is too long is cut off by the card, two of them never wrap.
    anchor = "center" if centered else "left_middle"
    controls += [
        {"label": {
            "type": "label", "text": "#card_text", "color": [1, 1, 1], "layer": 5, "font_type": "smooth",
            "text_alignment": "center" if centered else "left", "line_padding": 0, "size": ["default", "default"],
            "offset": [0 if centered else 7, 0], "anchor_from": anchor, "anchor_to": anchor, "localize": False,
            "bindings": [text_binding(), view(text, "#card_text")]}},
        {"button": {
            "type": "panel", "size": ["100%", "100%"], "layer": 6,
            "bindings": [text_binding(), view(f"(not {is_state('H')})")],
            "controls": [{"hit@common.button": {
                "$pressed_button_name": "button.form_button_click", "size": ["100%", "100%"],
                "controls": [
                    {"default": {"type": "panel", "size": ["100%", "100%"]}},
                    {"hover": fill([1, 1, 1], 0.18)},
                    {"pressed": fill([1, 1, 1], 0.34)},
                ],
                "bindings": [{"binding_type": "collection_details", "binding_collection_name": "form_buttons"}]}}]}},
    ]
    return {
        "type": "panel", "size": [card_w, card_h + GAP],
        "controls": [{"card": {"type": "panel", "size": ["100%", card_h], "clips_children": True, **TOP_LEFT,
                               "controls": controls}}],
        "bindings": [text_binding(), view(f"(('%.3s' * #form_button_text) = 'xs{letter}')")],
    }


def admin_heading(letter):
    # Also an empty one keeps its height: the columns next to each other begin at the same place.
    score = letter == "Q"
    anchor = "center" if score else "left_middle"
    label = {
        "type": "label", "text": "#cell_text", "color": [1, 1, 1] if score else [0.72, 0.78, 0.86], "layer": 3,
        "font_type": "smooth", "text_alignment": "center" if score else "left", "localize": False,
        "size": ["default", "default"], "offset": [0, 0] if score else [1, -1], "anchor_from": anchor, "anchor_to": anchor,
        "bindings": [text_binding(), view(f"(#form_button_text - 'xt{letter}H:')", "#cell_text")]}
    text = {"text": label}
    return {
        "type": "panel", "size": [CONTENT_W if score else COLUMN_W, SCORE_H + GAP if score else HEADER_H],
        "controls": [{"box": {**fill([0.12, 0.14, 0.18], 0.95, 1, ("100%", SCORE_H), **TOP_LEFT), "controls": [text]}}]
        if score else [text],
        "bindings": [text_binding(), view(f"(('%.4s' * #form_button_text) = 'xt{letter}H')")],
    }


def admin_groups(letter, x, heading_too=True):
    controls = [{f"heading_{letter}@server_form.xbf_shop_group_{letter}H": {}}] if heading_too else []
    controls.append({f"group_{letter}@server_form.xbf_shop_group_{letter}": {}})
    return {f"column_{letter}": {
        "type": "stack_panel", "orientation": "vertical", "size": [ADMIN_CARDS[letter][0], "100%c"], **TOP_LEFT,
        "offset": [x, 0], "controls": controls}}


def side_by_side(letters, **extra):
    controls, x = [], 0
    for letter in letters:
        controls.append(admin_groups(letter, x, letter in ADMIN_HEADINGS))
        x += ADMIN_CARDS[letter][0] + COL_GAP
    return {"type": "panel", "size": ["100%", "100%cm"], **TOP_LEFT, "controls": controls, **extra}


def menu_panel():
    tabs = {**admin_groups("N", 0, False)["column_N"], "layer": 2, "offset": [PAD, TOP_H]}
    page = {
        "type": "stack_panel", "orientation": "vertical", "size": [CONTENT_W, "100%c"], "layer": 2, **TOP_LEFT,
        "offset": [CONTENT_X, TOP_H],
        "controls": [
            {"score@server_form.xbf_shop_group_QH": {}},
            {"wide@server_form.xbf_shop_group_W": {}},
            {"three": side_by_side("MGK")},
            {"two": side_by_side("LR")},
        ],
    }
    lists = {
        "type": "panel", "size": [CONTENT_W + SCROLL_W, LISTS_H], "layer": 2, **TOP_LEFT, "offset": [CONTENT_X, LISTS_Y],
        "bindings": [{"binding_name": "#title_text"}, view(contains(MENU_LISTS))],
        "controls": [{"rows@common.scrolling_panel": {**scrolling("xbf_shop_admin_lists", ["100%", LISTS_H]), "offset": [0, 0]}}],
    }
    return frame(
        MENU, [CONTENT_X + CONTENT_W + SCROLL_W, MENU_H], f"((#title_text - '{MENU}') - '{MENU_LISTS}')",
        {"text_alignment": "right", "offset": [-26, 7], "anchor_from": "top_right", "anchor_to": "top_right"},
        [tabs, page, lists])


# ---- match results ----
NAME_W, VALUE_W, VALUES = 110, 38, 7       # value columns: kills deaths assists damage headshots plants defuses
TABLE_H, TABLE_GAP, HEAD_H = 98, 5, 16     # a line is 16 px: five rows are visible (ResultsTable.h VISIBLE_ROWS)
TEAM_COLOR = {"A": [1.0, 0.67, 0.0], "D": [0.33, 1.0, 1.0]}
RESULTS_W = 2 * PAD + 6 + NAME_W + VALUES * VALUE_W + SCROLL_W


def text_cell(tag, name_width=None):
    # A button that is nothing but a text. With `name_width`: of player names.
    shown = [text_binding(), view(f"(('%.4s' * #form_button_text) = '{tag}')")]
    label = {
        "type": "label", "text": "#cell_text", "color": [1, 1, 1], "layer": 4, "font_type": "smooth", "line_padding": 2,
        "localize": False,  # the translation takes the percent signs out
        **TOP_LEFT,
    }
    content = view(f"(#form_button_text - '{tag}:')", "#cell_text")
    if name_width is None:
        return {**label, "text_alignment": "center", "size": [VALUE_W, "default"], "bindings": [*shown, content]}
    # a name that is too long is cut off: on a second line it would push the names below it away from their values
    return {
        "type": "panel", "size": [name_width, "100%c"], "clips_children": True, **TOP_LEFT, "bindings": shown,
        "controls": [{"text": {**label, "size": ["default", "default"], "bindings": [text_binding(), content]}}],
    }


def text_group(cell, offset):
    # "100%cm": the height of the highest visible cell
    return {
        "type": "stack_panel", "orientation": "horizontal", "size": ["100%c", "100%cm"], "layer": 3,
        **TOP_LEFT, "offset": offset,
        "factory": {"name": "buttons", "control_name": f"server_form.{cell}"},
        "collection_name": "form_buttons",
        "bindings": [{"binding_name": "#form_button_length", "binding_name_override": "#collection_length"}],
    }


def result_groups(team, kinds):
    return [{f"group_{kind}@server_form.xbf_shop_result_group_{team}{kind}": {}} for kind in kinds]


def result_rows(team):
    return {"type": "panel", "size": ["100%", "100%cm + 1px"], **TOP_LEFT, "controls": result_groups(team, "NV")}


def scrolling(content, size):
    # below the heading
    return {
        "size": size, "offset": [0, HEAD_H], "layer": 3, **TOP_LEFT,
        "$show_background": False, "$scrolling_content": f"server_form.{content}",
        "$scroll_size": [4, "100% - 4px"], "$scroll_size_touch": [4, "100% - 4px"],
        # touch screens have no bar by default: nothing would say that there are more rows
        "$scroll_box_visible_touch": True, "$allow_scrolling_even_when_content_fits": False}


def result_table(index, team):
    return {
        "type": "panel", "size": [RESULTS_W - 2 * PAD, TABLE_H], "layer": 2,
        **TOP_LEFT, "offset": [PAD, TOP_H + index * (TABLE_H + TABLE_GAP)],
        "controls": [
            {"bg": fill([0.12, 0.14, 0.18], 0.95)},
            {"head": fill([0.19, 0.22, 0.27], 0.95, 2, ("100%", HEAD_H), **TOP_LEFT)},
            {"accent": fill(TEAM_COLOR[team], 1.0, 3, (2, "100%"), anchor_from="left_middle", anchor_to="left_middle")},
            *result_groups(team, "HT"),
            {"rows@common.scrolling_panel": scrolling(f"xbf_shop_result_rows_{team}", ["100%", TABLE_H - HEAD_H])},
        ],
    }


# ---- the lists of the lobby menu ----
LIST_W, LIST_GAP, LIST_ROWS = 104, 2, 11  # eleven players are visible, more can be scrolled to
LIST_X, LIST_H = PAD + MENU_COL_W + 8, HEAD_H + LIST_ROWS * 16 + 3
HALF_H = (LIST_H - 3) // 2
LISTS = {  # TeamLists.cpp: x, y, height, color
    "A": (0, 0, LIST_H, TEAM_COLOR["A"]),
    "D": (1, 0, LIST_H, TEAM_COLOR["D"]),
    "U": (2, 0, HALF_H, [1.0, 1.0, 1.0]),
    "S": (2, LIST_H - HALF_H, HALF_H, [0.6, 0.6, 0.6]),
}


def team_list(letter):
    x, y, height, color = LISTS[letter]
    return {
        "type": "panel", "size": [LIST_W, height], "layer": 2,
        **TOP_LEFT, "offset": [LIST_X + x * (LIST_W + LIST_GAP), TOP_H + y],
        "controls": [
            {"bg": fill([0.12, 0.14, 0.18], 0.95)},
            {"head": fill([0.19, 0.22, 0.27], 0.95, 2, ("100%", HEAD_H), **TOP_LEFT)},
            {"accent": fill(color, 1.0, 3, ("100%", 1), **TOP_LEFT, offset=[0, HEAD_H - 1])},
            {f"heading@server_form.xbf_shop_list_group_{letter}H": {}},
            {"rows@common.scrolling_panel": scrolling(f"xbf_shop_list_rows_{letter}", ["100%", height - HEAD_H])},
        ],
    }


def team_panel():
    columns = [column(PAD, [TEAM_COLUMN], MENU_COL_W), *map(team_list, LISTS)]
    return frame(
        TEAM, [LIST_X + 3 * LIST_W + 2 * LIST_GAP + PAD, TOP_H + LIST_H + PAD], f"(#title_text - '{TEAM}')",
        # the map and the mode, below the cards
        {"text_alignment": "left", "line_padding": 2, "size": [MENU_COL_W, "default"],
         "offset": [PAD + 1, TOP_H + HEADER_H + TEAM_ROWS * (CARD_H + GAP) + 4], **TOP_LEFT},
        columns)


def list_rows(letter):
    return {"type": "panel", "size": ["100%", "100%cm + 1px"], **TOP_LEFT,
            "controls": [{f"names@server_form.xbf_shop_list_group_{letter}N": {}}]}


def results_panel():
    return {
        "type": "panel", "size": [RESULTS_W, TOP_H + 2 * TABLE_H + TABLE_GAP + PAD], "layer": 2,
        "bindings": [{"binding_name": "#title_text"}, view(f"(not ((#title_text - '{RESULTS}') = #title_text))")],
        "controls": [
            {"bg": fill(BG, 0.93)},
            {"top": fill(HEAD, 0.97, 2, ("100%", TOP_H - 4), anchor_from="top_left", anchor_to="top_left")},
            {"title": {
                "type": "label", "text": "#results_title", "color": [0.72, 0.78, 0.86], "layer": 4, "font_type": "smooth",
                "offset": [PAD, 7], "anchor_from": "top_left", "anchor_to": "top_left",
                "bindings": [{"binding_name": "#title_text"}, view(f"(#title_text - '{RESULTS}')", "#results_title")]}},
            {"outcome": {
                "type": "label", "text": "#results_outcome", "color": [1, 1, 1], "layer": 4, "font_scale_factor": 1.3,
                "text_alignment": "center", "offset": [0, 5], "anchor_from": "top_middle", "anchor_to": "top_middle",
                "bindings": [{"binding_name": "#form_text"}, view("#form_text", "#results_outcome")]}},
            {"close@common.close_button": {"$close_button_offset": [0, 1], "layer": 10}},
            *[{f"table_{team}": result_table(i, team)} for i, team in enumerate("AD")],
        ],
    }


def main():
    raw = PATH.read_text(encoding="utf-8")
    raw = re.sub(r'("(?:\\.|[^"\\])*")|//[^\n]*|/\*.*?\*/', lambda m: m.group(1) or "", raw, flags=re.S)
    doc = {k: v for k, v in json.loads(raw).items() if not k.startswith("xbf_shop_")}

    forms = [c for c in doc["long_form"]["controls"] if not next(iter(c)).startswith("xbf_shop_")]
    # the default form hides itself when a layout marker is present
    default = next(iter(forms[0].values()))
    default["bindings"][1]["source_property_name"] = f"((#title_text - '{SHOP}') = #title_text)"
    for layout in LAYOUTS:
        forms.append({f"xbf_shop_{layout}@server_form.xbf_shop_panel_{layout}": {}})
        doc[f"xbf_shop_panel_{layout}"] = panel(layout)
    forms.append({"xbf_shop_results@server_form.xbf_shop_panel_results": {}})
    doc["xbf_shop_panel_results"] = results_panel()
    for name, lobby in (("menu", menu_panel()), ("team", team_panel())):
        forms.append({f"xbf_shop_{name}@server_form.xbf_shop_panel_{name}": {}})
        doc[f"xbf_shop_panel_{name}"] = lobby
    for team in "AD":
        doc[f"xbf_shop_result_rows_{team}"] = result_rows(team)
        for kind in "HTNV":
            names = kind in "HN"
            doc[f"xbf_shop_result_group_{team}{kind}"] = text_group(
                f"xbf_shop_result_cell_{team}{kind}", [6 if names else 6 + NAME_W, 1])
            doc[f"xbf_shop_result_cell_{team}{kind}"] = text_cell(f"xr{team}{kind}", NAME_W if names else None)
    for letter in LISTS:
        doc[f"xbf_shop_list_rows_{letter}"] = list_rows(letter)
        for kind in "HN":
            cell = f"xbf_shop_list_cell_{letter}{kind}"
            doc[f"xbf_shop_list_group_{letter}{kind}"] = text_group(cell, [4, 1])
            doc[cell] = text_cell(f"xt{letter}{kind}", LIST_W - 4 - SCROLL_W)
    doc["xbf_shop_admin_lists"] = side_by_side("IJU", size=["100%", "100%cm + 1px"])
    for letter in ADMIN_CARDS:
        doc[f"xbf_shop_group_{letter}"] = group(f"xbf_shop_card_{letter}")
        doc[f"xbf_shop_card_{letter}"] = admin_card(letter)
    for letter in ADMIN_HEADINGS + "Q":
        doc[f"xbf_shop_group_{letter}H"] = group(f"xbf_shop_heading_{letter}")
        doc[f"xbf_shop_heading_{letter}"] = admin_heading(letter)
    doc["long_form"]["controls"] = forms
    for cat in GROUPS + TEAM_COLUMN[0]:
        doc[f"xbf_shop_group_{cat}"] = group(f"xbf_shop_card_{cat}")
        doc[f"xbf_shop_card_{cat}"] = card(cat)
    PATH.write_text(json.dumps(doc, indent=2, ensure_ascii=False) + "\n", encoding="utf-8", newline="\n")
    print("ok", {k: (width(k), HEIGHT) for k in LAYOUTS})


if __name__ == "__main__":
    main()
